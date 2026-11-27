#pragma once
// ══════════════════════════════════════════════════════════════════════
//  INJECTOR PRO — main window (C++ / Qt6 port of diesel_dashboard_FINAL.py)
//
//  Split over several .cpp files to keep each part readable:
//    Dashboard_ui.cpp        window layout, header, panels, meters, table
//    Dashboard_coils.cpp     metering valve, coil 2/3, relay, valve shot
//    Dashboard_profiles.cpp  injector DB, presets, calibration table, PIN
//    Dashboard_logic.cpp     serial, telemetry parsing, filters, session
//    Dashboard_report.cpp    PDF report, CSV export, session log
//    Dashboard_theme.cpp     dark / light theme, stylesheets, language
// ══════════════════════════════════════════════════════════════════════
#include "AppSettings.h"
#include "InjectorDatabase.h"
#include "PresetStore.h"
#include "SafetyValidator.h"
#include "SessionLogger.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QJsonObject>
#include <QMainWindow>
#include <QPointer>
#include <QTimer>
#include <QVector>
#include <array>
#include <cmath>
#include <deque>
#include <optional>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QFrame;
class QGroupBox;
class QLabel;
class QLCDNumber;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSlider;
class QSpinBox;
class QSplitter;
class QTableWidget;
class CylinderGauge;
class ScopeWidget;
class SerialLink;

class Dashboard : public QMainWindow
{
    Q_OBJECT
public:
    Dashboard();
    ~Dashboard() override;

    // Apply the start-up dialog's choice (CamBox = true, Common Rail = false).
    void applyStartupMode(bool camBox);

    // Automated end-to-end check against the built-in simulator. Writes
    // screenshots / PDF / CSV into outDir and returns a process exit code.
    void runSelfTest(const QString& outDir);

protected:
    void closeEvent(QCloseEvent* e) override;

private:
    // ── constants ─────────────────────────────────────────────────────
    static constexpr int N_SAMPLES    = 300;
    static constexpr int TELEMETRY_MS = 10;
    static constexpr int GRAPH_FPS    = 30;
    static constexpr int COIL_COUNT   = 3;
    static constexpr int COIL_NAME_MAXLEN = 24;
    static const QStringList MODE_KEYS;      // JSON keys:  Idle .. CamBox
    static const QStringList MODE_DISPLAY;   // table text: Idle .. VE

    enum Col { C_MODE, C_RPM, C_RAIL, C_PW, C_TIME, C_TGT, C_MIN, C_MAX, C_UNIT, C_ACT, C_STAT, C_COUNT };

    // ── UI build (Dashboard_ui.cpp) ───────────────────────────────────
    void      buildUi();
    QWidget*  makeHeader();
    QWidget*  makeLeft();
    QWidget*  makeRight();
    QGroupBox* panelConn();
    QGroupBox* panelProfile();
    QGroupBox* panelParams();
    QGroupBox* panelActions();
    QGroupBox* panelMeters();
    QGroupBox* panelWaveform();
    QGroupBox* panelCylinders();
    QGroupBox* panelCalibTable();
    QGroupBox* panelLog();
    QLabel*   dim(const QString& en);
    QFrame*   vsep();
    void      setupShortcuts();

    // ── coils / MV / relay / shot (Dashboard_coils.cpp) ──────────────
    QGroupBox* panelCoils();
    QGroupBox* panelRelay();
    QGroupBox* panelShot();
    QWidget*  makeMvRow();
    QWidget*  makeCoilRow(int i);
    void      styleCoilRow(int i);
    void      styleRelayBtn();
    void      styleMvFault();
    void      onMvEnable(bool on);
    void      onMvMode(int idx, bool send = true);
    void      applyMvStatus(const QString& payload);
    void      onCoilToggle(int i, bool on);
    void      onCoilFire(int i);
    void      onCoilRename(int i);
    void      onCoilRun(int i, bool on);
    void      setCoilToggleUi(int i, bool on);
    void      setCoilRunUi(int i, bool on);
    void      applyCoilMask(const QString& payload);
    void      applyCoilInfo(const QString& payload);
    void      applyCoilPulses(const QString& payload);
    void      coilUiTick();
    void      onRelayToggle(bool on);
    void      applyRelayState(const QString& payload);
    void      onShot();
    void      loadCoilNames();
    void      saveCoilNames();

    // ── profiles / presets / table (Dashboard_profiles.cpp) ──────────
    void      refreshBrandCombo(const QString& select = {});
    void      onBrandChange(int idx);
    void      onModelChange(int idx);
    void      onTestModeChange(int idx);
    void      onCamboxProfileChange(int idx);
    void      onSearchChanged(const QString& text);
    void      loadModeParams(const QString& modeKey);
    void      applyParams(const QJsonObject& params, const QString& label);
    void      onAddProfile();
    void      editProfileDialog(const QString& pid);
    void      modelContextMenu(const QPoint& pos);
    void      tableContextMenu(const QPoint& pos);
    bool      verifyDevPin();
    void      refreshPresetCombo();
    void      onPresetPick(int idx);
    void      onPresetSaveAs();
    void      onPresetUpdate();
    void      onPresetDelete();
    QJsonObject tableAsPresetModes() const;
    void      populateCalibTable(const QJsonObject& profile);
    void      onCalibCellChanged(int row, int col);
    void      evaluateRow(int row);
    void      refreshCylindersFromTable();

