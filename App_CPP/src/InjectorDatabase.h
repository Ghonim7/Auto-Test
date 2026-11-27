#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

// Injector profile database (injector_db.json) — load, query, save.
class InjectorDatabase
{
public:
    InjectorDatabase();

    QJsonArray  profiles() const;
    QStringList brands() const;
    QList<QJsonObject> byBrand(const QString& brand) const;
    QJsonObject byId(const QString& id) const;   // empty object if not found
    QJsonObject camboxProfiles() const;

    void addProfile(const QJsonObject& p);
    void deleteProfile(const QString& id);
    void updateProfile(const QString& id, const QJsonObject& p);
    bool save();

    QString path() const { return m_path; }
    QString lastError() const { return m_error; }

private:
    void load();
    QString     m_path;
    QJsonObject m_data;
    QString     m_error;
};
