#ifndef RPC_PROTOCOL_HPP
#define RPC_PROTOCOL_HPP

#include <cstdint>

// Protocol IDs
enum class FunctionId : uint32_t {
    ADD = 1,
    MULTIPLY = 2
};

// Fixed binary payload frame (Network Envelopes)
#pragma pack(push, 1)
struct RpcRequestHeader {
    uint32_t payload_size;
    FunctionId func_id;
};

struct MathRequestPayload {
    int32_t a;
    int32_t b;
};

struct RpcResponse {
    int32_t status_code; // 0 = Success, -1 = Error
    int32_t result;
};
#pragma pack(pop)

constexpr int RPC_PORT = 9050;

#endif // RPC_PROTOCOL_HPP