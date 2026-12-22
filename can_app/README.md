# can_app: one C++ CAN API for SocketCAN (vcan/can) and PEAK PCAN-Basic

The application code uses `CanBus` (`send()` / `receive(timeout)`). The channel name chooses the backend:

| Channel name | Backend | Needs |
|---|---|---|
| `vcan0`, `vcan1`, `can0`, ... | SocketCAN | Linux kernel only (no PEAK software) |
| `PCAN_USBBUS1`, `PCAN_USBBUS2`, ... | PCAN-Basic | PEAK chardev driver + libpcanbasic, build with `make PCAN=1` |

```cpp
auto bus = open_can("vcan0");          // or "can0", or "PCAN_USBBUS1"
CanFrame f; f.id = 0x123; f.dlc = 2; f.data = {0x11, 0x22};
bus->send(f);
if (auto rx = bus->receive(std::chrono::milliseconds(100)))
    std::cout << to_string(*rx) << "\n";
```

## Build

```bash
sudo apt install g++ make can-utils
make            # SocketCAN only
make PCAN=1     # also PCAN-Basic channels
```

## Create vcan0 / vcan1

```bash
sudo modprobe vcan
sudo ip link add dev vcan0 type vcan && sudo ip link set vcan0 up
sudo ip link add dev vcan1 type vcan && sudo ip link set vcan1 up
```

Each vcan is a separate bus. Every program that opens `vcan0` sees every frame on `vcan0`:
```bash
./can_demo vcan0          # terminal 1: sends 0x321 every second
candump vcan0             # terminal 2: sees it
cansend vcan0 123#1122    # terminal 3: can_demo prints this as RX
```

To link vcan0 and vcan1 like two nodes on one physical bus, add a gateway in both directions:
```bash
sudo modprobe can-gw
sudo cangw -A -s vcan0 -d vcan1 -e
sudo cangw -A -s vcan1 -d vcan0 -e
./can_demo vcan0 vcan1    # sends on vcan0, receives on vcan1
```
Remove the gateways with `sudo cangw -F`.

## Real PEAK hardware without PCAN-Basic

The mainline Linux kernel driver (`peak_usb`) exposes PEAK adapters as SocketCAN interfaces. The same
code then works on real hardware by changing only the name, from `vcan0` to `can0`:
```bash
sudo ip link set can0 up type can bitrate 500000
./can_demo can0
```
This only works when PEAK's own `pcan` driver is **not** installed, because it blacklists `peak_usb`.
To switch back, uninstall it (`sudo make uninstall` in the PEAK driver folder) and reboot.

## With the Renode RT1064 demo

The RT1064 demo's Renode bus can be bridged to `vcan0` (uncomment the two `canBridge` lines in
`../RT1064_FlexCAN/renode/rt1064_flexcan.resc`). `./can_demo vcan0` then exchanges frames with the emulated firmware.
