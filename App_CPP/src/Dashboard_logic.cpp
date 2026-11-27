// Dashboard — serial connection, telemetry parsing + filtering, operating
// modes, START / STOP session, timers, calibration.
#include "Dashboard.h"
#include "I18n.h"
#include "ScopeWidget.h"
#include "SerialLink.h"
#include "Theme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLCDNumber>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSerialPortInfo>
#include <QSlider>
#include <QSpinBox>
#include <QTime>
#include <algorithm>

using namespace Theme;
using I18n::t;

// ══════════════════════════════════════════════════════════════════════
//  LOG
// ══════════════════════════════════════════════════════════════════════
void Dashboard::commLog(const QString& msg, const QString& color)
{
    if (!m_log) return;
    const QString c = color.isEmpty() ? (m_dark ? TXT_SEC : QString("#3A3A4A")) : color;
    m_log->appendHtml(QString("<span style='color:%1'>%2&nbsp;&nbsp;%3</span>")
                          .arg(c, QTime::currentTime().toString("HH:mm:ss.zzz"), msg.toHtmlEscaped()));
}

// ══════════════════════════════════════════════════════════════════════
//  CONNECTION
// ══════════════════════════════════════════════════════════════════════
void Dashboard::refreshPorts()
{
    if (m_link->isOpen() || m_closing) return;
    const QString cur = m_portCombo->currentData().toString();
    QStringList names;
    QList<QPair<QString, QString>> items;
    for (const QSerialPortInfo& info : QSerialPortInfo::availablePorts()) {
        const QString d = info.description().isEmpty() ? info.portName()
                                                       : QString("%1  ·  %2").arg(info.portName(), info.description());
        items.append({d, info.portName()});
        names << info.portName();
    }
    items.append({t("SIMULATOR (no hardware)"), SerialLink::SIM_PORT});
    // only rebuild when the set of ports changed (keeps an open dropdown stable)
    QStringList existing;
    for (int i = 0; i < m_portCombo->count(); ++i) existing << m_portCombo->itemData(i).toString();
    QStringList wanted;
    for (const auto& it : items) wanted << it.second;
    if (existing == wanted) return;
    QSignalBlocker b(m_portCombo);
    m_portCombo->clear();
    for (const auto& it : items) m_portCombo->addItem(it.first, it.second);
    const int idx = m_portCombo->findData(cur);
    m_portCombo->setCurrentIndex(idx >= 0 ? idx : 0);
}

void Dashboard::toggleConn()
{
    if (m_link->isOpen()) { m_link->close(); return; }
    const QString port = m_portCombo->currentData().toString();
    if (port.isEmpty()) { QMessageBox::warning(this, "No Port", "No COM ports found."); return; }
    m_connBtn->setEnabled(false);
    m_link->open(port, m_baudCombo->currentText().toInt());
    m_connBtn->setEnabled(true);
}

void Dashboard::setConnLabels()
{
    const bool ok = m_link && m_link->isOpen();
    I18n::bind(m_connBtn, ok ? "DISCONNECT" : "CONNECT");
    I18n::bind(m_connLbl, ok ? "●  CONNECTED" : "●  DISCONNECTED");
    m_connLbl->setStyleSheet(QString("color:%1; font-weight:bold; font-size:11px; font-family:monospace;").arg(ok ? GREEN : RED));
    if (ok && m_stale) {
        m_hdrConn->setText("⚠  " + t("NO DATA"));
        m_hdrConn->setStyleSheet(QString("color:%1; font-size:11px; font-family:monospace;").arg(AMBER));
    } else {
        const QString port = m_link ? m_link->portName() : QString();
        m_hdrConn->setText(ok ? QString("●  %1  %2").arg(port, t("CONNECTED")) : "●  " + t("DISCONNECTED"));
        m_hdrConn->setStyleSheet(QString("color:%1; font-size:11px; font-family:monospace;").arg(ok ? GREEN : RED));
    }
    m_portCombo->setEnabled(!ok);
    m_baudCombo->setEnabled(!ok);
    styleConnBtn();
}

