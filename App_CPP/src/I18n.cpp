#include "I18n.h"

#include <QAbstractButton>
#include <QGroupBox>
#include <QHash>
#include <QLabel>
#include <QWidget>

namespace I18n {

static Lang g_lang = Lang::En;

static const QHash<QString, QString>& table()
{
    static const QHash<QString, QString> t = {
        {"INJECTOR PRO", "نظام الحاقن"},
        {"COMMON RAIL", "كومن ريل"}, {"CAMBOX", "كام بوكس"},
        {"CAMBOX MODE", "وضع كام بوكس"}, {"DISCONNECTED", "غير متصل"},
        {"CONNECTED", "متصل"}, {"NO DATA", "لا توجد بيانات"},
        {"PULSES", "النبضات"}, {"PKT", "الحزم"}, {"LIGHT MODE", "الوضع الفاتح"},
        {"DARK MODE", "الوضع الداكن"},
        {"CALIBRATION TABLE  —  DELIVERY SPEC  (ml / 1000 pulses)", "جدول المعايرة — مواصفات الضخ (مل / 1000 نبضة)"},
        {"SAVE AS…", "حفظ باسم…"}, {"UPDATE", "تحديث"}, {"DELETE", "حذف"},
        {"Q INJECT  —  ml", "حقن الكمية — مل"}, {"WAVEFORM", "شكل الموجة"},
        {"FREEZE", "تجميد"}, {"LIVE", "مباشر"}, {"FROZEN", "مجمّد"},
        {"CONNECTION", "الاتصال"},
        {"CONNECT", "اتصال"}, {"DISCONNECT", "قطع الاتصال"}, {"Auto-Reconnect", "إعادة الاتصال تلقائياً"},
        {"INJECTOR ID", "معرّف الحاقن"}, {"INJECTOR PROFILE", "ملف الحاقن"},
        {"+ ADD", "+ إضافة"}, {"BRAND", "العلامة التجارية"}, {"MODEL", "الطراز"},
        {"TEST MODE", "وضع الاختبار"}, {"CAM PROFILE", "ملف الكامة"},
        {"Target RPM", "سرعة الدوران المستهدفة"}, {"No profile loaded", "لم يتم تحميل ملف"},
        {"Select a model to load profile", "اختر طرازاً لتحميل الملف"},
        {"Common Rail", "كومن ريل"}, {"CamBox  (Sync)", "كام بوكس (متزامن)"},
        {"PARAMETERS", "المعلمات"}, {"COILS", "الملفات"}, {"RELAY  ·  PEAK SUPPLY", "المرحل · تغذية الذروة"},
        {"VALVE SINGLE-SHOT", "طلقة صمام مفردة"}, {"ACTUATORS", "المشغلات"}, {"MEASUREMENTS", "القياسات"},
        {"START", "بدء"}, {"STOP", "إيقاف"}, {"SYNC PARAMS", "مزامنة المعلمات"},
        {"SAVE PDF REPORT", "حفظ تقرير PDF"}, {"EXPORT CSV", "تصدير CSV"},
        {"SET ZERO PRESSURE", "ضبط ضغط الصفر"}, {"INJ PULSE", "نبضة الحقن"}, {"ENGINE", "المحرك"},
        {"RUNNING", "قيد التشغيل"}, {"STOPPED", "متوقف"}, {"OFF", "إيقاف"}, {"ON", "تشغيل"},
        {"ENABLED", "مفعّل"}, {"DISABLED", "معطّل"}, {"FAULT", "عطل"}, {"OK", "سليم"},
        {"SHOT", "طلقة"}, {"RUN", "تشغيل"}, {"FIRE SHOT", "إطلاق طلقة"},
        {"FREQ (Hz)", "التردد (هرتز)"}, {"PW (µs)", "عرض النبضة (ميكروثانية)"},
        {"PULSE WIDTH (µs)", "عرض النبضة (ميكروثانية)"}, {"FREQUENCY (Hz)", "التردد (هرتز)"},
        {"DELAY ANGLE (°)", "زاوية التأخير (°)"}, {"Idle", "خامل"}, {"Medium", "متوسط"},
        {"Full Load", "حمولة كاملة"}, {"Leak Test", "اختبار التسريب"}, {"VE", "VE"},
        {"Test Mode", "وضع الاختبار"},
        {"RPM", "دورة/دقيقة"}, {"Time (s)", "الوقت (ث)"}, {"Target (ml)", "المستهدف (مل)"},
        {"Rail (bar)", "ضغط الريل (بار)"},
        {"Min", "الحد الأدنى"}, {"Max", "الحد الأقصى"}, {"Unit", "الوحدة"},
        {"Actual", "الفعلي"}, {"Status", "الحالة"},
        {"PASS", "ناجح"}, {"FAIL", "فشل"}, {"PRESSURE (PID)", "الضغط (PID)"},
        {"MANUAL (duty %)", "يدوي (نسبة التشغيل)"}, {"DELAY  —  waiting for RPM signal", "تأخير — بانتظار إشارة السرعة"},
        {"INJECTOR MODEL", "طراز الحاقن"}, {"PORT", "المنفذ"}, {"BAUD", "معدل البود"},
        {"RPM DIVISOR", "مقسّم السرعة"}, {"MODE", "الوضع"}, {"TARGET P (bar)", "الضغط المستهدف (بار)"},
        {"DUTY %", "نسبة التشغيل %"}, {"PWM FREQ (Hz)", "تردد PWM (هرتز)"},
        {"DURATION (µs)", "المدة (ميكروثانية)"}, {"AUTO-STOP (s)", "إيقاف تلقائي (ث)"},
        {"RUN TIME (s)  ·  0 = until STOP", "مدة التشغيل (ث) · 0 = حتى الإيقاف"},
        {"RUN = FREE-RUN AT FREQ FOR TIME  ·  FIRE = ONE PULSE", "تشغيل حر بالتردد للمدة · إطلاق = نبضة واحدة"},
        {"MANUAL — OPERATOR SELECTS 12V / 28V", "يدوي — يحدد المشغّل 12V / 28V"},
        {"ONE PULSE PER PRESS — NOT CONTINUOUS PWM", "نبضة واحدة لكل ضغطة — ليس PWM مستمراً"},
        {"PRESSURE", "الضغط"}, {"ANGLE", "الزاوية"},
        {"BAR", "بار"}, {"deg", "درجة"}, {"Hz", "هرتز"},
        {"METERING VALVE", "صمام القياس"},
        {"COMM LOG", "سجل الاتصال"}, {"CLEAR", "مسح"},
        {"CALIBRATION…", "المعايرة…"},
        {"— pick a preset —", "— اختر إعداداً —"},
        {"— Select Brand —", "— اختر العلامة —"}, {"— Select Model —", "— اختر الطراز —"},
        {"SIMULATOR (no hardware)", "محاكي (بدون جهاز)"},
        {"LEAK TEST (no injection)", "اختبار تسريب (بدون حقن)"},
        {"▶  RUN", "▶  تشغيل"}, {"■  STOP", "■  إيقاف"}, {"▶  SHOT", "▶  طلقة"},
        {"▶  FIRE SHOT", "▶  إطلاق طلقة"}, {"ON  ·  28V", "تشغيل · 28V"}, {"OFF  ·  12V", "إيقاف · 12V"},
        {"●  CONNECTED", "●  متصل"}, {"●  DISCONNECTED", "●  غير متصل"},
        {"↺  SYNC PARAMS", "↺  مزامنة المعلمات"}, {"◎  SET ZERO PRESSURE", "◎  ضبط ضغط الصفر"},
        {"⚙  CALIBRATION…", "⚙  المعايرة…"}, {"  CAMBOX MODE", "  وضع كام بوكس"},
    };
    return t;
}

void setLang(Lang l) { g_lang = l; }
Lang lang() { return g_lang; }
bool isArabic() { return g_lang == Lang::Ar; }

QString t(const QString& en)
{
    if (g_lang == Lang::En) return en;
    const QString core = en.trimmed();
    auto it = table().constFind(core);
    if (it == table().constEnd()) return en;
    // keep the original surrounding whitespace (used for visual padding)
    const int lead = en.indexOf(core);
    return en.left(lead) + it.value() + en.mid(lead + core.size());
}

static void applyText(QWidget* w, const QString& text)
{
    if (auto* l = qobject_cast<QLabel*>(w))             l->setText(text);
    else if (auto* b = qobject_cast<QAbstractButton*>(w)) b->setText(text);
    else if (auto* g = qobject_cast<QGroupBox*>(w))     g->setTitle(text);
}

void bind(QWidget* w, const QString& en)
{
    if (!w) return;
    w->setProperty("i18n_src", en);
    applyText(w, t(en));
}

void retranslate(QWidget* root)
{
    if (!root) return;
    const auto widgets = root->findChildren<QWidget*>();
    for (QWidget* w : widgets) {
        const QVariant src = w->property("i18n_src");
        if (src.isValid()) applyText(w, t(src.toString()));
    }
}

} // namespace I18n
