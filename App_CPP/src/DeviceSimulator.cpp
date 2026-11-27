#include "DeviceSimulator.h"

#include <QStringList>
#include <algorithm>
#include <cmath>

static constexpr double MV_MAX_DUTY_PCT = 30.0;

DeviceSimulator::DeviceSimulator(QObject* parent) : QObject(parent)
{
    m_timer.setInterval(10);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &DeviceSimulator::tick);
}

void DeviceSimulator::start()
{
    m_clock.start();
    m_lastMs = m_lastCpulseMs = m_lastRevMs = 0;
    enterMode(CAM);
    m_timer.start();
    emitLine("CamBox Pro (3-coil) - Ready  [SIMULATOR]");
    emitLine("MODE:CAM");
    reportCoils();
    reportCoilInfo();
    emitLine(QString("RELAY:%1").arg(m_relay ? 1 : 0));
    emitLine(QString("SQMODE:%1").arg(m_sq ? 1 : 0));
    emitLine("MV:0,PRESSURE,0.0,0,0.0,0,200");
}

void DeviceSimulator::stop() { m_timer.stop(); }

void DeviceSimulator::write(const QString& line)
{
    const QString cmd = line.trimmed();
    if (!cmd.isEmpty()) process(cmd);
}

void DeviceSimulator::enterMode(int m)
{
    for (int i = 0; i < 3; ++i) m_coilRun[i] = false;
    m_mode = m;
    m_revCount = 0;
    if (m == PUMP) {
        m_mvEn = false; m_mvFault = false; m_dutyPct = 0.0;
        m_int = 0; m_havePrev = false;
    }
}

double DeviceSimulator::pid(double target, double actual, double dt)
{
    const double err = target - actual;
    double deriv = m_havePrev ? (err - m_prevErr) / dt : 0.0;
    m_prevErr = err; m_havePrev = true;
    const double newInt = m_int + err * dt;
    // simulator works in duty % instead of raw LEDC counts (x4095/100)
    double out = (m_kp * err + m_ki * newInt + m_kd * deriv) * 100.0 / 4095.0;
    if (out > MV_MAX_DUTY_PCT) { out = MV_MAX_DUTY_PCT; if (err < 0) m_int = newInt; }
    else if (out < 0.0)        { out = 0.0;             if (err > 0) m_int = newInt; }
    else m_int = newInt;
    return out;
}