void Dashboard::onConnectionChanged(bool ok)
{
    m_stale = false;
    setConnLabels();
    if (ok) {
        commLog("CONNECTED  " + m_link->portName(), GREEN);
        m_haveData = false;
        m_lastData.start();
        sendCmd("COILS");
        sendCmd("RELAY");
        sendCmd("CINFO");
        // every SHOT uses SQFIRE; this puts RUN (CRUN) in square mode too
        sendCmd("SQMODE ON");
        // firmware P: is bar computed with PSCALE — push the bench calibration
        // so the PID loop and the display agree (the Python app treated P: as
        // millivolts while this firmware sends bar → pressure read ~0)
        if (m_cfg.telemetryInBar && m_cfg.pushPscale) sendCmd(m_cfg.pscaleCommand());
        // replay the start-up mode choice now that the port is open
        onMode(m_modeId);
        sendCmd("MV");
        QTimer::singleShot(700, this, [this] { if (m_link->isOpen()) sync(); });
    } else {
        commLog("DISCONNECTED", RED);
        resetFilters();
        m_haveData = false;
        m_mvFault.reset();
        styleMvFault();
    }
}

void Dashboard::onPacketRate(int pps)
{
    m_pktRate = pps;
    const QString c = pps >= 80 ? GREEN : pps >= 30 ? AMBER : RED;
    m_hdrPkt->setText(QString("PKT: %1/s").arg(pps));
    m_hdrPkt->setStyleSheet(QString("color:%1; font-size:11px; font-family:monospace;").arg(c));
}

void Dashboard::sendCmd(const QString& cmd)
{
    if (m_link->isOpen()) m_link->send(cmd);
}

void Dashboard::sendValidated(const QString& cmdIn)
{
    QString cmd = cmdIn;
    SafetyValidator::Result r{true, 0, {}};
    if (cmd.startsWith('w'))      { r = m_safety.pulse(cmd.mid(1).toInt()); cmd = QString("w%1").arg(r.value); }
    else if (cmd.startsWith('f')) { r = m_safety.freq(cmd.mid(1).toInt());  cmd = QString("f%1").arg(r.value); }
    else if (cmd.startsWith('a')) { r = m_safety.delay(cmd.mid(1).toInt()); cmd = QString("a%1").arg(r.value); }
    if (!r.msg.isEmpty()) commLog("⚠  " + r.msg, AMBER);
    sendCmd(cmd);
}

// ══════════════════════════════════════════════════════════════════════
//  INCOMING LINES
// ══════════════════════════════════════════════════════════════════════
void Dashboard::onLine(const QString& raw)
{
    if (raw.startsWith("P:"))       { onTelemetry(raw); return; }
    if (raw.startsWith("COILS:"))   { applyCoilMask(raw.mid(6).trimmed()); return; }
    if (raw.startsWith("RELAY:"))   { applyRelayState(raw.mid(6)); return; }
    if (raw.startsWith("CINFO:"))   { applyCoilInfo(raw.mid(6).trimmed()); return; }
    if (raw.startsWith("CPULSES:")) { applyCoilPulses(raw.mid(8).trimmed()); return; }
    if (raw.startsWith("MV:"))      { applyMvStatus(raw.mid(3).trimmed()); return; }
    if (raw.startsWith("[CAM]") || raw.startsWith("[PCV]")) return;
    commLog("RX  " + raw, raw.startsWith("ERR") ? RED : raw.startsWith("OK:") ? GREEN : QString());
}

double Dashboard::rawToBar(double p) const
{
    if (m_cfg.telemetryInBar) return p;                       // firmware already sends bar
    return (p - m_cfg.sensorZeroMv) * m_cfg.slopeBarPerMv;    // legacy: raw VX4 millivolts
}

void Dashboard::resetFilters()
{
    m_pDisp = m_pGraph = m_pSlew = 0.0;
    m_pWarm = false;
    m_rpmEma = 0.0;
    m_rpmWin.clear();
    m_injWin.clear();
    m_injRate = 0.0;
    m_injHold = m_camHold = 0;
    m_haveRev = false;
    m_snapP = 0.0;
    m_snapR = 0;
}

