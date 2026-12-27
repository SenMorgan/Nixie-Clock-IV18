#pragma once

#include <functional>

// Over-the-air updates, which also bring up mDNS for the host name.
class Ota {
public:
    struct Callbacks {
        std::function<void()> start;     // save and go offline
        std::function<void()> progress;  // keep the display alive
        std::function<void()> end;       // the restart follows: blank the tube
        std::function<void()> failed;    // resume
    };

    // Call on every pass; starts itself once the network is up.
    void loop(bool networkUp, const Callbacks& callbacks);

private:
    Callbacks _callbacks;
    bool _started = false;
};
