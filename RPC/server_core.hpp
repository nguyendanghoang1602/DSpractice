#pragma once
#include "rpc.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;

struct UploadSession {
    std::ofstream stream;
    fs::path temporary, destination;
    uint64_t expected = 0, received = 0, digest = rpc::FNV_OFFSET;
    bool active = false;

    void abort() {
        if (stream.is_open()) stream.close();
        if (!temporary.empty()) {
            std::error_code ec;
            fs::remove(temporary, ec);
        }
        active = false;
        temporary.clear();
    }
    ~UploadSession() { abort(); }
};

// Dispatch one named RPC request. A non-zero status carries an error message.
inline rpc::Message dispatch(const rpc::Message& request, UploadSession& upload) {
    rpc::Message reply{request.id, request.method, 0, {}};
    try {
        size_t position = 0;
        if (request.method == rpc::BEGIN_UPLOAD) {
            if (upload.active) throw std::runtime_error("An upload is already active");
            const std::string name = rpc::take_string(request.body, position);
            const uint64_t size = rpc::take_u64(request.body, position);
            if (position != request.body.size() || !rpc::valid_name(name))
                throw std::runtime_error("Invalid filename or metadata");

            fs::create_directories("received");
            const fs::path destination = fs::path("received") / name;
            const fs::path temporary = fs::path("received") / (name + ".part");
            if (fs::exists(destination) || fs::exists(temporary))
                throw std::runtime_error("Target file already exists");

            upload.destination = destination;
            upload.temporary = temporary;
            upload.stream.open(temporary, std::ios::binary | std::ios::trunc);
            if (!upload.stream) throw std::runtime_error("Cannot create destination file");
            upload.expected = size;
            upload.received = 0;
            upload.digest = rpc::FNV_OFFSET;
            upload.active = true;
            std::cout << "Receiving " << name << " (" << size << " bytes)\n";
        } else if (request.method == rpc::WRITE_CHUNK) {
            if (!upload.active) throw std::runtime_error("No active upload");
            const uint32_t length = rpc::take_u32(request.body, position);
            if (length > rpc::CHUNK_SIZE || length != request.body.size() - position ||
                upload.received > upload.expected || length > upload.expected - upload.received)
                throw std::runtime_error("Invalid chunk size");

            upload.stream.write(
                reinterpret_cast<const char*>(request.body.data() + position), length);
            if (!upload.stream) throw std::runtime_error("Disk write failed");
            upload.digest = rpc::update_hash(
                upload.digest, request.body.data() + position, length);
            upload.received += length;
        } else if (request.method == rpc::FINISH_UPLOAD) {
            if (!upload.active) throw std::runtime_error("No active upload");
            const uint64_t checksum = rpc::take_u64(request.body, position);
            if (position != request.body.size() || upload.received != upload.expected ||
                checksum != upload.digest)
                throw std::runtime_error("Size or FNV-1a checksum mismatch");

            upload.stream.close();
            if (upload.stream.fail()) throw std::runtime_error("Failed to close output file");
            fs::rename(upload.temporary, upload.destination);
            upload.temporary.clear();
            upload.active = false;
            std::cout << "Saved " << upload.destination.string() << " (checksum matched)\n";
        } else {
            throw std::runtime_error("Unknown RPC method");
        }
    } catch (const std::exception& ex) {
        reply.status = 1;
        rpc::append_string(reply.body, ex.what());
        upload.abort();
    }
    return reply;
}