// P:<bar>,A:<deg>,R:<rpm>,I:<shots>,D:<duty%>,C:<revs>
void Dashboard::onTelemetry(const QString& raw)
{
    double p = 0.0;
    int a = 0, r = 0, i = 0, d = 0;
    quint32 c = 0;
    bool haveD = false;
    for (const QString& part : raw.split(',')) {
        const int colon = part.indexOf(':');
        if (colon <= 0) continue;
        const QString k = part.left(colon), v = part.mid(colon + 1);
        bool ok = false;
        if (k == "P")      { const double x = v.toDouble(&ok); if (ok) p = x; else return; }
        else if (k == "A") a = v.toInt();
        else if (k == "R") r = v.toInt();
        else if (k == "I") i = v.toInt();
        else if (k == "D") { d = v.toInt(); haveD = true; }
        else if (k == "C") c = v.toUInt();
    }
    m_lastData.restart();
    if (!m_haveData) { m_haveData = true; }
    if (m_stale) { m_stale = false; setConnLabels(); }

    if (m_modeId == 0) { r = 0; }   // Common Rail: cam interrupt detached

    // ── revolutions this packet (cam pulse for the CAM trace) ─────────
    quint32 revs = 0;
    if (m_haveRev && c >= m_lastRev) revs = c - m_lastRev;
    m_lastRev = c;
    m_haveRev = true;

    // ── injection pulses this packet ──────────────────────────────────
    // Fixed firmware: I = shots fired since the previous packet (+ D = MV duty).
    // Older firmware sent I = duty% (PUMP) or the set frequency (CAM), which the
    // Python app summed as "pulses" — so for packets without D we count revs.
    int shots = haveD ? std::max(0, i) : ((m_modeId == 1 && m_sessionStart) ? int(revs) : 0);

    // ── pressure (3-stage EMI-resistant filter) ───────────────────────
    m_rawP = p;
    const double barIn = rawToBar(p);
    if (!m_pWarm) { m_pDisp = barIn; m_pGraph = barIn; }
    else {
        m_pDisp  = m_cfg.emaAlpha * barIn + (1.0 - m_cfg.emaAlpha) * m_pDisp;
        m_pGraph = 0.15 * barIn + 0.85 * m_pGraph;
    }
    double bar = std::clamp(m_pDisp, 0.0, m_cfg.barMax);
    if (!m_pWarm) m_pSlew = bar;
    else {
        bar = std::clamp(bar, m_pSlew - 80.0, m_pSlew + 80.0);   // slew limit (bar/cycle)
        m_pSlew = 0.20 * bar + 0.80 * m_pSlew;
    }
    m_pWarm = true;
    const double calibrated = m_pSlew + m_cfg.offsetBar;
    if (m_modeId == 1) m_snapP = 0.0;                            // CamBox: no rail sensor
    else m_snapP = calibrated < m_cfg.deadBandBar ? 0.0 : calibrated;

    // ── RPM: spike reject + median window ─────────────────────────────
    if (m_modeId == 0) { m_rpmWin.clear(); m_rpmEma = 0.0; }
    else {
        if (r > 0 && (m_rpmEma == 0.0 || std::abs(r - m_rpmEma) <= 500.0)) {
            m_rpmWin.push_back(r);
            if (m_rpmWin.size() > 25) m_rpmWin.pop_front();
        }
        if (r == 0 && m_rpmWin.size() > 0 && m_rpmEma > 0) {
            // stale cam (firmware reports 0 after 2 s) → decay to 0
            m_rpmWin.push_back(0);
            if (m_rpmWin.size() > 25) m_rpmWin.pop_front();
        }
        if (!m_rpmWin.empty()) {
            std::vector<int> s(m_rpmWin.begin(), m_rpmWin.end());
            std::nth_element(s.begin(), s.begin() + s.size() / 2, s.end());
            m_rpmEma = s[s.size() / 2];
        }
    }
    const int newR = int(std::lround(m_rpmEma / std::max(0.1, m_cfg.rpmDivisor)));
    if (std::abs(newR - m_snapR) > 5 || newR == 0) m_snapR = newR;
    m_snapA = a;
    m_snapD = d;

    // ── injection rate over a 200 ms window ───────────────────────────
    m_injWin.push_back(shots);
    if (m_injWin.size() > 20) m_injWin.pop_front();
    int sum = 0;
    for (int x : m_injWin) sum += x;
    m_injRate = sum / (m_injWin.size() * TELEMETRY_MS / 1000.0);
    m_snapI = m_injRate;
    m_totalPulses += shots;

    if (shots > 0) {
        m_injLed->setProperty("ledOn", true);
        styleMeters();
        m_ledTimer.start();
        m_injRateLbl->setText(QString("%1 inj/s").arg(std::lround(m_injRate)));
    } else if (m_injWin.size() == 20 && sum == 0) {
        m_injRateLbl->setText("0 inj/s");
    }
    if (haveD && m_modeId == 0) m_mvDutyLbl->setText(QString("duty: %1 %").arg(d));

    m_injHold = shots > 0 ? 2 : std::max(0, m_injHold - 1);
    m_camHold = revs > 0 ? 2 : std::max(0, m_camHold - 1);

    // waveform buffers (paused after STOP, like the original; LCDs stay live)
    if (!m_graphPaused) {
        auto push = [](std::deque<double>& q, double v) { q.push_back(v); if (q.size() > N_SAMPLES) q.pop_front(); };
        push(m_pBuf, m_modeId == 1 ? 0.0 : std::max(0.0, m_pGraph + m_cfg.offsetBar));
        push(m_iBuf, (shots > 0 || m_injHold > 0) ? 1.0 : 0.0);
        push(m_cBuf, (revs > 0 || m_camHold > 0) ? 1.0 : 0.0);
        m_graphDirty = true;
    }

    // session statistics
    if (m_sessionStart) {
        m_maxPressure = std::max(m_maxPressure, m_snapP);
        if (m_snapP > 0) {
            if (!m_minPressure || m_snapP < *m_minPressure) m_minPressure = m_snapP;
            m_sumPressure += m_snapP;
            ++m_cntPressure;
        }
        if (m_snapR > 0) {
            m_maxRpm = std::max(m_maxRpm, m_snapR);
            m_sumRpm += m_snapR;
            ++m_cntRpm;
        }
    }
}