    // ── serial / telemetry / session (Dashboard_logic.cpp) ───────────
    void      toggleConn();
    void      onConnectionChanged(bool ok);
    void      onLine(const QString& line);
    void      onTelemetry(const QString& line);
    void      onPacketRate(int pps);
    void      refreshPorts();
    void      sendCmd(const QString& cmd);
    void      sendValidated(const QString& cmd);
    void      onMode(int mid);
    void      onStart();
    void      onStop();
    void      sync();
    void      setPressureZero();
    void      calibrationDialog();
    void      tick();
    void      sessionTick();
    void      watchdogTick();
    void      blinkTick();
    void      updateDelayLabel();
    void      camVisible(bool vis);
    void      resetFilters();
    double    rawToBar(double p) const;
    double    avgPressure() const { return m_cntPressure ? m_sumPressure / m_cntPressure : 0.0; }
    int       avgRpm() const { return m_cntRpm ? int(std::lround(m_sumRpm / m_cntRpm)) : 0; }
    void      commLog(const QString& msg, const QString& color = {});
    void      setConnLabels();
    void      setRunLabel();
    void      setModeLabels();

    // ── report / export (Dashboard_report.cpp) ───────────────────────
    void      savePdf(const QString& forcedPath = {});
    void      exportCsv(const QString& forcedPath = {});
    void      logSession();

    // ── theme / language (Dashboard_theme.cpp) ───────────────────────
    void      toggleTheme();
    void      applyTheme();
    void      applyPalette();
    void      toggleLanguage();
    QString   calibTableStyle() const;
    void      styleConnBtn();
    void      styleButtons();
    void      styleMeters();

    // ══════════════════════════════════════════════════════════════════
    //  STATE
    // ══════════════════════════════════════════════════════════════════
    AppSettings      m_cfg;
    InjectorDatabase m_db;
    PresetStore      m_presets;
    SafetyValidator  m_safety;
    SessionLogger    m_sessionLog;
    SerialLink*      m_link = nullptr;

    bool   m_dark = true;
    int    m_modeId = 0;               // 0 = Common Rail (PUMP), 1 = CamBox (CAM)
    bool   m_graphPaused = false;
    bool   m_frozen = false;
    bool   m_graphDirty = false;
    bool   m_closing = false;
    bool   m_selfTest = false;         // --selftest: never touch the Desktop session log

    // buffers (ring of N_SAMPLES)
    std::deque<double> m_pBuf, m_iBuf, m_cBuf;

    // filters
    double m_pDisp = 0.0;              // slow EMA (bar)
    double m_pGraph = 0.0;             // fast EMA (bar)
    double m_pSlew = 0.0;              // slew-limited EMA (bar)
    bool   m_pWarm = false;
    double m_rawP = 0.0;               // last raw P field
    double m_rpmEma = 0.0;
    std::deque<int> m_rpmWin;          // median window (25)
    std::deque<int> m_injWin;          // 20 × 10 ms
    double m_injRate = 0.0;
    int    m_injHold = 0, m_camHold = 0;
    quint32 m_lastRev = 0;
    bool   m_haveRev = false;

    // snapshots shown at 30 fps
    double m_snapP = 0.0;
    int    m_snapR = 0, m_snapA = 0, m_snapD = 0;
    double m_snapI = 0.0;

    // alarms
    bool   m_blink = false, m_pAlarm = false, m_rAlarm = false;

    // session
    std::optional<QDateTime> m_sessionStart;
    qint64 m_sessionElapsed = 0;
    int    m_autoStopSecs = 0;
    qint64 m_totalPulses = 0;
    double m_maxPressure = 0.0, m_sumPressure = 0.0;
    std::optional<double> m_minPressure;
    qint64 m_cntPressure = 0, m_cntRpm = 0;
    double m_sumRpm = 0.0;
    int    m_maxRpm = 0;
    int    m_pktRate = 0;

    // watchdog / reconnect
    QElapsedTimer m_lastData;
    bool   m_haveData = false, m_stale = false, m_autoReconnect = false;

    // profile / table
    QJsonObject m_activeProfile;       // DB profile (empty if none)
    QString     m_activeMode = "Full Load";
    QString     m_tableSourcePreset;   // preset name currently in the table
    QString     m_tableSourceDb;       // DB profile id currently in the table

