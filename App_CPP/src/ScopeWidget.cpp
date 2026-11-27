#include "ScopeWidget.h"
#include "Theme.h"

#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>

ScopeWidget::ScopeWidget(const QString& label, const QColor& color, bool step, QWidget* parent)
    : QWidget(parent), m_label(label), m_color(color), m_step(step)
{
    setMinimumSize(50, 50);
    if (step) { m_lo = -0.1; m_hi = 1.2; }
}

void ScopeWidget::setData(const QVector<double>& samples) { m_data = samples; update(); }
void ScopeWidget::setDark(bool dark) { m_dark = dark; update(); }

void ScopeWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QColor bg   (m_dark ? Theme::G_BG : "#FFFFFF");
    const QColor axis (m_dark ? Theme::BORDER : "#D1D1D6");
    const QColor txt  (m_dark ? Theme::TXT_DIM : "#8E8E93");
    p.fillRect(rect(), bg);

    QColor frame = m_color; frame.setAlpha(60);
    p.setPen(frame);
    p.drawRoundedRect(rect().adjusted(0, 0, -1, -1), 4, 4);

    const int axisW = 34;
    const QRectF plot(axisW, 4, width() - axisW - 4, height() - 8);

    double lo = m_lo, hi = m_hi;
    if (hi <= lo) {
        lo = 0.0; hi = 1.0;
        for (double v : m_data) hi = std::max(hi, v);
        hi *= 1.1;
    }
    const double span = (hi - lo) > 1e-9 ? (hi - lo) : 1.0;

    // axis + labels
    p.setPen(axis);
    p.drawLine(QPointF(plot.left(), plot.top()), QPointF(plot.left(), plot.bottom()));
    p.setPen(txt);
    p.setFont(QFont("Consolas", 7));
    p.drawText(QRectF(2, plot.top() - 2, axisW - 4, 12), Qt::AlignRight, QString::number(hi, 'f', 0));
    p.drawText(QRectF(2, plot.bottom() - 10, axisW - 4, 12), Qt::AlignRight, QString::number(std::max(lo, 0.0), 'f', 0));
    QColor lc = m_color; lc.setAlpha(200);
    p.setPen(lc);
    p.save();
    p.translate(9, plot.center().y());
    p.rotate(-90);
    p.drawText(QRectF(-30, -6, 60, 12), Qt::AlignCenter, m_label);
    p.restore();

    if (m_data.size() < 2) return;
    const int n = m_data.size();
    auto X = [&](double i) { return plot.left() + plot.width() * i / double(n - 1); };
    auto Y = [&](double v) { return plot.bottom() - plot.height() * (v - lo) / span; };

    QPainterPath path;
    path.moveTo(X(0), Y(m_data[0]));
    for (int i = 1; i < n; ++i) {
        if (m_step) path.lineTo(X(i), Y(m_data[i - 1]));
        path.lineTo(X(i), Y(m_data[i]));
    }
    QPen pen(m_color); pen.setWidthF(1.2);
    p.setPen(pen);
    p.drawPath(path);
}
