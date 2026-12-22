# rt1064-can-sil

**Software-in-the-loop CAN bench: i.MX RT1064 FlexCAN firmware in Renode, talking over SocketCAN to a C++ plant simulator.**

```
     Renode (emulated i.MX RT1064)                     Linux host
  ┌────────────────────────────────┐          ┌──────────────────────────┐
  │  RT1064_FlexCAN firmware       │   CAN    │  can_app                 │
  │  (FLEXCAN2, 500 kbit/s)        │◄────────►│  (plant simulator)       │
  └────────────────────────────────┘  vcan0   └──────────────────────────┘
```

The same host application can also talk to real hardware: an RT1064 board on a PEAK USB adapter,
through SocketCAN (`can0`) or PCAN-Basic (`PCAN_USBBUS1`).

## Projects

| Folder | Description |
|---|---|
| [`RT1064_FlexCAN/`](RT1064_FlexCAN/README.md) | Bare-metal i.MX RT1064 (Cortex-M7) firmware with a FlexCAN driver, plus the Renode platform, scripts and smoke test. Builds with GCC + Make. |
| [`can_app/`](can_app/README.md) | C++ CAN library and demo app with SocketCAN and PEAK PCAN-Basic backends. The base for the plant simulator. |

Each folder is a self-contained project with its own Makefile. See its README for build and usage details.

## Quick start (Ubuntu)

```bash
make -C RT1064_FlexCAN && make -C RT1064_FlexCAN run    # firmware in Renode
make -C can_app && ./can_app/can_demo vcan0             # host app on a virtual CAN bus
```

The prerequisites (ARM GCC, Renode, vcan setup) are listed in the folder READMEs.

## Status

- Firmware sends and receives CAN frames in Renode, verified by `make -C RT1064_FlexCAN test`.
- The host CAN layer builds for SocketCAN and PCAN-Basic.
- To do: test the Renode ↔ `vcan0` bridge end to end, add shared CAN message definitions, add the plant model.

## License

`RT1064_FlexCAN/renode/model/RT1064_FlexCAN.cs` is derived from Renode's MIT-licensed `NXP_FlexCAN` model (Antmicro).
No license has been chosen yet for the rest of the repository.
