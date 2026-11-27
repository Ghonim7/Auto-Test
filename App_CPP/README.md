# INJECTOR PRO — C++ / Qt6 edition

C++ rewrite of `diesel_dashboard_FINAL.py`. It keeps every feature of the Python
dashboard and fixes its bugs (listed below). Talks to the same ESP32 firmware
over USB serial at 115200.

## Run

`..\Auto Test\Auto Test.exe`. Copy that whole folder to
another PC; Python is not needed there.

No hardware? Pick **SIMULATOR (no hardware)** in the PORT list. A built-in
ESP32 simulator speaks the same protocol: rail pressure follows the metering
valve duty, the cam spins at ~800 RPM, and coils pulse.

## Build

Needs Visual Studio 2022 (C++ workload) and Qt 6.8 `msvc2022_64` with the
`qtserialport` module (installed in `C:\Qt\6.8.3`).

```
build.bat
```

Automated end-to-end test against the simulator (28 checks, writes
screenshots, a PDF and a CSV):

```
"..\Auto Test\Auto Test.exe" --selftest C:\temp\selftest
```

## Data files

Same folder as the Python app (`%APPDATA%\CAM PRO`), so existing data carries
over: `injector_db.json`, `presets_common_rail.json`, `coil_names.json`, plus
`injectorpro_settings.json` (calibration, theme, language). The session log
is `Desktop\injector_sessions.csv`.

## Bugs fixed vs. the Python version

| # | Bug | Fix |
|---|-----|-----|
| 1 | **Pressure:** firmware sends `P:` in bar, but the dashboard treated it as millivolts, so the display read about 0. The firmware's PID also used a different scale than the bench calibration. | P is read as bar. The bench calibration is pushed to the board as `PSCALE` on connect, so the display and the PID agree. A legacy mV mode is available in ⚙ CALIBRATION. |
| 2 | `I:` was the MV duty (PUMP) or the set frequency (CAM), and it was summed as a "pulse count". The duty was also divided by 255 for a 12-bit PWM. | The firmware now sends `I:` = shots since the last packet and a new `D:` = duty %. |
| 3 | CamBox never disabled Coil 1, and the firmware booted with Coil 1 enabled, so every cam pulse also fired GPIO18 (the metering valve). | CamBox sends `COIL 1 OFF`, and the firmware boots with all coils disabled. |
| 4 | SAVE PDF crashed: the report referenced waveform graphs that were never built. | WAVEFORM panel restored. The report renders correctly with readable (dark-on-white) text. |
| 5 | FREQUENCY allowed up to 100 Hz (presets used 25 Hz), but the firmware rejects anything above 20 Hz. | Limited to 1–20 Hz. |
| 6 | Coil RUN always ran forever: its time box was hidden. | Shared RUN TIME (s) control added. |
| 7 | Leak Test row missing from the calibration table. | Restored (unit ml/min), with its own gauge. |
| 8 | Theme toggle reloaded the table and erased the entered Actual values. | Table is re-tinted only; values are kept. |
| 9 | PASS/FAIL was not re-evaluated when Min/Max were edited, and loading a preset didn't update the gauges. | Fixed. |
| 10 | Serial reader dropped telemetry packets (kept only the latest per batch) and read/wrote the port from two threads. | Every packet is processed on a single thread. |
| 11 | After STOP the pressure display froze, even though the metering valve was still driving the pump. | Readouts stay live after STOP; only the waveform pauses. |
| 12 | Session CSV got a row on every Esc press, and start-up crashed when the Desktop folder was missing (OneDrive). | Logs real sessions only, using the real Desktop path. |
| 13 | MV status (fault, duty) was read only once. | Polled every second while in Common Rail. |
| 14 | Meter colors were wrong (`#RRGGBBAA` is read as `#AARRGGBB` by Qt), so the RPM frame showed green. | Uses `rgba()`. |
| 15 | Language toggle broke the test-mode lookup in Arabic and corrupted labels after repeated toggles. | Stable keys plus re-translation from the stored source text. |
| 16 | Changing the test mode updated the screen but not the board. | Parameters are sent immediately when connected. |
| 17 | SET ZERO was lost on restart. | Saved. |
| 18 | Developer PIN stored in plain text; ADD could create duplicate profile ids. | SHA-256 hash; unique ids. |
| 19 | Communication log was a no-op. | COMM LOG panel (TX/RX). |
| 20 | VALVE SINGLE-SHOT panel was built but never shown. | Shown in CamBox mode, the only mode where the firmware accepts SHOT. |
