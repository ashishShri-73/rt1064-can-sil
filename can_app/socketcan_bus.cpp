// socketcan_bus.cpp - Linux SocketCAN backend (works with vcan*, can* incl. PEAK peak_usb)
#include "can_bus.hpp"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <linux/can.h>
#include <linux/can/raw.h>
#include <net/if.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

namespace {

class SocketCanBus final : public CanBus {
public:
    explicit SocketCanBus(const std::string& ifname) : ifname_(ifname) {
        fd_ = ::socket(PF_CAN, SOCK_RAW, CAN_RAW);
        if (fd_ < 0) throw CanError("socket(PF_CAN): " + std::string(std::strerror(errno)));

        ifreq ifr{};
        std::snprintf(ifr.ifr_name, IFNAMSIZ, "%s", ifname.c_str());
        if (::ioctl(fd_, SIOCGIFINDEX, &ifr) < 0) {
            ::close(fd_);
            throw CanError(ifname + ": no such CAN interface (create it with `ip link add`)");
        }

        sockaddr_can addr{};
        addr.can_family  = AF_CAN;
        addr.can_ifindex = ifr.ifr_ifindex;
        if (::bind(fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
            ::close(fd_);
            throw CanError("bind(" + ifname + "): " + std::strerror(errno));
        }
        // Default: other sockets on this host see our frames (loopback on),
        // this socket does not receive its own frames (recv_own_msgs off).
    }

    ~SocketCanBus() override { if (fd_ >= 0) ::close(fd_); }

    void send(const CanFrame& f) override {
        can_frame cf{};
        cf.can_id = f.ext ? ((f.id & CAN_EFF_MASK) | CAN_EFF_FLAG) : (f.id & CAN_SFF_MASK);
        if (f.rtr) cf.can_id |= CAN_RTR_FLAG;
        cf.len = f.dlc > 8 ? 8 : f.dlc;
        std::memcpy(cf.data, f.data.data(), cf.len);
        if (::write(fd_, &cf, sizeof(cf)) != static_cast<ssize_t>(sizeof(cf)))
            throw CanError("write(" + ifname_ + "): " + std::strerror(errno));
    }

    std::optional<CanFrame> receive(std::chrono::milliseconds timeout) override {
        pollfd p{fd_, POLLIN, 0};
        int r = ::poll(&p, 1, static_cast<int>(timeout.count()));
        if (r < 0) throw CanError("poll: " + std::string(std::strerror(errno)));
        if (r == 0) return std::nullopt;

        can_frame cf{};
        if (::read(fd_, &cf, sizeof(cf)) != static_cast<ssize_t>(sizeof(cf)))
            throw CanError("read(" + ifname_ + "): " + std::strerror(errno));
        if (cf.can_id & CAN_ERR_FLAG) return std::nullopt;   // error frames ignored

        CanFrame f;
        f.ext = (cf.can_id & CAN_EFF_FLAG) != 0;
        f.rtr = (cf.can_id & CAN_RTR_FLAG) != 0;
        f.id  = f.ext ? (cf.can_id & CAN_EFF_MASK) : (cf.can_id & CAN_SFF_MASK);
        f.dlc = cf.len > 8 ? 8 : cf.len;
        std::memcpy(f.data.data(), cf.data, f.dlc);
        return f;
    }

    std::string name() const override { return ifname_; }

private:
    std::string ifname_;
    int fd_ = -1;
};

} // namespace

std::unique_ptr<CanBus> make_socketcan(const std::string& ifname) {
    return std::make_unique<SocketCanBus>(ifname);
}
