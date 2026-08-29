#include "rpc_protocol.hpp"
#include <iostream>
#include <cstring>
#include <unistd.h>
#include <arpa/inet.h>

// Client Stub Class (Proxy Pattern)
class MathRpcClient {
public:
    explicit MathRpcClient(std::string ip, int port) 
        : server_ip_(std::move(ip)), server_port_(port) {}

    // Public method mimics local execution
    int32_t Add(int32_t a, int32_t b) {
        return invoke_rpc(FunctionId::ADD, a, b);
    }

    int32_t Multiply(int32_t a, int32_t b) {
        return invoke_rpc(FunctionId::MULTIPLY, a, b);
    }

private:
    std::string server_ip_;
    int server_port_;

    int32_t invoke_rpc(FunctionId func_id, int32_t a, int32_t b) {
        int sock_fd = socket(AF_INET, SOCK_STREAM, 0);
        if (sock_fd < 0) {
            throw std::runtime_error("Failed to create socket");
        }

        sockaddr_in server_addr{};
        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(server_port_);
        inet_pton(AF_INET, server_ip_.c_str(), &server_addr.sin_addr);

        if (connect(sock_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
            close(sock_fd);
            throw std::runtime_error("Connection to RPC server failed");
        }

        // 1. Marshalling Request
        RpcRequestHeader header{sizeof(MathRequestPayload), func_id};
        MathRequestPayload payload{a, b};

        write(sock_fd, &header, sizeof(header));
        write(sock_fd, &payload, sizeof(payload));

        // 2. Unmarshalling Response
        RpcResponse response{};
        read(sock_fd, &response, sizeof(response));

        close(sock_fd);

        if (response.status_code != 0) {
            throw std::runtime_error("RPC Server execution failure");
        }

        return response.result;
    }
};

int main() {
    try {
        MathRpcClient client("127.0.0.1", RPC_PORT);

        std::cout << "[Client] Invoking remote Add(35, 15)...\n";
        int32_t sum = client.Add(35, 15);
        std::cout << "[Client] Result: " << sum << "\n";

        std::cout << "[Client] Invoking remote Multiply(6, 7)...\n";
        int32_t product = client.Multiply(6, 7);
        std::cout << "[Client] Result: " << product << "\n";

    } catch (const std::exception& ex) {
        std::cerr << "[Client Error] " << ex.what() << "\n";
        return 1;
    }

    return 0;
}