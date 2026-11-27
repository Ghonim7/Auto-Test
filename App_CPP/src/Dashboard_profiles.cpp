// Dashboard — injector profile database, calibration presets, calibration
// table (PASS / FAIL), cylinder gauges and the developer-PIN dialogs.
#include "Dashboard.h"
#include "CylinderGauge.h"
#include "I18n.h"
#include "SerialLink.h"
#include "Theme.h"

#include <QComboBox>
#include <QCryptographicHash>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QInputDialog>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QSlider>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

using namespace Theme;
using I18n::t;

// SHA-256 of the developer PIN (the Python source kept the PIN in plain text).
static const char* DEV_PIN_SHA256 = "2c2c9c0554c811d1ffee8a21087f91fcc2a8385d042743453da07af1d12196bc";

static QString keyForDisplay(const QString& d) { return d == "VE" ? QString("CamBox") : d; }

static QString numText(const QJsonValue& v)
{
    if (v.isNull() || v.isUndefined()) return "—";
    if (v.isDouble()) {
        const double d = v.toDouble();
        return (d == std::floor(d) && std::abs(d) < 1e9) ? QString::number(qint64(d)) : QString::number(d, 'g', 6);
    }
    const QString s = v.toString().trimmed();
    return s.isEmpty() ? "—" : s;
}

static std::optional<double> cellNum(const QTableWidgetItem* it)
{
    if (!it) return std::nullopt;
    QString s = it->text().trimmed();
    s.replace(',', '.');
    if (s.isEmpty() || s == "—") return std::nullopt;
    bool ok = false;
    const double v = s.toDouble(&ok);
    return ok ? std::optional<double>(v) : std::nullopt;
}

// ══════════════════════════════════════════════════════════════════════
//  BRAND / MODEL / TEST MODE
// ══════════════════════════════════════════════════════════════════════
void Dashboard::refreshBrandCombo(const QString& select)
{
    const QString q = m_searchEdit ? m_searchEdit->text().trimmed().toLower() : QString();
    QSignalBlocker b(m_brandCombo);
    m_brandCombo->clear();
    m_brandCombo->addItem(t("— Select Brand —"), QString());
    for (const QString& brand : m_db.brands()) {
        bool match = q.isEmpty() || brand.toLower().contains(q);
        if (!match)
            for (const QJsonObject& p : m_db.byBrand(brand))
                if (p.value("model").toString().toLower().contains(q)) { match = true; break; }
        if (match) m_brandCombo->addItem(brand, brand);
    }
    int idx = 0;
    if (!select.isEmpty()) idx = std::max(0, m_brandCombo->findData(select));
    else if (!q.isEmpty() && m_brandCombo->count() == 2) idx = 1;   // auto-select single match
    m_brandCombo->setCurrentIndex(idx);
    b.unblock();
    onBrandChange(idx);
}

void Dashboard::onSearchChanged(const QString&) { refreshBrandCombo(); }

void Dashboard::onBrandChange(int idx)
{
    const QString brand = m_brandCombo->itemData(idx).toString();
    const QString q = m_searchEdit ? m_searchEdit->text().trimmed().toLower() : QString();
    {
        QSignalBlocker b(m_modelCombo);
        m_modelCombo->clear();
        m_modelCombo->addItem(t("— Select Model —"), QString());
        if (!brand.isEmpty())
            for (const QJsonObject& p : m_db.byBrand(brand)) {
                const QString model = p.value("model").toString();
                // when the brand itself didn't match the search, show only matching models
                if (!q.isEmpty() && !brand.toLower().contains(q) && !model.toLower().contains(q)) continue;
                m_modelCombo->addItem(model, p.value("id").toString());
            }
    }
    m_activeProfile = {};
    m_safety.clear();
    m_profileInfo->setText(brand.isEmpty() ? t("No profile loaded") : t("Select a model to load profile"));
    m_safetyLbl->clear();
}

