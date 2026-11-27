#pragma once
#include <QString>
#include <QStringList>

namespace Paths {

// Folder next to the running executable (bundled seed data lives there).
QString resourceDir();
// %APPDATA%\CAM PRO  — writable user data (same folder the Python app used,
// so existing coil names / database edits / presets carry over).
QString appDataDir();
QString appData(const QString& file);
// Copy <resourceDir>/<seed> to appData/<file> on first run, return appData path.
QString seededAppData(const QString& file, const QStringList& seedNames);
// Real Desktop folder (works with OneDrive-redirected desktops).
QString desktopDir();

} // namespace Paths
