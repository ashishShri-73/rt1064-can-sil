// can_bus.hpp - one CAN interface for SocketCAN (vcan0, can0, ...) and PEAK PCAN-Basic
#pragma once
#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

struct CanFrame {
    uint32_t id  = 0;       // 11-bit or 29-bit identifier
    bool     ext = false;   // 29-bit extended frame
    bool     rtr = false;   // remote frame
    uint8_t  dlc = 0;       // 0..8
    std::array<uint8_t, 8> data{};
};

class CanError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class CanBus {
public:
    virtual ~CanBus() = default;
    virtual void send(const CanFrame& f) = 0;
    // Waits up to 'timeout' for a frame. Returns std::nullopt on timeout.
    virtual std::optional<CanFrame> receive(std::chrono::milliseconds timeout) = 0;
    virtual std::string name() const = 0;
};

// Opens a channel by name:
//   "vcan0", "can0", ...              -> SocketCAN (bitrate is set with `ip link`, not here)
//   "PCAN_USBBUS1", "PCAN_USBBUS2"... -> PEAK PCAN-Basic (only if built with HAVE_PCANBASIC)
std::unique_ptr<CanBus> open_can(const std::string& channel, uint32_t bitrate = 500000);

std::string to_string(const CanFrame& f);