void Dashboard::onModelChange(int idx)
{
    const QString pid = m_modelCombo->itemData(idx).toString();
    if (pid.isEmpty()) return;
    const QJsonObject profile = m_db.byId(pid);
    if (profile.isEmpty()) return;
    m_activeProfile = profile;
    m_safety.setProfile(profile);
    const QJsonObject s = profile.value("safety").toObject();
    m_profileInfo->setText(QString("%1  |  %2\nMax: %3 µs  %4 Hz  %5 RPM")
                               .arg(profile.value("type").toString(), profile.value("engine").toString(),
                                    numText(s.value("max_pulse_us")), numText(s.value("max_freq_hz")),
                                    numText(s.value("max_rpm"))));
    m_safetyLbl->setText(QString("⚠  Limits: PW≤%1 µs  Freq≤%2 Hz").arg(m_safety.maxPulse()).arg(m_safety.maxFreq()));
    populateCalibTable(profile);
    m_tableSourceDb = pid;
    m_tableSourcePreset.clear();
    { QSignalBlocker b(m_presetCombo); m_presetCombo->setCurrentIndex(std::max(0, m_presetCombo->findData("db:" + pid))); }
    const QString mode = m_testModeCombo->currentData().toString();
    if (mode == "VE") onCamboxProfileChange(m_camboxCombo->currentIndex());
    else loadModeParams(mode);
    commLog(QString("LOADED injector: %1 — %2").arg(profile.value("brand").toString(), profile.value("model").toString()), BLUE);
}

void Dashboard::onTestModeChange(int)
{
    // item data holds the stable English key (the Python version translated
    // the visible text back and broke this lookup in Arabic mode)
    const QString mode = m_testModeCombo->currentData().toString();
    m_activeMode = mode;
    const bool isCb = (mode == "VE");
    m_camboxCombo->setVisible(isCb);
    m_camboxLbl->setVisible(isCb);
    if (isCb) onCamboxProfileChange(m_camboxCombo->currentIndex());
    else if (!m_activeProfile.isEmpty()) loadModeParams(mode);
}

void Dashboard::onCamboxProfileChange(int idx)
{
    const QString name = m_camboxCombo->itemData(idx).toString();
    const QJsonObject params = m_db.camboxProfiles().value(name).toObject();
    if (params.isEmpty()) return;
    applyParams(params, "CamBox — " + name);
}

void Dashboard::loadModeParams(const QString& mode)
{
    if (m_activeProfile.isEmpty()) return;
    const QJsonObject params = m_activeProfile.value("modes").toObject().value(keyForDisplay(mode)).toObject();
    if (params.isEmpty()) return;
    applyParams(params, QString("%1  —  %2").arg(m_activeProfile.value("model").toString(), t(mode)));
}

void Dashboard::applyParams(const QJsonObject& params, const QString& label)
{
    const auto pw  = m_safety.pulse(params.value("pulse_us").toInt(200));
    const auto fr  = m_safety.freq(params.value("freq_hz").toInt(2));
    const auto an  = m_safety.delay(params.value("delay_deg").toInt(0));
    const int  dur = params.value("duration_s").toInt(0);
    const int  rpm = params.value("rpm").toInt(0);

    for (auto [sp, sl, v] : {std::tuple{m_pwSp, m_pwSl, pw.value}, std::tuple{m_frSp, m_frSl, fr.value},
                             std::tuple{m_anSp, m_anSl, an.value}}) {
        QSignalBlocker b1(sp), b2(sl);
        sp->setValue(v);
        sl->setValue(v);
    }
    if (dur > 0) { m_autoStopSp->setValue(dur); m_autoStopSecs = dur; }
    if (rpm > 0) {
        m_rpmTargetLbl->setText(QString("%1: %2").arg(t("Target RPM")).arg(rpm));
        m_rpmTargetLbl->setStyleSheet(QString("color:%1; font-size:10px; font-family:monospace; padding:1px 0;").arg(PURPLE));
    } else {
        m_rpmTargetLbl->setText(QString("%1: %2").arg(t("Target RPM"), t("LEAK TEST (no injection)")));
        m_rpmTargetLbl->setStyleSheet(QString("color:%1; font-size:10px; font-family:monospace; padding:1px 0;").arg(AMBER));
    }
    for (const auto& r : {pw, fr, an}) if (!r.msg.isEmpty()) commLog("⚠  " + r.msg, AMBER);
    m_profileInfo->setText(QString("%1\nPW %2 µs  |  %3 Hz  |  %4°  |  %5 s")
                               .arg(label).arg(pw.value).arg(fr.value).arg(an.value).arg(dur));
    // Keep the board in step with what the screen shows (the Python version
    // only updated the spin boxes; the ESP32 kept the old values until START).
    if (m_link->isOpen()) {
        sendValidated(QString("w%1").arg(pw.value));
        sendValidated(QString("f%1").arg(fr.value));
        sendValidated(QString("a%1").arg(an.value));
    }
}

