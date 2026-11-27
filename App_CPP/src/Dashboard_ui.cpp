// Dashboard — window construction: header, left control column, right
// display column (meters, waveform, cylinders, calibration table, log).
#include "Dashboard.h"
#include "CylinderGauge.h"
#include "I18n.h"
#include "ScopeWidget.h"
#include "SerialLink.h"
#include "Theme.h"

#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLCDNumber>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QSlider>
#include <QSpinBox>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>
#include <tuple>

using namespace Theme;
using I18n::t;

const QStringList Dashboard::MODE_KEYS    = {"Idle", "Medium", "Full Load", "Leak Test", "CamBox"};
const QStringList Dashboard::MODE_DISPLAY = {"Idle", "Medium", "Full Load", "Leak Test", "VE"};

// ══════════════════════════════════════════════════════════════════════
Dashboard::Dashboard()
{
    m_cfg.load();
    m_dark = m_cfg.darkMode;
    I18n::setLang(m_cfg.arabic ? I18n::Lang::Ar : I18n::Lang::En);

    setWindowTitle("INJECTOR PRO  ·  Diesel Injection Test System");
    resize(1400, 860);
    setMinimumWidth(900);
    m_mono.start();

    m_pBuf.assign(N_SAMPLES, 0.0);
    m_iBuf.assign(N_SAMPLES, 0.0);
    m_cBuf.assign(N_SAMPLES, 0.0);

    m_link = new SerialLink(this);
    connect(m_link, &SerialLink::lineReceived, this, &Dashboard::onLine);
    connect(m_link, &SerialLink::connectionChanged, this, &Dashboard::onConnectionChanged);
    connect(m_link, &SerialLink::packetRate, this, &Dashboard::onPacketRate);
    connect(m_link, &SerialLink::errorOccurred, this, [this](const QString& m) { commLog("⚠  " + m, RED); });
    connect(m_link, &SerialLink::sent, this, [this](const QString& c) {
        if (c != "MV") commLog("TX  " + c, BLUE);   // skip the 1 Hz MV status poll
    });

    loadCoilNames();
    buildUi();
    applyTheme();

    m_ledTimer.setSingleShot(true);
    m_ledTimer.setInterval(80);
    connect(&m_ledTimer, &QTimer::timeout, this, [this] { styleMeters(); });

    connect(&m_alarmTimer, &QTimer::timeout, this, &Dashboard::blinkTick);           m_alarmTimer.start(420);
    connect(&m_sessionTimer, &QTimer::timeout, this, &Dashboard::sessionTick);       m_sessionTimer.start(1000);
    connect(&m_watchdogTimer, &QTimer::timeout, this, &Dashboard::watchdogTick);     m_watchdogTimer.start(2000);
    connect(&m_reconnectTimer, &QTimer::timeout, this, [this] {
        if (m_autoReconnect && !m_link->isOpen()) m_link->reconnect();
    });
    m_reconnectTimer.start(4000);
    connect(&m_portTimer, &QTimer::timeout, this, &Dashboard::refreshPorts);         m_portTimer.start(2000);
    connect(&m_graphTimer, &QTimer::timeout, this, &Dashboard::tick);                m_graphTimer.start(1000 / GRAPH_FPS);
    connect(&m_coilUiTimer, &QTimer::timeout, this, &Dashboard::coilUiTick);         m_coilUiTimer.start(250);
    // Live MV status (fault latch, measured duty, carrier) — the firmware only
    // reports MV: on request, so the Python UI showed stale values forever.
    connect(&m_mvPollTimer, &QTimer::timeout, this, [this] {
        if (m_link->isOpen() && m_modeId == 0) m_link->send("MV");
    });
    m_mvPollTimer.start(1000);

    setupShortcuts();
    refreshPorts();
}

Dashboard::~Dashboard() = default;

void Dashboard::closeEvent(QCloseEvent* e)
{
    m_closing = true;
    for (QTimer* tm : {&m_alarmTimer, &m_sessionTimer, &m_watchdogTimer, &m_reconnectTimer,
                       &m_portTimer, &m_graphTimer, &m_coilUiTimer, &m_mvPollTimer})
        tm->stop();
    if (m_link->isOpen()) {
        if (m_sessionStart) logSession();
        m_link->send("stop");       // never leave a solenoid energised on exit
        m_link->close();
    }
    m_cfg.darkMode = m_dark;
    m_cfg.arabic = I18n::isArabic();
    m_cfg.save();
    e->accept();
}

