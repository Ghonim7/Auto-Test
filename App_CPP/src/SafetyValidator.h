#pragma once
// Hard-limit validation before any parameter reaches the ESP32.
#include <QJsonObject>
#include <QString>
#include <algorithm>

class SafetyValidator
{
public:
    // Absolute hardware limits (never exceeded regardless of profile).
    // ABS_MAX_FREQ_HZ = 20: the firmware rejects f>20 (ERR:FREQ_RANGE_1-20);
    // the Python app allowed 100 Hz, so presets at 25 Hz silently failed.
    static constexpr int ABS_MAX_PULSE_US  = 3000;
    static constexpr int ABS_MIN_PULSE_US  = 200;
    static constexpr int ABS_MAX_FREQ_HZ   = 20;
    static constexpr int ABS_MIN_FREQ_HZ   = 1;
    static constexpr int ABS_MAX_DELAY_DEG = 45;
    static constexpr int ABS_MIN_DELAY_DEG = 0;

    void setProfile(const QJsonObject& p) { m_profile = p; }
    void clear() { m_profile = {}; }

    struct Result { bool ok; int value; QString msg; };

    Result pulse(int us) const
    {
        const int maxPw = limit("max_pulse_us", ABS_MAX_PULSE_US);
        const int v = std::clamp(us, ABS_MIN_PULSE_US, std::min(maxPw, ABS_MAX_PULSE_US));
        if (v != us) return {false, v, QString("Pulse clamped %1→%2 µs (limit %3 µs)").arg(us).arg(v).arg(maxPw)};
        return {true, v, {}};
    }
    Result freq(int hz) const
    {
        const int maxF = limit("max_freq_hz", ABS_MAX_FREQ_HZ);
        const int v = std::clamp(hz, ABS_MIN_FREQ_HZ, std::max(ABS_MIN_FREQ_HZ, std::min(maxF, ABS_MAX_FREQ_HZ)));
        if (v != hz) return {false, v, QString("Freq clamped %1→%2 Hz (limit %3 Hz)").arg(hz).arg(v).arg(std::min(maxF, ABS_MAX_FREQ_HZ))};
        return {true, v, {}};
    }
    Result delay(int deg) const
    {
        const int v = std::clamp(deg, ABS_MIN_DELAY_DEG, ABS_MAX_DELAY_DEG);
        if (v != deg) return {false, v, QString("Delay clamped %1→%2°").arg(deg).arg(v)};
        return {true, v, {}};
    }

    int maxPulse() const { return std::min(limit("max_pulse_us", ABS_MAX_PULSE_US), ABS_MAX_PULSE_US); }
    int maxFreq()  const { return std::min(limit("max_freq_hz", ABS_MAX_FREQ_HZ), ABS_MAX_FREQ_HZ); }

private:
    int limit(const char* key, int def) const
    {
        const QJsonObject s = m_profile.value("safety").toObject();
        return s.contains(key) ? s.value(key).toInt(def) : def;
    }
    QJsonObject m_profile;
};