// ══════════════════════════════════════════════════════════════════════
//  DEVELOPER PIN
// ══════════════════════════════════════════════════════════════════════
bool Dashboard::verifyDevPin()
{
    bool ok = false;
    const QString pin = QInputDialog::getText(this, "🔒  Developer Access", "Enter developer PIN:",
                                              QLineEdit::Password, {}, &ok);
    if (!ok) return false;
    const QByteArray h = QCryptographicHash::hash(pin.toUtf8(), QCryptographicHash::Sha256).toHex();
    if (h == DEV_PIN_SHA256) return true;
    QMessageBox::warning(this, "Access Denied", "❌  Incorrect PIN.");
    return false;
}

// ══════════════════════════════════════════════════════════════════════
//  ADD / EDIT / DELETE PROFILE
// ══════════════════════════════════════════════════════════════════════
void Dashboard::onAddProfile()
{
    if (!verifyDevPin()) return;
    QDialog dlg(this);
    dlg.setWindowTitle("Add Injector Profile");
    dlg.setMinimumWidth(360);
    auto* form = new QFormLayout(&dlg);
    form->setSpacing(8);
    form->setContentsMargins(16, 16, 16, 16);
    auto field = [](const QString& ph) { auto* e = new QLineEdit; e->setPlaceholderText(ph); return e; };
    auto* fBrand = field("e.g. Bosch / EUI Iveco");
    auto* fModel = field("e.g. CRI 2.0 TDI");
    auto* fType  = field("e.g. Common Rail Solenoid");
    auto* fEng   = field("e.g. 2.0 TDI");
    auto* fPw    = field("e.g. 800");
    auto* fHz    = field("e.g. 15");
    form->addRow("Brand", fBrand);
    form->addRow("Model", fModel);
    form->addRow("Type", fType);
    form->addRow("Engine", fEng);
    form->addRow("Max PW (µs)", fPw);
    form->addRow("Max Hz", fHz);
    auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(btns);
    if (dlg.exec() != QDialog::Accepted) return;

    const QString brand = fBrand->text().trimmed(), model = fModel->text().trimmed();
    if (brand.isEmpty() || model.isEmpty()) {
        QMessageBox::warning(this, "Add Profile", "Brand and Model are required.");
        return;
    }
    QString pid = brand.toUpper().replace(' ', '_') + "_" + model.toUpper().replace(' ', '_').left(20);
    // the Python version allowed duplicate ids, which made edits hit the wrong profile
    if (!m_db.byId(pid).isEmpty()) {
        int n = 2;
        while (!m_db.byId(QString("%1_%2").arg(pid).arg(n)).isEmpty()) ++n;
        pid = QString("%1_%2").arg(pid).arg(n);
    }
    bool okPw = false, okHz = false;
    int maxPw = fPw->text().trimmed().toInt(&okPw);
    int maxHz = fHz->text().trimmed().toInt(&okHz);
    if (!okPw) maxPw = 800;
    if (!okHz) maxHz = 15;

    auto mode = [](int rail, int pw, int hz, int dur, int delay, int rpm, double vmax, const char* unit) {
        return QJsonObject{{"rail_bar", rail}, {"pulse_us", pw}, {"freq_hz", hz}, {"duration_s", dur},
                           {"delay_deg", delay}, {"rpm", rpm}, {"vol_min", 0.0}, {"vol_target", 0.0},
                           {"vol_max", vmax}, {"vol_unit", unit}};
    };
    const QJsonObject p{
        {"id", pid}, {"brand", brand}, {"model", model},
        {"type", fType->text().trimmed().isEmpty() ? QString("Common Rail Solenoid") : fType->text().trimmed()},
        {"engine", fEng->text().trimmed()}, {"notes", ""},
        {"safety", QJsonObject{{"max_pulse_us", maxPw}, {"max_freq_hz", maxHz}, {"max_rpm", 4000}}},
        {"modes", QJsonObject{
            {"Idle",      mode(250, 200, 2, 60, 0, 800, 5.0, "ml/1000")},
            {"Medium",    mode(750, 350, 5, 60, 0, 1500, 15.0, "ml/1000")},
            {"Full Load", mode(1350, 500, 10, 60, 0, 3000, 25.0, "ml/1000")},
            {"Leak Test", mode(100, 200, 1, 30, 0, 0, 2.0, "ml/min")},
            {"CamBox",    mode(750, 350, 5, 120, 5, 1500, 15.0, "ml/1000")}}}};
    m_db.addProfile(p);
    refreshBrandCombo(brand);
    refreshPresetCombo();
    QMessageBox::information(this, "Add Profile",
                             QString("✓  %1  —  %2\nProfile added. Right-click the model to edit its spec values.").arg(brand, model));
}