void DeviceSimulator::tick()
{
    const qint64 now = m_clock.elapsed();
    const double dt = std::max<qint64>(1, now - m_lastMs) / 1000.0;
    m_lastMs = now;
    auto* rng = QRandomGenerator::global();

    // ── per-coil runners ──
    bool anyRun = false, stopped = false;
    for (int i = 0; i < 3; ++i) {
        if (!m_coilRun[i]) continue;
        if (m_coilStopMs[i] && now >= m_coilStopMs[i]) { m_coilRun[i] = false; stopped = true; continue; }
        anyRun = true;
        const qint64 period = 1000 / std::max(1, m_coilFreq[i]);
        while (now >= m_coilNextMs[i]) {
            m_coilNextMs[i] += period;
            m_coilPulses[i]++;
            m_shotsSinceTelem++;
        }
    }
    if (stopped) { reportCoilInfo(); emitCpulses(); }
    if (anyRun && now - m_lastCpulseMs >= 100) { m_lastCpulseMs = now; emitCpulses(); }

    // ── cam: spinning rig in CAM mode ──
    int rpm = 0;
    if (m_mode == CAM) {
        m_simRpm += (rng->generateDouble() - 0.5) * 6.0;
        m_simRpm = std::clamp(m_simRpm, 1550.0, 1650.0);
        rpm = int(m_simRpm);
        const qint64 revMs = qint64(60000.0 / m_simRpm);
        while (now - m_lastRevMs >= revMs) {
            m_lastRevMs += revMs;
            m_revCount++;
            if (m_running)
                for (int i = 0; i < 3; ++i)
                    if (m_coilEn[i] && !m_coilRun[i]) m_shotsSinceTelem++;
        }
        m_bar = 0.0;
    } else {
        // ── pump: MV duty → rail pressure (normally-open valve) ──
        if (!m_mvEn || m_mvFault) {
            m_dutyPct = 0.0;
        } else {
            const double want = (m_mvMode == 0)
                ? std::clamp(m_mvManual, 0.0, MV_MAX_DUTY_PCT)
                : pid(m_target, m_bar, dt);
            const double step = MV_MAX_DUTY_PCT * (dt / 0.2);   // 200 ms soft start
            m_dutyPct += std::clamp(want - m_dutyPct, -step, step);
        }
        const double eq = m_dutyPct / MV_MAX_DUTY_PCT * 1600.0;
        m_bar += (eq - m_bar) * std::min(1.0, dt / 0.35);
        if (m_bar < 0) m_bar = 0;
    }
    const double noise = (m_mode == PUMP && m_bar > 1.0) ? (rng->generateDouble() - 0.5) * 6.0 : 0.0;

    emitLine(QString("P:%1,A:%2,R:%3,I:%4,D:%5,C:%6")
                 .arg(std::max(0.0, m_bar + noise), 0, 'f', 1)
                 .arg(m_angle)
                 .arg(rpm)
                 .arg(m_shotsSinceTelem)
                 .arg(int(std::lround(m_dutyPct)))
                 .arg(m_revCount));
    m_shotsSinceTelem = 0;
}

void DeviceSimulator::reportCoils()
{
    emitLine(QString("COILS:%1,%2,%3").arg(m_coilEn[0]).arg(m_coilEn[1]).arg(m_coilEn[2]));
}

void DeviceSimulator::reportCoilInfo()
{
    emitLine(QString("CINFO:%1,%2,%3,%4,%5,%6,%7,%8,%9")
                 .arg(m_coilFreq[0]).arg(m_coilFreq[1]).arg(m_coilFreq[2])
                 .arg(m_coilPw[0]).arg(m_coilPw[1]).arg(m_coilPw[2])
                 .arg(m_coilRun[0] ? 1 : 0).arg(m_coilRun[1] ? 1 : 0).arg(m_coilRun[2] ? 1 : 0));
}

void DeviceSimulator::emitCpulses()
{
    emitLine(QString("CPULSES:%1,%2,%3").arg(m_coilPulses[0]).arg(m_coilPulses[1]).arg(m_coilPulses[2]));
}

void DeviceSimulator::reportMv()
{
    emitLine(QString("MV:%1,%2,%3,%4,%5,%6,%7")
                 .arg(m_mvEn ? 1 : 0)
                 .arg(m_mvMode == 1 ? "PRESSURE" : "MANUAL")
                 .arg(m_mvManual, 0, 'f', 1)
                 .arg(m_target, 0, 'f', 0)
                 .arg(m_dutyPct, 0, 'f', 1)
                 .arg(m_mvFault ? 1 : 0)
                 .arg(int(m_mvFreq)));
}

