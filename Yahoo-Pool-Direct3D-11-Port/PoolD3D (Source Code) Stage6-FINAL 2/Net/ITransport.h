// =============================================================================
//  ITransport.h - datagram transport used by NetSession (UDP in the game, a loopback in tests)
//  Non-blocking and polled from the game thread, so the original receive thread + mutex + queue are gone.
// =============================================================================
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace net {

struct Endpoint {
    uint32_t ip = 0;          // IPv4, host byte order
    uint16_t port = 0;
    bool operator==(const Endpoint& o) const { return ip == o.ip && port == o.port; }
    bool operator!=(const Endpoint& o) const { return !(*this == o); }
    std::string ToString() const {
        return std::to_string(ip >> 24) + "." + std::to_string((ip >> 16) & 255) + "." + std::to_string((ip >> 8) & 255) + "." +
               std::to_string(ip & 255) + ":" + std::to_string(port);
    }
};

struct ITransport {
    virtual ~ITransport() = default;
    virtual bool SendTo(const Endpoint& to, const uint8_t* data, size_t len) = 0;
    virtual bool Poll(Endpoint& from, std::vector<uint8_t>& data) = 0;    // false when nothing is waiting
    virtual void Close() = 0;
};

} // namespace net
