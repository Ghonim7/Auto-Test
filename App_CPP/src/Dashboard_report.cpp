// Dashboard — PDF report, CSV export, session log, and the automated
// self-test (--selftest) that drives the whole UI against the simulator.
#include "Dashboard.h"
#include "I18n.h"
#include "Paths.h"
#include "ScopeWidget.h"
#include "SerialLink.h"
#include "Theme.h"

#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPageSize>
#include <QPainter>
#include <QPrinter>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTextStream>
#include <QFileInfo>
#include <QRegularExpression>
#include <functional>
#include <memory>

using namespace Theme;

// ══════════════════════════════════════════════════════════════════════
//  PDF REPORT (A4)
// ══════════════════════════════════════════════════════════════════════
void Dashboard::savePdf(const QString& forcedPath)
{
    QString path = forcedPath;
    if (path.isEmpty()) {
        const QString def = QDir(Paths::desktopDir()).filePath(
            QString("Injector_Report_%1.pdf").arg(QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss")));
        path = QFileDialog::getSaveFileName(this, "Save PDF Report", def, "PDF Files (*.pdf)");
        if (path.isEmpty()) return;
    }

    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(path);
    printer.setPageSize(QPageSize(QPageSize::A4));
    printer.setPageMargins(QMarginsF(0, 0, 0, 0));

    QPainter p;
    if (!p.begin(&printer)) {
        if (forcedPath.isEmpty()) QMessageBox::critical(this, "PDF Error", "Cannot write to:\n" + path);
        return;
    }
    const QRectF page = printer.pageRect(QPrinter::DevicePixel);
    const double W = page.width(), H = page.height(), margin = W * 0.06;
    const double dpi = printer.resolution() > 0 ? printer.resolution() : 1200;
    const double pwPt = W / dpi * 72.0;
    auto pt = [&](double frac) { return std::max(5, int(std::lround(pwPt * frac * 1.5))); };
    auto font = [&](const char* fam, double frac, bool bold = false) {
        QFont f(fam); f.setPointSize(pt(frac)); f.setBold(bold); return f;
    };

    // header bar
    p.fillRect(QRectF(0, 0, W, H * 0.07), QColor(HEADER));
    p.setPen(QColor(GREEN));
    p.setFont(font("Arial", 0.018, true));
    p.drawText(QPointF(margin, H * 0.044), "INJECTOR PRO  —  Diesel Injection Test Report");
    p.setPen(QColor(TXT_SEC));
    p.setFont(font("Arial", 0.0095));
    const QString nowStr = QLocale(QLocale::English).toString(QDateTime::currentDateTime(), "dddd, dd MMMM yyyy  HH:mm");
    p.drawText(QPointF(W - margin - p.fontMetrics().horizontalAdvance(nowStr), H * 0.062), nowStr);

    auto hline = [&](double y) { p.setPen(QColor(BORDER2)); p.drawLine(QPointF(margin, y), QPointF(W - margin, y)); };
    auto section = [&](double x, double y, const QString& title, const QString& color) {
        p.setFont(font("Arial", 0.011, true)); p.setPen(QColor(color)); p.drawText(QPointF(x, y), title);
    };
    auto kv = [&](double x, double y, const QString& k, const QString& v, const QString& vc = "#1C1C1E") {
        p.setFont(font("Courier New", 0.0095, true)); p.setPen(QColor("#6E6E73")); p.drawText(QPointF(x, y), k);
        p.setFont(font("Courier New", 0.012)); p.setPen(QColor(vc)); p.drawText(QPointF(x + W * 0.135, y), v);
    };
    hline(H * 0.08);

    const double col1 = margin, col2 = W * 0.52, rowH = H * 0.030, y0 = H * 0.105;
    const QJsonObject& prof = m_activeProfile;
    auto orDash = [](const QString& s) { return s.trimmed().isEmpty() ? QString("—") : s; };
    section(col1, y0, "INJECTOR IDENTIFICATION", BLUE);
    kv(col1, y0 + rowH * 1, "INJECTOR ID", orDash(m_injIdEdit->text()), CYAN);
    kv(col1, y0 + rowH * 2, "BRAND", orDash(prof.value("brand").toString()));
    kv(col1, y0 + rowH * 3, "MODEL", orDash(prof.value("model").toString()));
    kv(col1, y0 + rowH * 4, "TYPE", orDash(prof.value("type").toString()));
    kv(col1, y0 + rowH * 5, "ENGINE", orDash(prof.value("engine").toString()));

    const qint64 el = m_sessionStart ? m_sessionStart->secsTo(QDateTime::currentDateTime()) : m_sessionElapsed;
    const QString dur = QString("%1:%2:%3").arg(el / 3600, 2, 10, QChar('0')).arg((el % 3600) / 60, 2, 10, QChar('0')).arg(el % 60, 2, 10, QChar('0'));
    section(col2, y0, "SESSION SUMMARY", AMBER);
    kv(col2, y0 + rowH * 1, "DURATION", dur);
    kv(col2, y0 + rowH * 2, "TEST MODE", m_activeMode, BLUE);
    kv(col2, y0 + rowH * 3, "SYSTEM", m_modeId == 1 ? "CamBox" : "Common Rail", BLUE);
    kv(col2, y0 + rowH * 4, "TOTAL PULSES", QLocale(QLocale::English).toString(m_totalPulses));
    kv(col2, y0 + rowH * 5, "PRESSURE", QString("peak %1  avg %2 BAR").arg(m_maxPressure, 0, 'f', 0).arg(avgPressure(), 0, 'f', 0), AMBER);
    kv(col2, y0 + rowH * 6, "RPM", QString("peak %1  avg %2").arg(m_maxRpm).arg(avgRpm()), PURPLE);

    const double yInfo = y0 + rowH * 7 + H * 0.005;
    hline(yInfo);

    // calibration results
    const double ytab = yInfo + H * 0.030;
    section(margin, ytab, "CALIBRATION RESULTS  —  DELIVERY SPEC", GREEN);
    const double usable = W - margin * 2;
    const QStringList cols = {"TEST MODE", "TARGET", "MIN", "MAX", "UNIT", "ACTUAL", "RESULT"};
    const double cfrac[] = {0.24, 0.12, 0.11, 0.11, 0.12, 0.13, 0.17};
    QVector<double> cx;
    double acc = margin;
    for (double fr : cfrac) { cx << acc; acc += usable * fr; }
    const double hdrY = ytab + H * 0.028;
    p.fillRect(QRectF(margin, hdrY - H * 0.018, usable, H * 0.024), QColor(HEADER));
    p.setFont(font("Arial", 0.0085, true));
    p.setPen(QColor(TXT_SEC));
    for (int i = 0; i < cols.size(); ++i) p.drawText(QPointF(cx[i] + W * 0.005, hdrY), cols[i]);

    auto cellTxt = [&](int r, int c) {
        const QTableWidgetItem* it = m_table->item(r, c);
        return it && !it->text().trimmed().isEmpty() ? it->text().trimmed() : QString("—");
    };
    const double rh = H * 0.030;
    double ry = hdrY + H * 0.006;
    int nPass = 0, nFail = 0;
    for (int r = 0; r < m_table->rowCount(); ++r) {
        ry += rh;
        if (r % 2 == 0) p.fillRect(QRectF(margin, ry - H * 0.020, usable, rh), QColor("#F2F2F7"));
        p.setFont(font("Courier New", 0.0105, true));
        p.setPen(QColor("#0A6B7A"));
        p.drawText(QPointF(cx[0] + W * 0.005, ry), MODE_DISPLAY.value(r));
        p.setFont(font("Courier New", 0.0105));
        p.setPen(QColor("#1C1C1E"));
        p.drawText(QPointF(cx[1] + W * 0.005, ry), cellTxt(r, C_TGT));
        p.drawText(QPointF(cx[2] + W * 0.005, ry), cellTxt(r, C_MIN));
        p.drawText(QPointF(cx[3] + W * 0.005, ry), cellTxt(r, C_MAX));
        p.drawText(QPointF(cx[4] + W * 0.005, ry), cellTxt(r, C_UNIT));
        const QString act = cellTxt(r, C_ACT);
        p.setPen(QColor(act == "—" ? "#8E8E93" : BLUE));
        p.drawText(QPointF(cx[5] + W * 0.005, ry), act);
        const QString st = m_table->item(r, C_STAT) ? m_table->item(r, C_STAT)->data(Qt::UserRole).toString() : QString();
        QString resT = "— not tested", resC = "#8E8E93";
        if (st == "PASS") { resT = "PASS"; resC = "#1E9E45"; ++nPass; }
        else if (st == "FAIL") { resT = "FAIL"; resC = RED; ++nFail; }
        p.setFont(font("Courier New", 0.0105, true));
        p.setPen(QColor(resC));
        p.drawText(QPointF(cx[6] + W * 0.005, ry), resT);
    }
    ry += rh * 1.2;
    const int tested = nPass + nFail;
    QString verdict = "NO MEASUREMENTS ENTERED", vc = "#8E8E93";
    if (tested > 0 && nFail == 0) { verdict = QString("OVERALL: PASS   (%1/%2 modes)").arg(nPass).arg(tested); vc = "#1E9E45"; }
    else if (nFail > 0) { verdict = QString("OVERALL: FAIL   (%1 of %2 modes out of spec)").arg(nFail).arg(tested); vc = RED; }
    p.setFont(font("Arial", 0.012, true));
    p.setPen(QColor(vc));
    p.drawText(QPointF(margin, ry), verdict);

    // waveform snapshots
    const double ywav = ry + H * 0.025;
    hline(ywav);
    section(margin, ywav + H * 0.028, "WAVEFORM SNAPSHOT", "#6E6E73");
    const double gw = (usable - W * 0.02) / 3.0, gy = ywav + H * 0.040, gh = H * 0.075;
    const QList<QPair<ScopeWidget*, QPair<QString, QString>>> graphs = {
        {m_scopeP, {"PRESSURE", G_AMBER}}, {m_scopeI, {"INJECTION", G_GREEN}}, {m_scopeC, {"CAM", G_BLUE}}};
    p.setFont(font("Arial", 0.008, true));
    for (int i = 0; i < graphs.size(); ++i) {
        const double gx = margin + i * (gw + W * 0.01);
        const QPixmap pm = graphs[i].first->grab().scaled(int(gw), int(gh), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        p.drawPixmap(QPointF(gx, gy), pm);
        p.setPen(QColor(BORDER2));
        p.drawRect(QRectF(gx, gy, gw, gh));
        p.setPen(QColor(graphs[i].second.second));
        p.drawText(QPointF(gx, gy + gh + H * 0.020), graphs[i].second.first);
    }

    // signature
    const double ysig = gy + gh + H * 0.06;
    p.setPen(QColor(BORDER2));
    p.drawLine(QPointF(margin, ysig), QPointF(margin + W * 0.30, ysig));
    p.drawLine(QPointF(W - margin - W * 0.30, ysig), QPointF(W - margin, ysig));
    p.setFont(font("Arial", 0.0085));
    p.setPen(QColor("#6E6E73"));
    p.drawText(QPointF(margin, ysig + H * 0.018), "Technician signature");
    p.drawText(QPointF(W - margin - W * 0.30, ysig + H * 0.018), "Date / Stamp");

    p.setFont(font("Arial", 0.009));
    p.drawText(QPointF(margin, H * 0.97), "INJECTOR PRO  ·  Diesel Injection Test System");
    p.drawText(QPointF(W - margin - W * 0.1, H * 0.97), "Page 1 / 1");
    p.end();

    commLog("PDF report saved: " + path, GREEN);
    if (forcedPath.isEmpty()) QMessageBox::information(this, "Report Saved", "PDF report saved to:\n" + path);
}

// ══════════════════════════════════════════════════════════════════════
//  CSV EXPORT
// ══════════════════════════════════════════════════════════════════════
static QString csvEsc(QString s)
{
    if (s.contains(',') || s.contains('"') || s.contains('\n')) { s.replace("\"", "\"\""); s = "\"" + s + "\""; }
    return s;
}

void Dashboard::exportCsv(const QString& forcedPath)
{
    const QString ts = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
    QString inj = m_injIdEdit->text().trimmed();
    if (inj.isEmpty()) inj = "unknown";
    QString path = forcedPath;
    if (path.isEmpty()) {
        QString safeInj = inj;
        safeInj.replace(QRegularExpression(R"([\\/:*?"<>|])"), "_");
        const QString def = QDir(Paths::desktopDir()).filePath(QString("INJ_%1_%2.csv").arg(safeInj, ts));
        path = QFileDialog::getSaveFileName(this, "Export CSV", def, "CSV Files (*.csv)");
        if (path.isEmpty()) return;
    }
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (forcedPath.isEmpty()) QMessageBox::critical(this, "Export Error", f.errorString());
        return;
    }
    QTextStream w(&f);
    w.setEncoding(QStringConverter::Utf8);
    w.setGenerateByteOrderMark(true);   // Excel opens UTF-8 (µ, °, Arabic) correctly
    auto row = [&](const QStringList& cells) {
        QStringList out;
        for (const QString& c : cells) out << csvEsc(c);
        w << out.join(',') << "\n";
    };
    const double minP = m_minPressure.value_or(0.0);
    row({"INJECTOR PRO — Test Session Export"});
    row({"Timestamp", ts});
    row({"Injector ID", inj});
    row({"Brand", m_activeProfile.value("brand").toString("—")});
    row({"Model", m_activeProfile.value("model").toString("—")});
    row({"Preset", m_presetCombo->currentText()});
    row({"Mode", m_modeId == 1 ? "CamBox" : "Common Rail"});
    row({"Test Mode", m_activeMode});
    row({"Pulse Width µs", QString::number(m_pwSp->value())});
    row({"Frequency Hz", QString::number(m_frSp->value())});
    row({"Delay Angle °", QString::number(m_anSp->value())});
    row({"Total Pulses", QString::number(m_totalPulses)});
    row({"Session s", QString::number(m_sessionStart ? m_sessionStart->secsTo(QDateTime::currentDateTime()) : m_sessionElapsed)});
    row({"Avg PKT/s", QString::number(m_pktRate)});
    row({});
    row({"Session Statistics", "Min", "Avg", "Max", "Unit"});
    row({"Pressure", QString::number(minP, 'f', 1), QString::number(avgPressure(), 'f', 1), QString::number(m_maxPressure, 'f', 1), "BAR"});
    row({"RPM", "—", QString::number(avgRpm()), QString::number(m_maxRpm), "RPM"});
    row({});
    row({"Live Reading (at export)", "Value", "Unit"});
    row({"Pressure", QString::number(m_snapP, 'f', 1), "BAR"});
    row({"RPM", QString::number(m_snapR), "RPM"});
    row({"Inj Rate", QString::number(m_snapI, 'f', 1), "inj/s"});
    row({});
    row({"Calibration", "RPM", "Rail bar", "PW µs", "Time s", "Target", "Min", "Max", "Unit", "Actual", "Result"});
    for (int r = 0; r < m_table->rowCount(); ++r) {
        QStringList cells{MODE_DISPLAY.value(r)};
        for (int c = C_RPM; c <= C_ACT; ++c) cells << (m_table->item(r, c) ? m_table->item(r, c)->text() : QString());
        const QString st = m_table->item(r, C_STAT) ? m_table->item(r, C_STAT)->data(Qt::UserRole).toString() : QString();
        cells << (st.isEmpty() ? "—" : st);
        row(cells);
    }
    f.close();
    commLog("CSV exported: " + path, CYAN);
    if (forcedPath.isEmpty()) QMessageBox::information(this, "Export CSV", "Saved:\n" + path);
}

// ══════════════════════════════════════════════════════════════════════
//  SESSION LOG
// ══════════════════════════════════════════════════════════════════════
void Dashboard::logSession()
{
    if (m_selfTest) return;
    QMap<QString, QString> row;
    row["timestamp"]        = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
    row["injector_id"]      = m_injIdEdit->text().trimmed().isEmpty() ? "—" : m_injIdEdit->text().trimmed();
    row["brand"]            = m_activeProfile.value("brand").toString("—");
    row["model"]            = m_activeProfile.value("model").toString("—");
    row["mode"]             = m_activeMode;
    row["pulse_us"]         = QString::number(m_pwSp->value());
    row["freq_hz"]          = QString::number(m_frSp->value());
    row["delay_deg"]        = QString::number(m_anSp->value());
    row["duration_s"]       = QString::number(m_sessionElapsed);
    row["total_pulses"]     = QString::number(m_totalPulses);
    row["max_pressure_bar"] = QString::number(m_maxPressure, 'f', 1);
    row["avg_pkt_s"]        = QString::number(m_pktRate);
    if (!m_sessionLog.log(row)) commLog("⚠  Session log write failed: " + m_sessionLog.path(), AMBER);
}

// ══════════════════════════════════════════════════════════════════════
//  SELF-TEST  (Auto Test.exe --selftest <outdir>)
// ══════════════════════════════════════════════════════════════════════
void Dashboard::runSelfTest(const QString& outDir)
{
    QDir().mkpath(outDir);
    m_selfTest = true;
    auto results = std::make_shared<QStringList>();
    auto fails = std::make_shared<int>(0);
    auto check = [results, fails](bool ok, const QString& what) {
        *results << QString("%1  %2").arg(ok ? "PASS" : "FAIL", what);
        if (!ok) ++*fails;
    };
    auto shot = [this, outDir](const QString& name) {
        grab().save(QDir(outDir).filePath(name + ".png"));
    };
    struct Step { int delayMs; std::function<void()> fn; };
    auto steps = std::make_shared<QList<Step>>();

    steps->append({300, [=] {
        const int i = m_portCombo->findData(SerialLink::SIM_PORT);
        check(i >= 0, "SIMULATOR entry present in PORT list");
        m_portCombo->setCurrentIndex(i);
        toggleConn();
        check(m_link->isOpen(), "connect to simulator");
    }});
    steps->append({1800, [=] {
        check(m_haveData, "telemetry received");
        check(m_pktRate >= 60, QString("packet rate %1/s (>=60)").arg(m_pktRate));
        check(m_coils[0].on, "Common Rail: metering valve auto-primed (ENABLED)");
        check(m_mvFault.has_value() && !*m_mvFault, "MV status reported OK (no fault)");
        m_mvDuty->setValue(15);   // drive the valve → rail pressure rises
    }});
    steps->append({2500, [=] {
        check(m_snapP > 300.0 && m_snapP < 1200.0, QString("rail pressure follows duty 15% → %1 bar").arg(m_snapP, 0, 'f', 0));
        // load an injector profile
        if (m_brandCombo->count() > 1) m_brandCombo->setCurrentIndex(1);
        if (m_modelCombo->count() > 1) m_modelCombo->setCurrentIndex(1);
        check(!m_activeProfile.isEmpty(), "injector profile loaded: " + m_activeProfile.value("model").toString());
        check(m_table->rowCount() == 5, "calibration table has 5 rows (incl. Leak Test)");
        check(m_table->item(0, C_MAX) && m_table->item(0, C_MAX)->text() != "—", "table filled from profile");
        // enter measurements: Idle in spec, Medium out of spec
        const double idleTgt = m_table->item(0, C_TGT)->text().toDouble();
        m_table->item(0, C_ACT)->setText(QString::number(idleTgt));
        m_table->item(1, C_ACT)->setText("999");
        check(m_table->item(0, C_STAT)->data(Qt::UserRole).toString() == "PASS", "Idle actual = target → PASS");
        check(m_table->item(1, C_STAT)->data(Qt::UserRole).toString() == "FAIL", "Medium actual 999 → FAIL");
        m_injIdEdit->setText("SELFTEST-0445110");
        onStart();
    }});
    steps->append({2000, [=] {
        check(m_sessionStart.has_value(), "session running after START");
        shot("01_common_rail_dark");
        onStop();
        check(!m_sessionStart.has_value(), "session stopped after STOP");
        // switch to CamBox
        onMode(1);
        check(m_coils[1].on && !m_coils[2].on, "CamBox: COIL 2 ON, COIL 3 OFF");
        check(m_table->item(0, C_MAX)->text() != "—", "table kept after mode switch");
        onStart();
    }});
    steps->append({2500, [=] {
        check(m_table->item(0, C_MAX)->text() != "—", "table kept while CamBox runs");
        check(m_table->item(0, C_STAT)->data(Qt::UserRole).toString() == "PASS", "entered results kept");
        check(m_snapR > 500, QString("CamBox RPM measured: %1").arg(m_snapR));
        check(m_totalPulses > 20, QString("injection pulses counted: %1").arg(m_totalPulses));
        check(m_injRate > 5, QString("injection rate %1 inj/s").arg(m_injRate, 0, 'f', 1));
        // per-coil runner on coil 3
        m_coils[2].freq->setValue(20);
        m_coilRunTime->setValue(1);
        m_coils[2].run->setChecked(true);
    }});
    steps->append({600, [=] {
        check(m_coils[2].running && m_coils[2].pcount > 3, QString("coil 3 RUN pulses %1").arg(m_coils[2].pcount));
    }});
    steps->append({1500, [=] {
        check(!m_coils[2].running, "coil 3 RUN auto-stopped after RUN TIME");
        shot("02_cambox_dark");
        onStop();
        savePdf(QDir(outDir).filePath("report.pdf"));
        exportCsv(QDir(outDir).filePath("export.csv"));
        check(QFileInfo(QDir(outDir).filePath("report.pdf")).size() > 10000, "PDF report written");
        check(QFileInfo(QDir(outDir).filePath("export.csv")).size() > 300, "CSV export written");
        toggleTheme();
    }});
    steps->append({400, [=] {
        shot("03_light_mode");
        toggleLanguage();
    }});
    steps->append({400, [=] {
        check(m_connBtn->text() == I18n::t("DISCONNECT") && I18n::isArabic(), "Arabic UI applied");
        shot("04_arabic_light");
        toggleLanguage();
        toggleTheme();
        check(m_connBtn->text() == "DISCONNECT", "back to English");
        m_logBtn->setChecked(true);
    }});
    steps->append({300, [=] {
        shot("05_comm_log");
        m_leftInner->grab().save(QDir(outDir).filePath("06_left_panel.png"));
        m_link->close();
        check(!m_link->isOpen(), "disconnect");
        QFile f(QDir(outDir).filePath("selftest.txt"));
        if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream ts(&f);
            ts.setEncoding(QStringConverter::Utf8);
            ts << results->join("\n") << "\n" << QString("\n%1 checks, %2 failed\n").arg(results->size()).arg(*fails);
        }
        qApp->exit(*fails == 0 ? 0 : 1);
    }});

    // run the steps one after another
    auto runner = std::make_shared<std::function<void(int)>>();
    *runner = [steps, runner](int i) {
        if (i >= steps->size()) return;
        QTimer::singleShot((*steps)[i].delayMs, [steps, runner, i] {
            (*steps)[i].fn();
            (*runner)(i + 1);
        });
    };
    (*runner)(0);
}
