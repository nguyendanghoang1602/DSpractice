#pragma once
#include "rpc.hpp"

// Presents remote calls as ordinary C++ methods.
class FileTransferStub {
    socket_t connection_;
    uint32_t next_request_id_ = 1;

    void call(uint32_t method, const std::vector<uint8_t>& body) {
        const uint32_t id = next_request_id_++;
        rpc::send_message(connection_, rpc::Message{id, method, 0, body});
        rpc::Message reply;
        if (!rpc::receive_message(connection_, reply) ||
            reply.id != id || reply.method != method)
            throw std::runtime_error("Invalid RPC response");
        if (reply.status != 0) {
            size_t offset = 0;
            throw std::runtime_error("Server rejected RPC: " +
                                     rpc::take_string(reply.body, offset));
        }
    }

public:
    FileTransferStub(const std::string& host, const std::string& port)
        : connection_(rpc::connect_tcp(host, port)) {}
    FileTransferStub(const FileTransferStub&) = delete;
    FileTransferStub& operator=(const FileTransferStub&) = delete;
    ~FileTransferStub() { close_socket(connection_); }

    void begin_upload(const std::string& name, uint64_t size) {
        std::vector<uint8_t> body;
        rpc::append_string(body, name);
        rpc::append_u64(body, size);
        call(rpc::BEGIN_UPLOAD, body);
    }
    void write_chunk(const uint8_t* bytes, size_t length) {
        std::vector<uint8_t> body;
        rpc::append_u32(body, static_cast<uint32_t>(length));
        body.insert(body.end(), bytes, bytes + length);
        call(rpc::WRITE_CHUNK, body);
    }
    void finish_upload(uint64_t checksum) {
        std::vector<uint8_t> body;
        rpc::append_u64(body, checksum);
        call(rpc::FINISH_UPLOAD, body);
    }
};
