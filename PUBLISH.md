# FretForge — Application Store Publish Record

Keep this file in the application project root. Update it when package
metadata, listing copy, assets, privacy choices, or submission status changes.

Portal: <https://dev.cardputer.cc/#/upload>
Source: <https://github.com/NaustudentX18/fretforge>

## Package

- Debian package path: `dist/FretForge_0.2.0_rev1_arm64.deb` (built from `cp0-cross-deb`)
- Package: `fretforge`
- Version: `0.2.0-rev1`
- Architecture: `arm64`
- Maintainer: Forest <forest@fretforge.local>
- APPLaunch desktop path: `/usr/share/APPLaunch/applications/fretforge.desktop`
- Executable path: `/usr/bin/fretforge`

## Source and Ownership

- Public source repository: https://github.com/NaustudentX18/fretforge
- Expected GitHub uploader/owner: NaustudentX18
- Hide uploader email: `true`

## Listing

- Application name: FretForge
- One-line summary (maximum 80 characters): `Flash and configure DIY Pico guitar controllers from Cardputer Zero`
- Description: Native LVGL guitar workshop for the Cardputer Zero: flash open-source YAGCC 0.58 firmware over PICOBOOT to a Pico 2 / Pico 2 W, map every fret, strum and Start/Select by pressing each control, calibrate an ADXL345 tilt sensor, pick one-tap target / light / wiring presets, test inputs live and save local JSON backups. Built for Clone Hero, YARG, Guitar Hero, Fortnite Festival and Stage Tour.
- Categories (maximum 6): Utility, Music, Hardware

## Assets

- 256 x 256 source icon: `assets/images/fretforge.png`
- Icon packaged in `.deb`: `/usr/share/APPLaunch/share/images/fretforge.png`
- Screenshot 1 (320 x 170): `screenshots/home.png`
- Screenshot 2 (320 x 170): `screenshots/flash.png`
- Screenshot 3 (320 x 170): `screenshots/inputs_map.png`
- Screenshot 4 (320 x 170): `screenshots/live.png`
- Optional screenshot 5 (portal supports up to 6): `screenshots/presets_target.png`
- Optional screenshot 6 (portal supports up to 6): `screenshots/calibrate.png`

## Preflight

- [ ] `.deb` exists and can be parsed.
- [x] Control fields contain Package, Version, Architecture, and Maintainer.
- [x] Architecture is appropriate for the package (`arm64` for native binaries).
- [x] APPLaunch `.desktop`, executable, and PNG icon exist inside the package.
- [x] Package name ownership and update version are valid.
- [ ] Listing copy and categories have been reviewed.
- [x] Four clean 320 x 170 baseline screenshots exist.
- [x] No credentials, tokens, or private server details are embedded.
- [ ] The user explicitly approved external submission.

## Submission Result

- Status: `not submitted`
- Submitted at: TODO
- Portal message: TODO
- Actions URL: TODO
- Tracking or pull-request URL: TODO

## Hardware verification note

Software paths (UI, protocol codecs, PICOBOOT audit against upstream
`picotool`, keymap, presets) are tested headless. Real PICOBOOT flashing,
press-twice GPIO mapping and ADXL345 capture still need a run with a Pico 2 and
guitar attached to the Cardputer Zero (see `docs/DEVICE-NOTES.md`). Do not
publish to the store until that run is recorded.
