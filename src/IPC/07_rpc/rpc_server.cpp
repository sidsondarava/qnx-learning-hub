#include "rpc_protocol.hpp"
#include <iostream>
#include <cstring>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>

// Core business functions to expose
int32_t service_add(int32_t a, int32_t b) {
    return a + b;
}

int32_t service_multiply(int32_t a, int32_t b) {
    return a * b;
}

// Server Skeleton / Dispatcher
RpcResponse dispatch_call(FunctionId func_id, const MathRequestPayload& args) {
    RpcResponse resp{};
    resp.status_code = 0;

    switch (func_id) {
        case FunctionId::ADD:
            resp.result = service_add(args.a, args.b);
            break;
        case FunctionId::MULTIPLY:
            resp.result = service_multiply(args.a, args.b);
            break;
        default:
            resp.status_code = -1; // Unknown function
            resp.result = 0;
            break;
    }
    return resp;
}

int main() {
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        std::cerr << "Socket creation failed.\n";
        return 1;
    }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(RPC_PORT);

    if (bind(server_fd, (struct sockaddr*)&address, sizeof(address)) < 0) {
        std::cerr << "Bind failed.\n";
        close(server_fd);
        return 1;
    }

    if (listen(server_fd, 5) < 0) {
        std::cerr << "Listen failed.\n";
        close(server_fd);
        return 1;
    }

    std::cout << "[Server] RPC Server listening on port " << RPC_PORT << "...\n";

    while (true) {
        sockaddr_in client_addr{};
        socklen_t client_len = sizeof(client_addr);
        int client_fd = accept(server_fd, (struct sockaddr*)&client_addr, &client_len);
        if (client_fd < 0) continue;

        // 1. Unmarshal header
        RpcRequestHeader header{};
        read(client_fd, &header, sizeof(header));

        // 2. Unmarshal payload
        MathRequestPayload payload{};
        read(client_fd, &payload, sizeof(payload));

        // 3. Dispatch & Execute
        RpcResponse response = dispatch_call(header.func_id, payload);

        // 4. Marshal and return result
        write(client_fd, &response, sizeof(response));

        close(client_fd);
    }

    close(server_fd);
    return 0;
}