void Dashboard::modelContextMenu(const QPoint& pos)
{
    const QString pid = m_modelCombo->currentData().toString();
    if (pid.isEmpty()) return;
    QMenu menu(this);
    QAction* editAct = menu.addAction("✏  Edit profile values");
    menu.addSeparator();
    QAction* delAct = menu.addAction("🗑  Delete profile");
    QAction* a = menu.exec(m_modelCombo->mapToGlobal(pos));
    if (a == editAct) {
        if (verifyDevPin()) editProfileDialog(pid);
    } else if (a == delAct) {
        if (!verifyDevPin()) return;
        const QJsonObject p = m_db.byId(pid);
        if (p.isEmpty()) return;
        if (QMessageBox::question(this, "Delete Profile",
                                  QString("Delete  %1 — %2 ?").arg(p.value("brand").toString(), p.value("model").toString()))
            == QMessageBox::Yes) {
            m_db.deleteProfile(pid);
            if (m_tableSourceDb == pid) { m_tableSourceDb.clear(); populateCalibTable({}); }
            refreshBrandCombo();
            refreshPresetCombo();
        }
    }
}

void Dashboard::editProfileDialog(const QString& pid)
{
    const QJsonObject profile = m_db.byId(pid);
    if (profile.isEmpty()) return;
    QDialog dlg(this);
    dlg.setWindowTitle(QString("Edit  %1 — %2").arg(profile.value("brand").toString(), profile.value("model").toString()));
    dlg.setMinimumSize(480, 540);
    auto fld = [](const QJsonValue& v) {
        return new QLineEdit(v.isUndefined() || v.isNull() ? QString() : numText(v) == "—" ? QString() : numText(v));
    };
    auto* tabs = new QTabWidget;
    auto* infoW = new QWidget;
    auto* infoF = new QFormLayout(infoW);
    infoF->setSpacing(6);
    const QJsonObject s = profile.value("safety").toObject();
    auto* fBrand = new QLineEdit(profile.value("brand").toString());
    auto* fModel = new QLineEdit(profile.value("model").toString());
    auto* fType  = new QLineEdit(profile.value("type").toString());
    auto* fEng   = new QLineEdit(profile.value("engine").toString());
    auto* fMaxPw = fld(s.value("max_pulse_us"));
    auto* fMaxHz = fld(s.value("max_freq_hz"));
    auto* fMaxRpm = fld(s.value("max_rpm"));
    infoF->addRow("Brand", fBrand);
    infoF->addRow("Model", fModel);
    infoF->addRow("Type", fType);
    infoF->addRow("Engine", fEng);
    infoF->addRow("Max PW (µs)", fMaxPw);
    infoF->addRow("Max Hz", fMaxHz);
    infoF->addRow("Max RPM", fMaxRpm);
    tabs->addTab(infoW, "INFO");

    struct F { const char* key; const char* label; bool isInt; };
    static const F fields[] = {{"rpm", "RPM", true}, {"pulse_us", "PW (µs)", true}, {"freq_hz", "Hz", true},
                               {"duration_s", "Time (s)", true}, {"delay_deg", "Delay (°)", true},
                               {"rail_bar", "Rail BAR", true}, {"vol_target", "Target ml", false},
                               {"vol_min", "Min ml", false}, {"vol_max", "Max ml", false}};
    QMap<QString, QMap<QString, QLineEdit*>> modeFields;
    const QJsonObject modes = profile.value("modes").toObject();
    for (int i = 0; i < MODE_KEYS.size(); ++i) {
        const QJsonObject mp = modes.value(MODE_KEYS[i]).toObject();
        auto* w = new QWidget;
        auto* f = new QFormLayout(w);
        f->setSpacing(6);
        for (const F& fd : fields) {
            auto* e = fld(mp.value(fd.key));
            f->addRow(fd.label, e);
            modeFields[MODE_KEYS[i]][fd.key] = e;
        }
        auto* unit = new QLineEdit(mp.value("vol_unit").toString(MODE_KEYS[i] == "Leak Test" ? "ml/min" : "ml/1000"));
        f->addRow("Unit", unit);
        modeFields[MODE_KEYS[i]]["vol_unit"] = unit;
        tabs->addTab(w, MODE_DISPLAY[i]);
    }
    auto* v = new QVBoxLayout(&dlg);
    v->addWidget(tabs);
    auto* btns = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    v->addWidget(btns);
    if (dlg.exec() != QDialog::Accepted) return;

    auto num = [](QLineEdit* e, const QJsonValue& def) -> QJsonValue {
        bool ok = false;
        const double d = e->text().trimmed().replace(',', '.').toDouble(&ok);
        return ok ? QJsonValue(d) : def;
    };
    QJsonObject upd = profile;
    upd["brand"]  = fBrand->text().trimmed().isEmpty() ? profile.value("brand") : QJsonValue(fBrand->text().trimmed());
    upd["model"]  = fModel->text().trimmed().isEmpty() ? profile.value("model") : QJsonValue(fModel->text().trimmed());
    upd["type"]   = fType->text().trimmed();
    upd["engine"] = fEng->text().trimmed();
    upd["safety"] = QJsonObject{{"max_pulse_us", num(fMaxPw, s.value("max_pulse_us").toInt(800)).toInt()},
                                {"max_freq_hz",  num(fMaxHz, s.value("max_freq_hz").toInt(15)).toInt()},
                                {"max_rpm",      num(fMaxRpm, s.value("max_rpm").toInt(4000)).toInt()}};
    QJsonObject newModes = modes;
    for (const QString& mk : MODE_KEYS) {
        QJsonObject mp = newModes.value(mk).toObject();
        for (const F& fd : fields) {
            const QJsonValue nv = num(modeFields[mk][fd.key], mp.value(fd.key));
            if (nv.isUndefined() || nv.isNull()) continue;
            mp[fd.key] = fd.isInt ? QJsonValue(int(std::lround(nv.toDouble()))) : nv;
        }
        const QString unit = modeFields[mk]["vol_unit"]->text().trimmed();
        if (!unit.isEmpty()) mp["vol_unit"] = unit;
        newModes[mk] = mp;
    }
    upd["modes"] = newModes;
    m_db.updateProfile(pid, upd);
    refreshBrandCombo(upd.value("brand").toString());
    const int mi = m_modelCombo->findData(pid);
    if (mi > 0) m_modelCombo->setCurrentIndex(mi);
    refreshPresetCombo();
    QMessageBox::information(this, "Edit Profile", "✓  Changes saved.");
}

