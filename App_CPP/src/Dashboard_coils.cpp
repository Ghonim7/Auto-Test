// Dashboard — COILS panel (Metering Valve on Coil 1, injector coils 2/3),
// RELAY (12 V / 28 V peak supply) and VALVE SINGLE-SHOT.
#include "Dashboard.h"
#include "I18n.h"
#include "Paths.h"
#include "SerialLink.h"
#include "Theme.h"

#include <QComboBox>
#include <QFile>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QSpinBox>
#include <QVBoxLayout>

using namespace Theme;
using I18n::t;

static const char* COIL_PIN_LABELS[3]    = {"COIL 1 · 12V", "COIL 2 · GPIO23", "COIL 3 · GPIO4"};
static const char* COIL_DEFAULT_NAMES[3] = {"COIL 1", "COIL 2", "COIL 3"};

// ── coil names (coil_names.json, shared with the Python app) ──────────
void Dashboard::loadCoilNames()
{
    m_coilNames = {COIL_DEFAULT_NAMES[0], COIL_DEFAULT_NAMES[1], COIL_DEFAULT_NAMES[2]};
    QFile f(Paths::appData("coil_names.json"));
    if (!f.open(QIODevice::ReadOnly)) return;
    const QJsonArray saved = QJsonDocument::fromJson(f.readAll()).object().value("names").toArray();
    for (int i = 0; i < std::min<int>(COIL_COUNT, saved.size()); ++i) {
        const QString s = saved[i].toString().trimmed();
        if (!s.isEmpty()) m_coilNames[i] = s.left(COIL_NAME_MAXLEN);
    }
}

void Dashboard::saveCoilNames()
{
    QSaveFile f(Paths::appData("coil_names.json"));
    if (!f.open(QIODevice::WriteOnly)) return;
    f.write(QJsonDocument(QJsonObject{{"names", QJsonArray::fromStringList(m_coilNames)}}).toJson());
    f.commit();
}

// ══════════════════════════════════════════════════════════════════════
QGroupBox* Dashboard::panelCoils()
{
    auto* box = new QGroupBox;
    I18n::bind(box, "COILS");
    auto* v = new QVBoxLayout(box);
    v->setSpacing(6);
    for (int i = 0; i < COIL_COUNT; ++i) v->addWidget(i == 0 ? makeMvRow() : makeCoilRow(i));

    // Shared run time for the RUN buttons. In the Python build the per-coil
    // TIME box had been hidden "in favour of a shared panel" that was never
    // added, so RUN always ran forever (CRUN n 0).
    auto* rt = new QHBoxLayout;
    rt->addWidget(dim("RUN TIME (s)  ·  0 = until STOP"), 1);
    m_coilRunTime = new QSpinBox;
    m_coilRunTime->setRange(0, 3600);
    m_coilRunTime->setValue(0);
    m_coilRunTime->setSpecialValueText("∞");
    m_coilRunTime->setToolTip("How long RUN free-runs a coil (CRUN n <ms>). 0 = until you press STOP.");
    rt->addWidget(m_coilRunTime);
    v->addLayout(rt);

    auto* hint = dim("RUN = FREE-RUN AT FREQ FOR TIME  ·  FIRE = ONE PULSE");
    v->addWidget(hint);
    return box;
}

