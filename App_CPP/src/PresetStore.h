#pragma once
#include <QJsonObject>
#include <QStringList>

// Common-Rail calibration presets (presets_common_rail.json). Extra JSON-only
// fields (pressure_bar, freq_hz, return_min/max, leak_limit_bar, ...) are
// preserved on save/update so nothing typed by hand is ever lost.
class PresetStore
{
public:
    PresetStore();

    QStringList names() const;
    QJsonObject byName(const QString& name) const;   // empty if not found
    void        upsert(const QString& name, const QJsonObject& modes);
    void        remove(const QString& name);
    bool        save();
    QString     path() const { return m_path; }

private:
    QString     m_path;
    QJsonObject m_data;
};