// ══════════════════════════════════════════════════════════════════════
//  PRESETS (calibration table toolbar)
// ══════════════════════════════════════════════════════════════════════
void Dashboard::refreshPresetCombo()
{
    const QString cur = m_presetCombo->currentData().toString();
    QSignalBlocker b(m_presetCombo);
    m_presetCombo->clear();
    m_presetCombo->addItem(t("— pick a preset —"), QString());
    const QStringList names = m_presets.names();
    for (const QString& n : names) m_presetCombo->addItem(n, "preset:" + n);
    // every bundled injector profile too, so the picker is complete at start-up
    for (const auto& v : m_db.profiles()) {
        const QJsonObject p = v.toObject();
        QString name = QString("%1 — %2").arg(p.value("brand").toString(), p.value("model").toString());
        if (!names.contains(name)) m_presetCombo->addItem(name, "db:" + p.value("id").toString());
    }
    m_presetCombo->setCurrentIndex(std::max(0, m_presetCombo->findData(cur)));
}

void Dashboard::onPresetPick(int idx)
{
    const QString data = m_presetCombo->itemData(idx).toString();
    if (data.isEmpty()) return;
    if (data.startsWith("db:")) {
        const QString pid = data.mid(3);
        const QJsonObject p = m_db.byId(pid);
        if (p.isEmpty()) return;
        populateCalibTable(p);
        m_tableSourceDb = pid;
        m_tableSourcePreset.clear();
        commLog("LOADED injector: " + m_presetCombo->currentText(), BLUE);
        return;
    }
    const QString name = data.mid(7);
    const QJsonObject preset = m_presets.byName(name);
    if (preset.isEmpty()) return;
    QJsonObject modes;
    for (const QString& mk : MODE_KEYS) {
        const QJsonObject src = preset.value("modes").toObject().value(mk).toObject();
        // older presets stored the RPM column in freq_hz (the Python table
        // conflated the two); prefer an explicit rpm field when present
        const QJsonValue rpm = src.contains("rpm") ? src.value("rpm") : src.value("freq_hz");
        modes[mk] = QJsonObject{{"rpm", rpm}, {"rail_bar", src.value("pressure_bar")},
                                {"pulse_us", src.value("pulse_us")}, {"duration_s", src.value("duration_s")},
                                {"vol_target", src.value("vol_target")}, {"vol_min", src.value("vol_min")},
                                {"vol_max", src.value("vol_max")},
                                {"vol_unit", mk == "Leak Test" ? "ml/min" : "ml/1000"}};
    }
    populateCalibTable(QJsonObject{{"modes", modes}});
    m_tableSourcePreset = name;
    m_tableSourceDb.clear();
    commLog("LOADED preset: " + name, BLUE);
}

