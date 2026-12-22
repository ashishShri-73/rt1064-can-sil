# can_tools.py - Renode monitor commands to print and inject CAN frames
#
# Loaded by rt1064_flexcan.resc. Adds these monitor commands:
#   can_log      <controller>                       print every frame the firmware transmits
#   can_send     <controller> <id> [b0 b1 ... b7]   inject one frame into the controller (RX side)
#                                                   IDs > 0x7FF are sent as 29-bit extended frames
#   can_periodic <controller> <id> <period_ms>      inject a frame with an incrementing counter
#                                                   every <period_ms> of *emulated* time
#   can_periodic_stop
#
# Example:  can_send sysbus.flexcan2 0x321 0xDE 0xAD 0xBE 0xEF
import clr
from System import Array, Byte, Action
from Antmicro.Renode.Core.CAN import CANMessageFrame
from Antmicro.Renode.Peripherals.CAN import ICAN
from Antmicro.Renode.Time import TimeInterval

def _num(v):
    if isinstance(v, str):
        return int(v, 0)
    return int(v)

def _ican(device):
    try:
        return clr.Convert(device, ICAN)
    except:
        print("%s is not a CAN controller" % device.GetName())
        return None

def _fmt(f):
    data = list(f.Data) if f.Data is not None else []
    if f.ExtendedFormat:
        ident = "EXT ID=0x%08X" % f.ExtendedId
    else:
        ident = "STD ID=0x%03X" % f.StandardIdPart
    payload = " RTR" if f.RemoteFrame else " DATA: " + " ".join("%02X" % b for b in data)
    return "%s  DLC=%d %s" % (ident, len(data), payload)

def _make_frame(ident, data):
    payload = Array[Byte]([Byte(b & 0xFF) for b in data])
    if ident > 0x7FF:
        return CANMessageFrame.CreateWithExtendedId(ident, payload, True, False, False, False)
    # (standardIdPart, extendedIdPart, data, extended, rtr, fd, brs)
    return CANMessageFrame(ident, 0, payload, False, False, False, False)

_handlers = {}

def mc_can_log(device):
    can = _ican(device)
    if can is None:
        return
    name = device.GetName()
    if name in _handlers:
        print("can_log already active on %s" % name)
        return
    def on_tx(frame):
        device.InfoLog("CAN TX  " + _fmt(frame))
    h = Action[CANMessageFrame](on_tx)
    can.FrameSent += h
    _handlers[name] = h
    print("Logging frames transmitted by %s" % name)

def mc_can_send(device, ident, *data):
    can = _ican(device)
    if can is None:
        return
    vals = [_num(d) for d in data][:8]
    frame = _make_frame(_num(ident), vals)
    device.InfoLog("CAN INJ " + _fmt(frame))
    can.OnFrameReceived(frame)

_periodic = {"run": False, "count": 0}

def mc_can_periodic(device, ident, period_ms):
    can = _ican(device)
    if can is None:
        return
    ident = _num(ident)
    period = TimeInterval.FromMilliseconds(_num(period_ms))
    machine = self.Machine
    _periodic["run"] = True
    def tick(ts):
        if not _periodic["run"]:
            return
        c = _periodic["count"]
        _periodic["count"] = c + 1
        frame = _make_frame(ident, [0xA5, (c >> 8) & 0xFF, c & 0xFF, 0x5A])
        device.InfoLog("CAN INJ " + _fmt(frame))
        can.OnFrameReceived(frame)
        machine.ScheduleAction(period, Action[TimeInterval](tick), "can_periodic")
    machine.ScheduleAction(period, Action[TimeInterval](tick), "can_periodic")
    print("Injecting ID 0x%X every %s ms into %s" % (ident, period_ms, device.GetName()))

def mc_can_periodic_stop():
    _periodic["run"] = False
