# Keep Going (健身器续命)

Mobi (莫比) sold smart ellipticals, bikes, rowers and treadmills. The ellipticals and bikes have
**no physical resistance buttons**: the magnet resistance can only be changed from the Mobi phone
app, and that app requires a login. Mobi has since shut down and the login servers are gone.
Machines that cost thousands of yuan, in the homes of many owners, can no longer be adjusted.

Keep Going brings them back. It is an Android and iOS app that talks to the machine over Bluetooth LE
**with no account and no network**, using the exact commands the official app used. Those commands
were recovered by reverse-engineering two versions of the official APK with Kiro. The project
started as [Keep Going Elliptical](https://github.com/abcchen2/keep-going-elliptical) (Kiroween 2026,
category Resurrection) and now covers every Mobi machine family.

[中文说明 README.zh-CN.md](README.zh-CN.md) · [Protocol notes (EN)](docs/PROTOCOL.en.md) ·
[协议分析 (中文)](docs/PROTOCOL.md) · [Testing a bike, rower or treadmill](docs/TESTING.md) ·
[How Kiro was used](docs/KIRO_USAGE.md)

## Supported machines

| Machine | Resistance from the app | Workout recording | Status |
|---|---|---|---|
| Elliptical | yes | yes | tested on the owner's 2.0 box machine |
| Bike | yes (same commands as ellipticals) | yes | implemented from the official app, waiting for volunteer logs |
| Rower | no, set it on the machine | yes (2.0 box upload mode 2/3, FTMS) | rowers that only send stroke intervals show "not supported yet" |
| Treadmill | **never: read-only** | yes | the app never starts, stops or changes a treadmill |

**Treadmill safety.** The official app starts and stops the belt by itself. This app does not. Every
Bluetooth write passes a write gate that holds it until the machine type is known and drops it for
good once the machine is a treadmill (by name, by type report, by treadmill-only frames, or because
the same device was a treadmill before). Use the treadmill's own buttons and safety key.

## Disclaimer

Keep Going Elliptical is an independent personal project. It is not affiliated with,
endorsed by, or connected to Mobi (莫比), AnyTum, or any successor. It was built for
personal use with the author's own machine after the vendor shut down its servers. It
contains no code, images, or other assets from the official app; the Bluetooth protocol
was reimplemented from observed device behavior so the hardware remains usable.

## Why generic fitness apps fail on these machines

Mobi used four different control boards, and each one changes resistance in a non-standard way:

| Board (how it is detected) | What the official app does | What a generic client gets wrong |
|---|---|---|
| **2.0 box** (service 0x8800) | Writes `11 82 07` to 0x88FF ("unlock") once per connection, then `02 LL VV` to 0x880F. LL is the number of **decimal digits** of the level: 5 → `02 01 05`, 12 → `02 02 0C` | Without the unlock the box ignores writes; a fixed `01` breaks levels ≥ 10 |
| **1.0 box** (FFE0, frames start with 0xAB) | Writes `AB 03 00 TT SS LV xx` to FFE3, with TT/SS/xx **copied from the last frame the machine sent** | Fixed bytes are ignored; nothing can be sent before the first frame |
| **HuanTong board** (FFF0, name `MOBI-E…`) | Sends the user weight once, then `20 C1 LV 00 CS` **every second** for the whole session | A one-off write changes resistance briefly, then it falls back |
| **FTMS** (0x1826) | Request Control `00`, then `04 PP` with **one byte** PP = level × 10 | 2-byte (SINT16) or unscaled values land on the wrong level |

On top of that, the official app sends every GATT operation strictly one at a time. On Android,
a second write issued before the first completes is silently dropped (for example the resistance
write right after the unlock). This app does the same serialization.

## Features

- Scan and connect without login; the protocol is detected in the same order as the official app, or forced manually.
- Machine family from the machine's own type report: labels, units and the live numbers follow it
  (cadence, stroke rate and strokes, or speed, incline and step rate).