void Dashboard::setupShortcuts()
{
    auto sc = [this](const QKeySequence& k, auto slot) {
        auto* s = new QShortcut(k, this);
        s->setContext(Qt::ApplicationShortcut);
        connect(s, &QShortcut::activated, this, slot);
    };
    sc(QKeySequence(Qt::Key_F5), [this] { onStart(); });
    sc(QKeySequence(Qt::Key_F6), [this] { onStop(); });
    sc(QKeySequence(Qt::Key_Escape), [this] { onStop(); });       // emergency STOP
    sc(QKeySequence("Ctrl+S"), [this] { savePdf(); });
    sc(QKeySequence("Ctrl+E"), [this] { exportCsv(); });
    sc(QKeySequence("Ctrl+R"), [this] { sync(); });
    sc(QKeySequence("Ctrl+L"), [this] { toggleTheme(); });

    m_startBtn->setToolTip("Start injection  ·  F5");
    m_stopBtn->setToolTip("Stop injection  ·  F6 / Esc");
    m_reportBtn->setToolTip("Save PDF report  ·  Ctrl+S");
    m_csvBtn->setToolTip("Export CSV  ·  Ctrl+E");
    m_themeBtn->setToolTip("Toggle Light / Dark  ·  Ctrl+L");
}

// ══════════════════════════════════════════════════════════════════════
void Dashboard::buildUi()
{
    auto* root = new QWidget;
    setCentralWidget(root);
    auto* main = new QVBoxLayout(root);
    main->setContentsMargins(0, 0, 0, 0);
    main->setSpacing(0);
    main->addWidget(makeHeader());

    m_splitter = new QSplitter(Qt::Horizontal);
    m_splitter->setChildrenCollapsible(false);
    m_splitter->setHandleWidth(8);
    m_splitter->addWidget(makeLeft());
    m_splitter->addWidget(makeRight());
    m_splitter->setStretchFactor(0, 0);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setSizes({360, 1000});

    auto* outer = new QWidget;
    auto* ol = new QHBoxLayout(outer);
    ol->setContentsMargins(12, 10, 12, 12);
    ol->addWidget(m_splitter);
    main->addWidget(outer, 1);
}

QLabel* Dashboard::dim(const QString& en)
{
    auto* l = new QLabel;
    I18n::bind(l, en);
    l->setProperty("dimLabel", true);
    l->setWordWrap(true);
    l->setMinimumWidth(0);
    l->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    return l;
}

QFrame* Dashboard::vsep()
{
    auto* f = new QFrame;
    f->setFrameShape(QFrame::VLine);
    f->setStyleSheet(QString("color:%1;").arg(BORDER2));
    f->setFixedHeight(22);
    return f;
}

// ── header ────────────────────────────────────────────────────────────
QWidget* Dashboard::makeHeader()
{
    m_header = new QWidget;
    m_header->setFixedHeight(44);
    auto* h = new QHBoxLayout(m_header);
    h->setContentsMargins(12, 0, 12, 0);
    h->setSpacing(8);

    m_logo = new QLabel;
    I18n::bind(m_logo, "  INJECTOR PRO");
    m_logo->setStyleSheet(QString("color:%1; font-size:15px; font-weight:bold; font-family:monospace; letter-spacing:2px;").arg(GREEN));
    m_hdrMode   = new QLabel;
    m_hdrConn   = new QLabel;
    m_hdrPulses = new QLabel("PULSES: 0");
    m_hdrPkt    = new QLabel("PKT: — /s");
    m_hdrTimer  = new QLabel("⏱  00:00:00");
    for (QLabel* l : {m_hdrPulses, m_hdrPkt, m_hdrTimer})
        l->setStyleSheet(QString("color:%1; font-size:11px; font-family:monospace;").arg(TXT_DIM));

    m_themeBtn = new QPushButton;
    m_themeBtn->setFixedHeight(28);
    connect(m_themeBtn, &QPushButton::clicked, this, &Dashboard::toggleTheme);
    m_langBtn = new QPushButton(I18n::isArabic() ? "English" : "العربية");
    m_langBtn->setFixedHeight(28);
    m_langBtn->setToolTip("Switch Arabic / English");
    connect(m_langBtn, &QPushButton::clicked, this, &Dashboard::toggleLanguage);

    h->addWidget(m_logo);
    h->addWidget(m_hdrMode);
    h->addStretch();
    h->addWidget(m_hdrTimer);
    h->addWidget(vsep());
    h->addWidget(m_hdrPkt);
    h->addWidget(vsep());
    h->addWidget(m_hdrPulses);
    h->addWidget(vsep());
    h->addWidget(m_themeBtn);
    h->addWidget(m_langBtn);
    h->addWidget(vsep());
    h->addWidget(m_hdrConn);
    return m_header;
}

