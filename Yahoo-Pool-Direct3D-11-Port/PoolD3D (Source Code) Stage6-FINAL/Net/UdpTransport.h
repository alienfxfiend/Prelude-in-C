// =============================================================================
//  UdpTransport.h - WinSock UDP implementation of ITransport (was the g_netSocket + recv thread code)
//  Non-blocking; the game thread polls it each frame, so no thread / mutex / queue is needed.
// =============================================================================
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <memory>
#include <string>
#include "ITransport.h"

namespace net {

class UdpTransport : public ITransport {
public:
    ~UdpTransport() override;
    static std::unique_ptr<UdpTransport> CreateHost(uint16_t port);          // bind 0.0.0.0:port   (was NetStartHost's socket)
    static std::unique_ptr<UdpTransport> CreateClient();                     // unbound socket      (was NetStartClient's socket)
    static bool ParseIPv4(const std::string& text, uint32_t& ipHostOrder);   // "192.168.1.20" -> host-order integer

    bool SendTo(const Endpoint& to, const uint8_t* data, size_t len) override;
    bool Poll(Endpoint& from, std::vector<uint8_t>& data) override;
    void Close() override;

private:
    UdpTransport() = default;
    bool Init();
    SOCKET m_sock = INVALID_SOCKET;
    bool m_wsa = false;
};

} // namespace net
