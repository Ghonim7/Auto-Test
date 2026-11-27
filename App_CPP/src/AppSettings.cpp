#include "AppSettings.h"
#include "Paths.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

static QString settingsPath() { return Paths::appData("injectorpro_settings.json"); }

void AppSettings::load()
{
    QFile f(settingsPath());
    if (!f.open(QIODevice::ReadOnly)) return;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    auto d = [&](const char* k, double& v) { if (o.contains(k)) v = o.value(k).toDouble(v); };
    auto b = [&](const char* k, bool& v)   { if (o.contains(k)) v = o.value(k).toBool(v); };
    auto i = [&](const char* k, int& v)    { if (o.contains(k)) v = o.value(k).toInt(v); };
    d("sensor_zero_mv", sensorZeroMv);
    d("slope_bar_per_mv", slopeBarPerMv);
    d("bar_max", barMax);
    d("offset_bar", offsetBar);
    d("dead_band_bar", deadBandBar);
    d("ema_alpha", emaAlpha);
    b("telemetry_in_bar", telemetryInBar);
    b("push_pscale", pushPscale);
    d("rpm_divisor", rpmDivisor);
    d("pressure_warn", pressureWarn);
    d("pressure_alarm", pressureAlarm);
    i("rpm_warn", rpmWarn);
    i("rpm_alarm", rpmAlarm);
    b("dark_mode", darkMode);
    b("arabic", arabic);
    if (slopeBarPerMv <= 0.0) slopeBarPerMv = 2.355;
    if (emaAlpha <= 0.0 || emaAlpha > 1.0) emaAlpha = 0.2;
    if (rpmDivisor < 0.1) rpmDivisor = 1.0;
}

void AppSettings::save() const
{
    QJsonObject o;
    o["sensor_zero_mv"]   = sensorZeroMv;
    o["slope_bar_per_mv"] = slopeBarPerMv;
    o["bar_max"]          = barMax;
    o["offset_bar"]       = offsetBar;
    o["dead_band_bar"]    = deadBandBar;
    o["ema_alpha"]        = emaAlpha;
    o["telemetry_in_bar"] = telemetryInBar;
    o["push_pscale"]      = pushPscale;
    o["rpm_divisor"]      = rpmDivisor;
    o["pressure_warn"]    = pressureWarn;
    o["pressure_alarm"]   = pressureAlarm;
    o["rpm_warn"]         = rpmWarn;
    o["rpm_alarm"]        = rpmAlarm;
    o["dark_mode"]        = darkMode;
    o["arabic"]           = arabic;
    QSaveFile f(settingsPath());
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
        f.commit();
    }
}

QString AppSettings::pscaleCommand() const
{
    // bar = (V - v0) / (vmax - v0) * pmax   with  slope = pmax / ((vmax - v0) * 1000)
    const double pmax = 2000.0;
    const double v0   = sensorZeroMv / 1000.0;
    const double vmax = v0 + pmax / (slopeBarPerMv * 1000.0);
    return QString("PSCALE %1 %2 %3")
        .arg(v0, 0, 'f', 4).arg(vmax, 0, 'f', 4).arg(pmax, 0, 'f', 0);
}
