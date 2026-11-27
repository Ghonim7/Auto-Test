// INJECTOR PRO — Diesel injector / common-rail pump test bench dashboard.
// C++ / Qt6 rewrite of diesel_dashboard_FINAL.py.
//
//   "Auto Test.exe"                     normal start (mode picker first)
//   "Auto Test.exe" --selftest <dir>    automated end-to-end test against the
//                                       built-in simulator (writes PNG/PDF/CSV)
#include "Dashboard.h"
#include "ModePicker.h"
#include "Theme.h"

#include <QApplication>
#include <QDir>
#include <QLockFile>
#include <QMessageBox>
#include <QPalette>
#include <QStandardPaths>
#include <QStyleFactory>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("INJECTOR PRO");
    QApplication::setOrganizationName("CAM PRO");
    QApplication::setStyle(QStyleFactory::create("Fusion"));

    const QStringList args = app.arguments();
    const int st = args.indexOf("--selftest");
    const bool selfTest = st >= 0;

    // single instance (replaces the Python localhost-socket lock)
    QLockFile lock(QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation)).filePath("injector_pro.lock"));
    lock.setStaleLockTime(0);
    if (!selfTest && !lock.tryLock(100)) {
        QMessageBox::warning(nullptr, "Already Running", "INJECTOR PRO is already running!");
        return 0;
    }

    // dark palette so Fusion never falls back to light colours
    QPalette dp;
    dp.setColor(QPalette::Window, QColor(Theme::BG));
    dp.setColor(QPalette::WindowText, QColor(Theme::TXT_PRI));
    dp.setColor(QPalette::Base, QColor(Theme::PANEL));
    dp.setColor(QPalette::Text, QColor(Theme::TXT_PRI));
    dp.setColor(QPalette::Button, QColor(Theme::BORDER));
    dp.setColor(QPalette::ButtonText, QColor(Theme::TXT_PRI));
    dp.setColor(QPalette::Highlight, QColor(Theme::BLUE));
    dp.setColor(QPalette::HighlightedText, QColor("#FFFFFF"));
    QApplication::setPalette(dp);

    bool camBox = false;
    if (!selfTest) {
        ModePicker picker;
        if (picker.exec() != QDialog::Accepted || picker.choice() == ModePicker::None) return 0;
        camBox = picker.choice() == ModePicker::CamBox;
    }

    Dashboard win;
    win.applyStartupMode(camBox);
    if (selfTest) {
        win.resize(1500, 950);
        win.show();
        const QString out = args.value(st + 1, QDir::current().filePath("selftest_out"));
        win.runSelfTest(out);
    } else {
        win.showMaximized();
    }
    return app.exec();
}