// ══════════════════════════════════════════════════════════════════════
//  MODES
// ══════════════════════════════════════════════════════════════════════
void Dashboard::applyStartupMode(bool camBox) { onMode(camBox ? 1 : 0); }

void Dashboard::onMode(int mid)
{
    m_modeId = mid;
    sendCmd(mid == 1 ? "MODE CAM" : "MODE PUMP");
    camVisible(mid == 1);
    m_shotBox->setVisible(mid == 1);
    m_coils[0].frame->setEnabled(mid == 0);   // MV only exists in PUMP mode

    if (mid == 1) {
        // CamBox: EUI (Coil 2) fires with the cam. Coil 1 is the metering valve
        // wiring (GPIO18) — the Python app never disabled it, and the firmware
        // boots with Coil 1 enabled, so every cam pulse also fired GPIO18.
        sendCmd("COIL 1 OFF");
        sendCmd("COIL 2 ON");
        sendCmd("COIL 3 OFF");
        setCoilToggleUi(1, true);
        setCoilToggleUi(2, false);
        m_coils[0].on = false;
        { QSignalBlocker b(m_mvEnableBtn); m_mvEnableBtn->setChecked(false); }
        I18n::bind(m_mvEnableBtn, "DISABLED");
        styleCoilRow(0);
        commLog("CamBox → COIL 1 OFF · COIL 2 ON · COIL 3 OFF", PURPLE);
    } else {
        sendCmd("COIL 2 OFF");
        sendCmd("COIL 3 OFF");
        setCoilToggleUi(1, false);
        setCoilToggleUi(2, false);
        // auto-prime the Metering Valve: MANUAL + duty 0 + ENABLE ON
        { QSignalBlocker b(m_mvModeCombo); m_mvModeCombo->setCurrentIndex(1); }
        onMvMode(1, false);
        sendCmd("MV_MODE MANUAL");
        { QSignalBlocker b(m_mvDuty); m_mvDuty->setValue(0); }
        sendCmd("MV_DUTY 0");
        { QSignalBlocker b(m_mvEnableBtn); m_mvEnableBtn->setChecked(true); }
        I18n::bind(m_mvEnableBtn, "ENABLED");
        m_coils[0].on = true;
        styleCoilRow(0);
        sendCmd("MV_ENABLE ON");
        commLog("Common Rail → MODE PUMP · MV auto-primed (MANUAL · duty=0 · ENABLED) — turn DUTY to drive", BLUE);
        m_rpmEma = 0.0;
        m_snapR = 0;
        m_rpmWin.clear();
        m_injWin.clear();
        std::fill(m_cBuf.begin(), m_cBuf.end(), 0.0);
    }
    sendCmd("CINFO");      // a mode change halts the per-coil runners on the board
    setModeLabels();
}

