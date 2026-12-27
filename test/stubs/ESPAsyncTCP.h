#pragma once

// AsyncClient of ESPAsyncTCP 2.0.0, reduced to what espMqttClient uses, over a model network with
// a broker behind it. As in the original (ESPAsyncTCP.cpp): _pcb stays null from connect() until
// the connected callback, so disconnected() is true and abort() does nothing during the handshake;
// a handshake that fails reports the error and then the disconnect.

#include <Arduino.h>

#include <functional>
#include <vector>

#include <Transport/ClientPosixIPAddress.h>

class AsyncClient;

struct StubPcb {
    AsyncClient* owner;
    uint32_t due;           // when the handshake ends
    bool fails;             // it ends with an error instead
    bool never;             // lwIP never reports anything
    bool established;
    bool sessionOpen;       // the broker accepted a CONNECT and saw no DISCONNECT
    std::vector<uint8_t> in;
    uint32_t inDue;
};

struct StubNet {
    enum class Mode { Answer, Silent, Refuse, Never };
    Mode mode = Mode::Answer;
    uint32_t rtt = 2;
    uint32_t synTimeoutMs = 21000;  // lwIP: six SYN retransmissions 3 s apart
    bool connectFails = false;      // tcp_connect() returns an error at once
    std::vector<StubPcb*> pcbs;
    size_t maxPcbs = 0;
    // abort() inside the connected callback: ESPAsyncTCP then still returns ERR_OK to lwIP, which
    // goes on using the socket tcp_abort() has freed.
    int usesAfterFree = 0;
    int syns = 0;
    int mqttConnects = 0;
    int wills = 0;                  // sessions that ended without DISCONNECT

    void remove(StubPcb* pcb) {
        for (size_t i = 0; i < pcbs.size(); ++i) {
            if (pcbs[i] == pcb) pcbs.erase(pcbs.begin() + i);
        }
        if (pcb->sessionOpen) ++wills;
        delete pcb;
    }
    bool has(StubPcb* pcb) const {
        for (StubPcb* p : pcbs) {
            if (p == pcb) return true;
        }
        return false;
    }
    void step();                    // delivers what is due; defined below AsyncClient
};

inline StubNet g_net;

typedef std::function<void(void*, AsyncClient*)> AcConnectHandler;
typedef std::function<void(void*, AsyncClient*, void*, size_t)> AcDataHandler;

class AsyncClient {
public:
    void onConnect(AcConnectHandler handler, void* arg) { _connectCb = handler; _connectArg = arg; }
    void onDisconnect(AcConnectHandler handler, void* arg) { _discardCb = handler; _discardArg = arg; }
    void onPoll(AcConnectHandler, void*) {}
    void onData(AcDataHandler handler, void* arg) { _dataCb = handler; _dataArg = arg; }
    void setNoDelay(bool) {}

    bool connect(IPAddress, uint16_t) {
        if (_pcb != nullptr || g_net.connectFails) return false;
        const StubNet::Mode mode = g_net.mode;
        const uint32_t after = mode == StubNet::Mode::Silent ? g_net.synTimeoutMs : g_net.rtt;
        g_net.pcbs.push_back(new StubPcb{this, g_millis + after, mode != StubNet::Mode::Answer,
                                         mode == StubNet::Mode::Never, false, false, {}, 0});
        ++g_net.syns;
        g_net.maxPcbs = std::max(g_net.maxPcbs, g_net.pcbs.size());
        return true;
    }
    bool connect(const char*, uint16_t port) { return connect(IPAddress(1u), port); }
    bool connected() { return _pcb != nullptr; }
    bool disconnected() { return _pcb == nullptr; }

    void abort() {
        if (_pcb == nullptr) return;
        if (_inConnectCallback) ++g_net.usesAfterFree;
        g_net.remove(_pcb);
        error();
    }

    // close(true): FIN, the socket stays lwIP's; safe inside the connected callback.
    void close(bool) {
        if (_pcb == nullptr) return;
        g_net.remove(_pcb);
        error();
    }

    size_t write(const char* data, size_t length) {
        if (_pcb == nullptr) return 0;
        const uint8_t type = static_cast<uint8_t>(data[0]) & 0xF0;
        if (type == 0x10) {
            ++g_net.mqttConnects;
            _pcb->sessionOpen = true;
            reply({0x20, 2, 0, 0});
        } else if (type == 0xC0) {
            reply({0xD0, 0});
        } else if (type == 0xE0) {
            _pcb->sessionOpen = false;
        }
        return length;
    }

    // Called by the model network.
    void handshakeDone(StubPcb* pcb) {
        _pcb = pcb;
        _inConnectCallback = true;
        if (_connectCb) _connectCb(_connectArg, this);
        _inConnectCallback = false;
    }
    void error() {
        _pcb = nullptr;
        if (_discardCb) _discardCb(_discardArg, this);
    }
    void data(std::vector<uint8_t> bytes) {
        if (_dataCb) _dataCb(_dataArg, this, bytes.data(), bytes.size());
    }

private:
    void reply(std::vector<uint8_t> bytes) {
        _pcb->in = bytes;
        _pcb->inDue = g_millis + g_net.rtt;
    }

    StubPcb* _pcb = nullptr;
    bool _inConnectCallback = false;
    AcConnectHandler _connectCb, _discardCb;
    AcDataHandler _dataCb;
    void* _connectArg = nullptr;
    void* _discardArg = nullptr;
    void* _dataArg = nullptr;
};

inline void StubNet::step() {
    const std::vector<StubPcb*> now = pcbs;
    for (StubPcb* p : now) {
        if (!has(p)) continue;
        if (!p->established && !p->never && g_millis >= p->due) {
            AsyncClient* owner = p->owner;
            if (p->fails) {
                remove(p);
                owner->error();
            } else {
                p->established = true;
                owner->handshakeDone(p);
            }
        } else if (p->established && !p->in.empty() && g_millis >= p->inDue) {
            const std::vector<uint8_t> bytes = p->in;
            p->in.clear();
            p->owner->data(bytes);
        }
    }
}
