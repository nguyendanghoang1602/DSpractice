// Native C++17 integration tests. No Python runtime or test framework needed.
#include "../RPC/server_core.hpp"
#include "../RPC/client_stub.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <thread>

namespace fs = std::filesystem;

void check(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

struct WorkingDirectory {
    fs::path old_directory = fs::current_path();
    fs::path sandbox;
    WorkingDirectory() {
        auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        sandbox = fs::temp_directory_path() / ("cpp_rpc_test_" + std::to_string(stamp));
        fs::create_directories(sandbox);
        fs::current_path(sandbox);
    }
    ~WorkingDirectory() {
        fs::current_path(old_directory);
        std::error_code error;
        fs::remove_all(sandbox, error);
    }
};

// Run the REAL RPC framing and dispatch code over 127.0.0.1 at an ephemeral port.
// Each fixture handles a single network connection in a separate C++ thread.
class ServerFixture {
    socket_t listener_ = bad_socket;
    std::thread worker_;
    std::exception_ptr error_;
    std::string port_;
public:
    ServerFixture() {
        listener_ = rpc::listen_tcp("0");
        sockaddr_in address{};
#ifdef _WIN32
        int address_length = sizeof(address);
#else
        socklen_t address_length = sizeof(address);
#endif
        if (getsockname(listener_, reinterpret_cast<sockaddr*>(&address),
                        &address_length) != 0)
            throw std::runtime_error("getsockname failed");
        port_ = std::to_string(ntohs(address.sin_port));
        worker_ = std::thread([this]() {
            const socket_t peer = accept(listener_, nullptr, nullptr);
            if (peer == bad_socket) return;
            try {
                UploadSession upload;
                rpc::Message request;
                while (rpc::receive_message(peer, request))
                    rpc::send_message(peer, dispatch(request, upload));
            } catch (...) {
                error_ = std::current_exception();
            }
            close_socket(peer);
        });
    }
    ServerFixture(const ServerFixture&) = delete;
    ServerFixture& operator=(const ServerFixture&) = delete;
    const std::string& port() const { return port_; }
    void finish() {
        if (worker_.joinable()) worker_.join();
        if (error_) std::rethrow_exception(error_);
    }
    ~ServerFixture() {
        // Wake a waiting accept() if the test did not manage to connect.
        if (worker_.joinable()) {
            try {
                socket_t wake = rpc::connect_tcp("127.0.0.1", port_);
                close_socket(wake);
            } catch (...) {}
            worker_.join();
        }
        if (listener_ != bad_socket) close_socket(listener_);
    }
};

std::vector<uint8_t> read_file(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    check(static_cast<bool>(input), "Missing output file: " + path.string());
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(input),
                                std::istreambuf_iterator<char>());
}

void upload(FileTransferStub& stub, const std::string& filename,
            const std::vector<uint8_t>& bytes, bool wrong_checksum = false,
            size_t stop_after = static_cast<size_t>(-1)) {
    stub.begin_upload(filename, static_cast<uint64_t>(bytes.size()));
    const size_t limit = std::min(bytes.size(), stop_after);
    uint64_t checksum = rpc::FNV_OFFSET;
    for (size_t pos = 0; pos < limit;) {
        const size_t length = std::min<size_t>(rpc::CHUNK_SIZE, limit - pos);
        stub.write_chunk(bytes.data() + pos, length);
        checksum = rpc::update_hash(checksum, bytes.data() + pos, length);
        pos += length;
    }
    stub.finish_upload(wrong_checksum ? (checksum ^ 1ULL) : checksum);
}

bool throws_with(const std::function<void()>& work, const std::string& phrase) {
    try { work(); }
    catch (const std::exception& ex) {
        return std::string(ex.what()).find(phrase) != std::string::npos;
    }
    return false;
}

