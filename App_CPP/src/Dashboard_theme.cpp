// Dashboard — dark / light theme and English / Arabic language switching.
#include "Dashboard.h"
#include "CylinderGauge.h"
#include "I18n.h"
#include "ScopeWidget.h"
#include "SerialLink.h"
#include "Theme.h"

#include <QApplication>
#include <QComboBox>
#include <QGroupBox>
#include <QHeaderView>
#include <QLabel>
#include <QLCDNumber>
#include <QLineEdit>
#include <QPalette>
#include <QPushButton>
#include <QTableWidget>
#include <QLayout>
#include <QSplitter>
#include <QTimer>

using namespace Theme;
using I18n::t;

// ══════════════════════════════════════════════════════════════════════
//  STYLESHEETS
// ══════════════════════════════════════════════════════════════════════
QString Theme::styleDark()
{
    return QString(R"(
QMainWindow, QWidget { background: %1; color: %2; font-family: 'Segoe UI', Arial, sans-serif; font-size: 12px; }
QGroupBox { background: %3; border: 1px solid %4; border-radius: 8px; margin-top: 24px; padding-top: 4px; }
QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top left; left: 12px; padding: 0 6px;
                   background: %3; color: %5; font-size: 9px; font-weight: bold; }
QGroupBox QWidget { background: %3; }
QLabel { color: %6; font-size: 12px; background: transparent; }
QComboBox { background: %4; border: 1px solid %7; border-radius: 6px; padding: 5px 10px; color: %2;
            font-size: 12px; font-family: 'Consolas', monospace; min-height: 18px;
            selection-background-color: %8; selection-color: #FFFFFF; }
QComboBox:hover { border-color: %8; background: #1E1E22; }
QComboBox:focus { border: 1px solid %8; background: #1A1A20; }
QComboBox:disabled { color: %5; }
QComboBox QAbstractItemView { background: %3; border: 1px solid %7; color: %2; selection-background-color: %8;
                              selection-color: #FFFFFF; padding: 2px; outline: none; }
QSpinBox, QDoubleSpinBox, QLineEdit { background: %4; border: 1px solid %7; border-radius: 6px; padding: 4px 8px; color: %2;
            font-size: 12px; font-family: 'Consolas', monospace; min-height: 18px; selection-background-color: %8; }
QSpinBox:hover, QDoubleSpinBox:hover, QLineEdit:hover { border-color: %8; }
QSpinBox:focus, QDoubleSpinBox:focus, QLineEdit:focus { border: 1px solid %8; background: #1A1A20; }
QSpinBox:disabled, QDoubleSpinBox:disabled { color: %5; border-color: %4; }
QSlider::groove:horizontal { border: none; height: 4px; background: %4; border-radius: 2px; }
QSlider::handle:horizontal { background: %9; width: 14px; height: 14px; margin: -5px 0; border-radius: 7px; border: 2px solid %1; }
QSlider::sub-page:horizontal { background: %9; border-radius: 2px; }
QPushButton { background: %4; border: 1px solid %7; color: %6; padding: 6px 14px; border-radius: 7px; font-size: 12px; font-weight: 500; }
QPushButton:hover { background: %7; color: %2; border-color: %8; }
QPushButton:pressed { background: %1; color: %2; border-color: %8; }
QPushButton:checked { border-color: %8; color: %2; }
QPushButton:disabled { color: %5; border-color: %4; background: %3; }
QCheckBox { color: %6; font-size: 10px; background: transparent; }
QScrollBar:vertical { background: %3; width: 8px; margin: 0; border-radius: 4px; }
QScrollBar::handle:vertical { background: %7; border-radius: 4px; min-height: 24px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QToolTip { background: %3; color: %2; border: 1px solid %7; border-radius: 5px; font-size: 11px; padding: 5px 8px; }
QPlainTextEdit { background: %1; color: %6; border: 1px solid %4; border-radius: 6px; }
QMenu { background: %3; color: %2; border: 1px solid %7; padding: 4px; }
QMenu::item { padding: 6px 20px; border-radius: 4px; }
QMenu::item:selected { background: rgba(10,132,255,51); }
QTabWidget::pane { border: 1px solid %7; border-radius: 6px; }
QTabBar::tab { background: %4; color: %6; padding: 5px 12px; border-radius: 4px; margin-right: 2px; }
QTabBar::tab:selected { background: rgba(10,132,255,68); color: %2; }
QDialog { background: %3; }
QSplitter::handle { background: transparent; }
)").arg(BG, TXT_PRI, PANEL, BORDER, TXT_DIM, TXT_SEC, BORDER2, BLUE, CYAN);
}

QString Theme::styleLight()
{
    return QString(R"(
QMainWindow, QWidget { background: #F8F9FA; color: #1C1C1E; font-family: 'Segoe UI', Arial, sans-serif; font-size: 12px; }
QGroupBox { background: #FFFFFF; border: 1px solid #E0E0E6; border-radius: 8px; margin-top: 24px; padding-top: 4px; }
QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top left; left: 12px; padding: 0 6px;
                   background: #FFFFFF; color: #0056B3; font-size: 9px; font-weight: bold; }
QGroupBox QWidget { background: #FFFFFF; }
QLabel { color: #1C1C1E; font-size: 12px; font-weight: 500; background: transparent; }
QComboBox { background: #FFFFFF; border: 1px solid #D1D1D6; border-radius: 6px; padding: 5px 10px; color: #1C1C1E;
            font-size: 12px; font-family: 'Consolas', monospace; min-height: 18px; selection-background-color: #0A84FF; selection-color: #FFFFFF; }
QComboBox:hover { border-color: #0A84FF; background: #F5F5F9; }
QComboBox:disabled { color: #AEAEB2; }
QComboBox QAbstractItemView { background: #FFFFFF; border: 1px solid #D1D1D6; color: #1C1C1E; selection-background-color: #0A84FF; selection-color: #FFFFFF; outline: none; }
QSpinBox, QDoubleSpinBox, QLineEdit { background: #FFFFFF; border: 1px solid #D1D1D6; border-radius: 6px; padding: 4px 8px; color: #1C1C1E;
            font-size: 12px; font-family: 'Consolas', monospace; min-height: 18px; selection-background-color: #0A84FF; }
QSpinBox:hover, QDoubleSpinBox:hover, QLineEdit:hover { border-color: #0A84FF; background: #F5F5F9; }
QSpinBox:focus, QDoubleSpinBox:focus, QLineEdit:focus { border: 1px solid #0A84FF; }
QSpinBox:disabled, QDoubleSpinBox:disabled { color: #AEAEB2; }
QSlider::groove:horizontal { border: none; height: 4px; background: #D1D1D6; border-radius: 2px; }
QSlider::handle:horizontal { background: #0A84FF; width: 14px; height: 14px; margin: -5px 0; border-radius: 7px; border: 2px solid #F8F9FA; }
QSlider::sub-page:horizontal { background: #0A84FF; border-radius: 2px; }
QPushButton { background: #FFFFFF; border: 1px solid #D1D1D6; color: #1C1C1E; padding: 6px 14px; border-radius: 7px; font-size: 12px; font-weight: 500; }
QPushButton:hover { background: #F2F2F7; border-color: #0A84FF; }
QPushButton:pressed { background: #E5E5EA; border-color: #0A84FF; }
QPushButton:checked { border-color: #0A84FF; }
QPushButton:disabled { color: #AEAEB2; border-color: #E5E5EA; background: #F8F9FA; }
QCheckBox { color: #3A3A4A; font-size: 10px; background: transparent; }
QScrollBar:vertical { background: #F2F2F7; width: 8px; margin: 0; border-radius: 4px; }
QScrollBar::handle:vertical { background: #C7C7CC; border-radius: 4px; min-height: 24px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QToolTip { background: #FFFFFF; color: #1C1C1E; border: 1px solid #D1D1D6; border-radius: 5px; font-size: 11px; padding: 5px 8px; }
QPlainTextEdit { background: #FFFFFF; color: #3A3A4A; border: 1px solid #E0E0E6; border-radius: 6px; }
QMenu { background: #FFFFFF; color: #1C1C1E; border: 1px solid #D1D1D6; padding: 4px; }
QMenu::item { padding: 6px 20px; border-radius: 4px; }
QMenu::item:selected { background: rgba(10,132,255,51); }
QTabWidget::pane { border: 1px solid #D1D1D6; border-radius: 6px; }
QTabBar::tab { background: #EBEBF0; color: #3A3A4A; padding: 5px 12px; border-radius: 4px; margin-right: 2px; }
QTabBar::tab:selected { background: rgba(10,132,255,68); color: #1C1C1E; }
QDialog { background: #FFFFFF; }
QSplitter::handle { background: transparent; }
)");
}

// ══════════════════════════════════════════════════════════════════════
void Dashboard::toggleTheme()
{
    m_dark = !m_dark;
    m_cfg.darkMode = m_dark;
    m_cfg.save();
    applyTheme();
}

void Dashboard::applyPalette()
{
    QPalette p;
    if (m_dark) {
        p.setColor(QPalette::Window, QColor(BG));
        p.setColor(QPalette::WindowText, QColor(TXT_PRI));
        p.setColor(QPalette::Base, QColor(PANEL));
        p.setColor(QPalette::AlternateBase, QColor(BORDER));
        p.setColor(QPalette::ToolTipBase, QColor(PANEL));
        p.setColor(QPalette::ToolTipText, QColor(TXT_PRI));
        p.setColor(QPalette::Text, QColor(TXT_PRI));
        p.setColor(QPalette::Button, QColor(BORDER));
        p.setColor(QPalette::ButtonText, QColor(TXT_PRI));
        p.setColor(QPalette::BrightText, QColor(RED));
        p.setColor(QPalette::Highlight, QColor(BLUE));
        p.setColor(QPalette::HighlightedText, QColor("#FFFFFF"));
        p.setColor(QPalette::Disabled, QPalette::WindowText, QColor(TXT_DIM));
        p.setColor(QPalette::Disabled, QPalette::Text, QColor(TXT_DIM));
        p.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(TXT_DIM));
    } else {
        p.setColor(QPalette::Window, QColor("#F2F2F7"));
        p.setColor(QPalette::WindowText, QColor("#1C1C1E"));
        p.setColor(QPalette::Base, QColor("#FFFFFF"));
        p.setColor(QPalette::AlternateBase, QColor("#E5E5EA"));
        p.setColor(QPalette::Text, QColor("#1C1C1E"));
        p.setColor(QPalette::Button, QColor("#E5E5EA"));
        p.setColor(QPalette::ButtonText, QColor("#1C1C1E"));
        p.setColor(QPalette::Highlight, QColor(BLUE));
        p.setColor(QPalette::HighlightedText, QColor("#FFFFFF"));
    }
    QApplication::setPalette(p);
}

QString Dashboard::calibTableStyle() const
{
    const QString bg = m_dark ? PANEL : "#FFFFFF", txt = m_dark ? TXT_PRI : "#1C1C1E", grid = m_dark ? BG : "#E0E0E6";
    const QString hbg = m_dark ? HEADER : "#EBEBF0", htxt = m_dark ? TXT_SEC : "#3A3A4A", hline = m_dark ? BORDER2 : "#C7C7CC";
    return QString("QTableWidget { background:%1; color:%2; border:none; font-family:Consolas,monospace; font-size:11px; gridline-color:%3; }"
                   "QTableWidget::item { padding: 4px 2px; border: none; }"
                   "QTableWidget::item:selected { background:rgba(10,132,255,51); color:%2; }"
                   "QHeaderView::section { background:%4; color:%5; border:none; font-size:9px; font-weight:bold;"
                   " padding:2px 1px; border-bottom:1px solid %6; }"
                   "QTableCornerButton::section { background:%4; border:none; }")
        .arg(bg, txt, grid, hbg, htxt, hline);
}

void Dashboard::styleConnBtn()
{
    const bool connected = m_link && m_link->isOpen();
    if (m_dark)
        m_connBtn->setStyleSheet(connected
            ? QString("QPushButton {background:#2A1010;color:%1;font-weight:600;border-radius:7px;border:1px solid #44181A;}"
                      "QPushButton:hover {background:#44181A;border-color:%1;}").arg(RED)
            : QString("QPushButton {background:#081428;color:%1;font-weight:600;border-radius:7px;border:1px solid #102248;}"
                      "QPushButton:hover {background:#102248;color:%2;border-color:%1;}").arg(BLUE, TXT_PRI));
    else
        m_connBtn->setStyleSheet(connected
            ? "QPushButton {background:#FFE5E3;color:#C0281E;font-weight:600;border-radius:7px;border:1px solid #FFBBBA;}"
              "QPushButton:hover {background:#FFBBBA;border-color:#FF453A;}"
            : "QPushButton {background:#E5F0FF;color:#0A5CC7;font-weight:600;border-radius:7px;border:1px solid #B8D4FF;}"
              "QPushButton:hover {background:#B8D4FF;color:#063A8A;border-color:#0A84FF;}");
}

void Dashboard::styleButtons()
{
    const bool dk = m_dark;
    auto btn = [](QPushButton* b, const QString& bg, const QString& fg, const QString& bd,
                  const QString& hbg, const QString& hfg, const QString& hbd, const QString& pbg, const QString& extra = {}) {
        b->setStyleSheet(QString("QPushButton {background:%1;color:%2;border:1px solid %3;border-radius:7px;font-weight:600;%8}"
                                 "QPushButton:hover {background:%4;color:%5;border-color:%6;}"
                                 "QPushButton:pressed {background:%7;}"
                                 "QPushButton:checked {background:%4;color:%5;border-color:%6;}")
                             .arg(bg, fg, bd, hbg, hfg, hbd, pbg, extra));
    };
    const QString small = "font-size:11px;";
    if (dk) {
        btn(m_startBtn, "#0A2218", GREEN, "#163C28", "#163C28", GREEN, GREEN, "#061009");
        btn(m_stopBtn, "#2A1010", RED, "#44181A", "#44181A", RED, RED, "#100506");
        btn(m_syncBtn, "#081428", BLUE, "#102248", "#102248", TXT_PRI, BLUE, "#050C18", small);
        btn(m_reportBtn, "#081A12", GREEN, "#102C1E", "#102C1E", TXT_PRI, GREEN, "#040D09", small);
        btn(m_csvBtn, "#0A1820", CYAN, "#122838", "#122838", TXT_PRI, CYAN, "#050C10", small);
        btn(m_zeroBtn, "#1A1008", AMBER, "#3A2810", "#2A1A0C", TXT_PRI, AMBER, "#100800", small);
        btn(m_calBtn, "#1A1008", AMBER, "#3A2810", "#2A1A0C", TXT_PRI, AMBER, "#100800", small);
        btn(m_logBtn, BORDER, TXT_SEC, BORDER2, BORDER2, TXT_PRI, BLUE, BG, "font-size:10px;");
        btn(m_addBtn, "#081428", BLUE, "#102248", "#102248", TXT_PRI, BLUE, "#050C18", small);
        btn(m_shotBtn, "#081428", BLUE, "#102248", "#102248", TXT_PRI, BLUE, "#050C18");
        btn(m_freezeBtn, BORDER, BLUE, BORDER2, "#241E08", AMBER, AMBER, BG, "font-size:9px;padding:0 8px;");
        btn(m_themeBtn, BORDER, TXT_SEC, BORDER2, BORDER2, TXT_PRI, BLUE, BG, "font-size:10px;padding:0 10px;");
        btn(m_langBtn, BORDER, TXT_SEC, BORDER2, BORDER2, TXT_PRI, BLUE, BG, "font-size:10px;padding:0 10px;");
    } else {
        btn(m_startBtn, "#D4F5E2", "#1A6B3A", "#A8DFC0", "#A8DFC0", "#1A6B3A", GREEN, "#7DC49A");
        btn(m_stopBtn, "#FFE5E3", "#C0281E", "#FFBBBA", "#FFBBBA", "#C0281E", RED, "#FFAAAA");
        btn(m_syncBtn, "#E5F0FF", "#0A5CC7", "#B8D4FF", "#B8D4FF", "#063A8A", BLUE, "#98C0F5", small);
        btn(m_reportBtn, "#D4F5E2", "#1A6B3A", "#A8DFC0", "#A8DFC0", "#0F4A28", GREEN, "#7DC49A", small);
        btn(m_csvBtn, "#D4F0F5", "#0A6B7A", "#A0D8E0", "#A0D8E0", "#064A56", CYAN, "#70C0CC", small);
        btn(m_zeroBtn, "#FFF3D4", "#7A4800", "#FFD980", "#FFE9A8", "#4A2A00", AMBER, "#FFDB8A", small);
        btn(m_calBtn, "#FFF3D4", "#7A4800", "#FFD980", "#FFE9A8", "#4A2A00", AMBER, "#FFDB8A", small);
        btn(m_logBtn, "#FFFFFF", "#3A3A4A", "#D1D1D6", "#E5F0FF", "#063A8A", BLUE, "#E5E5EA", "font-size:10px;");
        btn(m_addBtn, "#E5F0FF", "#0A5CC7", "#B8D4FF", "#B8D4FF", "#063A8A", BLUE, "#98C0F5", small);
        btn(m_shotBtn, "#E5F0FF", "#0A5CC7", "#B8D4FF", "#B8D4FF", "#063A8A", BLUE, "#98C0F5");
        btn(m_freezeBtn, "#E5F0FF", BLUE, "#B8D4FF", "#FFF3D4", "#9A5E00", "#FFDB8A", "#E5E5EA", "font-size:9px;padding:0 8px;");
        btn(m_themeBtn, "#E5E5EA", "#3C3C43", "#C7C7CC", "#D1D1D6", "#1C1C1E", BLUE, "#AEAEB2", "font-size:10px;padding:0 10px;");
        btn(m_langBtn, "#E5E5EA", "#3C3C43", "#C7C7CC", "#D1D1D6", "#1C1C1E", BLUE, "#AEAEB2", "font-size:10px;padding:0 10px;");
    }
    styleConnBtn();
}

void Dashboard::styleMeters()
{
    const bool dk = m_dark;
    const QString frameSs = QString("QWidget#meterFrame{background:%1; border:1px solid %2; border-radius:6px;}")
                                .arg(dk ? PANEL : "#FFFFFF", dk ? BORDER2 : "#E0E0E6");
    for (QWidget* f : {m_frameR, m_frameP, m_frameA, m_frameInj, m_frameEngine}) f->setStyleSheet(frameSs);
    for (QLCDNumber* lcd : {m_lcdR, m_lcdP, m_lcdA}) {
        const QString c = lcd->property("accent").toString();
        lcd->setStyleSheet(QString("QLCDNumber{color:%1; background:%2; border:1px solid %3; border-radius:4px;}")
                               .arg(c, dk ? G_BG : "#FBFCFD", rgba(c, dk ? 70 : 110)));
    }
    const auto labels = findChildren<QLabel*>();
    for (QLabel* l : labels) {
        const QVariant title = l->property("meterTitle");
        const QVariant unit = l->property("meterUnit");
        if (title.isValid()) {
            const QString c = title.toString() == TXT_DIM ? (dk ? TXT_SEC : "#6E6E73") : title.toString();
            l->setStyleSheet(QString("color:%1; font-size:9px; font-weight:bold; letter-spacing:2px; font-family:monospace; border:none; background:transparent;")
                                 .arg(rgba(c, dk ? 200 : 255)));
        } else if (unit.isValid())
            l->setStyleSheet(QString("color:%1; font-size:10px; font-family:monospace; border:none; background:transparent;")
                                 .arg(rgba(unit.toString(), dk ? 170 : 220)));
        else if (l->property("dimLabel").toBool())
            l->setStyleSheet(QString("color:%1; font-size:9px; font-weight:bold; letter-spacing:1px; font-family:monospace; background:transparent; border:none;")
                                 .arg(dk ? "#6E6E73" : "#3A3A4A"));
        else if (l->property("infoCard").toBool())
            l->setStyleSheet(QString("color:%1; font-size:9px; font-family:monospace; padding:4px; border:1px solid %2; border-radius:4px;")
                                 .arg(dk ? TXT_SEC : "#3A3A4A", dk ? BORDER : "#E0E0E6"));
    }
    const bool on = m_ledTimer.isActive() && m_injLed->property("ledOn").toBool();
    if (!m_ledTimer.isActive()) m_injLed->setProperty("ledOn", false);
    m_injLed->setStyleSheet(on ? QString("background:%1; border-radius:10px; border:2px solid #60FF90;").arg(GREEN)
                               : QString("background:%1; border-radius:10px; border:2px solid %2;")
                                     .arg(dk ? "#0A1A0D" : "#EAF7EE", dk ? "#1A3A20" : "#BEE3C7"));
}

void Dashboard::applyTheme()
{
    const bool dk = m_dark;
    setStyleSheet(dk ? Theme::styleDark() : Theme::styleLight());
    applyPalette();
    I18n::bind(m_themeBtn, dk ? "LIGHT MODE" : "DARK MODE");
    m_header->setStyleSheet(dk ? QString("background:%1; border-bottom:1px solid %2;").arg(HEADER, BORDER2)
                               : QString("background:#FFFFFF; border-bottom:1px solid #E0E0E6;"));
    styleButtons();
    styleMeters();
    for (int i = 0; i < COIL_COUNT; ++i) styleCoilRow(i);
    styleRelayBtn();
    for (ScopeWidget* s : {m_scopeP, m_scopeI, m_scopeC}) s->setDark(dk);
    for (CylinderGauge* c : m_cyl) if (c) c->setDark(dk);

    // re-tint the table WITHOUT reloading it (the Python version re-populated
    // the table on every theme toggle and wiped the technician's Actual values)
    m_table->setStyleSheet(calibTableStyle());
    static const QStringList darkRows  = {"#0A1820", "#0A1808", "#1A0808", "#1A1408", "#100A20"};
    static const QStringList lightRows = {"#EAF4FA", "#EDF7E8", "#FBECEC", "#FBF6E8", "#F1EBFA"};
    {
        QSignalBlocker b(m_table);
        for (int r = 0; r < m_table->rowCount(); ++r)
            for (int c = 0; c < m_table->columnCount(); ++c)
                if (QTableWidgetItem* it = m_table->item(r, c)) {
                    it->setBackground(QColor(dk ? darkRows.value(r) : lightRows.value(r)));
                    if (c == C_MIN || c == C_MAX || c == C_UNIT || (c == C_STAT && it->data(Qt::UserRole).toString().isEmpty()))
                        it->setForeground(QColor(dk ? TXT_PRI : "#1C1C1E"));
                }
    }
    blinkTick();
    QTimer::singleShot(0, this, [this] { fitLeftColumn(); });
}

// ══════════════════════════════════════════════════════════════════════
void Dashboard::toggleLanguage()
{
    I18n::setLang(I18n::isArabic() ? I18n::Lang::En : I18n::Lang::Ar);
    m_cfg.arabic = I18n::isArabic();
    m_cfg.save();
    I18n::retranslate(this);
    m_langBtn->setText(I18n::isArabic() ? "English" : "العربية");

    // combos: visible text translated, item data keeps the stable key
    auto retrCombo = [](QComboBox* cb, const QString& placeholderEn = {}) {
        for (int i = 0; i < cb->count(); ++i) {
            const QString key = cb->itemData(i).toString();
            if (key.isEmpty() && !placeholderEn.isEmpty()) cb->setItemText(i, t(placeholderEn));
        }
    };
    for (int i = 0; i < m_testModeCombo->count(); ++i) m_testModeCombo->setItemText(i, t(m_testModeCombo->itemData(i).toString()));
    for (int i = 0; i < m_mvModeCombo->count(); ++i) m_mvModeCombo->setItemText(i, t(m_mvModeCombo->itemData(i).toString()));
    retrCombo(m_brandCombo, "— Select Brand —");
    retrCombo(m_modelCombo, "— Select Model —");
    retrCombo(m_presetCombo, "— pick a preset —");
    const int sim = m_portCombo->findData(SerialLink::SIM_PORT);
    if (sim >= 0) m_portCombo->setItemText(sim, t("SIMULATOR (no hardware)"));

    for (int c = 0; c < m_table->columnCount(); ++c)
        if (QTableWidgetItem* h = m_table->horizontalHeaderItem(c)) h->setText(t(h->data(Qt::UserRole).toString()));
    {
        QSignalBlocker b(m_table);
        for (int r = 0; r < m_table->rowCount(); ++r) {
            if (QTableWidgetItem* it = m_table->item(r, C_MODE)) {
                it->setText(t(it->data(Qt::UserRole).toString()));
                it->setFont(QFont(I18n::isArabic() ? "Segoe UI" : "Consolas", 10, QFont::Bold));
            }
            if (QTableWidgetItem* st = m_table->item(r, C_STAT)) {
                const QString s = st->data(Qt::UserRole).toString();
                if (s == "PASS") st->setText("✓  " + t("PASS"));
                else if (s == "FAIL") st->setText("✗  " + t("FAIL"));
            }
        }
    }
    refreshCylindersFromTable();
    m_coils[0].name->setText(t("METERING VALVE"));
    if (m_activeProfile.isEmpty()) m_profileInfo->setText(t("No profile loaded"));
    setConnLabels();
    setRunLabel();
    setModeLabels();
    styleMvFault();
    updateDelayLabel();
    QTimer::singleShot(0, this, [this] { fitLeftColumn(); });
}

// Size the left control column to its real (styled) content so nothing is
// clipped — stylesheet padding is only known after the widgets are polished.
void Dashboard::fitLeftColumn()
{
    if (!m_leftInner || !m_leftScroll) return;
    m_leftInner->ensurePolished();
    if (m_leftInner->layout()) m_leftInner->layout()->activate();
    const int w = std::max(340, m_leftInner->minimumSizeHint().width() + 18);
    m_leftScroll->setMinimumWidth(w);
    QList<int> sizes = m_splitter->sizes();
    if (sizes.size() == 2 && sizes[0] < w) {
        const int total = sizes[0] + sizes[1];
        m_splitter->setSizes({w, std::max(100, total - w)});
    }
}
