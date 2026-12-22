# RT1064_FlexCAN

Bare-metal **FlexCAN demo for the NXP i.MX RT1064 (Cortex-M7)**. It builds with **GNU Make + arm-none-eabi-gcc**
and runs under the **[Renode](https://renode.io) emulator**, which prints the CAN traffic.

* Single FlexCAN (**FLEXCAN2**) at 500 kbit/s, classic CAN 2.0B, interrupt-driven RX.
* Console on **LPUART1** at 115200 8N1 (on the EVK, the OpenSDA virtual COM port).
* Register-level code. It needs **no MCUXpresso SDK** and no IDE.
* Renode setup with a patched FlexCAN model and monitor commands to inject CAN frames and log them.

```
[    300 ms] RX  STD ID=0x321  DLC=4  DATA: A5 00 00 5A
[    500 ms] TX  STD ID=0x123  DLC=8  DATA: 00 00 00 00 CA FE BA BE
[   2000 ms] TX  EXT ID=0x18FF1234  DLC=4  DATA: 11 22 33 03
[   6268 ms] RX  EXT ID=0x1ABCDEF0  DLC=3  DATA: 09 08 07
```

---

## Contents

- [Quick start](#quick-start)
- [Requirements](#requirements)
- [Build](#build)
- [Run in Renode](#run-in-renode)
- [Test](#test)
- [Run on the MIMXRT1064-EVK](#run-on-the-mimxrt1064-evk)
- [What the firmware does](#what-the-firmware-does)
- [Repository layout](#repository-layout)
- [Implementation notes](#implementation-notes)
- [Credits and licensing](#credits-and-licensing)

---

## Quick start

```bash
sudo apt install gcc-arm-none-eabi libnewlib-arm-none-eabi make
make            # build build/rt1064_flexcan.elf
make run        # start Renode: UART window + CAN log
```

## Requirements

| Tool | Version tested | Install (Ubuntu) |
|---|---|---|
| arm-none-eabi-gcc + newlib-nano | 13.2 | `sudo apt install gcc-arm-none-eabi libnewlib-arm-none-eabi` |
| GNU Make | 4.x | `sudo apt install make` |
| Renode | 1.16.1 | see below |

To install Renode with the portable build (no root, no .NET install needed):

```bash
mkdir -p ~/renode && cd ~/renode
wget https://github.com/renode/renode/releases/download/v1.16.1/renode-1.16.1.linux-portable-dotnet.tar.gz
tar xzf renode-1.16.1.linux-portable-dotnet.tar.gz --strip-components=1
echo 'export PATH=$HOME/renode:$PATH' >> ~/.bashrc && source ~/.bashrc
```

If Renode is not on your PATH, pass its location: `make run RENODE=~/renode/renode`.

## Build

```bash
make                       # build/rt1064_flexcan.elf, .bin, .hex, .map
make LOOPBACK=1            # FlexCAN internal loopback: the firmware receives its own frames
make CAN_INSTANCE=1        # FLEXCAN1 instead of FLEXCAN2 (see note below)
make CORE_CLOCK=528000000u # SysTick reference clock
make DEFS=-DFOO=1          # extra defines
make V=1                   # show full compiler command lines
make size                  # section sizes
make clean
```

When a build option changes, the Makefile rebuilds everything, so you don't need `make clean` between variants.

| Make variable | C define | Default | Meaning |
|---|---|---|---|
| `CAN_INSTANCE` | `APP_CAN_INSTANCE` | `2` | `1` = FLEXCAN1 (IRQ 36), `2` = FLEXCAN2 (IRQ 37) |
| `LOOPBACK` | `APP_CAN_LOOPBACK` | `0` | `1` = `CTRL1.LPB` internal loopback |
| `CORE_CLOCK` | `APP_CORE_CLOCK_HZ` | `600000000u` | core clock for the 1 ms SysTick. Renode's SysTick is set to match |
| `PREFIX` | | `arm-none-eabi-` | toolchain prefix |

**FLEXCAN1:** the Renode platform only wires FLEXCAN2. For `CAN_INSTANCE=1`, enable the commented
`flexcan1` block in `renode/rt1064_flexcan.repl` and replace `flexcan2` with `flexcan1` in `renode/rt1064_flexcan.resc`.

## Run in Renode

```bash
make run                                       # builds if needed, then starts Renode
renode/run_renode.sh prebuilt/rt1064_flexcan.elf   # reference ELF, no build needed
```

Two windows show the traffic:

* **UART (`lpuart1`)**: the firmware prints every frame it transmits (TX) and receives (RX).
* **Renode console/log**: `can_tools.py` logs every frame the firmware puts on the bus, and every frame injected into it:
  ```
  [INFO] flexcan2: CAN TX  STD ID=0x123  DLC=8  DATA: 00 00 00 00 CA FE BA BE
  [INFO] flexcan2: CAN INJ STD ID=0x321  DLC=4  DATA: A5 00 00 5A
  ```

Monitor commands added by `renode/can_tools.py`:

| Command | Effect |
|---|---|
| `can_send sysbus.flexcan2 0x321 0xDE 0xAD` | inject one frame. IDs above `0x7FF` are sent as 29-bit extended |
| `can_periodic sysbus.flexcan2 0x321 300` | inject a counter frame every 300 ms of emulated time (started by the .resc) |
| `can_periodic_stop` | stop the periodic injection |
| `can_log sysbus.flexcan2` | log every frame the firmware transmits (started by the .resc) |

**Watch the bus with `candump` (SocketCAN).** Create a virtual CAN interface, then uncomment the two
`canBridge` lines in `renode/rt1064_flexcan.resc`:
```bash
sudo apt install can-utils
sudo modprobe vcan && sudo ip link add vcan0 type vcan && sudo ip link set vcan0 up
candump vcan0
```
The SocketCAN bridge has not been tested end to end yet.

## Test

```bash
make test                  # headless Renode run of build/rt1064_flexcan.elf
```

`tests/renode_smoke_test.sh` runs the firmware in Renode without a window, injects an extended frame,
and checks the UART output and the bus log. It passes when:

* the firmware sends the standard and the extended frame
* it receives the periodic frame and the injected frame with the correct IDs
* no RX frames are dropped
* the frames show up in the Renode bus log

The script exits non-zero on failure.

## Run on the MIMXRT1064-EVK

The image is linked for RAM: code in ITCM at `0x00000000`, data and stack in DTCM at `0x20000000`.
Load it with a debugger, for example `pyocd` or a J-Link with GDB:

```bash
pyocd gdbserver -t mimxrt1064 &        # or: JLinkGDBServer -device MIMXRT1064xxx6A -if SWD
arm-none-eabi-gdb build/rt1064_flexcan.elf \
  -ex 'target remote :3333' -ex 'load' \
  -ex 'set $sp = *(unsigned int *)0' -ex 'set $pc = *(unsigned int *)4' -ex 'continue'
```
J-Link's GDB server listens on port 2331 instead of 3333.

Then open the board's virtual COM port at 115200 8N1, for example `picocom -b 115200 /dev/ttyACM0`.

* CAN needs a second node and termination on connector J11. Without an ACK, the console prints `TX-FAIL(no ACK)`.
  For a single-board test, use `make LOOPBACK=1`.
* Booting from the internal QSPI flash (XIP at `0x70000000`) needs the FCB/IVT/BOOT_DATA headers
  (from NXP's SDK `xip/` folder) and a flash linker script. These are not included.

## What the firmware does

| | |
|---|---|
| CAN controller | FLEXCAN2 @ `0x401D4000`, IRQ 37 |
| Bit rate | 500 kbit/s from a 24 MHz CAN_CLK_ROOT (OSC): prescaler 3, 16 tq, 81 % sample point |
| Mailboxes | MB0–1: RX, any std ID · MB2–3: RX, any ext ID · MB8: TX |
| TX | every 500 ms: std `0x123` (8 bytes, counter + `CA FE BA BE`); every 4th period also ext `0x18FF1234` |
| RX | interrupt handler, then a 32-entry ring buffer; the main loop prints each frame |
| Pins (EVK) | LPUART1 TX/RX `GPIO_AD_B0_12/13` · FLEXCAN2 TX/RX `GPIO_AD_B0_14/15` |
| Memory | ITCM ~10 KB code · DTCM ~5 KB data + 8 KB stack |

## Repository layout

```
.
├── Makefile                     build / run / test
├── MIMXRT1064_ram.ld            linker script (ITCM code, DTCM data and stack)
├── src/
│   ├── startup_MIMXRT1064.c         vector table, Reset_Handler, SystemInit
│   ├── rt1064_regs.h                minimal register definitions (CCM, IOMUXC, LPUART, FlexCAN, NVIC)
│   ├── flexcan.c / flexcan.h        FlexCAN driver: init, bit timing, TX, RX IRQ, RX queue
│   ├── main.c                       clocks, pins, UART console, demo loop
│   └── syscalls.c                   newlib-nano stubs (printf goes to LPUART1)
├── renode/
│   ├── rt1064_flexcan.resc          Renode script: machine, CAN hub, UART window, CAN logging
│   ├── rt1064_flexcan.repl          RT1064 EVK platform + FlexCAN2
│   ├── can_tools.py                 monitor commands can_log / can_send / can_periodic
│   ├── model/RT1064_FlexCAN.cs      patched FlexCAN model (compiled by Renode at load time)
│   └── run_renode.sh
├── tests/renode_smoke_test.sh   headless Renode test (make test)
└── prebuilt/rt1064_flexcan.elf  reference build, for trying Renode without a toolchain
```

## Implementation notes

* **Startup:** `Reset_Handler` runs `SystemInit`, which enables the FPU, sets VTOR and disables WDOG1, WDOG2 and RTWDOG
  (RTWDOG is enabled out of reset on RT10xx). It then copies `.data`, clears `.bss` and calls `main`.
* **printf:** newlib-nano `_write()` in `syscalls.c` sends output to `console_putc()` and on to LPUART1.
* **Why a custom Renode FlexCAN model?** Renode's `imxrt1064.repl` only puts a placeholder ("tag") on the FlexCAN ranges.
  The FlexCAN model shipped with Renode 1.16.1 (`S32K3XX_FlexCAN`) has three bugs with the accept-all mailboxes used here:
  * the received ID is never written back, so it reads as 0
  * IDE is not compared, so extended frames land in the standard mailboxes
  * the RX interrupt is not raised on reception

  `renode/model/RT1064_FlexCAN.cs` is the upstream `NXP_FlexCAN` model, renamed and patched to fix these
  (search for `PATCH`). Renode compiles it when the `.resc` is loaded.
* **Not modelled in Renode:** CTRL1 bit timing (one warning at init, and the register reads back 0), clocks and pin muxing.

## Credits and licensing

* `renode/model/RT1064_FlexCAN.cs` is derived from Renode's `NXP_FlexCAN` model
  (Copyright © Antmicro, MIT License, <https://github.com/renode/renode-infrastructure>). Its header records the changes.
* No license has been chosen yet for the rest of the repository. Add a `LICENSE` file before publishing.
