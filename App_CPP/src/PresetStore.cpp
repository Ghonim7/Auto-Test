#include "PresetStore.h"
#include "Paths.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>

PresetStore::PresetStore()
{
    m_path = Paths::seededAppData("presets_common_rail.json",
                                  {"presets_common_rail.json", "presets_common.json"});
    m_data = QJsonObject{{"version", 1}, {"presets", QJsonArray{}}};
    QFile f(m_path);
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        if (doc.isObject()) m_data = doc.object();
    } else {
        save();   // first run: write an empty template the tech can find/edit
    }
    if (!m_data.value("presets").isArray()) m_data["presets"] = QJsonArray{};
}

QStringList PresetStore::names() const
{
    QStringList out;
    for (const auto& v : m_data.value("presets").toArray())
        out << v.toObject().value("name").toString("(unnamed)");
    return out;
}

QJsonObject PresetStore::byName(const QString& name) const
{
    for (const auto& v : m_data.value("presets").toArray()) {
        const QJsonObject o = v.toObject();
        if (o.value("name").toString() == name) return o;
    }
    return {};
}

void PresetStore::upsert(const QString& name, const QJsonObject& modes)
{
    QJsonArray a = m_data.value("presets").toArray();
    for (int i = 0; i < a.size(); ++i) {
        QJsonObject o = a[i].toObject();
        if (o.value("name").toString() == name) {
            o["modes"] = modes;
            a[i] = o;
            m_data["presets"] = a;
            save();
            return;
        }
    }
    a.append(QJsonObject{{"name", name}, {"modes", modes}});
    m_data["presets"] = a;
    save();
}

void PresetStore::remove(const QString& name)
{
    QJsonArray a, src = m_data.value("presets").toArray();
    for (const auto& v : src)
        if (v.toObject().value("name").toString() != name) a.append(v);
    m_data["presets"] = a;
    save();
}

bool PresetStore::save()
{
    QSaveFile f(m_path);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(m_data).toJson(QJsonDocument::Indented));
    return f.commit();
}
