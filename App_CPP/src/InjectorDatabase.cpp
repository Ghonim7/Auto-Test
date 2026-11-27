#include "InjectorDatabase.h"
#include "Paths.h"

#include <QFile>
#include <QJsonDocument>
#include <QSaveFile>
#include <QSet>
#include <algorithm>

InjectorDatabase::InjectorDatabase()
{
    m_path = Paths::seededAppData("injector_db.json", {"injector_db.json"});
    m_data = QJsonObject{{"version", "1.1"}, {"profiles", QJsonArray{}}};
    load();
}

void InjectorDatabase::load()
{
    QFile f(m_path);
    if (!f.open(QIODevice::ReadOnly)) { m_error = "injector_db.json not found — empty database."; return; }
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        m_error = "injector_db.json parse error: " + err.errorString();
        return;
    }
    m_data = doc.object();
    if (!m_data.value("profiles").isArray()) m_data["profiles"] = QJsonArray{};
}

bool InjectorDatabase::save()
{
    QSaveFile f(m_path);
    if (!f.open(QIODevice::WriteOnly)) { m_error = f.errorString(); return false; }
    f.write(QJsonDocument(m_data).toJson(QJsonDocument::Indented));
    return f.commit();
}

QJsonArray InjectorDatabase::profiles() const { return m_data.value("profiles").toArray(); }

QStringList InjectorDatabase::brands() const
{
    QSet<QString> s;
    for (const auto& v : profiles()) s.insert(v.toObject().value("brand").toString());
    QStringList out(s.begin(), s.end());
    std::sort(out.begin(), out.end());
    return out;
}

QList<QJsonObject> InjectorDatabase::byBrand(const QString& brand) const
{
    QList<QJsonObject> out;
    for (const auto& v : profiles()) {
        const QJsonObject o = v.toObject();
        if (o.value("brand").toString() == brand) out.append(o);
    }
    return out;
}

QJsonObject InjectorDatabase::byId(const QString& id) const
{
    for (const auto& v : profiles()) {
        const QJsonObject o = v.toObject();
        if (o.value("id").toString() == id) return o;
    }
    return {};
}

QJsonObject InjectorDatabase::camboxProfiles() const { return m_data.value("cambox_profiles").toObject(); }

void InjectorDatabase::addProfile(const QJsonObject& p)
{
    QJsonArray a = profiles();
    a.append(p);
    m_data["profiles"] = a;
    save();
}

void InjectorDatabase::deleteProfile(const QString& id)
{
    QJsonArray a, src = profiles();
    for (const auto& v : src)
        if (v.toObject().value("id").toString() != id) a.append(v);
    m_data["profiles"] = a;
    save();
}

void InjectorDatabase::updateProfile(const QString& id, const QJsonObject& p)
{
    QJsonArray a = profiles();
    for (int i = 0; i < a.size(); ++i) {
        if (a[i].toObject().value("id").toString() == id) {
            a[i] = p;
            m_data["profiles"] = a;
            save();
            return;
        }
    }
}
