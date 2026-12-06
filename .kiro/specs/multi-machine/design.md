# Design Document — Bikes, rowers and treadmills

## Overview

The four protocol classes stay. Three things are added around them:

1. a **write gate** in the BLE layer that holds, sends or drops writes depending on the
   machine family, so a treadmill can never be controlled whatever a protocol does;
2. a **`MachineFamily`** derived from the reported device type, used by the tracker and UI;
3. family-specific **parsing** for bike, rower and treadmill data in the existing protocols.

## Why the safety fix comes first

An audit of the current Android code (same logic on iOS) found these writes would reach a treadmill:

| Path | What is sent | Trigger |
|---|---|---|
| `V2Protocol` 0x8813 handler → `reportRpm(byte 2)` → `WorkoutTracker` auto start → `V2Protocol.sendWorkout` | `11 82 07` to 0x88FF, `04` (start) to 0x880F | treadmill reports steps while 0x8801 bit 1 is set |
| Workout card start / pause / finish | 2.0: `04` / `05` / `03`; FTMS: `07` / `08 02` / `08 01` | user taps a button. FTMS `07` starts the belt |
| `FtmsProtocol.start` | Request Control `00` to 0x2AD9 | every FTMS connection |
| Resistance slider, reconnect restore (`EllipticalController`) | 2.0 `02 LL VV`, 1.0 `AB 03 …`, FTMS `04 PP` | user action / reconnect |
| `EllipticalController.sendRaw` | any bytes | debug tool |
| Forced HuanTong protocol | weight frame and `20 C1 …` every second | user forces the protocol |

The official app itself starts and stops the belt automatically (countdown, sport state machine:
`MotionStateMachine` 118/124/135, `V2Handler` 69–117, `FtmsHandler` 49–90). We do not copy that.

## Components

### `ble/WriteGate` (new, pure Kotlin / Swift, no platform APIs)

```
enum GateState { PENDING, OPEN, CLOSED }
class WriteGate {
    state: GateState = PENDING
    fun submit(write: PendingWrite): Decision   // SEND, HOLD, DROP
    fun open(): List<PendingWrite>              // PENDING -> OPEN, returns held writes in order
    fun close(reason): List<PendingWrite>       // any -> CLOSED, returns dropped writes (callbacks get false)
    fun allowDescriptor(charUuid): Boolean      // false for 0x2AD9 unless OPEN
}
```

- `GattLink.write()` asks the gate before queueing. HOLD keeps the op in the gate; DROP calls the
  completion with `false` and logs once per characteristic (`log_write_blocked`).
- `GattLink.enableNotify()` asks `allowDescriptor` for the CCCD write.
- `close()` is one-way for the connection. `open()` after `close()` is ignored.
- The gate is reset to PENDING on every new connection.

Decision on placement: inside `GattLink`, below the protocols, so a protocol bug, the raw-write
tool or a forced protocol cannot bypass it. The alternative (checks in each protocol) was rejected
because the audit above shows writes from five different places.

### Who resolves the gate

`EllipticalController.onLinkReady()` (before `protocol.start()`):

1. CLOSE if the name starts with `MB-MTH` / `MB-T`, if the address is in
   `AppSettings.treadmillAddresses`, or if the FTMS service has 0x2ACD.
2. Otherwise OPEN at once for FTMS (no 0x2ACD) and HuanTong.
3. Otherwise leave PENDING; the protocol resolves it through a new `ProtocolHost.resolveFamily(family)`:
   - `V2Protocol`: after the 0x8802 read callback (success or failure; failure → UNKNOWN → OPEN).
   - `V1Protocol`: on the first `AB 04` frame (byte 3), or CLOSE on the first `AD` / `AE` frame.
4. Late evidence (`FtmsProtocol` gets a 0x2ACD notification, `V1Protocol` gets `AD` / `AE`) calls
   `resolveFamily(TREADMILL)`, which closes the gate even when it is OPEN.