int main() {
    try {
        [[maybe_unused]] NetworkInit network;
        WorkingDirectory work;
        int passed = 0;
        auto test = [&](const std::string& name, const std::function<void()>& action) {
            action();
            std::cout << "[PASS] " << name << "\n";
            ++passed;
        };

        test("text file via RPC network", []() {
            const std::vector<uint8_t> bytes{'H','e','l','l','o',' ','f','r','o','m',' ','R','P','C','\n'};
            ServerFixture server;
            {
                FileTransferStub stub("127.0.0.1", server.port());
                upload(stub, "hello.txt", bytes);
            }
            server.finish();
            check(read_file("received/hello.txt") == bytes, "Text file differs");
        });
        test("empty file via RPC network", []() {
            const std::vector<uint8_t> bytes;
            ServerFixture server;
            {
                FileTransferStub stub("127.0.0.1", server.port());
                upload(stub, "empty.bin", bytes);
            }
            server.finish();
            check(read_file("received/empty.bin") == bytes, "Empty file differs");
        });
        test("180000-byte binary file in multiple chunks", []() {
            std::vector<uint8_t> bytes(180000);
            for (size_t i = 0; i < bytes.size(); ++i)
                bytes[i] = static_cast<uint8_t>((i * 37 + 91) & 255);
            ServerFixture server;
            {
                FileTransferStub stub("127.0.0.1", server.port());
                upload(stub, "binary.bin", bytes);
            }
            server.finish();
            check(read_file("received/binary.bin") == bytes, "Binary file differs");
        });
        test("existing destination cannot be overwritten", []() {
            ServerFixture server;
            {
                FileTransferStub stub("127.0.0.1", server.port());
                check(throws_with([&]() { stub.begin_upload("hello.txt", 1); },
                                  "already exists"), "Overwrite was not blocked");
            }
            server.finish();
        });
        test("unsafe path rejected", []() {
            ServerFixture server;
            {
                FileTransferStub stub("127.0.0.1", server.port());
                check(throws_with([&]() { stub.begin_upload("../escape.txt", 1); },
                                  "Invalid filename"), "Path traversal accepted");
            }
            server.finish();
            check(!fs::exists("escape.txt"), "Created an unexpected file");
        });
        test("wrong checksum rejected and temporary file removed", []() {
            const std::vector<uint8_t> bytes{1, 2, 3, 4, 5};
            ServerFixture server;
            {
                FileTransferStub stub("127.0.0.1", server.port());
                check(throws_with([&]() { upload(stub, "badcheck.bin", bytes, true); },
                                  "checksum mismatch"), "Bad checksum accepted");
            }
            server.finish();
            check(!fs::exists("received/badcheck.bin.part"), "Temporary file was not removed");
            check(!fs::exists("received/badcheck.bin"), "Corrupted file was finalized");
        });
        test("incomplete upload rejected", []() {
            const std::vector<uint8_t> bytes{5, 4, 3, 2, 1};
            ServerFixture server;
            {
                FileTransferStub stub("127.0.0.1", server.port());
                check(throws_with([&]() { upload(stub, "short.bin", bytes, false, 3); },
                                  "checksum mismatch"), "Short upload accepted");
            }
            server.finish();
            check(!fs::exists("received/short.bin.part"), "Short upload part file remained");
        });
        test("oversized chunk rejected", []() {
            std::vector<uint8_t> bytes(rpc::CHUNK_SIZE + 1, 42);
            ServerFixture server;
            {
                FileTransferStub stub("127.0.0.1", server.port());
                stub.begin_upload("largechunk.bin", bytes.size());
                check(throws_with([&]() { stub.write_chunk(bytes.data(), bytes.size()); },
                                  "Invalid chunk size"), "Oversized chunk accepted");
            }
            server.finish();
            check(!fs::exists("received/largechunk.bin.part"), "Chunk part file remained");
        });
        std::cout << "All " << passed << " C++ integration tests passed.\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "[FAIL] " << ex.what() << "\n";
        return 1;
    }
}