QJsonObject Dashboard::tableAsPresetModes() const
{
    const QJsonObject cur = m_tableSourcePreset.isEmpty() ? QJsonObject() : m_presets.byName(m_tableSourcePreset);
    auto num = [](const QTableWidgetItem* it) -> QJsonValue {
        const auto v = cellNum(it);
        return v ? QJsonValue(*v) : QJsonValue(QJsonValue::Null);
    };
    QJsonObject modes;
    for (int r = 0; r < m_table->rowCount(); ++r) {
        const QString key = keyForDisplay(m_table->item(r, C_MODE)->data(Qt::UserRole).toString());
        const QJsonObject ex = cur.value("modes").toObject().value(key).toObject();
        QJsonObject m = ex;   // keep every extra field the preset carried
        m["rpm"]          = num(m_table->item(r, C_RPM));
        m["pressure_bar"] = num(m_table->item(r, C_RAIL));
        m["pulse_us"]     = num(m_table->item(r, C_PW));
        m["duration_s"]   = num(m_table->item(r, C_TIME));
        m["vol_target"]   = num(m_table->item(r, C_TGT));
        m["vol_min"]      = num(m_table->item(r, C_MIN));
        m["vol_max"]      = num(m_table->item(r, C_MAX));
        for (const char* k : {"freq_hz", "return_min", "return_max", "leak_limit_bar"})
            if (!m.contains(k)) m[k] = QJsonValue(QJsonValue::Null);
        modes[key] = m;
    }
    return modes;
}

void Dashboard::onPresetSaveAs()
{
    bool ok = false;
    const QString name = QInputDialog::getText(this, "Save Preset", "Injector model name:", QLineEdit::Normal, {}, &ok).trimmed();
    if (!ok || name.isEmpty()) return;
    if (!m_presets.byName(name).isEmpty() &&
        QMessageBox::question(this, "Overwrite?", QString("A preset named '%1' already exists. Overwrite?").arg(name)) != QMessageBox::Yes)
        return;
    m_presets.upsert(name, tableAsPresetModes());
    m_tableSourcePreset = name;
    m_tableSourceDb.clear();
    refreshPresetCombo();
    { QSignalBlocker b(m_presetCombo); m_presetCombo->setCurrentIndex(std::max(0, m_presetCombo->findData("preset:" + name))); }
    commLog("SAVED preset: " + name, GREEN);
}

void Dashboard::onPresetUpdate()
{
    const QString data = m_presetCombo->currentData().toString();
    if (!data.startsWith("preset:")) {
        QMessageBox::information(this, "No preset selected",
                                 data.startsWith("db:") ? "This entry is an injector-database profile.\nUse SAVE AS… to make an editable preset from it, or right-click the MODEL box to edit the profile."
                                                        : "Pick a preset from the dropdown first.");
        return;
    }
    const QString name = data.mid(7);
    m_tableSourcePreset = name;
    m_presets.upsert(name, tableAsPresetModes());
    commLog("UPDATED preset: " + name, AMBER);
}