// ── left column ───────────────────────────────────────────────────────
QWidget* Dashboard::makeLeft()
{
    auto* inner = new QWidget;
    auto* v = new QVBoxLayout(inner);
    v->setSpacing(10);
    v->setContentsMargins(0, 0, 4, 0);
    v->addWidget(panelConn());
    v->addWidget(panelProfile());
    v->addWidget(panelParams());
    v->addWidget(panelCoils());
    v->addWidget(panelRelay());
    v->addWidget(panelShot());
    v->addWidget(panelActions());
    v->addStretch();

    auto* scroll = new QScrollArea;
    scroll->setWidget(inner);
    scroll->setWidgetResizable(true);
    scroll->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setStyleSheet("QScrollArea { background: transparent; border: none; }");
    // never clip the controls: the column is at least as wide as its content
    m_leftScroll = scroll;
    m_leftInner = inner;
    return scroll;
}

// ── right column ──────────────────────────────────────────────────────
QWidget* Dashboard::makeRight()
{
    auto* inner = new QWidget;
    auto* v = new QVBoxLayout(inner);
    v->setSpacing(8);
    v->setContentsMargins(0, 0, 0, 0);
    v->addWidget(panelMeters());
    v->addWidget(panelWaveform());
    auto* body = new QHBoxLayout;
    body->setSpacing(8);
    body->addWidget(panelCylinders(), 2);
    body->addWidget(panelCalibTable(), 5);
    v->addLayout(body, 4);
    v->addWidget(panelLog());
    return inner;
}

// ── connection ────────────────────────────────────────────────────────
QGroupBox* Dashboard::panelConn()
{
    auto* box = new QGroupBox;
    I18n::bind(box, "CONNECTION");
    auto* g = new QGridLayout(box);
    g->setSpacing(8);

    g->addWidget(dim("PORT"), 0, 0);
    m_portCombo = new QComboBox;
    g->addWidget(m_portCombo, 0, 1);
    g->addWidget(dim("BAUD"), 1, 0);
    m_baudCombo = new QComboBox;
    m_baudCombo->addItems({"115200", "57600", "9600"});
    g->addWidget(m_baudCombo, 1, 1);

    m_connBtn = new QPushButton;
    connect(m_connBtn, &QPushButton::clicked, this, &Dashboard::toggleConn);
    g->addWidget(m_connBtn, 2, 0, 1, 2);

    m_connLbl = new QLabel;
    m_connLbl->setAlignment(Qt::AlignCenter);
    g->addWidget(m_connLbl, 3, 0, 1, 2);

    m_autoReconnCb = new QCheckBox;
    I18n::bind(m_autoReconnCb, "Auto-Reconnect");
    connect(m_autoReconnCb, &QCheckBox::toggled, this, [this](bool v) { m_autoReconnect = v; });
    g->addWidget(m_autoReconnCb, 4, 0, 1, 2);

    g->addWidget(dim("INJECTOR ID"), 5, 0);
    m_injIdEdit = new QLineEdit;
    m_injIdEdit->setPlaceholderText("e.g. 0445110xxx");
    m_injIdEdit->setMaxLength(30);
    g->addWidget(m_injIdEdit, 5, 1);
    g->setColumnStretch(1, 1);
    setConnLabels();
    return box;
}

