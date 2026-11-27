#include "CylinderGauge.h"
#include "Theme.h"

#include <QPainter>
#include <algorithm>

CylinderGauge::CylinderGauge(const QString& label, const QString& unit, QWidget* parent)
    : QWidget(parent), m_label(label), m_unit(unit)
{
    setMinimumSize(45, 120);
}

void CylinderGauge::setActual(std::optional<double> v) { m_actual = v; update(); }
void CylinderGauge::setDark(bool dark) { m_dark = dark; update(); }

void CylinderGauge::setSpec(double target, double low, double high, double scaleMax)
{
    m_target = target;
    m_low    = low;
    m_high   = high;
    m_scale  = scaleMax > 0.0 ? scaleMax : std::max({high * 1.25, target * 1.5, 5.0});
    update();
}

void CylinderGauge::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const int W = width(), H = height();
    const int cx  = W / 2;
    const int cw  = std::max(20, std::min(32, W - 40));
    const int top = 30;
    const int bot = H - 48;
    const int ch  = std::max(1, bot - top);
    const int x0  = cx - cw / 2;

    auto yFor = [&](double val) {
        const double frac = m_scale > 0 ? std::clamp(val / m_scale, 0.0, 1.0) : 0.0;
        return int(bot - frac * ch);
    };

    const QColor cBg      (m_dark ? Theme::BG      : "#FFFFFF");
    const QColor cOutline (m_dark ? Theme::BORDER2 : "#C7C7CC");
    const QColor cDim     (m_dark ? Theme::TXT_DIM : "#9A9AA0");
    const QColor cSec     (m_dark ? Theme::TXT_SEC : "#1C1C1E");

    p.fillRect(0, 0, W, H, cBg);

    // acceptable zone
    if (m_high > 0) {
        const int yHi = yFor(m_high), yLo = yFor(m_low);
        QColor zone(Theme::GREEN); zone.setAlpha(35);
        p.fillRect(x0, yHi, cw, yLo - yHi, zone);
    }

    const bool inSpec = m_actual && *m_actual >= m_low && *m_actual <= m_high;

    // actual fill
    if (m_actual) {
        const int yAct = yFor(*m_actual);
        QColor fill(inSpec ? Theme::GREEN : Theme::RED); fill.setAlpha(150);
        p.fillRect(x0 + 2, yAct, cw - 4, bot - yAct, fill);
    }

    QPen pen(cOutline); pen.setWidth(1); p.setPen(pen);
    p.drawRect(x0, top, cw, ch);

    // graduations
    p.setFont(QFont("Consolas", 7));
    const int steps = 5;
    for (int i = 0; i <= steps; ++i) {
        const double val = m_scale * i / steps;
        const int yg = yFor(val);
        const int tick = (i % 2 == 0) ? 8 : 4;
        pen.setColor(cDim); p.setPen(pen);
        p.drawLine(x0 + cw, yg, x0 + cw + tick, yg);
        if (i % 2 == 0 && (x0 + cw + 11 + 28) <= W)
            p.drawText(x0 + cw + 11, yg + 4, QString::number(val, 'f', 0));
    }

    // target line
    if (m_target > 0) {
        const int yt = yFor(m_target);
        QPen tp{QColor(Theme::AMBER)}; tp.setWidth(2); tp.setStyle(Qt::DashLine);
        p.setPen(tp);
        p.drawLine(x0 - 4, yt, x0 + cw + 4, yt);
        tp.setStyle(Qt::SolidLine); p.setPen(tp);
        p.setFont(QFont("Consolas", 7, QFont::Bold));
        p.drawText(x0 - 4, yt - 3, QString("►%1").arg(m_target, 0, 'f', 1));
    }

    // label + unit
    p.setFont(QFont("Consolas", 8, QFont::Bold));
    pen.setColor(cSec); p.setPen(pen);
    p.drawText(QRect(0, bot + 8, W, 14), Qt::AlignHCenter, m_label);
    p.setFont(QFont("Consolas", 7));
    pen.setColor(cDim); p.setPen(pen);
    p.drawText(QRect(0, bot + 22, W, 12), Qt::AlignHCenter, m_unit);

    // readout
    if (m_actual) {
        p.setFont(QFont("Consolas", 9, QFont::Bold));
        pen.setColor(QColor(inSpec ? Theme::GREEN : Theme::RED)); p.setPen(pen);
        p.drawText(QRect(0, bot + 34, W, 14), Qt::AlignHCenter, QString::number(*m_actual, 'f', 2));
    } else {
        p.setFont(QFont("Consolas", 7));
        pen.setColor(cDim); p.setPen(pen);
        p.drawText(QRect(0, bot + 34, W, 14), Qt::AlignHCenter, "—.—");
    }

    p.setFont(QFont("Consolas", 7));
    pen.setColor(cDim); p.setPen(pen);
    p.drawText(QRect(0, 6, W, 14), Qt::AlignHCenter, QString("max %1").arg(m_scale, 0, 'f', 0));
}