`resolveFamily(TREADMILL)` also stores the address in `AppSettings.treadmillAddresses`, sets
`MachineState.readOnly = true` and logs the reason.

Held writes before OPEN: the existing 1.0 queue already waits for a frame; the 2.0 unlock and
resistance writes queued during setup wait for the 0x8802 read, which is the first op in the FIFO,
so the visible delay is one GATT round trip.

Defence in depth: `EllipticalController.setResistance`, `sendResistanceNow`, the reconnect restore
and `sendToMachine` return early when `state.readOnly`.

### `model/MachineFamily`

```
enum MachineFamily(typeCode, movementLabelRes, movementUnitRes) {
    ELLIPTICAL(11), BIKE(10), ROWER(9), TREADMILL(12), UNKNOWN(null)
    companion fun fromType(code: Int?): MachineFamily
}
```

`MachineState.family` is derived from `machineType` (existing). `ResistanceTables.typeName` /
`describe` gain bike, rower and treadmill sub-type names from `EnumDeviceKt` (only names that
survived decompilation; jadx placeholders such as `f68` become "sub type N").

### `MachineState` additions

| Field | Used by | Notes |
|---|---|---|
| `readOnly: Boolean` | UI, controller | true once the gate is CLOSED |
| `strokeRate`, `strokeRateUpdatedAt` | rower | spm |
| `deviceStrokes: Double?` | rower | running counter |
| `speedUpdatedAt` | treadmill | staleness for `deviceSpeedKmh` |
| `incline: Double?`, `stepRate: Double?` | treadmill | display only |
| `machineError: Int?` | treadmill | 1.0 byte 17, 2.0 0x880E emergency stop |

`reportRpm` stays for ellipticals and bikes. New helpers in `MachineProtocol`: `reportStrokeRate`,
`reportSpeed`, `reportTreadmill(incline, stepRate)`.

### Protocol changes

| Protocol | Bike | Rower | Treadmill |
|---|---|---|---|
| V2 | table fix (sub types 24, 25, 32, 33) | 0x8813 len 11/13: spm, power, strokes; 0x8811 mode 1 → "not supported yet" + raw log | 0x8813 treadmill layout, 0x8814 notify (logged, step rate 30000/x), 0x8803 ×10 scaling, 0x880E `[1]==2` |
| V1 | unchanged | `AB 03` and rower `AB 04` frames → family ROWER, "not supported yet" + raw log | treadmill `AB 04` layout, `AD` step rate, `AE` fold state (log only) |
| HuanTong | unchanged | n/a | n/a (never a treadmill officially; the name rule still closes the gate) |
| FTMS | family from first data notify | subscribe and parse 0x2AD1 | subscribe and parse 0x2ACD, never touch 0x2AD9 |

FTMS today sets the family from the presence of 0x2ACE and calls everything else a bike. New rule:
first data notification wins. Before any arrives, presence order is 0x2ACD > 0x2ACE > 0x2AD1 > 0x2AD2.

### Workout tracker

`WorkoutTracker.tick()` gets a `movement(m, now): Double` helper:

| Family | Movement signal | Distance fallback | Calorie fallback |
|---|---|---|---|
| elliptical, unknown | rpm | rpm / 2.68 / 4 | official formula (unchanged) |
| bike | rpm | rpm / 2.68 | official formula |
| rower | strokeRate | none (source NONE) | none |
| treadmill | deviceSpeedKmh > 0 | machine speed × time (FORMULA) | none, shown as "not reported" |

Auto start, auto pause and the time-weighted average use the movement signal. A third
`DeviceCounter(maxStepPerSecond = 2.0)` counts rower strokes. Average resistance is not shown for
rowers and treadmills.

`WorkoutRecord` gains `machineType: Int` (JSON `"type"`, default 11 when missing) and
`strokes: Int?` (`"strokes"`). Old history therefore loads unchanged.

### UI

