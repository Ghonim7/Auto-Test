#pragma once
#include <QMap>
#include <QString>
#include <QStringList>

// Append-only CSV log of every test session (Desktop\injector_sessions.csv).
class SessionLogger
{
public:
    SessionLogger();
    bool log(const QMap<QString, QString>& row);
    QString path() const { return m_path; }
    static const QStringList& header();
private:
    QString m_path;
};
