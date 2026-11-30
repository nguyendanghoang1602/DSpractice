#include "server_core.hpp"

int main(int argc, char** argv) {
    try {
        [[maybe_unused]] NetworkInit network;
        const std::string port = argc > 1 ? argv[1] : "5050";
        const socket_t listener = rpc::listen_tcp(port);
        std::cout << "RPC file server listening on 127.0.0.1:" << port << "\n";
        for (;;) {
            const socket_t peer = accept(listener, nullptr, nullptr);
            if (peer == bad_socket) continue;
            std::cout << "Client connected\n";
            {
                UploadSession upload;
                try {
                    rpc::Message request;
                    while (rpc::receive_message(peer, request))
                        rpc::send_message(peer, dispatch(request, upload));
                } catch (const std::exception& ex) {
                    std::cerr << "Connection error: " << ex.what() << "\n";
                }
            }
            close_socket(peer);
        }
    } catch (const std::exception& ex) {
        std::cerr << "Server error: " << ex.what() << "\n";
        return 1;
    }
}