- Resistance card hidden when `readOnly` or the family is ROWER. The read-only notice replaces it.
- Workout card: movement label/unit per family; treadmill shows speed, incline, step rate.
- History: family name and unit per entry.
- Strings that say "elliptical" in connect hints and waiting texts become generic. `app_name`,
  `app_subtitle`, `ios_bt_usage` stay as they are until the owner renames the app.

### Demo mode

`DemoMachine(family)`. Elliptical keeps today's model. Bike: same cadence model, type 10 sub 21.
Rower: 20–30 spm, reports distance / kcal / stroke counters. Treadmill: speed 5–8 km/h, incline
0–3, reports distance and kcal counters, and the controller calls `resolveFamily(TREADMILL)` so the
read-only UI appears. The connect card gets a family picker next to the demo button.

### Diagnostics for volunteers

- `EllipticalController` builds the summary header (Requirement 8.1) when the log is copied.
- Protocols log the first 3 notifications per characteristic in hex (`log_first_frames`) and every
  rejected frame (`log_frame_rejected`).
- `docs/TESTING.md` / `docs/TESTING.zh-CN.md`: steps, what to post, treadmill read-only statement.

## Key decisions

| Decision | Why |
|---|---|
| Gate in `GattLink`, not in protocols | Five independent write sources today; one choke point is auditable. |
| PENDING holds writes instead of sending them | The family is not known at connect time on 2.0 / 1.0 boxes. |
| Any treadmill evidence closes the gate, no override | A false positive only costs control of one machine; a false negative can injure. |
| Remember treadmill addresses | The first writes after a reconnect happen before 0x8802 is read again. |
| No treadmill calorie formula | The official app has none (`MotionData.setTreadmillData`); inventing one would be unverifiable. |
| Rower interval analysis deferred | Needs the official `RowingAnalysis` port (sub-type tuned constants) and cannot be checked without a log from a real rower. |
| Do not port the official 60/30 rpm substitution | Our `reportRpm` drops out-of-range values; substituting would add phantom calories. |

Known differences with 4.5.17 kept on purpose (affect ellipticals, out of scope here):
`ResistanceTables.readWriteMode` returns 2 where 4.5.17 `ToolsKt` 305–321 returns 0 for raw 2
and ≥ 6, and the table is applied whenever 0x8806 has no max. Both need an elliptical log to settle.

## Testing strategy

- **Unit tests (new, JVM, `app/src/test`)** for the pure parts: `WriteGate` (PENDING→OPEN flush
  order, PENDING→CLOSED drop, CLOSED is one-way, 0x2AD9 descriptor refused), the parsers
  (0x8813 rower/treadmill, 1.0 treadmill frame, 0x2AD1, 0x2ACD) using frames built from the
  documented layouts, and `MachineFamily.fromType`. Adds `testImplementation("junit:junit:4.13.2")`;
  `scripts/check.ps1` runs `testDebugUnitTest`. iOS mirrors are reviewed by the parity hook.
- **Demo mode** for each family on a phone: tracker, history, read-only UI.
- **Elliptical regression**: demo elliptical plus the owner's real machine (2.0 box): resistance
  must still change on the first slider move after connect and after a reconnect.
- **Volunteers**: a pre-release APK/IPA from the feature branch; logs posted per `docs/TESTING*.md`.

## Open questions only hardware can answer

- 2.0 treadmills: value of 0x8801, whether 0x8813 streams without a start command, distance unit and the 0x18 scaling, 0x8814 unit.
- 1.0 treadmills: whether status/fold frames arrive without the official automatic `AB 00 …` write on FFED.
- FTMS treadmills and rowers: whether data streams without Request Control `00`.
- 2.0 bikes: real max for sub types 23, 25, 33 (jadx output is ambiguous), whether 0x8813 bytes 9–10 are watts.
- Rowers: 0x8813 speed unit, which upload mode real rowers use, 1.0 rower frame version.
