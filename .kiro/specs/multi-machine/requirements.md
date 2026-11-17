# Requirements Document

> Origin: Mobi also sells exercise bikes, rowing machines and treadmills, and their owners lost
> the official app too. The owner decided (conversation of this spec):
> - bikes get full support (resistance control + workout recording);
> - rowers get workout recording only;
> - treadmills get workout recording only and the app must never control them;
> - the app name and subtitle stay unchanged for now (a contest is still running). Later decision:
>   the owner forked the project as keep-going-fitness, which uses the generic name Keep Going /
>   健身器续命; keep-going-elliptical keeps the old name. Install IDs stay unchanged in both;
> - nobody on the team owns a bike, rower or treadmill. Hardware testing will come from forum
>   volunteers, so the app must produce logs a non-technical tester can copy and post.
>
> Facts come from the decompiled official app 4.5.17 (`E:\Kiro\tools\mbjs_src`), with 3.5.9.1
> (`E:\Kiro\tools\mobi_src`) noted where it differs. Every byte format must be documented in
> `docs/PROTOCOL.md` / `docs/PROTOCOL.en.md` with its source location.

## Introduction

Extend the app from ellipticals to the other Mobi machine families on the same four control
boards (2.0 / 1.0 / HuanTong / FTMS). The first deliverable is a safety fix: the current code
would send start/pause/stop and resistance frames to a treadmill (see Requirement 1).

## Glossary

- **Machine family**: elliptical (device type code 11), bike (10), rower (9), treadmill (12), or unknown.
- **Movement signal**: the live value that shows the user is exercising. Cadence (rpm) for
  ellipticals and bikes, stroke rate (spm) for rowers, belt speed for treadmills.
- **Write gate**: the single check in the BLE layer that decides whether a characteristic or
  descriptor write may reach the machine.
- **Treadmill evidence**: any signal listed in Requirement 1.1.

## Requirements

### Requirement 1: Never control a treadmill

**User Story:** As a treadmill owner, I want the app to only read data, so that it can never start, stop or change my belt while I am on it.

#### Acceptance Criteria

1. The system SHALL treat a connection as a treadmill WHEN any of these is true:
   a. 2.0 box: 0x8802 byte 0 is 12;
   b. 1.0 box: an `AB 04` status frame has byte 3 = 12, or an `AD` or `AE` frame is received (treadmill-only frames);
   c. FTMS: the service exposes Treadmill Data 0x2ACD, or a 0x2ACD notification arrives;
   d. the advertised name starts with `MB-MTH` or `MB-T` (official scan-list rule);
   e. the device address was classified as a treadmill in an earlier session.
2. WHILE a connection is treated as a treadmill THEN the write gate SHALL refuse every characteristic write on every protocol path, including the debug raw-write tool and a manually forced protocol, and SHALL refuse the notification/indication descriptor write on the FTMS Control Point 0x2AD9.
3. Until the machine family is known, the write gate SHALL hold characteristic writes in order. WHEN the family resolves to treadmill THEN it SHALL drop them; otherwise it SHALL send them in the original order. The family is known:
   a. 2.0 box: when the 0x8802 read completes or fails;
   b. 1.0 box: when the first `AB 04` frame arrives;
   c. FTMS and HuanTong: at service discovery.
4. Treadmill classification SHALL be one-way for the connection. Late evidence (for example a 0x2ACD notification) SHALL close the gate at once and SHALL be remembered for the device address.
5. WHILE a treadmill is connected THEN the system SHALL NOT call the protocol's resistance or start/pause/stop functions at all, in addition to the write gate.
6. WHILE a treadmill is connected THEN the UI SHALL hide resistance control and SHALL show a persistent notice: the app only records data; use the treadmill's own buttons and safety key.
7. Each refused write SHALL be logged once per characteristic per connection, so testers can confirm that nothing was sent.
8. The write gate SHALL be implemented as one class that does not depend on Android/iOS APIs, so it can be unit-tested.

### Requirement 2: Machine family detection and wording

