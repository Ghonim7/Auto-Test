#pragma once
// ══════════════════════════════════════════════════════════════════════
//  Apple-inspired industrial dark design system (same palette as the
//  original Python dashboard) + the dark / light Qt stylesheets.
// ══════════════════════════════════════════════════════════════════════
#include <QColor>
#include <QString>

namespace Theme {

inline const QString BG       = "#121214";
inline const QString PANEL    = "#1C1C1E";
inline const QString HEADER   = "#0A0A0C";
inline const QString BORDER   = "#2C2C2E";
inline const QString BORDER2  = "#3A3A3C";

inline const QString GREEN    = "#30D158";
inline const QString AMBER    = "#FF9F0A";
inline const QString BLUE     = "#0A84FF";
inline const QString PURPLE   = "#BF5AF2";
inline const QString RED      = "#FF453A";
inline const QString CYAN     = "#30B0C7";

inline const QString TXT_PRI  = "#E5E5EA";
inline const QString TXT_SEC  = "#8E8E93";
inline const QString TXT_DIM  = "#48484A";

inline const QString G_BG     = "#121214";
inline const QString G_AMBER  = "#FF9F0A";
inline const QString G_GREEN  = "#30D158";
inline const QString G_BLUE   = "#30B0C7";

QString styleDark();
QString styleLight();

// Qt stylesheets read 8-digit hex as #AARRGGBB, so "#BF5AF250" (meant as
// purple @ 31 %) rendered green in the Python app. Always use rgba() instead.
inline QString rgba(const QString& hex, int alpha)
{
    const QColor c(hex);
    return QString("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(alpha);
}

} // namespace Theme