void Dashboard::setModeLabels()
{
    const bool cb = (m_modeId == 1);
    I18n::bind(m_modeLbl, cb ? "CAMBOX" : "COMMON RAIL");
    m_modeLbl->setStyleSheet(QString("color:%1; font-size:11px; font-family:monospace; letter-spacing:1px; border:none;").arg(cb ? PURPLE : BLUE));
    I18n::bind(m_hdrMode, cb ? "  CAMBOX MODE" : "  COMMON RAIL");
    m_hdrMode->setStyleSheet(QString("color:%1; font-size:11px; font-family:monospace;").arg(cb ? PURPLE : BLUE));
}

void Dashboard::setRunLabel()
{
    const bool run = m_sessionStart.has_value();
    I18n::bind(m_runLbl, run ? "RUNNING" : "STOPPED");
    m_runLbl->setStyleSheet(QString("color:%1; font-family:monospace; border:none;").arg(run ? GREEN : RED));
    m_hdrTimer->setStyleSheet(QString("color:%1; font-size:11px; font-family:monospace;").arg(run ? GREEN : TXT_DIM));
}

void Dashboard::camVisible(bool vis)
{
    for (QWidget* w : std::initializer_list<QWidget*>{m_frLbl, m_frSp, m_frSl}) w->setVisible(!vis);
    for (QWidget* w : std::initializer_list<QWidget*>{m_anLbl, m_anSp, m_anSl, m_delayLbl}) w->setVisible(vis);
}

void Dashboard::updateDelayLabel()
{
    if (m_modeId != 1) return;
    if (m_rpmEma > 10) {
        const double period = 60000.0 / m_rpmEma;
        const double delay = m_anSp->value() / 360.0 * period;
        m_delayLbl->setText(QString("DELAY  %1 ms  (%2°  @ %3 RPM)").arg(delay, 0, 'f', 3).arg(m_anSp->value()).arg(int(m_rpmEma)));
    } else {
        m_delayLbl->setText(t("DELAY  —  waiting for RPM signal"));
    }
}

// ══════════════════════════════════════════════════════════════════════
//  START / STOP / SYNC
// ══════════════════════════════════════════════════════════════════════
void Dashboard::onStart()
{
    sendValidated(QString("w%1").arg(m_pwSp->value()));
    sendValidated(QString("f%1").arg(m_frSp->value()));
    sendValidated(QString("a%1").arg(m_anSp->value()));
    sendCmd("start");
    commLog("▶  START", GREEN);
    m_graphPaused = false;
    m_sessionStart = QDateTime::currentDateTime();
    m_sessionElapsed = 0;
    m_maxPressure = 0.0;
    m_minPressure.reset();
    m_sumPressure = 0.0;
    m_cntPressure = 0;
    m_sumRpm = 0.0;
    m_cntRpm = 0;
    m_maxRpm = 0;
    m_totalPulses = 0;
    setRunLabel();
}

void Dashboard::onStop()
{
    sendCmd("stop");
    commLog("■  STOP", RED);
    m_graphPaused = true;
    // log only real sessions (Python appended a CSV row on every Esc press)
    if (m_sessionStart) {
        m_sessionElapsed = m_sessionStart->secsTo(QDateTime::currentDateTime());
        logSession();
    }
    m_sessionStart.reset();
    for (int i = 1; i < COIL_COUNT; ++i) if (m_coils[i].running) setCoilRunUi(i, false);
    setRunLabel();
}

void Dashboard::sync()
{
    sendValidated(QString("w%1").arg(m_pwSp->value()));
    sendValidated(QString("f%1").arg(m_frSp->value()));
    sendValidated(QString("a%1").arg(m_anSp->value()));
    sendCmd("COILS");
    sendCmd("RELAY");
    sendCmd("CINFO");
    if (m_modeId == 0) sendCmd("MV");
    commLog("↺  SYNC", CYAN);
}