void Dashboard::onPresetDelete()
{
    const QString data = m_presetCombo->currentData().toString();
    if (!data.startsWith("preset:")) {
        QMessageBox::information(this, "No preset selected", "Pick a preset from the dropdown first.");
        return;
    }
    const QString name = data.mid(7);
    if (QMessageBox::question(this, "Delete preset?", QString("Delete preset '%1'?  This cannot be undone.").arg(name)) != QMessageBox::Yes)
        return;
    m_presets.remove(name);
    m_tableSourcePreset.clear();
    refreshPresetCombo();
    m_presetCombo->setCurrentIndex(0);
    populateCalibTable({});
    commLog("DELETED preset: " + name, RED);
}

// ══════════════════════════════════════════════════════════════════════
//  CALIBRATION TABLE
// ══════════════════════════════════════════════════════════════════════
void Dashboard::populateCalibTable(const QJsonObject& profile)
{
    QSignalBlocker b(m_table);
    m_table->setRowCount(0);
    const QJsonObject modes = profile.value("modes").toObject();
    static const QStringList darkRows  = {"#0A1820", "#0A1808", "#1A0808", "#1A1408", "#100A20"};
    static const QStringList lightRows = {"#EAF4FA", "#EDF7E8", "#FBECEC", "#FBF6E8", "#F1EBFA"};
    const QColor defTxt(m_dark ? TXT_PRI : "#1C1C1E");

    for (int r = 0; r < MODE_KEYS.size(); ++r) {
        const QJsonObject mp = modes.value(MODE_KEYS[r]).toObject();
        m_table->insertRow(r);
        const QColor bg(m_dark ? darkRows[r] : lightRows[r]);
        auto cell = [&](const QString& txt, bool editable, const QString& color = {}) {
            auto* it = new QTableWidgetItem(txt);
            if (!editable) it->setFlags(it->flags() & ~Qt::ItemIsEditable);
            it->setForeground(color.isEmpty() ? defTxt : QColor(color));
            it->setBackground(bg);
            it->setTextAlignment(Qt::AlignCenter);
            return it;
        };
        auto* name = cell(t(MODE_DISPLAY[r]), false, CYAN);
        name->setData(Qt::UserRole, MODE_DISPLAY[r]);
        name->setFont(QFont(I18n::isArabic() ? "Segoe UI" : "Consolas", 10, QFont::Bold));
        m_table->setItem(r, C_MODE, name);
        m_table->setItem(r, C_RPM,  cell(numText(mp.value("rpm")), true, PURPLE));
        m_table->setItem(r, C_RAIL, cell(numText(mp.value("rail_bar")), true, AMBER));
        m_table->setItem(r, C_PW,   cell(numText(mp.value("pulse_us")), true, AMBER));
        m_table->setItem(r, C_TIME, cell(numText(mp.value("duration_s")), true, TXT_SEC));
        m_table->setItem(r, C_TGT,  cell(numText(mp.value("vol_target")), true, GREEN));
        m_table->setItem(r, C_MIN,  cell(numText(mp.value("vol_min")), true));
        m_table->setItem(r, C_MAX,  cell(numText(mp.value("vol_max")), true));
        QString unit = mp.value("vol_unit").toString(MODE_KEYS[r] == "Leak Test" ? "ml/min" : "ml/1000");
        if (unit == "ml/1000") unit = "ml/1k";
        m_table->setItem(r, C_UNIT, cell(unit, false));
        m_table->setItem(r, C_ACT,  cell("", true, BLUE));
        m_table->setItem(r, C_STAT, cell("—", false));
    }
    b.unblock();
    refreshCylindersFromTable();
}

void Dashboard::onCalibCellChanged(int row, int col)
{
    if (col == C_ACT || col == C_MIN || col == C_MAX || col == C_TGT) {
        // re-evaluate on Min/Max edits too (Python only reacted to Actual)
        evaluateRow(row);
        refreshCylindersFromTable();
    }
}

