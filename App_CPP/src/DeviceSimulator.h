#pragma once
// In-process ESP32 simulator — speaks the same serial protocol as
// ESP32_Injector_Final.ino so the dashboard can be demonstrated, tested and
// used for operator training without any hardware connected.
// Pick "SIMULATOR (no hardware)" in the PORT list.
#include <QElapsedTimer>
#include <QObject>
#include <QRandomGenerator>
#include <QString>
#include <QTimer>

class DeviceSimulator : public QObject
{
    Q_OBJECT
public:
    explicit DeviceSimulator(QObject* parent = nullptr);
    void start();
    void stop();
    void write(const QString& line);

signals:
    void lineReceived(const QString& line);

private:
    void tick();
    void process(const QString& cmd);
    void emitLine(const QString& s) { emit lineReceived(s); }
    void reportCoils();
    void reportCoilInfo();
    void emitCpulses();
    void reportMv();
    void enterMode(int m);
    double pid(double target, double actual, double dt);

    QTimer        m_timer;
    QElapsedTimer m_clock;
    qint64        m_lastMs = 0, m_lastCpulseMs = 0, m_lastRevMs = 0;

    enum { CAM = 0, PUMP = 1 };
    int    m_mode = CAM;
    bool   m_running = false;
    int    m_pw = 1000, m_freq = 10, m_angle = 0;
    bool   m_coilEn[3] = {false, false, false};
    int    m_coilFreq[3] = {10, 10, 10};
    int    m_coilPw[3] = {1000, 1000, 1000};
    bool   m_coilRun[3] = {false, false, false};
    qint64 m_coilNextMs[3] = {0, 0, 0};
    qint64 m_coilStopMs[3] = {0, 0, 0};
    quint32 m_coilPulses[3] = {0, 0, 0};
    bool   m_relay = false, m_sq = true;

    // pump / MV
    bool   m_mvEn = false, m_mvFault = false;
    int    m_mvMode = 1;           // 0 manual, 1 pressure
    double m_mvManual = 0.0, m_target = 0.0, m_dutyPct = 0.0, m_mvFreq = 200;
    double m_bar = 0.0;
    double m_kp = 0.8, m_ki = 0.05, m_kd = 0.01, m_int = 0.0, m_prevErr = 0.0;
    bool   m_havePrev = false;

    // cam
    double  m_simRpm = 1600.0;     // raw sensor RPM (dashboard divides by RPM DIVISOR)
    quint32 m_revCount = 0;
    quint32 m_shotsSinceTelem = 0;
};