    // coils (index 0 = Metering Valve, 1..2 = injector coils)
    struct CoilUi {
        QWidget* frame = nullptr; QLabel* dot = nullptr; QLineEdit* name = nullptr;
        QLabel* pin = nullptr; QPushButton* toggle = nullptr; QPushButton* fire = nullptr;
        QSpinBox* freq = nullptr; QSpinBox* pw = nullptr; QPushButton* run = nullptr;
        QLabel* led = nullptr; QLabel* pulseLbl = nullptr;
        bool on = false, running = false;
        std::optional<qint64> deadlineMs;
        quint32 pcount = 0, prevPc = 0; double prate = 0.0;
        std::optional<qint64> prevPt; qint64 ledLit = 0;
    };
    std::array<CoilUi, COIL_COUNT> m_coils;
    QStringList m_coilNames;
    QElapsedTimer m_mono;              // monotonic clock for coil timing

    // MV widgets
    QPushButton* m_mvEnableBtn = nullptr;
    QPushButton* m_mvFaultLbl = nullptr;
    QComboBox*   m_mvModeCombo = nullptr;
    QSpinBox*    m_mvTargetP = nullptr;
    QSpinBox*    m_mvDuty = nullptr;
    QSpinBox*    m_mvFreq = nullptr;
    QLabel*      m_mvPLbl = nullptr, *m_mvDutyLbl = nullptr, *m_mvFreqLbl = nullptr;
    std::optional<bool> m_mvFault;     // unknown until the board reports
    QSpinBox*    m_coilRunTime = nullptr;

    bool         m_relayOn = false;
    QPushButton* m_relayBtn = nullptr;
    QGroupBox*   m_shotBox = nullptr;
    QSpinBox*    m_shotSp = nullptr;
    QPushButton* m_shotBtn = nullptr;

    // ── widgets ───────────────────────────────────────────────────────
    QWidget*     m_header = nullptr;
    QLabel*      m_logo = nullptr;
    QLabel*      m_hdrMode = nullptr, *m_hdrConn = nullptr, *m_hdrPulses = nullptr,
                *m_hdrPkt = nullptr, *m_hdrTimer = nullptr;
    QPushButton* m_themeBtn = nullptr, *m_langBtn = nullptr;
    QSplitter*   m_splitter = nullptr;
    QWidget*     m_leftScroll = nullptr, *m_leftInner = nullptr;
    void         fitLeftColumn();

    QComboBox*   m_portCombo = nullptr, *m_baudCombo = nullptr;
    QPushButton* m_connBtn = nullptr;
    QLabel*      m_connLbl = nullptr;
    QCheckBox*   m_autoReconnCb = nullptr;
    QLineEdit*   m_injIdEdit = nullptr;

    QLineEdit*   m_searchEdit = nullptr;
    QPushButton* m_addBtn = nullptr;
    QComboBox*   m_brandCombo = nullptr, *m_modelCombo = nullptr, *m_testModeCombo = nullptr,
                *m_camboxCombo = nullptr;
    QLabel*      m_camboxLbl = nullptr, *m_rpmTargetLbl = nullptr, *m_profileInfo = nullptr,
                *m_safetyLbl = nullptr;

    QLabel*      m_pwLbl = nullptr, *m_frLbl = nullptr, *m_anLbl = nullptr, *m_delayLbl = nullptr;
    QSpinBox*    m_pwSp = nullptr, *m_frSp = nullptr, *m_anSp = nullptr;
    QSlider*     m_pwSl = nullptr, *m_frSl = nullptr, *m_anSl = nullptr;
    QDoubleSpinBox* m_rpmDivSp = nullptr;

    QPushButton* m_startBtn = nullptr, *m_stopBtn = nullptr, *m_syncBtn = nullptr,
                *m_reportBtn = nullptr, *m_csvBtn = nullptr, *m_zeroBtn = nullptr,
                *m_calBtn = nullptr, *m_logBtn = nullptr;
    QSpinBox*    m_autoStopSp = nullptr;

    QWidget*     m_frameR = nullptr, *m_frameP = nullptr, *m_frameA = nullptr,
                *m_frameInj = nullptr, *m_frameEngine = nullptr;
    QLCDNumber*  m_lcdR = nullptr, *m_lcdP = nullptr, *m_lcdA = nullptr;
    QLabel*      m_injLed = nullptr, *m_injRateLbl = nullptr, *m_runLbl = nullptr, *m_modeLbl = nullptr;
    QTimer       m_ledTimer;

    ScopeWidget* m_scopeP = nullptr, *m_scopeI = nullptr, *m_scopeC = nullptr;
    QPushButton* m_freezeBtn = nullptr;
    QLabel*      m_freezeLbl = nullptr;

    std::array<CylinderGauge*, 5> m_cyl{};
    QComboBox*   m_presetCombo = nullptr;
    QPushButton* m_presetSaveBtn = nullptr, *m_presetUpdBtn = nullptr, *m_presetDelBtn = nullptr;
    QTableWidget* m_table = nullptr;

    QGroupBox*   m_logBox = nullptr;
    QPlainTextEdit* m_log = nullptr;

    // timers
    QTimer m_alarmTimer, m_sessionTimer, m_watchdogTimer, m_reconnectTimer,
           m_portTimer, m_graphTimer, m_coilUiTimer, m_mvPollTimer;
};