**User Story:** As an owner of any Mobi machine, I want the app to recognise my machine type, so that labels and numbers make sense.

#### Acceptance Criteria

1. The system SHALL derive the machine family from the reported device type code (2.0: 0x8802, 1.0: `AB 04` byte 3 or a rower frame `AB 03`), from the name on HuanTong boards (`MOBI-E` = elliptical, other names = bike), and on FTMS from the first data notification (0x2ACE elliptical, 0x2AD2 bike, 0x2AD1 rower, 0x2ACD treadmill), falling back to which data characteristics exist.
2. The machine description SHALL use the official sub-type names (`EnumDeviceKt.getDeviceSubtypeName`) for bikes, rowers and treadmills where the name survived decompilation, and "sub type N" otherwise.
3. The movement-signal label and unit SHALL follow the family: cadence rpm (elliptical, bike, unknown), stroke rate spm (rower), step rate steps/min (treadmill).
4. Connect-screen hints and the HuanTong / FTMS / 1.0 waiting texts SHALL use generic wording ("machine") instead of "elliptical". In keep-going-fitness `app_name` and `app_subtitle` are generic too (Keep Going / 健身器续命).

### Requirement 3: Bikes

**User Story:** As a Mobi bike owner, I want to set resistance and record workouts like elliptical owners do.

#### Acceptance Criteria

1. Resistance and start/pause/stop commands for bikes SHALL be byte-identical to the elliptical ones on every protocol (official handlers have no bike-specific frames).
2. The 2.0 bike resistance table SHALL match 4.5.17 `V2Handler`: sub type 1 → mode 0 / max 24; 18 → 3/24; 19, 20 → 2/32; 21 → 3/32; 22 → 2/32; 23 → 3/24; 24 → 3/32; 25 (fan bike MBH2201) → 0/24; 32 → 3/32; 33 → 2/8; other → 0/24. The 1.0 bike table SHALL stay as it is (it already matches).
3. For bikes the formula speed SHALL be rpm / 2.68 km/h (no elliptical /4) and the calorie formulas SHALL be the same as for ellipticals without the elliptical sub type 17 power factor.
4. FTMS bikes SHALL be parsed from Indoor Bike Data 0x2AD2 (cadence resolution 0.5).

### Requirement 4: Rowers, workout recording

**User Story:** As a Mobi rower owner, I want time, distance, calories, strokes and stroke rate recorded, even though the app does not control my rower.

#### Acceptance Criteria

1. The system SHALL NOT send resistance commands to rowers, and the UI SHALL hide resistance control for rowers. Start/pause/stop SHALL be forwarded as for other non-treadmill machines (same conditions as the official app).
2. WHERE a 2.0 box is in upload mode 2 or 3 THEN the system SHALL read 0x8813: byte 2 stroke rate (spm), bytes 3–4 duration, bytes 5–6 distance (m), bytes 7–8 kcal/10, bytes 9–10 power (W, length ≥ 11), bytes 11–12 stroke count (length ≥ 13), all big-endian. Distance, kcal and strokes SHALL be treated as running counters.
3. WHERE the machine is an FTMS rower THEN the system SHALL parse Rower Data 0x2AD1 (little-endian, inverted bit 0): stroke rate (×0.5), stroke count, total distance, pace, power, total energy, heart rate, elapsed time.
4. The movement signal SHALL be the stroke rate, stale after 5 s.
5. Stroke count SHALL be accumulated from counter increments only (same `DeviceCounter` rules as distance and calories).
6. WHERE only stroke intervals are available (2.0 upload mode 1 via 0x8811, or a 1.0 rower) THEN the system SHALL show that this rower's data is not supported yet and SHALL log the raw frames. Stroke detection from intervals (official `RowingAnalysis`) is deferred until a tester supplies a log from such a rower (Requirement 9 tasks).

### Requirement 5: Treadmills, workout recording

**User Story:** As a Mobi treadmill owner, I want my walk or run recorded without the app touching the treadmill.

#### Acceptance Criteria

