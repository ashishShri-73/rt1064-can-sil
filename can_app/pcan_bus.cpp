// pcan_bus.cpp - PEAK PCAN-Basic backend (needs PEAK's chardev "pcan" driver + libpcanbasic)
// Built only with -DHAVE_PCANBASIC (make PCAN=1).
#include "can_bus.hpp"

#ifdef HAVE_PCANBASIC
#include <PCANBasic.h>
#include <cstring>
#include <poll.h>
#include <thread>

namespace {

TPCANHandle channel_from_name(const std::string& n) {
    if (n.rfind("PCAN_USBBUS", 0) == 0) {
        int idx = std::stoi(n.substr(11));                  // PCAN_USBBUS1..16
        if (idx >= 1 && idx <= 8)  return static_cast<TPCANHandle>(PCAN_USBBUS1 + idx - 1);
        if (idx >= 9 && idx <= 16) return static_cast<TPCANHandle>(PCAN_USBBUS9 + idx - 9);
    }
    throw CanError("unknown PCAN channel '" + n + "' (use PCAN_USBBUS1..16)");
}

TPCANBaudrate baud_from_bitrate(uint32_t br) {
    switch (br) {
        case 1000000: return PCAN_BAUD_1M;
        case 800000:  return PCAN_BAUD_800K;
        case 500000:  return PCAN_BAUD_500K;
        case 250000:  return PCAN_BAUD_250K;
        case 125000:  return PCAN_BAUD_125K;
        case 100000:  return PCAN_BAUD_100K;
        default: throw CanError("unsupported bitrate " + std::to_string(br));
    }
}

std::string status_text(TPCANStatus st) {
    char buf[256] = {};
    CAN_GetErrorText(st, 0, buf);
    return buf;
}

class PcanBus final : public CanBus {
public:
    PcanBus(const std::string& name, uint32_t bitrate)
        : name_(name), ch_(channel_from_name(name)) {
        TPCANStatus st = CAN_Initialize(ch_, baud_from_bitrate(bitrate), 0, 0, 0);
        if (st != PCAN_ERROR_OK) throw CanError(name + ": " + status_text(st));
        // On Linux the receive event is a file descriptor usable with poll()
        if (CAN_GetValue(ch_, PCAN_RECEIVE_EVENT, &rx_fd_, sizeof(rx_fd_)) != PCAN_ERROR_OK)
            rx_fd_ = -1;
    }
    ~PcanBus() override { CAN_Uninitialize(ch_); }

    void send(const CanFrame& f) override {
        TPCANMsg m{};
        m.ID      = f.id;
        m.MSGTYPE = (f.ext ? PCAN_MESSAGE_EXTENDED : PCAN_MESSAGE_STANDARD) |
                    (f.rtr ? PCAN_MESSAGE_RTR : 0);
        m.LEN     = f.dlc > 8 ? 8 : f.dlc;
        std::memcpy(m.DATA, f.data.data(), m.LEN);
        TPCANStatus st = CAN_Write(ch_, &m);
        if (st != PCAN_ERROR_OK) throw CanError(name_ + " write: " + status_text(st));
    }

    std::optional<CanFrame> receive(std::chrono::milliseconds timeout) override {
        auto deadline = std::chrono::steady_clock::now() + timeout;
        for (;;) {
            TPCANMsg m{};
            TPCANTimestamp ts{};
            TPCANStatus st = CAN_Read(ch_, &m, &ts);
            if (st == PCAN_ERROR_OK) {
                if (m.MSGTYPE & PCAN_MESSAGE_STATUS) continue;   // bus status, not data
                CanFrame f;
                f.id  = m.ID;
                f.ext = (m.MSGTYPE & PCAN_MESSAGE_EXTENDED) != 0;
                f.rtr = (m.MSGTYPE & PCAN_MESSAGE_RTR) != 0;
                f.dlc = m.LEN > 8 ? 8 : m.LEN;
                std::memcpy(f.data.data(), m.DATA, f.dlc);
                return f;
            }
            if (!(st & PCAN_ERROR_QRCVEMPTY)) throw CanError(name_ + " read: " + status_text(st));

            auto left = std::chrono::duration_cast<std::chrono::milliseconds>(
                deadline - std::chrono::steady_clock::now());
            if (left.count() <= 0) return std::nullopt;
            if (rx_fd_ >= 0) {
                pollfd p{rx_fd_, POLLIN, 0};
                ::poll(&p, 1, static_cast<int>(left.count()));
            } else {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
    }

    std::string name() const override { return name_; }

private:
    std::string name_;
    TPCANHandle ch_;
    int rx_fd_ = -1;
};

} // namespace

std::unique_ptr<CanBus> make_pcan(const std::string& name, uint32_t bitrate) {
    return std::make_unique<PcanBus>(name, bitrate);
}
#endif // HAVE_PCANBASIC
