# Product

Keep Going (健身器续命) revives Mobi (莫比) smart fitness machines after the vendor shut down its
servers. It started as Keep Going Elliptical: the ellipticals have no physical resistance buttons
and the official app needs a login that no longer works, so thousands of machines became unusable.
It now also covers Mobi bikes, rowers and treadmills on the same four control boards.

- Users: Mobi owners, mostly Chinese-speaking, non-technical. The UI follows the system
  language: English is the default (`res/values/strings.xml`), Simplified Chinese in
  `res/values-zh/strings.xml`. Code, comments, specs and submission docs are English
  (Chinese docs are mirrors).
- Every user-visible string, including log lines, is a string resource present in BOTH files.
  Never hard-code UI text in Kotlin. State that is shown later stores a resource id or
  `UiText`, not a resolved string, so a language change applies to it too.
- Core job: connect over BLE with no account and control resistance exactly like the official app
  (ellipticals and bikes). Rowers and treadmills: record workouts only.
- Safety: a treadmill is never controlled, not even started or stopped (spec multi-machine, req 1).
- Secondary: per-workout time, distance, calories, heart rate, local history.
- No network access, no accounts, no analytics. Everything stays on the phone.
- Never ship code or assets from the official app. Only document protocol facts needed for
  interoperability, with the decompiled source location as evidence.
- When behaviour differs between official app versions, follow 4.5.17 and note 3.5.9.1.
- Install IDs stay `com.keepgoing.elliptical` (Android `applicationId`, iOS bundle id) so existing
  installs upgrade in place and keep their history. The Kotlin package keeps the same name.
