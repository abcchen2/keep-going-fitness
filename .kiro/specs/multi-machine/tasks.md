# Implementation Plan — Bikes, rowers and treadmills

Work on a feature branch. Phase 0 can ship on its own as a safety release.
Every task: Android first, then the iOS mirror; strings in both `strings.xml`; protocol docs updated.

## Phase 0 — Treadmill write gate (safety)

- [x] 1. Unit-test setup
  - Add `testImplementation("junit:junit:4.13.2")`, `app/src/test/...`, and `testDebugUnitTest` in `scripts/check.ps1`.
  - _Requirements: 1.8_
- [x] 2. `WriteGate` class and tests
  - PENDING / OPEN / CLOSED, ordered hold, drop with `false` callbacks, one-way close, 0x2AD9 descriptor rule, once-per-characteristic log.
  - Mirror in `ios/KeepGoing/Ble/WriteGate.swift`.
  - _Requirements: 1.2, 1.3, 1.4, 1.7, 1.8_
- [x] 3. Wire the gate into `GattLink.write` / `enableNotify` (Android and iOS)
  - Reset to PENDING on each connection; raw-write tool goes through the same path.
  - _Requirements: 1.2, 1.3_
- [x] 4. Resolve the gate
  - `ProtocolHost.resolveFamily`; controller pre-checks (name prefix, remembered address, FTMS 0x2ACD); V2 after 0x8802; V1 on `AB 04` / `AD` / `AE`; FTMS late 0x2ACD; HuanTong opens at once.
  - `AppSettings.treadmillAddresses`, `MachineState.readOnly`.
  - _Requirements: 1.1, 1.3, 1.4_
- [x] 5. Controller guards and read-only UI
  - Early returns in `setResistance`, `sendResistanceNow`, reconnect restore, `sendToMachine`.
  - Hide the resistance card, show the read-only notice.
  - _Requirements: 1.5, 1.6_
- [ ] 6. Elliptical regression check and docs (docs done; real-machine check open)
  - Demo elliptical + owner's 2.0 elliptical: first resistance change after connect and after reconnect still works.
  - Document the gate in both PROTOCOL files and `mobi-protocol.md`.
  - _Requirements: 9.3_

## Phase 1 — Bikes and shared groundwork

- [x] 7. `MachineFamily` and sub-type names
  - `fromType`, labels/units, bike/rower/treadmill names from `EnumDeviceKt`; FTMS family from first data notification.
  - _Requirements: 2.1, 2.2_
- [x] 8. Bike resistance table (2.0 sub types 24, 25, 32, 33) and checks of speed/calorie rules
  - _Requirements: 3.1, 3.2, 3.3, 3.4_
- [x] 9. Tracker movement signal per family, history record `type` field with backward-compatible loading
  - _Requirements: 6.1, 6.2, 6.3_
- [x] 10. UI wording: movement label/unit, generic connect hints, family in history
  - _Requirements: 2.3, 2.4, 6.4_
- [x] 11. Demo mode family picker (elliptical, bike first)
  - _Requirements: 7.1_
- [x] 12. Volunteer diagnostics
  - Log summary header, first 3 frames per characteristic, rejected frames, `docs/TESTING.md` + `docs/TESTING.zh-CN.md`.
  - _Requirements: 8.1, 8.2, 8.3_
- [ ] 13. Pre-release build for bike volunteers; collect logs; fix what they show (CI builds the APK/IPA per push; logs open)

## Phase 2 — Rowers (recording only)

- [x] 14. Rower data: V2 0x8813 (len 11/13), FTMS 0x2AD1 parser and tests, stroke counter, resistance hidden
  - _Requirements: 4.1, 4.2, 4.3, 4.4, 4.5_
- [x] 15. "Not supported yet" path with raw logging for 0x8811-only and 1.0 rowers
  - _Requirements: 4.6_
- [x] 16. Demo rower, history strokes
  - _Requirements: 6.3, 7.1, 7.2_
- [ ] 17. (Only after a volunteer log) stroke detection from intervals, port of the official `RowingAnalysis` rules

## Phase 3 — Treadmills (recording only)

- [x] 18. Treadmill parsers and tests: V2 0x8813 / 0x8814 / 0x880E / 0x8803 scaling, 1.0 `AB 04` / `AD`, FTMS 0x2ACD / 0x2ADA
  - _Requirements: 5.1, 5.2, 5.3_
- [x] 19. Tracker: speed as movement signal, distance fallback, calories "not reported"
  - _Requirements: 5.4, 5.5, 5.7_
- [x] 20. Treadmill UI (speed, incline, step rate, error / emergency stop) and demo treadmill
  - _Requirements: 5.6, 7.1, 7.2, 7.3_
- [ ] 21. Update `workout-metrics.md`, PROTOCOL files; volunteer pre-release (docs done; volunteer logs open)
  - _Requirements: 9.3_
