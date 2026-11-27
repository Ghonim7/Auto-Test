#include "SessionLogger.h"
#include "Paths.h"

#include <QDir>
#include <QFile>
#include <QTextStream>

const QStringList& SessionLogger::header()
{
    static const QStringList h = {
        "timestamp", "injector_id", "brand", "model",
        "mode", "pulse_us", "freq_hz", "delay_deg",
        "duration_s", "total_pulses", "max_pressure_bar", "avg_pkt_s"};
    return h;
}

static QString csvField(QString s)
{
    if (s.contains(',') || s.contains('"') || s.contains('\n')) {
        s.replace("\"", "\"\"");
        s = "\"" + s + "\"";
    }
    return s;
}

SessionLogger::SessionLogger()
{
    // Python crashed at start-up when ~/Desktop did not exist (OneDrive
    // desktops); the real Desktop path is resolved here instead. The file is
    // created on the first logged session, not on every program start.
    m_path = QDir(Paths::desktopDir()).filePath("injector_sessions.csv");
}

bool SessionLogger::log(const QMap<QString, QString>& row)
{
    const bool isNew = !QFile::exists(m_path);
    QFile f(m_path);
    if (!f.open(QIODevice::Append | QIODevice::Text)) return false;
    QTextStream ts(&f);
    ts.setEncoding(QStringConverter::Utf8);
    if (isNew) ts << header().join(',') << "\n";
    QStringList fields;
    for (const QString& k : header()) fields << csvField(row.value(k));
    ts << fields.join(',') << "\n";
    return true;
}