// ══════════════════════════════════════════════════════════════════════
//  CALIBRATION
// ══════════════════════════════════════════════════════════════════════
void Dashboard::setPressureZero()
{
    if (!m_link->isOpen() || !m_haveData) {
        QMessageBox::warning(this, "SET ZERO", "No sensor data yet — connect ESP32 first.");
        return;
    }
    // current raw reading → equivalent sensor millivolts → new zero point
    const double newZero = m_cfg.sensorZeroMv + m_pDisp / m_cfg.slopeBarPerMv;
    m_cfg.sensorZeroMv = std::round(newZero * 10.0) / 10.0;
    m_cfg.save();
    if (m_cfg.telemetryInBar && m_cfg.pushPscale) sendCmd(m_cfg.pscaleCommand());
    resetFilters();
    QMessageBox::information(this, "SET ZERO",
                             QString("Zero calibrated (saved).\nSensor zero = %1 mV").arg(m_cfg.sensorZeroMv, 0, 'f', 1));
}

void Dashboard::calibrationDialog()
{
    QDialog dlg(this);
    dlg.setWindowTitle("Pressure calibration & alarm limits");
    auto* f = new QFormLayout(&dlg);
    f->setSpacing(8);
    f->setContentsMargins(16, 16, 16, 16);

    auto* units = new QComboBox;
    units->addItem("bar  (current firmware, PSCALE)", true);
    units->addItem("raw mV  (legacy firmware)", false);
    units->setCurrentIndex(m_cfg.telemetryInBar ? 0 : 1);
    auto* push = new QCheckBox("Send PSCALE to the ESP32 on connect");
    push->setChecked(m_cfg.pushPscale);
    auto dsb = [](double lo, double hi, double v, int dec, double step) {
        auto* s = new QDoubleSpinBox; s->setRange(lo, hi); s->setDecimals(dec); s->setSingleStep(step); s->setValue(v); return s;
    };
    auto* zero  = dsb(0, 3300, m_cfg.sensorZeroMv, 1, 1.0);
    auto* slope = dsb(0.001, 100, m_cfg.slopeBarPerMv, 4, 0.01);
    auto* offs  = dsb(-200, 200, m_cfg.offsetBar, 1, 1.0);
    auto* dead  = dsb(0, 100, m_cfg.deadBandBar, 1, 1.0);
    auto* ema   = dsb(0.01, 1.0, m_cfg.emaAlpha, 2, 0.01);
    auto* bmax  = dsb(100, 3000, m_cfg.barMax, 0, 50);
    auto* pw    = dsb(0, 3000, m_cfg.pressureWarn, 0, 50);
    auto* pa    = dsb(0, 3000, m_cfg.pressureAlarm, 0, 50);
    auto* rw    = new QSpinBox; rw->setRange(0, 10000); rw->setValue(m_cfg.rpmWarn);
    auto* ra    = new QSpinBox; ra->setRange(0, 10000); ra->setValue(m_cfg.rpmAlarm);
    f->addRow("Telemetry P units", units);
    f->addRow("", push);
    f->addRow("Sensor zero (mV @ 0 bar)", zero);
    f->addRow("Slope (bar / mV)", slope);
    f->addRow("Fine trim offset (bar)", offs);
    f->addRow("Dead band (bar)", dead);
    f->addRow("Smoothing EMA α", ema);
    f->addRow("Sensor full scale (bar)", bmax);
    f->addRow("Pressure WARN (bar)", pw);
    f->addRow("Pressure ALARM (bar)", pa);
    f->addRow("RPM WARN", rw);
    f->addRow("RPM ALARM", ra);
    auto* info = new QLabel(QString("PSCALE sent to the board: %1").arg(m_cfg.pscaleCommand()));
    info->setWordWrap(true);
    f->addRow(info);
    auto* btns = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel | QDialogButtonBox::RestoreDefaults);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    connect(btns->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, &dlg, [&] {
        const AppSettings d;
        units->setCurrentIndex(0); push->setChecked(true);
        zero->setValue(d.sensorZeroMv); slope->setValue(d.slopeBarPerMv); offs->setValue(d.offsetBar);
        dead->setValue(d.deadBandBar); ema->setValue(d.emaAlpha); bmax->setValue(d.barMax);
        pw->setValue(d.pressureWarn); pa->setValue(d.pressureAlarm); rw->setValue(d.rpmWarn); ra->setValue(d.rpmAlarm);
    });
    f->addRow(btns);
    if (dlg.exec() != QDialog::Accepted) return;

    m_cfg.telemetryInBar = units->currentData().toBool();
    m_cfg.pushPscale = push->isChecked();
    m_cfg.sensorZeroMv = zero->value();
    m_cfg.slopeBarPerMv = slope->value();
    m_cfg.offsetBar = offs->value();
    m_cfg.deadBandBar = dead->value();
    m_cfg.emaAlpha = ema->value();
    m_cfg.barMax = bmax->value();
    m_cfg.pressureWarn = pw->value();
    m_cfg.pressureAlarm = pa->value();
    m_cfg.rpmWarn = rw->value();
    m_cfg.rpmAlarm = ra->value();
    m_cfg.save();
    if (m_link->isOpen() && m_cfg.telemetryInBar && m_cfg.pushPscale) sendCmd(m_cfg.pscaleCommand());
    resetFilters();
    commLog("Calibration saved: " + m_cfg.pscaleCommand(), AMBER);
}

