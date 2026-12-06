#include "UdpTransport.h"

#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif

namespace net {

bool UdpTransport::Init() {
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return false;
    m_wsa = true;
    m_sock = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (m_sock == INVALID_SOCKET) return false;
    u_long nonBlock = 1;
    ioctlsocket(m_sock, FIONBIO, &nonBlock);
    return true;
}

UdpTransport::~UdpTransport() { Close(); }

std::unique_ptr<UdpTransport> UdpTransport::CreateHost(uint16_t port) {
    std::unique_ptr<UdpTransport> t(new UdpTransport());
    if (!t->Init()) return nullptr;
    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = INADDR_ANY;
    if (::bind(t->m_sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) return nullptr;
    return t;
}

std::unique_ptr<UdpTransport> UdpTransport::CreateClient() {
    std::unique_ptr<UdpTransport> t(new UdpTransport());
    return t->Init() ? std::move(t) : nullptr;
}

bool UdpTransport::ParseIPv4(const std::string& text, uint32_t& ip) {
    in_addr a;
    if (inet_pton(AF_INET, text.c_str(), &a) != 1) return false;
    ip = ntohl(a.s_addr);
    return true;
}

bool UdpTransport::SendTo(const Endpoint& to, const uint8_t* data, size_t len) {
    if (m_sock == INVALID_SOCKET) return false;
    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(to.port);
    addr.sin_addr.s_addr = htonl(to.ip);
    return ::sendto(m_sock, reinterpret_cast<const char*>(data), static_cast<int>(len), 0,
                    reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != SOCKET_ERROR;
}

bool UdpTransport::Poll(Endpoint& from, std::vector<uint8_t>& data) {
    if (m_sock == INVALID_SOCKET) return false;
    char buf[4096];
    for (int attempts = 0; attempts < 64; ++attempts) {
        sockaddr_in src = {};
        int srcLen = sizeof(src);
        int ret = ::recvfrom(m_sock, buf, sizeof(buf), 0, reinterpret_cast<sockaddr*>(&src), &srcLen);
        if (ret > 0) {
            from.ip = ntohl(src.sin_addr.s_addr);
            from.port = ntohs(src.sin_port);
            data.assign(reinterpret_cast<uint8_t*>(buf), reinterpret_cast<uint8_t*>(buf) + ret);
            return true;
        }
        if (ret == SOCKET_ERROR && WSAGetLastError() == WSAECONNRESET) continue;   // ICMP "port unreachable" from an earlier send: ignore
        return false;                                                              // WSAEWOULDBLOCK: nothing waiting
    }
    return false;
}

void UdpTransport::Close() {
    if (m_sock != INVALID_SOCKET) { closesocket(m_sock); m_sock = INVALID_SOCKET; }
    if (m_wsa) { WSACleanup(); m_wsa = false; }
}

} // namespace net