- Resistance (ellipticals, bikes): + / −, level bar. The range comes from the machine (0x8806 / 0x2AD6) or the official per-model table. The level the machine reports back is shown.
- Workout tracking: time, distance, calories, heart rate, movement, speed, kcal/min, averages, and local history.
  Calories and distance use the machine's own totals when it sends them, otherwise the official formulas
  (ellipticals and bikes; rowers and treadmills have none, so missing values show as not reported).
  Totals are accumulated once per second from real elapsed time, with stale-signal detection and a burn-rate cap
  (the owner's previous home-made app showed 300+ kcal in under 10 minutes).
- Auto start / auto pause / reconnect that restores the level.
- Diagnostics: full GATT log; "Copy log" adds a summary for volunteers; raw hex writes (never to a treadmill).
- **Demo mode** for each family (elliptical, bike, rower, treadmill), so the app can be tried without a Mobi machine.
- English / Chinese UI and logs, following the system language.

## Try it (testers)

1. Install the APK from the [latest GitHub Release](../../releases/latest) (Android 8.0+), or the
   `keep-going-fitness-apk` artifact of a CI run.
2. Open the app, tap **No Mobi machine? Try demo mode** and pick a machine. No Bluetooth permission is needed.
3. Within 1–2 s the workout starts by itself. On the elliptical or bike, change the resistance with
   **+ / −**: the "Machine feedback" number follows after ~300 ms, cadence drops at higher levels and
   heart rate rises. The treadmill demo shows the read-only notice instead of the resistance card.
4. In the **Demo mode** card, turn off **Exercising** to see the movement go to 0 and, after the
   auto-pause time (Settings, default 60 s), the workout pauses itself.
5. Press and hold **Hold to finish**, then **Save record**; the workout appears under **History**.

The UI follows the system language: English by default, Simplified Chinese on Chinese systems
(`res/values` and `res/values-zh`). Switching the language while a workout runs keeps the session.
With a real Mobi machine: power it on and exercise for a few seconds to wake the box, close the
official app, tap **Scan for devices**, then pick the highlighted `MOBI…` / `MB-…` device.

## Build

Requires JDK 17 and Android SDK 34.

```bash
./gradlew assembleDebug          # macOS / Linux
```

```powershell
$env:JAVA_HOME="C:\Program Files\jdk17"; .\gradlew.bat assembleDebug   # Windows
# or: powershell -File scripts/check.ps1   (build + unit tests + lint, finds a JDK 17 automatically)
```

APK: `app/build/outputs/apk/debug/app-debug.apk`. CI (`.github/workflows/android.yml`) builds every
push; pushing a `v*` tag publishes the APK as a release.

## ESP32 round display

The Waveshare ESP32-S3-Touch-AMOLED-1.75C firmware builds independently with PlatformIO. [Firmware and build instructions](firmware/elliptical-amoled/README.md) · [UI design and prototypes](docs/elliptical-amoled/椭圆机圆屏界面设计说明.md)

## iOS (personal sideload)

`ios/` holds a native SwiftUI port (spec: `.kiro/specs/ios-app`): connect, resistance control for all
four boxes, every machine family including the treadmill write gate, workout tracking, history and
settings (Me tab, advanced settings), demo mode and the log.

No Mac is needed. `.github/workflows/ios.yml` builds an **unsigned** IPA on a GitHub-hosted Mac
(artifact `keep-going-fitness-ipa`; attached to the release on `v*` tags). To install it on your
own iPhone with a free Apple ID:

1. On Windows, install [Sideloadly](https://sideloadly.io/) plus iTunes and iCloud **from apple.com**
   (not the Microsoft Store versions).
2. Connect the iPhone by USB, trust the computer, drop `keep-going-fitness-unsigned.ipa` into
   Sideloadly, enter your Apple ID and start.
3. On the iPhone: Settings → Privacy & Security → **Developer Mode** on (restart), then
   Settings → General → VPN & Device Management → trust your Apple ID.
4. A free Apple ID signature lasts 7 days (max. 3 sideloaded apps). Re-sign with Sideloadly before it
   expires; the app and its data stay.

Limits of v1: keep the app in the foreground. iOS suspends it when the screen locks, which stops the
HuanTong 1 Hz keep-alive and may drop the connection. The project file and the `.strings` files are
generated in CI from `ios/project.yml` and the Android `strings.xml` (`scripts/gen-ios-strings.ps1`).

## Project layout

```
app/src/main/java/com/keepgoing/elliptical/
├── EllipticalController.kt   scan, connect, reconnect, protocol choice, demo mode
├── ble/GattLink.kt           serialized GATT queue (one op in flight, 3 s timeout)
├── ble/WriteGate.kt          treadmill write gate (holds / sends / drops every write)
├── protocol/                 V2Protocol, V1Protocol, HuanTongProtocol, FtmsProtocol, DemoMachine, Frames (parsers)
├── workout/                  WorkoutTracker (1 Hz loop), CalorieModel (official formulas)
├── model/                    state, settings
└── ui/                       Jetpack Compose
ios/KeepGoing/                SwiftUI port, same file names as the Kotlin code (Ble/, Protocol/, Workout/, UI/)
.kiro/                        specs, steering and hooks used to build this with Kiro
app/src/test/                 unit tests: write gate, frame parsers, machine families
docs/                         protocol analysis (zh/en), testing guide for volunteers, Kiro usage write-up
```

## Built with Kiro

The protocol reverse-engineering, the Android app, the workout math and this submission were built
with Kiro during the Kiroween 2026 submission period; the multi-machine support followed the same spec-driven workflow (.kiro/specs/multi-machine). Specs, steering and hooks are in
[`.kiro/`](.kiro). Details: [docs/KIRO_USAGE.md](docs/KIRO_USAGE.md).

## Legal

This is an independent interoperability project so owners can keep using hardware they bought.
It is not affiliated with or endorsed by Mobi. The repository contains **no code, images or other
assets from the official app**. All code was written for this project. It does contain facts and
numeric data needed for compatibility, each documented with its source location in
[docs/PROTOCOL.en.md](docs/PROTOCOL.en.md):
- BLE UUIDs and command/data byte formats;
- the per-model resistance ranges;
- the coefficients and the 97-value lookup table of the official calorie formulas, so that
  calories match what owners saw in the official app.

The decompiled sources were used for analysis on the developer's machine and are not published.

Licensed under the [MIT License](LICENSE).