// ── Coil 1 = fuel Metering Valve (PWM, PID or manual duty) ────────────
QWidget* Dashboard::makeMvRow()
{
    CoilUi& c = m_coils[0];
    c.frame = new QWidget;
    auto* fv = new QVBoxLayout(c.frame);
    fv->setContentsMargins(8, 7, 8, 7);
    fv->setSpacing(6);

    auto* top = new QHBoxLayout;
    top->setSpacing(6);
    c.dot = new QLabel("●");
    c.dot->setFixedWidth(12);
    top->addWidget(c.dot);
    c.name = new QLineEdit(t("METERING VALVE"));
    c.name->setReadOnly(true);
    top->addWidget(c.name, 1);
    c.pin = new QLabel(COIL_PIN_LABELS[0]);
    top->addWidget(c.pin);
    fv->addLayout(top);

    auto* bot = new QHBoxLayout;
    bot->setSpacing(6);
    c.toggle = new QPushButton;
    I18n::bind(c.toggle, "DISABLED");
    c.toggle->setCheckable(true);
    c.toggle->setMinimumHeight(28);
    c.toggle->setToolTip("Gate the metering-valve PWM output (MV_ENABLE ON|OFF)");
    connect(c.toggle, &QPushButton::toggled, this, &Dashboard::onMvEnable);
    m_mvEnableBtn = c.toggle;
    bot->addWidget(c.toggle, 2);

    m_mvFaultLbl = new QPushButton("● —");
    m_mvFaultLbl->setFixedHeight(28);
    m_mvFaultLbl->setToolTip("Latched fault flag from the board — click to clear (MV_FAULT_CLEAR)");
    connect(m_mvFaultLbl, &QPushButton::clicked, this, [this] {
        sendCmd("MV_FAULT_CLEAR");
        sendCmd("MV");
    });
    bot->addWidget(m_mvFaultLbl, 1);
    fv->addLayout(bot);

    auto* m = new QHBoxLayout;
    m->setSpacing(6);
    m->addWidget(dim("MODE"));
    m_mvModeCombo = new QComboBox;
    m_mvModeCombo->addItem(t("PRESSURE (PID)"), "PRESSURE (PID)");
    m_mvModeCombo->addItem(t("MANUAL (duty %)"), "MANUAL (duty %)");
    connect(m_mvModeCombo, &QComboBox::currentIndexChanged, this, [this](int i) { onMvMode(i, true); });
    m->addWidget(m_mvModeCombo, 1);
    fv->addLayout(m);

    auto* tg = new QGridLayout;
    tg->setSpacing(4);
    tg->addWidget(dim("TARGET P (bar)"), 0, 0);
    m_mvTargetP = new QSpinBox;
    m_mvTargetP->setRange(0, 2000);
    m_mvTargetP->setSingleStep(10);
    m_mvTargetP->setKeyboardTracking(false);
    m_mvTargetP->setToolTip("Rail pressure target — closed-loop PID (TARGET_P <bar>)");
    connect(m_mvTargetP, &QSpinBox::valueChanged, this, [this](int v) { sendCmd(QString("TARGET_P %1").arg(v)); });
    tg->addWidget(m_mvTargetP, 0, 1);

    tg->addWidget(dim("DUTY %"), 1, 0);
    m_mvDuty = new QSpinBox;
    m_mvDuty->setRange(0, 30);
    m_mvDuty->setSuffix(" %");
    m_mvDuty->setKeyboardTracking(false);
    m_mvDuty->setToolTip("Manual duty override — capped at 30% for safety (MV_DUTY <pct>)");
    connect(m_mvDuty, &QSpinBox::valueChanged, this, [this](int v) { sendCmd(QString("MV_DUTY %1").arg(v)); });
    tg->addWidget(m_mvDuty, 1, 1);

    tg->addWidget(dim("PWM FREQ (Hz)"), 2, 0);
    m_mvFreq = new QSpinBox;
    m_mvFreq->setRange(100, 1000);
    m_mvFreq->setValue(200);
    m_mvFreq->setSingleStep(10);
    m_mvFreq->setSuffix(" Hz");
    m_mvFreq->setKeyboardTracking(false);
    m_mvFreq->setToolTip("Metering-valve PWM CARRIER frequency, 100–1000 Hz.\nContinuous PWM base — not a pulse rate.\nLive-tunable; duty is preserved (MV_FREQ <hz>).");
    connect(m_mvFreq, &QSpinBox::valueChanged, this, [this](int v) { sendCmd(QString("MV_FREQ %1").arg(v)); });
    tg->addWidget(m_mvFreq, 2, 1);
    tg->setColumnStretch(0, 1);
    fv->addLayout(tg);

    auto* r = new QHBoxLayout;
    r->setSpacing(6);
    m_mvPLbl = new QLabel("P: — bar");
    m_mvDutyLbl = new QLabel("duty: — %");
    m_mvFreqLbl = new QLabel("f: — Hz");
    for (QLabel* l : {m_mvPLbl, m_mvDutyLbl, m_mvFreqLbl}) r->addWidget(l, 1);
    fv->addLayout(r);

    onMvMode(0, false);   // start in PRESSURE mode (DUTY disabled), nothing sent yet
    styleCoilRow(0);
    return c.frame;
}

