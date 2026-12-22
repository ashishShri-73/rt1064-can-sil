// main.cpp - send/receive demo on SocketCAN (vcan0, can0) or PCAN-Basic (PCAN_USBBUS1)
//
//   ./can_demo vcan0                 receive + print, send 0x321 every second
//   ./can_demo vcan0 vcan1           send on vcan0, receive on vcan1 (needs cangw, see README)
//   ./can_demo PCAN_USBBUS1          same on a PEAK adapter via PCAN-Basic (make PCAN=1)
#include "can_bus.hpp"

#include <atomic>
#include <csignal>
#include <iostream>

static std::atomic<bool> g_run{true};

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: " << argv[0] << " <tx-channel> [rx-channel]\n"
                  << "  channels: vcan0, can0, ... or PCAN_USBBUS1 ...\n";
        return 1;
    }
    std::signal(SIGINT, [](int) { g_run = false; });

    try {
        auto tx = open_can(argv[1]);
        std::unique_ptr<CanBus> rx_owned = (argc > 2) ? open_can(argv[2]) : nullptr;
        CanBus& rx = rx_owned ? *rx_owned : *tx;

        std::cout << "TX on " << tx->name() << ", RX on " << rx.name() << "  (Ctrl+C to stop)\n";

        uint32_t counter = 0;
        auto next_tx = std::chrono::steady_clock::now();

        while (g_run) {
            if (std::chrono::steady_clock::now() >= next_tx) {
                CanFrame f;
                f.id = 0x321;
                f.dlc = 4;
                f.data = {0xA5, uint8_t(counter >> 8), uint8_t(counter), 0x5A};
                tx->send(f);
                std::cout << "TX " << tx->name() << "  " << to_string(f) << "\n";
                counter++;
                next_tx += std::chrono::seconds(1);
            }
            if (auto f = rx.receive(std::chrono::milliseconds(50))) {
                std::cout << "RX " << rx.name() << "  " << to_string(*f) << "\n";
            }
        }
    } catch (const CanError& e) {
        std::cerr << "CAN error: " << e.what() << "\n";
        return 2;
    }
    return 0;
}
