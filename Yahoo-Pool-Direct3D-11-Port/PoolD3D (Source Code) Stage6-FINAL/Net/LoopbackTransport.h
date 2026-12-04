// =============================================================================
//  LoopbackTransport.h - in-memory UDP stand-in for tests and offline demos.
//  Can drop / duplicate / reorder datagrams to exercise the protocol's robustness.
// =============================================================================
#pragma once
#include <deque>
#include <map>
#include <memory>
#include <random>
#include "ITransport.h"

namespace net {

class LoopbackNetwork {
public:
    struct Impairments { double drop = 0, duplicate = 0, reorder = 0; };
    explicit LoopbackNetwork(unsigned seed = 1) : m_rng(seed) {}
    Impairments impairments;

    std::unique_ptr<ITransport> Open(const Endpoint& self) { return std::unique_ptr<ITransport>(new Port(this, self)); }
    int delivered = 0, dropped = 0;

    // deliver a raw datagram with an arbitrary (spoofed) source address; ignores the impairments
    void Inject(const Endpoint& from, const Endpoint& to, const std::vector<uint8_t>& data) {
        m_queues[key(to)].push_back(Dgram{ from, data }); ++delivered;
    }

private:
    struct Dgram { Endpoint from; std::vector<uint8_t> data; };
    class Port : public ITransport {
    public:
        Port(LoopbackNetwork* n, Endpoint s) : m_n(n), m_self(s) { n->m_queues[key(s)]; ++n->m_open[key(s)]; }
        ~Port() override { Close(); }
        bool SendTo(const Endpoint& to, const uint8_t* d, size_t len) override { return m_n->Deliver(m_self, to, d, len); }
        bool Poll(Endpoint& from, std::vector<uint8_t>& out) override {
            auto& q = m_n->m_queues[key(m_self)];
            if (q.empty()) return false;
            from = q.front().from; out = std::move(q.front().data); q.pop_front(); return true;
        }
        void Close() override { if (m_n) { --m_n->m_open[key(m_self)]; m_n = nullptr; } }
    private:
        LoopbackNetwork* m_n; Endpoint m_self;
    };
    static uint64_t key(const Endpoint& e) { return (uint64_t(e.ip) << 16) | e.port; }
    bool Deliver(const Endpoint& from, const Endpoint& to, const uint8_t* d, size_t len) {
        std::uniform_real_distribution<double> u(0, 1);
        if (m_open[key(to)] <= 0) { ++dropped; return true; }
        if (u(m_rng) < impairments.drop) { ++dropped; return true; }
        int copies = (u(m_rng) < impairments.duplicate) ? 2 : 1;
        for (int i = 0; i < copies; ++i) {
            Dgram g{ from, std::vector<uint8_t>(d, d + len) };
            auto& q = m_queues[key(to)];
            if (!q.empty() && u(m_rng) < impairments.reorder) q.insert(q.end() - 1, std::move(g)); else q.push_back(std::move(g));
            ++delivered;
        }
        return true;
    }
    std::map<uint64_t, std::deque<Dgram>> m_queues; std::map<uint64_t, int> m_open; std::mt19937 m_rng;
    friend class Port;
};

} // namespace net