void Dashboard::onMvEnable(bool on)
{
    m_coils[0].on = on;
    I18n::bind(m_mvEnableBtn, on ? "ENABLED" : "DISABLED");
    styleCoilRow(0);
    sendCmd(QString("MV_ENABLE %1").arg(on ? "ON" : "OFF"));
}

void Dashboard::onMvMode(int idx, bool send)
{
    const bool pressure = (idx == 0);
    m_mvTargetP->setEnabled(pressure);
    m_mvDuty->setEnabled(!pressure);
    if (send) sendCmd(QString("MV_MODE %1").arg(pressure ? "PRESSURE" : "MANUAL"));
}

void Dashboard::styleMvFault()
{
    if (!m_mvFaultLbl) return;
    if (!m_mvFault.has_value()) {
        m_mvFaultLbl->setText("● —");
        m_mvFaultLbl->setStyleSheet(QString("QPushButton{color:%1; background:transparent; border:1px solid %2; border-radius:6px; font-weight:700; padding:0 8px;}")
                                        .arg(m_dark ? TXT_DIM : "#9A9AA2", m_dark ? BORDER2 : "#D8D8DE"));
    } else if (*m_mvFault) {
        m_mvFaultLbl->setText("● " + t("FAULT"));
        m_mvFaultLbl->setStyleSheet(QString("QPushButton{color:#FFFFFF; background:%1; border-radius:6px; font-weight:700; letter-spacing:1px; padding:0 8px;}").arg(RED));
    } else {
        m_mvFaultLbl->setText("● " + t("OK"));
        m_mvFaultLbl->setStyleSheet(QString("QPushButton{color:%1; background:%2; border:1px solid %3; border-radius:6px; font-weight:700; letter-spacing:1px; padding:0 8px;}")
                                        .arg(GREEN, m_dark ? "#0A2218" : "#EAF7EE", m_dark ? "#1E5233" : "#BEE3C7"));
    }
}

// MV:<en>,<mode>,<manual>,<target>,<actual_pct>,<fault>[,<freq_hz>]
void Dashboard::applyMvStatus(const QString& payload)
{
    const QStringList p = payload.split(',');
    if (p.size() < 6) return;
    bool ok1, ok2;
    const bool   en     = p[0] == "1";
    const QString mode  = p[1];
    const double actual = p[4].toDouble(&ok1);
    const bool   fault  = p[5] == "1";
    const int    freq   = p.size() >= 7 ? p[6].toInt(&ok2) : -1;
    if (!ok1) return;

    if (m_mvEnableBtn->isChecked() != en) {
        QSignalBlocker b(m_mvEnableBtn);
        m_mvEnableBtn->setChecked(en);
        I18n::bind(m_mvEnableBtn, en ? "ENABLED" : "DISABLED");
        m_coils[0].on = en;
        styleCoilRow(0);
    }
    const int want = mode.toUpper().startsWith("PRESSURE") ? 0 : 1;
    if (m_mvModeCombo->currentIndex() != want) {
        QSignalBlocker b(m_mvModeCombo);
        m_mvModeCombo->setCurrentIndex(want);
        onMvMode(want, false);
    }
    m_mvDutyLbl->setText(QString("duty: %1 %").arg(actual, 0, 'f', 1));
    if (freq > 0) {
        m_mvFreqLbl->setText(QString("f: %1 Hz").arg(freq));
        if (m_mvFreq->value() != freq) { QSignalBlocker b(m_mvFreq); m_mvFreq->setValue(freq); }
    }
    m_mvFault = fault;
    styleMvFault();
}