void Dashboard::evaluateRow(int row)
{
    QTableWidgetItem* st = m_table->item(row, C_STAT);
    if (!st) return;
    QSignalBlocker b(m_table);
    const auto actual = cellNum(m_table->item(row, C_ACT));
    const auto lo = cellNum(m_table->item(row, C_MIN));
    const auto hi = cellNum(m_table->item(row, C_MAX));
    if (!actual || !hi) {
        st->setText("—");
        st->setForeground(QColor(m_dark ? TXT_PRI : "#1C1C1E"));
        st->setData(Qt::UserRole, QString());
        return;
    }
    const bool ok = *actual >= lo.value_or(0.0) && *actual <= *hi;
    st->setText(ok ? "✓  " + t("PASS") : "✗  " + t("FAIL"));
    st->setData(Qt::UserRole, ok ? "PASS" : "FAIL");
    st->setForeground(QColor(ok ? GREEN : RED));
}

void Dashboard::refreshCylindersFromTable()
{
    for (int r = 0; r < m_table->rowCount() && r < int(m_cyl.size()); ++r) {
        const double tgt = cellNum(m_table->item(r, C_TGT)).value_or(0.0);
        const double lo  = cellNum(m_table->item(r, C_MIN)).value_or(0.0);
        const double hi  = cellNum(m_table->item(r, C_MAX)).value_or(5.0);
        m_cyl[r]->setSpec(tgt, lo, hi, std::max({hi * 1.3, tgt * 1.6, 5.0}));
        m_cyl[r]->setActual(cellNum(m_table->item(r, C_ACT)));
        m_cyl[r]->setUnit(m_table->item(r, C_UNIT) && m_table->item(r, C_UNIT)->text() == "ml/min" ? "ml/min" : "ml");
        m_cyl[r]->setLabel(t(MODE_DISPLAY[r]));
    }
}

// Right-click a spec cell → PIN-protected edit. When the table came from the
// injector database the value is written back to injector_db.json.
void Dashboard::tableContextMenu(const QPoint& pos)
{
    const QModelIndex idx = m_table->indexAt(pos);
    const int row = idx.row(), col = idx.column();
    static const QMap<int, QPair<QString, QString>> FIELD = {
        {C_RPM, {"rpm", "RPM"}}, {C_RAIL, {"rail_bar", "Rail (bar)"}}, {C_PW, {"pulse_us", "PW (µs)"}},
        {C_TIME, {"duration_s", "Time (s)"}}, {C_TGT, {"vol_target", "Target (ml)"}},
        {C_MIN, {"vol_min", "Min (ml)"}}, {C_MAX, {"vol_max", "Max (ml)"}}};
    if (row < 0 || !FIELD.contains(col)) return;
    const QString modeName = m_table->item(row, C_MODE)->data(Qt::UserRole).toString();
    const QString fieldLbl = FIELD[col].second;
    const QString curVal = m_table->item(row, col) ? m_table->item(row, col)->text() : "—";
    QMenu menu(this);
    QAction* edit = menu.addAction(QString("✏  Edit  [%1]  %2  =  %3").arg(modeName, fieldLbl, curVal));
    if (menu.exec(m_table->viewport()->mapToGlobal(pos)) != edit) return;
    if (!verifyDevPin()) return;

    bool ok = false;
    const QString nv = QInputDialog::getText(this, "Edit  " + fieldLbl,
                                             QString("%1  →  %2\nCurrent: %3\n\nNew value:").arg(modeName, fieldLbl, curVal),
                                             QLineEdit::Normal, curVal, &ok).trimmed();
    if (!ok || nv.isEmpty()) return;
    bool isNum = false;
    const double d = QString(nv).replace(',', '.').toDouble(&isNum);
    if (!isNum) { QMessageBox::warning(this, "Invalid Value", "Please enter a number."); return; }
    const bool isInt = (col == C_RPM || col == C_RAIL || col == C_PW || col == C_TIME);
    const QJsonValue typed = isInt ? QJsonValue(int(std::lround(d))) : QJsonValue(d);

    if (!m_tableSourceDb.isEmpty()) {
        QJsonObject upd = m_db.byId(m_tableSourceDb);
        if (!upd.isEmpty()) {
            QJsonObject modes = upd.value("modes").toObject();
            QJsonObject mp = modes.value(keyForDisplay(modeName)).toObject();
            mp[FIELD[col].first] = typed;
            modes[keyForDisplay(modeName)] = mp;
            upd["modes"] = modes;
            m_db.updateProfile(m_tableSourceDb, upd);
            if (m_activeProfile.value("id").toString() == m_tableSourceDb) m_activeProfile = upd;
        }
    }
    m_table->item(row, col)->setText(numText(typed));   // fires cellChanged → re-evaluate
}