// ── injector profile ──────────────────────────────────────────────────
QGroupBox* Dashboard::panelProfile()
{
    auto* box = new QGroupBox;
    I18n::bind(box, "INJECTOR PROFILE");
    auto* g = new QGridLayout(box);
    g->setSpacing(6);

    m_searchEdit = new QLineEdit;
    m_searchEdit->setPlaceholderText("🔍  Search brand / model...");
    connect(m_searchEdit, &QLineEdit::textChanged, this, &Dashboard::onSearchChanged);
    m_addBtn = new QPushButton;
    I18n::bind(m_addBtn, "+ ADD");
    m_addBtn->setToolTip("Add an injector profile (developer PIN)");
    connect(m_addBtn, &QPushButton::clicked, this, &Dashboard::onAddProfile);
    auto* sr = new QHBoxLayout;
    sr->setSpacing(4);
    sr->addWidget(m_searchEdit, 1);
    sr->addWidget(m_addBtn);
    g->addLayout(sr, 0, 0, 1, 2);

    g->addWidget(dim("BRAND"), 1, 0);
    m_brandCombo = new QComboBox;
    connect(m_brandCombo, &QComboBox::currentIndexChanged, this, &Dashboard::onBrandChange);
    g->addWidget(m_brandCombo, 1, 1);

    g->addWidget(dim("MODEL"), 2, 0);
    m_modelCombo = new QComboBox;
    m_modelCombo->setContextMenuPolicy(Qt::CustomContextMenu);
    m_modelCombo->setToolTip("Right-click: edit / delete profile (developer PIN)");
    connect(m_modelCombo, &QComboBox::currentIndexChanged, this, &Dashboard::onModelChange);
    connect(m_modelCombo, &QWidget::customContextMenuRequested, this, &Dashboard::modelContextMenu);
    g->addWidget(m_modelCombo, 2, 1);

    g->addWidget(dim("TEST MODE"), 3, 0);
    m_testModeCombo = new QComboBox;
    for (const QString& k : {QString("Full Load"), QString("Idle"), QString("Medium"), QString("Leak Test"), QString("VE")})
        m_testModeCombo->addItem(t(k), k);
    connect(m_testModeCombo, &QComboBox::currentIndexChanged, this, &Dashboard::onTestModeChange);
    g->addWidget(m_testModeCombo, 3, 1);

    m_camboxLbl = dim("CAM PROFILE");
    g->addWidget(m_camboxLbl, 4, 0);
    m_camboxCombo = new QComboBox;
    const QStringList cb = m_db.camboxProfiles().keys();
    for (const QString& k : cb.isEmpty() ? QStringList{"Idle"} : cb) m_camboxCombo->addItem(k, k);
    connect(m_camboxCombo, &QComboBox::currentIndexChanged, this, &Dashboard::onCamboxProfileChange);
    g->addWidget(m_camboxCombo, 4, 1);
    m_camboxLbl->setVisible(false);
    m_camboxCombo->setVisible(false);

    m_rpmTargetLbl = new QLabel(t("Target RPM") + ": —");
    m_rpmTargetLbl->setAlignment(Qt::AlignCenter);
    m_rpmTargetLbl->setStyleSheet(QString("color:%1; font-size:10px; font-family:monospace; padding:1px 0;").arg(PURPLE));
    g->addWidget(m_rpmTargetLbl, 5, 0, 1, 2);

    m_profileInfo = new QLabel(t("No profile loaded"));
    m_profileInfo->setAlignment(Qt::AlignCenter);
    m_profileInfo->setWordWrap(true);
    m_profileInfo->setProperty("infoCard", true);
    g->addWidget(m_profileInfo, 6, 0, 1, 2);

    m_safetyLbl = new QLabel;
    m_safetyLbl->setAlignment(Qt::AlignCenter);
    m_safetyLbl->setStyleSheet(QString("color:%1; font-size:9px; font-family:monospace; padding:2px 0;").arg(AMBER));
    g->addWidget(m_safetyLbl, 7, 0, 1, 2);
    g->setColumnStretch(1, 1);

    refreshBrandCombo();
    return box;
}