// ── Coil 2 / Coil 3 injector rows ─────────────────────────────────────
QWidget* Dashboard::makeCoilRow(int i)
{
    CoilUi& c = m_coils[i];
    c.frame = new QWidget;
    auto* fv = new QVBoxLayout(c.frame);
    fv->setContentsMargins(8, 7, 8, 7);
    fv->setSpacing(6);

    auto* top = new QHBoxLayout;
    top->setSpacing(6);
    c.dot = new QLabel("●");
    c.dot->setFixedWidth(12);
    top->addWidget(c.dot);
    c.name = new QLineEdit(m_coilNames[i]);
    c.name->setMaxLength(COIL_NAME_MAXLEN);
    c.name->setPlaceholderText(COIL_DEFAULT_NAMES[i]);
    c.name->setToolTip("Click to rename this coil — saved between sessions");
    connect(c.name, &QLineEdit::editingFinished, this, [this, i] { onCoilRename(i); });
    top->addWidget(c.name, 1);
    c.pin = new QLabel(COIL_PIN_LABELS[i]);
    top->addWidget(c.pin);
    fv->addLayout(top);

    auto* bot = new QHBoxLayout;
    bot->setSpacing(6);
    c.toggle = new QPushButton;
    I18n::bind(c.toggle, "OFF");
    c.toggle->setCheckable(true);
    c.toggle->setMinimumHeight(28);
    c.toggle->setToolTip(QString("Enable / disable %1 (COIL %2 ON|OFF)").arg(m_coilNames[i]).arg(i + 1));
    connect(c.toggle, &QPushButton::toggled, this, [this, i](bool on) { onCoilToggle(i, on); });
    bot->addWidget(c.toggle, 2);
    c.fire = new QPushButton;
    I18n::bind(c.fire, "▶  SHOT");
    c.fire->setMinimumHeight(28);
    c.fire->setToolTip(QString("One square pulse on %1 — 100% HIGH for the coil's PW µs (SQFIRE %2 <pw>)").arg(m_coilNames[i]).arg(i + 1));
    connect(c.fire, &QPushButton::clicked, this, [this, i] { onCoilFire(i); });
    bot->addWidget(c.fire, 1);
    fv->addLayout(bot);

    auto* p = new QGridLayout;
    p->setSpacing(4);
    c.freq = new QSpinBox;
    c.freq->setRange(1, 20);   // thermal cap: 20 Hz max
    c.freq->setValue(10);
    c.freq->setKeyboardTracking(false);
    c.freq->setToolTip(QString("Coil %1 free-run frequency, 1–20 Hz (CFREQ %1 <hz>)").arg(i + 1));
    connect(c.freq, &QSpinBox::valueChanged, this, [this, i](int hz) { sendCmd(QString("CFREQ %1 %2").arg(i + 1).arg(hz)); });
    int pwCol;
    if (i == 1) {          // Coil 2 = EUI, cam-synced — no frequency needed
        c.freq->hide();
        p->addWidget(dim("PW (µs)"), 0, 0);
        pwCol = 1;
    } else {
        p->addWidget(dim("FREQ (Hz)"), 0, 0);
        p->addWidget(c.freq, 0, 1);
        p->addWidget(dim("PW (µs)"), 0, 2);
        pwCol = 3;
    }
    c.pw = new QSpinBox;
    c.pw->setRange(50, 100000);
    c.pw->setSingleStep(50);
    c.pw->setValue(1000);
    c.pw->setKeyboardTracking(false);
    c.pw->setToolTip(QString("Coil %1 SQUARE pulse width — 50 µs .. 100 ms (CPW %1 <us>, used by SHOT and RUN)").arg(i + 1));
    connect(c.pw, &QSpinBox::valueChanged, this, [this, i](int us) { sendCmd(QString("CPW %1 %2").arg(i + 1).arg(us)); });
    p->addWidget(c.pw, 0, pwCol);
    fv->addLayout(p);

    auto* r = new QHBoxLayout;
    r->setSpacing(6);
    c.run = new QPushButton;
    I18n::bind(c.run, "▶  RUN");
    c.run->setCheckable(true);
    c.run->setMinimumHeight(28);
    c.run->setToolTip(QString("Free-run coil %1 at its freq for the RUN TIME (CRUN %1 / CSTOP %1)").arg(i + 1));
    connect(c.run, &QPushButton::toggled, this, [this, i](bool on) { onCoilRun(i, on); });
    r->addWidget(c.run, 2);
    c.led = new QLabel("◉");
    c.led->setFixedWidth(14);
    r->addWidget(c.led);
    c.pulseLbl = new QLabel("0 · 0 Hz");
    r->addWidget(c.pulseLbl, 1);
    fv->addLayout(r);

    styleCoilRow(i);
    return c.frame;
}

