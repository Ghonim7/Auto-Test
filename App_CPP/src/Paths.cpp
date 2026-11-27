#include "Paths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QStandardPaths>

namespace Paths {

QString resourceDir()
{
    return QCoreApplication::applicationDirPath();
}

QString appDataDir()
{
    QString base = qEnvironmentVariable("APPDATA");
    if (base.isEmpty()) base = QDir::homePath();
    const QString dir = QDir(base).filePath("CAM PRO");
    QDir().mkpath(dir);
    return dir;
}

QString appData(const QString& file)
{
    return QDir(appDataDir()).filePath(file);
}

QString seededAppData(const QString& file, const QStringList& seedNames)
{
    const QString target = appData(file);
    if (!QFile::exists(target)) {
        for (const QString& seed : seedNames) {
            // look next to the exe, then one and two levels up (dev builds)
            const QStringList candidates = {
                QDir(resourceDir()).filePath(seed),
                QDir(resourceDir()).filePath("../" + seed),
                QDir(resourceDir()).filePath("../../" + seed),
                QDir(resourceDir()).filePath("../../../" + seed),
            };
            bool copied = false;
            for (const QString& c : candidates) {
                if (QFile::exists(c) && QFile::copy(c, target)) {
                    QFile::setPermissions(target, QFile::permissions(target) | QFile::WriteOwner);
                    copied = true;
                    break;
                }
            }
            if (copied) break;
        }
    }
    return target;
}

QString desktopDir()
{
    QString d = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    if (d.isEmpty() || !QDir(d).exists()) d = QDir::homePath();
    return d;
}

} // namespace Paths