// ── parameters ────────────────────────────────────────────────────────
QGroupBox* Dashboard::panelParams()
{
    auto* box = new QGroupBox;
    I18n::bind(box, "PARAMETERS");
    auto* g = new QGridLayout(box);
    g->setSpacing(6);

    auto row = [&](const QString& label, int lo, int hi, int val, int step,
                   QLabel*& lbl, QSpinBox*& sp, QSlider*& sl) {
        lbl = dim(label);
        sp = new QSpinBox;
        sp->setRange(lo, hi);
        sp->setValue(val);
        sp->setSingleStep(step);
        sp->setKeyboardTracking(false);   // typing "800" must not send 8, 80, 800
        sl = new QSlider(Qt::Horizontal);
        sl->setRange(lo, hi);
        sl->setValue(val);
        sl->setSingleStep(step);
        sl->setPageStep(step * 5);
        connect(sp, &QSpinBox::valueChanged, sl, &QSlider::setValue);
        connect(sl, &QSlider::valueChanged, sp, &QSpinBox::setValue);
    };
    row("PULSE WIDTH (µs)", SafetyValidator::ABS_MIN_PULSE_US, SafetyValidator::ABS_MAX_PULSE_US, 1000, 50, m_pwLbl, m_pwSp, m_pwSl);
    // firmware accepts 1..20 Hz only (was 1..100 in the Python UI → ERR:FREQ_RANGE)
    row("FREQUENCY (Hz)", 1, SafetyValidator::ABS_MAX_FREQ_HZ, 10, 1, m_frLbl, m_frSp, m_frSl);
    row("DELAY ANGLE (°)", 0, SafetyValidator::ABS_MAX_DELAY_DEG, 0, 1, m_anLbl, m_anSp, m_anSl);

    connect(m_pwSp, &QSpinBox::valueChanged, this, [this](int v) { sendValidated(QString("w%1").arg(v)); });
    connect(m_frSp, &QSpinBox::valueChanged, this, [this](int v) { sendValidated(QString("f%1").arg(v)); });
    // angle: send on slider release / editing finished only (no serial flood)
    m_anSl->setTracking(true);
    connect(m_anSl, &QSlider::sliderReleased, this, [this] { sendValidated(QString("a%1").arg(m_anSp->value())); });
    connect(m_anSp, &QSpinBox::editingFinished, this, [this] { sendValidated(QString("a%1").arg(m_anSp->value())); });

    int r = 0;
    for (auto [lbl, sp, sl] : {std::tuple{m_pwLbl, m_pwSp, m_pwSl},
                               std::tuple{m_frLbl, m_frSp, m_frSl},
                               std::tuple{m_anLbl, m_anSp, m_anSl}}) {
        g->addWidget(lbl, r, 0, 1, 2);
        g->addWidget(sp, r, 2);
        g->addWidget(sl, r + 1, 0, 1, 3);
        r += 2;
    }
    m_delayLbl = new QLabel("DELAY  —  ms");
    m_delayLbl->setStyleSheet(QString("color:%1; font-size:11px; font-family:monospace; padding:2px 0;").arg(PURPLE));
    g->addWidget(m_delayLbl, 6, 0, 1, 3);

    g->addWidget(dim("RPM DIVISOR"), 7, 0, 1, 2);
    m_rpmDivSp = new QDoubleSpinBox;
    m_rpmDivSp->setRange(0.1, 10.0);
    m_rpmDivSp->setSingleStep(0.01);
    m_rpmDivSp->setDecimals(2);
    m_rpmDivSp->setValue(m_cfg.rpmDivisor);
    m_rpmDivSp->setToolTip("Actual ÷ displayed RPM correction (saved)");
    connect(m_rpmDivSp, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        m_cfg.rpmDivisor = v;
        m_cfg.save();
    });
    g->addWidget(m_rpmDivSp, 7, 2);
    g->setColumnStretch(0, 1);
    camVisible(false);
    return box;
}

// ── actuators ─────────────────────────────────────────────────────────
QGroupBox* Dashboard::panelActions()
{
    auto* box = new QGroupBox;
    I18n::bind(box, "ACTUATORS");
    auto* g = new QGridLayout(box);
    g->setSpacing(8);

    m_startBtn = new QPushButton;
    I18n::bind(m_startBtn, "  START");
    m_startBtn->setFont(QFont("Arial", 13, QFont::Bold));
    m_startBtn->setMinimumHeight(52);
    connect(m_startBtn, &QPushButton::clicked, this, &Dashboard::onStart);

    m_stopBtn = new QPushButton;
    I18n::bind(m_stopBtn, "  STOP");
    m_stopBtn->setFont(QFont("Arial", 13, QFont::Bold));
    m_stopBtn->setMinimumHeight(52);
    connect(m_stopBtn, &QPushButton::clicked, this, &Dashboard::onStop);

    m_syncBtn = new QPushButton;
    I18n::bind(m_syncBtn, "↺  SYNC PARAMS");
    m_syncBtn->setMinimumHeight(30);
    m_syncBtn->setToolTip("Re-send all parameters to ESP32  ·  Ctrl+R");
    connect(m_syncBtn, &QPushButton::clicked, this, &Dashboard::sync);

    auto* asRow = new QWidget;
    auto* ah = new QHBoxLayout(asRow);
    ah->setContentsMargins(0, 0, 0, 0);
    ah->setSpacing(6);
    ah->addWidget(dim("AUTO-STOP (s)"));
    m_autoStopSp = new QSpinBox;
    m_autoStopSp->setRange(0, 3600);
    m_autoStopSp->setSpecialValueText("OFF");
    m_autoStopSp->setToolTip("0 = disabled. Auto-stops test after N seconds.");
    connect(m_autoStopSp, &QSpinBox::valueChanged, this, [this](int v) { m_autoStopSecs = v; });
    ah->addWidget(m_autoStopSp);

    m_zeroBtn = new QPushButton;
    I18n::bind(m_zeroBtn, "◎  SET ZERO PRESSURE");
    m_zeroBtn->setMinimumHeight(30);
    m_zeroBtn->setToolTip("Press at zero pressure — re-zeroes the sensor from the current reading (saved)");
    connect(m_zeroBtn, &QPushButton::clicked, this, &Dashboard::setPressureZero);

    m_calBtn = new QPushButton;
    I18n::bind(m_calBtn, "⚙  CALIBRATION…");
    m_calBtn->setMinimumHeight(30);
    m_calBtn->setToolTip("Pressure sensor calibration, alarm limits, telemetry units");
    connect(m_calBtn, &QPushButton::clicked, this, &Dashboard::calibrationDialog);

    m_reportBtn = new QPushButton;
    I18n::bind(m_reportBtn, "  SAVE PDF REPORT");
    m_reportBtn->setMinimumHeight(30);
    connect(m_reportBtn, &QPushButton::clicked, this, [this] { savePdf(); });

    m_csvBtn = new QPushButton;
    I18n::bind(m_csvBtn, "  EXPORT CSV");
    m_csvBtn->setMinimumHeight(30);
    connect(m_csvBtn, &QPushButton::clicked, this, [this] { exportCsv(); });

    m_logBtn = new QPushButton;
    I18n::bind(m_logBtn, "COMM LOG");
    m_logBtn->setCheckable(true);
    m_logBtn->setMinimumHeight(26);
    m_logBtn->setToolTip("Show the serial communication log (TX / RX)");
    connect(m_logBtn, &QPushButton::toggled, this, [this](bool on) { m_logBox->setVisible(on); });

    g->addWidget(m_startBtn, 0, 0);
    g->addWidget(m_stopBtn, 0, 1);
    g->addWidget(m_syncBtn, 1, 0, 1, 2);
    g->addWidget(asRow, 2, 0, 1, 2);
    g->addWidget(m_zeroBtn, 3, 0);
    g->addWidget(m_calBtn, 3, 1);
    g->addWidget(m_reportBtn, 4, 0);
    g->addWidget(m_csvBtn, 4, 1);
    g->addWidget(m_logBtn, 5, 0, 1, 2);
    return box;
}