void Dashboard::styleCoilRow(int i)
{
    CoilUi& c = m_coils[i];
    if (!c.frame) return;
    const bool dk = m_dark, on = c.on;
    QString frameBdr = dk ? BORDER2 : "#E0E0E6";
    if (on) frameBdr = dk ? "#1E5233" : GREEN;
    c.frame->setObjectName("coilFrame");
    c.frame->setStyleSheet(QString("QWidget#coilFrame{background:%1; border:1px solid %2; border-radius:6px;}")
                               .arg(dk ? PANEL : "#FFFFFF", frameBdr));
    c.name->setStyleSheet(QString("QLineEdit { background:%1; color:%2; border:1px solid %3; border-radius:5px;"
                                  " padding:3px 7px; font-family:monospace; font-size:11px; font-weight:600; letter-spacing:1px; }"
                                  "QLineEdit:focus { border-color:%4; }")
                              .arg(dk ? BORDER : "#F2F2F6", dk ? TXT_PRI : "#1A1A1E", dk ? BORDER2 : "#D8D8DE", BLUE));
    c.dot->setStyleSheet(QString("color:%1; font-size:13px; border:none; background:transparent;")
                             .arg(on ? GREEN : (dk ? TXT_DIM : "#C6C6CC")));
    c.pin->setStyleSheet(QString("color:%1; font-size:9px; font-weight:bold; font-family:monospace; border:none; background:transparent;")
                             .arg(dk ? TXT_DIM : "#9A9AA2"));
    if (on) {
        c.toggle->setStyleSheet(QString("QPushButton {background:%1;color:%2;border:1px solid %3;border-radius:6px;font-size:11px;font-weight:700;letter-spacing:1px;}"
                                        "QPushButton:hover {background:%4;} QPushButton:pressed {background:%5;}")
                                    .arg(dk ? "#0A2218" : "#DFF5E6", dk ? GREEN : "#0E6B2E", GREEN,
                                         dk ? "#163C28" : "#CDEDD8", dk ? "#061009" : "#BCE3CA"));
    } else {
        const QString bdr = dk ? BORDER2 : "#D8D8DE";
        c.toggle->setStyleSheet(QString("QPushButton {background:%1;color:%2;border:1px solid %3;border-radius:6px;font-size:11px;font-weight:700;letter-spacing:1px;}"
                                        "QPushButton:hover {border-color:%4;color:%4;} QPushButton:pressed {background:%3;}")
                                    .arg(dk ? "#1A1A1E" : "#EDEDF2", dk ? TXT_SEC : "#6A6A72", bdr, GREEN));
    }
    if (c.fire)
        c.fire->setStyleSheet(QString("QPushButton {background:%1;color:%2;border:1px solid %3;border-radius:6px;font-size:11px;font-weight:600;}"
                                      "QPushButton:hover {background:%4;color:%5;border-color:%2;} QPushButton:pressed {background:%6;color:%5;}")
                                  .arg(dk ? "#081428" : "#EAF2FF", BLUE, dk ? "#102248" : "#C4DBFF",
                                       dk ? "#102248" : "#D3E5FF", dk ? TXT_PRI : "#0A3F86", dk ? "#050C18" : "#BBD6FF"));
    if (c.run) {
        if (c.running)
            c.run->setStyleSheet(QString("QPushButton {background:%1;color:%2;border:1px solid %2;border-radius:6px;font-size:11px;font-weight:700;letter-spacing:1px;}"
                                         "QPushButton:hover {background:%3;}")
                                     .arg(dk ? "#08201F" : "#DDF6F4", CYAN, dk ? "#0C2E2C" : "#CBEEEB"));
        else
            c.run->setStyleSheet(QString("QPushButton {background:%1;color:%2;border:1px solid %3;border-radius:6px;font-size:11px;font-weight:700;letter-spacing:1px;}"
                                         "QPushButton:hover {border-color:%4;color:%4;}")
                                     .arg(dk ? "#1A1A1E" : "#EDEDF2", dk ? TXT_SEC : "#6A6A72", dk ? BORDER2 : "#D8D8DE", CYAN));
    }
    if (c.led)
        c.led->setStyleSheet(QString("color:%1; font-size:13px; border:none; background:transparent;")
                                 .arg(c.ledLit ? CYAN : (dk ? "#203A38" : "#CFE8E5")));
    const QString lblSs = QString("color:%1; font-size:10px; font-family:monospace; border:none; background:transparent;")
                              .arg(dk ? TXT_SEC : "#6A6A72");
    if (c.pulseLbl) c.pulseLbl->setStyleSheet(lblSs);
    if (i == 0) {
        for (QLabel* l : {m_mvPLbl, m_mvDutyLbl, m_mvFreqLbl}) if (l) l->setStyleSheet(lblSs);
        styleMvFault();
    }
}

