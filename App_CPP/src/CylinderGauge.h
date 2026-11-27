#pragma once
#include <QWidget>
#include <optional>

// Vertical graduated cylinder (lab measuring tube): target line, acceptable
// range (green zone) and the measured actual value (green / red fill).
class CylinderGauge : public QWidget
{
    Q_OBJECT
public:
    CylinderGauge(const QString& label, const QString& unit, QWidget* parent = nullptr);

    void setActual(std::optional<double> v);
    void setDark(bool dark);
    // scaleMax <= 0 → automatic
    void setSpec(double target, double low, double high, double scaleMax = 0.0);
    void setLabel(const QString& l) { m_label = l; update(); }
    void setUnit(const QString& u)  { m_unit = u; update(); }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QString m_label, m_unit;
    double  m_target = 0.0, m_low = 0.0, m_high = 5.0, m_scale = 25.0;
    std::optional<double> m_actual;
    bool    m_dark = true;
};