1. 2.0 box: the system SHALL subscribe to 0x880E (belt state, `[1]==2` = emergency stop), 0x8813 and 0x8814, and SHALL parse 0x8813 as: byte 0 speed /10 km/h, byte 1 incline (bit 7 set → 128 − value), byte 2 step rate, bytes 5–6 distance, bytes 7–8 kcal/10; distance and kcal ×10 WHEN 0x8803 = 0x18. Byte 2 SHALL NOT be reported as cadence.
2. 1.0 box: the system SHALL parse treadmill `AB 04` frames (byte 7 speed /10, byte 8 incline, byte 9 heart rate, byte 10 step rate, bytes 11–12 duration, 13–14 distance ×10, 15–16 kcal, byte 17 error code) and `AD` frames (step rate = 30000 / value).
3. FTMS: the system SHALL parse Treadmill Data 0x2ACD per its flags (speed 0.01 km/h, total distance, incline 0.1 %, total energy, heart rate, elapsed time) and Machine Status 0x2ADA, using notifications and reads only.
4. The movement signal SHALL be the machine-reported belt speed > 0, stale after 5 s.
5. Distance SHALL come from the machine counter, or ELSE from machine speed × elapsed time (labelled formula). Calories SHALL come only from the machine counter; IF the machine reports none THEN calories SHALL show as "not reported" (the official app has no treadmill calorie formula).
6. The UI SHALL show speed, incline and step rate for treadmills, and SHALL show machine error codes and emergency stop from the log/status line.
7. The workout card's start/pause/finish SHALL only affect the app's recording for treadmills; nothing is sent (Requirement 1.5).

### Requirement 6: Workout tracking and history for every family

**User Story:** As a user, I want history entries to say which machine they came from and show the right units.

#### Acceptance Criteria

1. All rules in `.kiro/steering/workout-metrics.md` SHALL hold for every family: accumulate only in the 1 Hz tick, 5 s staleness for the movement signal, machine totals only as `DeviceCounter` increments, 20 kcal/min cap on formula calories.
2. Auto start, auto pause and the average "cadence" SHALL use the family's movement signal.
3. A workout record SHALL store the device type code and, for rowers, the stroke count. Records saved by earlier versions SHALL load as elliptical records.
4. The history list SHALL show the machine family and the family's movement-signal unit.

### Requirement 7: Demo mode for every family

**User Story:** As a developer or contest judge without these machines, I want to simulate each family, so that the UI and tracker can be checked.

#### Acceptance Criteria

1. Demo mode SHALL offer elliptical (default, unchanged behaviour), bike, rower and treadmill.
2. The simulated rower and treadmill SHALL report machine-side totals (they have no formula path); the simulated elliptical and bike SHALL not, as today.
3. The simulated treadmill SHALL show the same read-only UI as a real one.

### Requirement 8: Logs volunteers can post

**User Story:** As a forum volunteer with a bike, rower or treadmill, I want to copy one log and post it, so that the developer can fix my machine without owning it.

#### Acceptance Criteria

1. The copied log SHALL begin with a summary: app version, platform, device name, discovered services, chosen protocol, machine family, type / sub type, 2.0 upload mode (0x8801) and 0x8803 value.
2. The log SHALL contain the hex of the first 3 notifications of every subscribed characteristic, and of every frame the parser rejected.
3. `docs/TESTING.md` and `docs/TESTING.zh-CN.md` SHALL tell volunteers what to do (connect, exercise 2 minutes, change resistance where allowed, copy the log) and SHALL state that treadmills are read-only.

### Requirement 9: Platform parity and documentation

1. Every protocol, BLE and workout change SHALL be made in both `app/` and `ios/`.
2. Every new user-visible string SHALL exist in both Android `strings.xml` files.
3. `docs/PROTOCOL.md`, `docs/PROTOCOL.en.md` and `.kiro/steering/mobi-protocol.md` SHALL document the write gate, the new byte formats and their decompiled-source locations; `.kiro/steering/workout-metrics.md` SHALL name the movement signal per family.