// ── coil actions ──────────────────────────────────────────────────────
void Dashboard::setCoilToggleUi(int i, bool on)
{
    CoilUi& c = m_coils[i];
    c.on = on;
    if (c.toggle->isChecked() != on) { QSignalBlocker b(c.toggle); c.toggle->setChecked(on); }
    I18n::bind(c.toggle, on ? "ON" : "OFF");
    styleCoilRow(i);
}

void Dashboard::onCoilToggle(int i, bool on)
{
    setCoilToggleUi(i, on);
    sendCmd(QString("COIL %1 %2").arg(i + 1).arg(on ? "ON" : "OFF"));
}

void Dashboard::onCoilFire(int i)
{
    // explicit SQUARE pulse (100% HIGH, no P&H, no chop) at the coil's own PW
    sendCmd(QString("SQFIRE %1 %2").arg(i + 1).arg(m_coils[i].pw->value()));
}

void Dashboard::onCoilRename(int i)
{
    CoilUi& c = m_coils[i];
    QString txt = c.name->text().trimmed().left(COIL_NAME_MAXLEN);
    if (txt.isEmpty()) { txt = COIL_DEFAULT_NAMES[i]; c.name->setText(txt); }
    if (txt == m_coilNames[i]) return;
    m_coilNames[i] = txt;
    saveCoilNames();
    c.toggle->setToolTip(QString("Enable / disable %1 (COIL %2 ON|OFF)").arg(txt).arg(i + 1));
    c.fire->setToolTip(QString("One square pulse on %1 (SQFIRE %2 <pw>)").arg(txt).arg(i + 1));
}

void Dashboard::setCoilRunUi(int i, bool on)
{
    CoilUi& c = m_coils[i];
    c.running = on;
    if (c.run->isChecked() != on) { QSignalBlocker b(c.run); c.run->setChecked(on); }
    I18n::bind(c.run, on ? "■  STOP" : "▶  RUN");
    if (!on) {
        c.deadlineMs.reset();
        c.prate = 0.0;
        c.prevPt.reset();
        c.pulseLbl->setText(QString("%1 · 0 Hz").arg(c.pcount));
    }
    styleCoilRow(i);
}

void Dashboard::onCoilRun(int i, bool on)
{
    CoilUi& c = m_coils[i];
    if (on) {
        const int secs = m_coilRunTime->value();
        c.deadlineMs = secs > 0 ? std::optional<qint64>(m_mono.elapsed() + secs * 1000LL) : std::nullopt;
        c.prevPc = 0;
        c.pcount = 0;
        c.prevPt.reset();
        sendCmd(QString("CRUN %1 %2").arg(i + 1).arg(qint64(secs) * 1000));
        commLog(QString("CRUN %1 @ %2 Hz for %3  (%4)").arg(i + 1).arg(c.freq->value())
                    .arg(secs == 0 ? QString("∞") : QString("%1 s").arg(secs), m_coilNames[i]), CYAN);
    } else {
        sendCmd(QString("CSTOP %1").arg(i + 1));
    }
    setCoilRunUi(i, on);
}