// ── measurements (big displays) ───────────────────────────────────────
QGroupBox* Dashboard::panelMeters()
{
    auto* box = new QGroupBox;
    I18n::bind(box, "MEASUREMENTS");
    auto* h = new QVBoxLayout(box);
    h->setSpacing(4);

    auto meter = [&](const QString& label, const QString& color, int digits, const QString& unit,
                     QWidget*& frame, QLCDNumber*& lcd) {
        frame = new QWidget;
        frame->setObjectName("meterFrame");
        auto* v = new QVBoxLayout(frame);
        v->setContentsMargins(10, 8, 10, 8);
        v->setSpacing(4);
        auto* lbl = new QLabel;
        I18n::bind(lbl, label);
        lbl->setAlignment(Qt::AlignCenter);
        lbl->setProperty("meterTitle", color);
        lcd = new QLCDNumber;
        lcd->setDigitCount(digits);
        lcd->setMinimumSize(10, 55);
        lcd->setSegmentStyle(QLCDNumber::Flat);
        lcd->setProperty("accent", color);
        auto* ul = new QLabel;
        I18n::bind(ul, unit);
        ul->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        ul->setProperty("meterUnit", color);
        v->addWidget(lbl);
        v->addWidget(lcd, 1);
        v->addWidget(ul);
        frame->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    };
    meter("RPM", PURPLE, 5, "RPM", m_frameR, m_lcdR);
    meter("PRESSURE", AMBER, 7, "BAR", m_frameP, m_lcdP);
    meter("ANGLE", BLUE, 3, "deg", m_frameA, m_lcdA);

    m_frameInj = new QWidget;
    m_frameInj->setObjectName("meterFrame");
    auto* v2 = new QVBoxLayout(m_frameInj);
    v2->setContentsMargins(10, 8, 10, 8);
    v2->setSpacing(6);
    auto* injTitle = new QLabel;
    I18n::bind(injTitle, "INJ PULSE");
    injTitle->setAlignment(Qt::AlignCenter);
    injTitle->setProperty("meterTitle", GREEN);
    m_injLed = new QLabel;
    m_injLed->setMinimumHeight(55);
    m_injLed->setProperty("ledOn", false);
    m_injRateLbl = new QLabel("0 inj/s");
    m_injRateLbl->setAlignment(Qt::AlignCenter);
    m_injRateLbl->setProperty("meterUnit", GREEN);
    v2->addWidget(injTitle);
    v2->addWidget(m_injLed, 1);
    v2->addWidget(m_injRateLbl);
    m_frameInj->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);

    m_frameEngine = new QWidget;
    m_frameEngine->setObjectName("meterFrame");
    auto* sv = new QVBoxLayout(m_frameEngine);
    sv->setContentsMargins(10, 8, 10, 8);
    sv->setSpacing(6);
    auto* sl = new QLabel;
    I18n::bind(sl, "ENGINE");
    sl->setAlignment(Qt::AlignCenter);
    sl->setProperty("meterTitle", TXT_DIM);
    m_runLbl = new QLabel;
    m_runLbl->setAlignment(Qt::AlignCenter);
    m_runLbl->setFont(QFont("Arial", 14, QFont::Bold));
    m_modeLbl = new QLabel;
    m_modeLbl->setAlignment(Qt::AlignCenter);
    sv->addWidget(sl);
    sv->addStretch();
    sv->addWidget(m_runLbl);
    sv->addWidget(m_modeLbl);
    sv->addStretch();

    auto* top = new QHBoxLayout;
    top->setSpacing(6);
    top->addWidget(m_frameR, 1);
    top->addWidget(m_frameP, 1);
    top->addWidget(m_frameInj, 1);
    auto* bot = new QHBoxLayout;
    bot->setSpacing(6);
    bot->addWidget(m_frameA, 1);
    bot->addWidget(m_frameEngine, 2);
    h->addLayout(top, 3);
    h->addLayout(bot, 2);
    setRunLabel();
    setModeLabels();
    return box;
}

