#pragma once
// Persistent settings (pressure calibration, RPM divisor, theme, language).
// The Python version kept calibration as source-code constants and SET ZERO
// was lost on restart; here everything is saved to %APPDATA%\CAM PRO.
#include <QString>

struct AppSettings
{
    // ── Pressure sensor calibration (measured on the bench) ──────────
    //   0 BAR → 112 mV, 260 BAR → 227 mV, 540 BAR → 339 mV  (VX4 at GPIO14)
    double sensorZeroMv   = 112.0;   // mV at 0 bar
    double slopeBarPerMv  = 2.355;   // bar per mV
    double barMax         = 1600.0;  // sensor full scale (display clamp)
    double offsetBar      = -9.0;    // fine zero trim
    double deadBandBar    = 5.0;     // below this → shown as 0
    double emaAlpha       = 0.20;    // display smoothing (0.01 slow .. 0.5 fast)

    // Telemetry P: field units.
    //   true  = firmware sends bar (current firmware, PSCALE pushed on connect)
    //   false = legacy firmware that sends raw VX4 millivolts
    bool   telemetryInBar = true;
    bool   pushPscale     = true;    // send PSCALE on connect so PID uses the same calibration

    double rpmDivisor     = 2.0;     // actual ÷ displayed (gear / trigger correction)

    // Safety alarm thresholds
    double pressureWarn   = 1400.0;
    double pressureAlarm  = 1600.0;
    int    rpmWarn        = 3000;
    int    rpmAlarm       = 4000;

    bool   darkMode       = true;
    bool   arabic         = false;

    void load();
    void save() const;

    // PSCALE <v0> <vmax> <pmax> matching the calibration above.
    QString pscaleCommand() const;
};