// COILS:<c1>,<c2>,<c3> — firmware owns the truth; coil 1 is the MV (own gate)
void Dashboard::applyCoilMask(const QString& payload)
{
    const QStringList p = payload.split(',');
    for (int i = 1; i < std::min<int>(COIL_COUNT, p.size()); ++i) {
        const bool on = p[i].trimmed() == "1";
        if (on != m_coils[i].on || m_coils[i].toggle->isChecked() != on) setCoilToggleUi(i, on);
    }
}

// CINFO:<f1..3>,<pw1..3>,<run1..3>
void Dashboard::applyCoilInfo(const QString& payload)
{
    const QStringList p = payload.split(',');
    if (p.size() < 3 * COIL_COUNT) return;
    for (int i = 1; i < COIL_COUNT; ++i) {
        CoilUi& c = m_coils[i];
        const int f = p[i].toInt(), pw = p[COIL_COUNT + i].toInt();
        const bool run = p[2 * COIL_COUNT + i].trimmed() == "1";
        if (f > 0 && c.freq->value() != f) { QSignalBlocker b(c.freq); c.freq->setValue(f); }
        if (pw > 0 && c.pw->value() != pw) { QSignalBlocker b(c.pw); c.pw->setValue(pw); }
        if (run != c.running) setCoilRunUi(i, run);
    }
}

// CPULSES:<c1>,<c2>,<c3> — live per-coil counts → blink + measured rate
void Dashboard::applyCoilPulses(const QString& payload)
{
    const QStringList p = payload.split(',');
    const qint64 now = m_mono.elapsed();
    for (int i = 1; i < std::min<int>(COIL_COUNT, p.size()); ++i) {
        CoilUi& c = m_coils[i];
        const quint32 cnt = p[i].toUInt();
        if (cnt != c.pcount) {
            c.ledLit = now;
            c.led->setStyleSheet(QString("color:%1; font-size:13px; border:none; background:transparent;").arg(CYAN));
        }
        if (c.prevPt) {
            const double dt = (now - *c.prevPt) / 1000.0;
            if (dt > 0 && cnt >= c.prevPc) c.prate = 0.6 * c.prate + 0.4 * ((cnt - c.prevPc) / dt);
        }
        c.prevPc = cnt;
        c.prevPt = now;
        c.pcount = cnt;
        c.pulseLbl->setText(QString("%1 · %2 Hz").arg(cnt).arg(c.prate, 0, 'f', 0));
    }
}

void Dashboard::coilUiTick()
{
    const qint64 now = m_mono.elapsed();
    for (int i = 1; i < COIL_COUNT; ++i) {
        CoilUi& c = m_coils[i];
        if (c.ledLit && now - c.ledLit > 150) {
            c.ledLit = 0;
            c.led->setStyleSheet(QString("color:%1; font-size:13px; border:none; background:transparent;")
                                     .arg(m_dark ? "#203A38" : "#CFE8E5"));
        }
        if (c.running && c.deadlineMs) {
            const qint64 rem = *c.deadlineMs - now;
            c.run->setText(rem <= 0 ? t("■  STOP") : QString("%1 (%2s)").arg(t("■  STOP")).arg(rem / 1000 + 1));
        }
    }
}

// ══════════════════════════════════════════════════════════════════════
//  RELAY — manual 12 V / 28 V Peak-supply select (GPIO19)
// ══════════════════════════════════════════════════════════════════════
QGroupBox* Dashboard::panelRelay()
{
    auto* box = new QGroupBox;
    I18n::bind(box, "RELAY  ·  PEAK SUPPLY");
    auto* v = new QVBoxLayout(box);
    v->setSpacing(6);
    m_relayBtn = new QPushButton;
    I18n::bind(m_relayBtn, "OFF  ·  12V");
    m_relayBtn->setCheckable(true);
    m_relayBtn->setMinimumHeight(34);
    m_relayBtn->setToolTip("Manual Peak-supply select (RELAY ON|OFF).\nOFF = 12 V, ON = 28 V — confirm the mapping on your relay board.");
    connect(m_relayBtn, &QPushButton::toggled, this, &Dashboard::onRelayToggle);
    v->addWidget(m_relayBtn);
    v->addWidget(dim("MANUAL — OPERATOR SELECTS 12V / 28V"));
    styleRelayBtn();
    return box;
}

