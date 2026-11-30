#include "client_stub.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;

int main(int argc, char** argv) {
    if (argc < 2 || argc > 4) {
        std::cerr << "Usage: rpc_client <file> [host=127.0.0.1] [port=5050]\n";
        return 1;
    }
    try {
        [[maybe_unused]] NetworkInit network;
        const fs::path source = fs::u8path(argv[1]);
        if (!fs::is_regular_file(source))
            throw std::runtime_error("Input is not a regular file");
        const std::string name = source.filename().string();
        if (!rpc::valid_name(name))
            throw std::runtime_error("Use only ASCII letters, digits, dots, dashes or underscores in filenames");
        const uint64_t size = fs::file_size(source);
        std::ifstream input(source, std::ios::binary);
        if (!input) throw std::runtime_error("Cannot open input file");

        FileTransferStub service(argc > 2 ? argv[2] : "127.0.0.1",
                                 argc > 3 ? argv[3] : "5050");
        service.begin_upload(name, size);
        std::vector<uint8_t> block(rpc::CHUNK_SIZE);
        uint64_t sent = 0, checksum = rpc::FNV_OFFSET;
        while (sent < size) {
            const size_t n = static_cast<size_t>(
                std::min<uint64_t>(block.size(), size - sent));
            input.read(reinterpret_cast<char*>(block.data()),
                       static_cast<std::streamsize>(n));
            if (static_cast<size_t>(input.gcount()) != n)
                throw std::runtime_error("Source file changed during transfer");
            checksum = rpc::update_hash(checksum, block.data(), n);
            service.write_chunk(block.data(), n);
            sent += n;
        }
        service.finish_upload(checksum);
        std::cout << "Upload successful: " << name << " (" << sent
                  << " bytes; FNV-1a verified)\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Upload failed: " << ex.what() << "\n";
        return 1;
    }
}