// ── waveform (restored: the Python build dropped this panel but the PDF
//    report still referenced its graphs → AttributeError on SAVE PDF) ─────
QGroupBox* Dashboard::panelWaveform()
{
    auto* box = new QGroupBox;
    I18n::bind(box, "WAVEFORM");
    auto* v = new QHBoxLayout(box);
    v->setContentsMargins(4, 4, 4, 4);
    v->setSpacing(4);
    m_scopeP = new ScopeWidget("BAR", QColor(G_AMBER), false);
    m_scopeI = new ScopeWidget("INJ", QColor(G_GREEN), true);
    m_scopeC = new ScopeWidget("CAM", QColor(G_BLUE), true);
    for (ScopeWidget* s : {m_scopeP, m_scopeI, m_scopeC}) {
        s->setFixedHeight(56);
        v->addWidget(s, 1);
    }
    auto* col = new QVBoxLayout;
    m_freezeBtn = new QPushButton;
    I18n::bind(m_freezeBtn, "FREEZE");
    m_freezeBtn->setCheckable(true);
    m_freezeBtn->setFixedHeight(24);
    connect(m_freezeBtn, &QPushButton::toggled, this, [this](bool on) {
        m_frozen = on;
        I18n::bind(m_freezeLbl, on ? "FROZEN" : "LIVE");
        m_freezeLbl->setStyleSheet(QString("color:%1; font-size:9px; font-family:monospace;").arg(on ? AMBER : GREEN));
        if (!on) m_graphDirty = true;
    });
    m_freezeLbl = new QLabel;
    I18n::bind(m_freezeLbl, "LIVE");
    m_freezeLbl->setAlignment(Qt::AlignCenter);
    m_freezeLbl->setStyleSheet(QString("color:%1; font-size:9px; font-family:monospace;").arg(GREEN));
    col->addWidget(m_freezeBtn);
    col->addWidget(m_freezeLbl);
    v->addLayout(col);
    return box;
}

// ── cylinder gauges ───────────────────────────────────────────────────
QGroupBox* Dashboard::panelCylinders()
{
    auto* box = new QGroupBox;
    I18n::bind(box, "Q INJECT  —  ml");
    auto* h = new QHBoxLayout(box);
    h->setSpacing(4);
    h->setContentsMargins(4, 4, 4, 4);
    for (int i = 0; i < MODE_KEYS.size(); ++i) {
        m_cyl[i] = new CylinderGauge(t(MODE_DISPLAY[i]), "ml");
        m_cyl[i]->setSpec(0.0, 0.0, 5.0, 25.0);
        h->addWidget(m_cyl[i], 1);
    }
    box->setMinimumWidth(0);
    box->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    return box;
}