// ══════════════════════════════════════════════════════════════════════
//  TIMERS
// ══════════════════════════════════════════════════════════════════════
void Dashboard::tick()
{
    m_lcdP->display(QString::number(m_snapP, 'f', 0));
    m_lcdR->display(m_snapR);
    m_lcdA->display(m_snapA);
    m_mvPLbl->setText(QString("P: %1 bar").arg(m_snapP, 0, 'f', 0));
    m_hdrPulses->setText(QString("%1: %2").arg(t("PULSES")).arg(QLocale(QLocale::English).toString(m_totalPulses)));
    updateDelayLabel();
    m_pAlarm = m_snapP >= m_cfg.pressureWarn;
    m_rAlarm = m_snapR >= m_cfg.rpmWarn;

    if (m_graphDirty && !m_frozen) {
        m_graphDirty = false;
        m_scopeP->setData(QVector<double>(m_pBuf.begin(), m_pBuf.end()));
        m_scopeI->setData(QVector<double>(m_iBuf.begin(), m_iBuf.end()));
        m_scopeC->setData(QVector<double>(m_cBuf.begin(), m_cBuf.end()));
    }
}

void Dashboard::sessionTick()
{
    if (m_sessionStart) {
        m_sessionElapsed = m_sessionStart->secsTo(QDateTime::currentDateTime());
        const qint64 h = m_sessionElapsed / 3600, m = (m_sessionElapsed % 3600) / 60, s = m_sessionElapsed % 60;
        m_hdrTimer->setText(QString("⏱  %1:%2:%3").arg(h, 2, 10, QChar('0')).arg(m, 2, 10, QChar('0')).arg(s, 2, 10, QChar('0')));
        if (m_autoStopSecs > 0 && m_sessionElapsed >= m_autoStopSecs) onStop();
    } else {
        m_hdrTimer->setText("⏱  00:00:00");
    }
}

void Dashboard::watchdogTick()
{
    if (!m_link->isOpen()) return;
    const bool stale = m_lastData.isValid() && m_lastData.elapsed() > 3000;
    if (stale != m_stale) {
        m_stale = stale;
        setConnLabels();
        if (stale) commLog("⚠  NO DATA for 3 s", AMBER);
    }
}

void Dashboard::blinkTick()
{
    m_blink = !m_blink;
    const QString bg  = m_dark ? PANEL : "#FFFFFF";
    const QString bdr = m_dark ? BORDER2 : "#E0E0E6";
    auto style = [&](QWidget* f, bool alarm, bool red) {
        const QString c = red ? RED : AMBER;
        const QString b = alarm && m_blink ? c : bdr;
        const QString w = alarm && m_blink ? "2px" : "1px";
        f->setStyleSheet(QString("QWidget#meterFrame{background:%1; border:%2 solid %3; border-radius:6px;}").arg(bg, w, b));
    };
    style(m_frameP, m_pAlarm, m_snapP >= m_cfg.pressureAlarm);
    style(m_frameR, m_rAlarm, m_snapR >= m_cfg.rpmAlarm);
}
