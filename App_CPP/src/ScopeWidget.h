#pragma once
#include <QWidget>
#include <QVector>

// Minimal fast strip-chart (replaces pyqtgraph). Draws either a line trace
// (pressure) or a step trace (injection / cam pulses) with a left axis.
class ScopeWidget : public QWidget
{
    Q_OBJECT
public:
    explicit ScopeWidget(const QString& label, const QColor& color, bool step,
                         QWidget* parent = nullptr);

    void setData(const QVector<double>& samples);
    void setDark(bool dark);
    // fixed range (step traces use 0..1); line traces autoscale when max<=min
    void setRange(double lo, double hi) { m_lo = lo; m_hi = hi; update(); }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QString         m_label;
    QColor          m_color;
    bool            m_step;
    bool            m_dark = true;
    double          m_lo = 0.0, m_hi = 0.0;
    QVector<double> m_data;
};