// ── calibration table ─────────────────────────────────────────────────
QGroupBox* Dashboard::panelCalibTable()
{
    auto* box = new QGroupBox;
    I18n::bind(box, "CALIBRATION TABLE  —  DELIVERY SPEC  (ml / 1000 pulses)");
    box->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto* v = new QVBoxLayout(box);
    v->setContentsMargins(6, 6, 6, 6);

    auto* pv = new QHBoxLayout;
    pv->setSpacing(6);
    pv->setContentsMargins(0, 0, 0, 4);
    pv->addWidget(dim("INJECTOR MODEL"));
    m_presetCombo = new QComboBox;
    m_presetCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_presetCombo->setToolTip("Pick an injector model to auto-fill the calibration table.\nYou can still edit any cell after loading.");
    connect(m_presetCombo, &QComboBox::currentIndexChanged, this, &Dashboard::onPresetPick);
    pv->addWidget(m_presetCombo, 1);
    m_presetSaveBtn = new QPushButton;
    I18n::bind(m_presetSaveBtn, "SAVE AS…");
    m_presetSaveBtn->setToolTip("Save the current table values as a new preset");
    connect(m_presetSaveBtn, &QPushButton::clicked, this, &Dashboard::onPresetSaveAs);
    m_presetUpdBtn = new QPushButton;
    I18n::bind(m_presetUpdBtn, "UPDATE");
    m_presetUpdBtn->setToolTip("Overwrite the selected preset with the current table values");
    connect(m_presetUpdBtn, &QPushButton::clicked, this, &Dashboard::onPresetUpdate);
    m_presetDelBtn = new QPushButton;
    I18n::bind(m_presetDelBtn, "DELETE");
    m_presetDelBtn->setToolTip("Delete the selected preset (confirmation required)");
    connect(m_presetDelBtn, &QPushButton::clicked, this, &Dashboard::onPresetDelete);
    for (QPushButton* b : {m_presetSaveBtn, m_presetUpdBtn, m_presetDelBtn}) {
        b->setStyleSheet("QPushButton { padding:4px 10px; font-size:10px; font-weight:600; letter-spacing:1px; border-radius:5px; }");
        pv->addWidget(b);
    }
    v->addLayout(pv);

    m_table = new QTableWidget(0, C_COUNT);
    const QStringList cols = {"Test Mode", "RPM", "Rail (bar)", "PW (µs)", "Time (s)", "Target (ml)",
                              "Min", "Max", "Unit", "Actual", "Status"};
    for (int c = 0; c < C_COUNT; ++c) {
        auto* it = new QTableWidgetItem(t(cols[c]));
        it->setData(Qt::UserRole, cols[c]);
        m_table->setHorizontalHeaderItem(c, it);
    }
    auto* hdr = m_table->horizontalHeader();
    const int minW[C_COUNT] = {96, 50, 58, 60, 54, 70, 46, 46, 54, 60, 64};
    hdr->setMinimumSectionSize(44);
    hdr->setDefaultAlignment(Qt::AlignCenter);
    hdr->setMinimumHeight(42);
    for (int c = 0; c < C_COUNT; ++c) {
        m_table->setColumnWidth(c, minW[c]);
        hdr->setSectionResizeMode(c, QHeaderView::Stretch);
    }
    hdr->setTextElideMode(Qt::ElideNone);
    m_table->setTextElideMode(Qt::ElideNone);
    m_table->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(48);
    m_table->setWordWrap(false);
    m_table->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::SelectedClicked |
                             QAbstractItemView::EditKeyPressed | QAbstractItemView::AnyKeyPressed);
    m_table->setSelectionBehavior(QAbstractItemView::SelectItems);
    m_table->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_table, &QTableWidget::cellChanged, this, &Dashboard::onCalibCellChanged);
    connect(m_table, &QWidget::customContextMenuRequested, this, &Dashboard::tableContextMenu);
    v->addWidget(m_table);

    refreshPresetCombo();
    populateCalibTable({});
    return box;
}

// ── communication log (Python's _comm_log was an empty stub) ──────────
QGroupBox* Dashboard::panelLog()
{
    m_logBox = new QGroupBox;
    I18n::bind(m_logBox, "COMM LOG");
    auto* v = new QVBoxLayout(m_logBox);
    v->setContentsMargins(6, 6, 6, 6);
    m_log = new QPlainTextEdit;
    m_log->setReadOnly(true);
    m_log->setMaximumBlockCount(2000);
    m_log->setMinimumHeight(110);
    m_log->setMaximumHeight(170);
    m_log->setStyleSheet("font-family:Consolas,monospace; font-size:10px;");
    auto* clr = new QPushButton;
    I18n::bind(clr, "CLEAR");
    clr->setFixedHeight(22);
    connect(clr, &QPushButton::clicked, m_log, &QPlainTextEdit::clear);
    auto* row = new QHBoxLayout;
    row->addStretch();
    row->addWidget(clr);
    v->addWidget(m_log);
    v->addLayout(row);
    m_logBox->setVisible(false);
    return m_logBox;
}
