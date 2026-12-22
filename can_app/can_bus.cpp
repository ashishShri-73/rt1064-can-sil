// can_bus.cpp - backend selection + helpers
#include "can_bus.hpp"
#include <cstdio>

std::unique_ptr<CanBus> make_socketcan(const std::string& ifname);
#ifdef HAVE_PCANBASIC
std::unique_ptr<CanBus> make_pcan(const std::string& name, uint32_t bitrate);
#endif

std::unique_ptr<CanBus> open_can(const std::string& channel, uint32_t bitrate) {
    if (channel.rfind("PCAN_", 0) == 0) {
#ifdef HAVE_PCANBASIC
        return make_pcan(channel, bitrate);
#else
        (void)bitrate;
        throw CanError("built without PCAN-Basic support (rebuild with: make PCAN=1)");
#endif
    }
    return make_socketcan(channel);
}

std::string to_string(const CanFrame& f) {
    char buf[96];
    int n = std::snprintf(buf, sizeof(buf), f.ext ? "%08X [%u]" : "     %03X [%u]",
                          f.id, static_cast<unsigned>(f.dlc));
    std::string s(buf, n);
    if (f.rtr) return s + " RTR";
    for (unsigned i = 0; i < f.dlc; i++) {
        std::snprintf(buf, sizeof(buf), " %02X", f.data[i]);
        s += buf;
    }
    return s;
}