void DeviceSimulator::process(const QString& cmd)
{
    const QStringList tok = cmd.split(' ', Qt::SkipEmptyParts);
    const QString head = tok.value(0);
    auto coilN = [&](int idx) { return tok.value(idx).toInt(); };

    if (cmd == "start") { m_running = true; m_revCount = 0; emitLine("OK:START"); }
    else if (cmd == "stop") {
        m_running = false;
        for (int i = 0; i < 3; ++i) m_coilRun[i] = false;
        emitLine("OK:STOP"); reportCoilInfo();
    }
    else if (cmd == "mode") { m_running = false; enterMode(m_mode == CAM ? PUMP : CAM); emitLine(m_mode == CAM ? "OK:MODE:CAM" : "OK:MODE:PUMP"); }
    else if (cmd == "MODE CAM")  { m_running = false; if (m_mode != CAM) enterMode(CAM); emitLine("OK:MODE:CAM"); }
    else if (cmd == "MODE PUMP") { m_running = false; if (m_mode != PUMP) enterMode(PUMP); emitLine("OK:MODE:PUMP"); }
    else if (cmd == "MODE") emitLine(m_mode == CAM ? "MODE:CAM" : "MODE:PUMP");
    else if (cmd.startsWith('w')) { const int v = cmd.mid(1).toInt(); if (v >= 100 && v <= 5000) { m_pw = v; emitLine(QString("OK:PW:%1").arg(v)); } else emitLine("ERR:PW_RANGE_100-5000"); }
    else if (cmd.startsWith('f')) { const int v = cmd.mid(1).toInt(); if (v >= 1 && v <= 20) { m_freq = v; emitLine(QString("OK:FREQ:%1").arg(v)); } else emitLine("ERR:FREQ_RANGE_1-20"); }
    else if (cmd.startsWith('a')) { const int v = cmd.mid(1).toInt(); if (v >= 0 && v <= 359) { m_angle = v; emitLine(QString("OK:ANGLE:%1").arg(v)); } else emitLine("ERR:ANGLE_RANGE_0-359"); }
    else if (head == "TARGET_P") { m_target = tok.value(1).toDouble(); emitLine(QString("OK:TARGET_P:%1").arg(m_target, 0, 'f', 0)); }
    else if (cmd == "MV") reportMv();
    else if (head == "MV_FREQ") { const int hz = tok.value(1).toInt(); if (hz < 100 || hz > 1000) emitLine("ERR:MV_FREQ_RANGE_100-1000"); else { m_mvFreq = hz; emitLine(QString("OK:MV_FREQ:%1").arg(hz)); } }
    else if (head == "MV_ENABLE") {
        if (tok.value(1) == "ON") {
            if (m_mode != PUMP) { emitLine("ERR:MV_NOT_IN_PUMP_MODE"); return; }
            m_mvFault = false; m_dutyPct = 0; m_mvEn = true; emitLine("OK:MV_ENABLE:ON");
        } else { m_mvEn = false; m_dutyPct = 0; emitLine("OK:MV_ENABLE:OFF"); }
    }
    else if (head == "MV_MODE") { m_mvMode = tok.value(1) == "MANUAL" ? 0 : 1; m_int = 0; m_havePrev = false; emitLine("OK:MV_MODE:" + tok.value(1)); }
    else if (head == "MV_DUTY") { const double p = tok.value(1).toDouble(); if (p < 0 || p > MV_MAX_DUTY_PCT) emitLine("ERR:MV_DUTY_RANGE_0-30"); else { m_mvManual = p; emitLine(QString("OK:MV_DUTY:%1").arg(p, 0, 'f', 1)); } }
    else if (cmd == "MV_FAULT_CLEAR") { m_mvFault = false; emitLine("OK:MV_FAULT_CLEAR"); }
    else if (head == "PID") { m_kp = tok.value(1).toDouble(); m_ki = tok.value(2).toDouble(); m_kd = tok.value(3).toDouble(); emitLine("OK:PID"); }
    else if (head == "PSCALE") emitLine("OK:" + cmd);
    else if (cmd == "COILS") reportCoils();
    else if (head == "COIL") {
        const bool on = tok.value(2) == "ON";
        if (tok.value(1) == "ALL") for (bool& e : m_coilEn) e = on;
        else { const int n = coilN(1); if (n < 1 || n > 3) { emitLine("ERR:COIL_RANGE_1-3"); return; } m_coilEn[n - 1] = on; }
        emitLine(QString("OK:COIL:%1:%2").arg(tok.value(1), on ? "ON" : "OFF"));
        reportCoils();
    }
    else if (head == "CFREQ") { const int n = coilN(1), hz = tok.value(2).toInt(); if (n < 1 || n > 3 || hz < 1 || hz > 20) { emitLine("ERR:CFREQ_HZ_1-20"); return; } m_coilFreq[n - 1] = hz; emitLine(QString("OK:CFREQ:%1:%2").arg(n).arg(hz)); reportCoilInfo(); }
    else if (head == "CPW")   { const int n = coilN(1), us = tok.value(2).toInt(); if (n < 1 || n > 3 || us < 50 || us > 100000) { emitLine("ERR:CPW_WIDTH_50-100000"); return; } m_coilPw[n - 1] = us; emitLine(QString("OK:CPW:%1:%2").arg(n).arg(us)); reportCoilInfo(); }
    else if (head == "CRUN") {
        const int n = coilN(1); const qint64 ms = tok.value(2).toLongLong();
        if (n < 1 || n > 3) { emitLine("ERR:CRUN_RANGE_1-3"); return; }
        if (n == 1 && m_mode == PUMP) { emitLine("ERR:CRUN_COIL1_IS_PCV_IN_PUMP_MODE"); return; }
        const qint64 now = m_clock.elapsed();
        m_coilPulses[n - 1] = 0; m_coilNextMs[n - 1] = now;
        m_coilStopMs[n - 1] = ms > 0 ? now + ms : 0; m_coilRun[n - 1] = true;
        emitLine(QString("OK:CRUN:%1:%2Hz:%3ms").arg(n).arg(m_coilFreq[n - 1]).arg(ms));
        reportCoilInfo();
    }
    else if (head == "CSTOP") {
        if (tok.value(1) == "ALL") for (bool& r : m_coilRun) r = false;
        else { const int n = coilN(1); if (n >= 1 && n <= 3) m_coilRun[n - 1] = false; }
        emitLine("OK:CSTOP:" + tok.value(1)); reportCoilInfo(); emitCpulses();
    }
    else if (cmd == "CINFO") reportCoilInfo();
    else if (head == "SQFIRE" || head == "HARD" || head == "FIRE") {
        const int n = coilN(1);
        if (n < 1 || n > 3) { emitLine("ERR:" + head + "_RANGE_1-3"); return; }
        if (n == 1 && m_mode == PUMP) { emitLine("ERR:" + head + "_COIL1_IS_PCV_IN_PUMP_MODE"); return; }
        m_shotsSinceTelem++;
        emitLine(QString("OK:%1:%2:%3us").arg(head).arg(n).arg(tok.value(2, QString::number(m_coilPw[n - 1]))));
    }
    else if (head == "SHOT") {
        if (m_mode == PUMP) { emitLine("ERR:SHOT_NOT_IN_PUMP_MODE"); return; }
        m_shotsSinceTelem++;
        emitLine(QString("OK:SHOT:%1us").arg(tok.value(1, "1000")));
    }
    else if (head == "SQMODE" || head == "MAXPOWER") {
        if (tok.size() > 1) { m_sq = tok.value(1) == "ON"; emitLine(QString("OK:%1:%2").arg(head, m_sq ? "ON" : "OFF")); }
        emitLine(QString("%1:%2").arg(head).arg(m_sq ? 1 : 0));
    }
    else if (cmd == "RELAY") emitLine(QString("RELAY:%1").arg(m_relay ? 1 : 0));
    else if (head == "RELAY") { m_relay = tok.value(1) == "ON"; emitLine(QString("OK:RELAY:%1").arg(m_relay ? "ON" : "OFF")); emitLine(QString("RELAY:%1").arg(m_relay ? 1 : 0)); }
    else if (cmd == "STATUS") emitLine(QString("── STATUS ── mode=%1 running=%2 (simulator)").arg(m_mode == CAM ? "CAM" : "PUMP").arg(m_running ? "yes" : "no"));
    else emitLine("ERR:UNKNOWN:" + cmd);
}
