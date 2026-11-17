# Testing a bike, rower or treadmill

[中文](TESTING.zh-CN.md)

Nobody on the team owns a Mobi bike, rower or treadmill. If you do, one log from your machine is
enough to fix or confirm its support. It takes about five minutes.

**Treadmills are read-only.** The app never sends anything to a treadmill: no start, no stop, no
speed, no incline. Use the treadmill's own buttons and keep the safety key clipped on, as always.
The log shows a "Write blocked" line for every characteristic the app refused to write.

## Steps

1. Install the latest APK (Android) or IPA (iOS) from the repository releases. Close the official
   Mobi app if it is still installed.
2. Power on the machine and exercise for a few seconds so the Bluetooth box wakes up.
3. In the app, tap **Scan for devices** and pick your machine (names start with `MOBI` or `MB-`).
4. Exercise for **2 minutes**:
   - bike: pedal, then change the resistance with + / − a few times;
   - rower: row at a steady pace;
   - treadmill: start the belt with the treadmill's own buttons and walk.
5. Tap **Hold to finish**, then open **Settings → Log & debug → Copy log**.
6. Paste the log into a forum post or issue, together with the model name printed on the machine.

## What the log contains

The copied text starts with a summary (app version, phone, device name, Bluetooth services,
protocol, machine type, and two 2.0 box settings), followed by:

- the first 3 frames of every characteristic the machine sends;
- every frame the app could not interpret ("Frame not understood");
- what the app decided: machine family, "Write gate open" or "Treadmill detected … read-only".

The log contains no account data and nothing from your phone besides its model and system version.
The Bluetooth address of the machine is included so repeated logs can be matched.

## Known limits

- Rowers that only send stroke intervals (2.0 box upload mode 1, or a 1.0 box) show "data format
  not supported yet". Their log is exactly what is needed to add them.
- Treadmill calories are shown only if the treadmill reports them; the official app has no formula.
