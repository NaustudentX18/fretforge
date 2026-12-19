# FretForge — Decision Record (2026-12-15)

Status: **CONFIRMED by Forest (2026-12-15)**. Build can start against this record.

| # | Decision | Value | Status |
|---|---|---|---|
| D1 | Firmware track | Open-source **YAGCC v0.58** on **Pi Pico 2** (RP2350 non-W); official 3DPCS firmware is RP2040-only/proprietary → unsupported notice only | **Confirmed** |
| D2 | App name / slug | **FretForge** / `fretforge` | **Confirmed** |
| D3 | License | **GPL-3.0** (derived from GPL-3.0 YAGCC protocol/firmware); notices for Pico SDK/BTstack/Pico-PIO-USB/LVGL/fmt | **Confirmed** |
| D4 | Publish intent | Personal/private on FogoPuter; never publish to any Application Store without explicit ask | **Confirmed** |
| D5 | Hardware inventory | **DIY handwired**: 5× Kailh/Cali frets, 2× Cherry MX strum, 2× Start/Select micro switches, red USB-C breakout to Pico 2 USB lines; Pico 2 (non-W); **no whammy**; **GY-291 ADXL345** on I2C0 SDA=GP0/SCL=GP1 (3V3+GND); **no SK9822 LEDs**; **no joystick/click** → see `HARDWARE-PROFILE.md` | **Confirmed** |
| D6 | Flashing method | libusb PICOBOOT + UF2 parser; RPI-RP2 MSD copy fallback; udev rule from deb postinst | Chosen |
| D7 | Config transport | libusb vendor control transfers on YAGCC interface 1 (VID 0x1209 PIDs 1–4 + X360 ids) | Chosen |
| D8 | UI stack | C++17 + LVGL 9.5 + CMake/CPack via `cpz-cmake`; 320×170 title 20/content 130/hint 20; keyboard-only | Chosen |
| D9 | Visual direction | Dark OLED "Stage Dark" tokens per `UX-BLUEPRINT.md`, Montserrat 10/12/14, custom LVGL vector icons | Chosen |
| D10 | v1 settings scope | Wizard + Home + Live Test + Guide + Settings hub (Guitar/Inputs/Feel/Lights/Modes/App); capability-aware UI: no whammy/LED/stick → skip/Not fitted; core verified on Forest's DIY build per `HARDWARE-PROFILE.md`; v1.1/v2 lists in `SETTINGS-BLUEPRINT.md` | Chosen |
| D11 | App data location | `/home/<user>/.local/share/fretforge/` (backups, logs) | Chosen |
| D12 | Repository state | Worktree uncommitted; no commits/pushes/publish without Forest | Rule |