void Dashboard::styleRelayBtn()
{
    const bool dk = m_dark;
    if (m_relayOn)
        m_relayBtn->setStyleSheet(QString("QPushButton {background:%1;color:%2;border:1px solid %2;border-radius:7px;font-size:12px;font-weight:700;letter-spacing:1px;}"
                                          "QPushButton:hover {background:%3;} QPushButton:pressed {background:%4;}")
                                      .arg(dk ? "#1A1008" : "#FFF3E0", AMBER, dk ? "#2A1A0C" : "#FFE8C4", dk ? "#100800" : "#FFDFA8"));
    else
        m_relayBtn->setStyleSheet(QString("QPushButton {background:%1;color:%2;border:1px solid %3;border-radius:7px;font-size:12px;font-weight:700;letter-spacing:1px;}"
                                          "QPushButton:hover {border-color:%4;color:%4;} QPushButton:pressed {background:%3;}")
                                      .arg(dk ? "#1A1A1E" : "#EDEDF2", dk ? TXT_SEC : "#6A6A72", dk ? BORDER2 : "#D8D8DE", AMBER));
}

void Dashboard::onRelayToggle(bool on)
{
    m_relayOn = on;
    I18n::bind(m_relayBtn, on ? "ON  ·  28V" : "OFF  ·  12V");
    styleRelayBtn();
    sendCmd(on ? "RELAY ON" : "RELAY OFF");
}

void Dashboard::applyRelayState(const QString& payload)
{
    const bool on = payload.trimmed() == "1";
    if (on == m_relayOn && m_relayBtn->isChecked() == on) return;
    m_relayOn = on;
    { QSignalBlocker b(m_relayBtn); m_relayBtn->setChecked(on); }
    I18n::bind(m_relayBtn, on ? "ON  ·  28V" : "OFF  ·  12V");
    styleRelayBtn();
}

// ══════════════════════════════════════════════════════════════════════
//  VALVE SINGLE-SHOT — one hardware-timed plain pulse on GPIO18 (SHOT <us>).
//  Built but never added to the window in the Python version. The firmware
//  refuses it in PUMP mode (LEDC owns GPIO18), so it is shown in CamBox only.
// ══════════════════════════════════════════════════════════════════════
QGroupBox* Dashboard::panelShot()
{
    m_shotBox = new QGroupBox;
    I18n::bind(m_shotBox, "VALVE SINGLE-SHOT");
    auto* g = new QGridLayout(m_shotBox);
    g->setSpacing(8);
    g->addWidget(dim("DURATION (µs)"), 0, 0);
    m_shotSp = new QSpinBox;
    m_shotSp->setRange(500, 5000);
    m_shotSp->setSingleStep(100);
    m_shotSp->setValue(1000);
    m_shotSp->setToolTip("One precise pulse on the valve (GPIO18), 500–5000 µs.\nHardware-timed falling edge — not continuous PWM.");
    g->addWidget(m_shotSp, 0, 1);
    m_shotBtn = new QPushButton;
    I18n::bind(m_shotBtn, "▶  FIRE SHOT");
    m_shotBtn->setMinimumHeight(34);
    connect(m_shotBtn, &QPushButton::clicked, this, &Dashboard::onShot);
    g->addWidget(m_shotBtn, 1, 0, 1, 2);
    g->addWidget(dim("ONE PULSE PER PRESS — NOT CONTINUOUS PWM"), 2, 0, 1, 2);
    m_shotBox->setVisible(false);
    return m_shotBox;
}

void Dashboard::onShot()
{
    sendCmd(QString("SHOT %1").arg(m_shotSp->value()));
}
