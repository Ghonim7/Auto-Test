#pragma once
// English / Arabic UI text. Every user-visible phrase is written in English
// in the code and passed through I18n::t(); the language switch re-applies
// all registered widgets from their stored English source text, so toggling
// back and forth never corrupts labels (the Python version translated the
// *current* text in place, which broke dynamic labels after a few toggles).
#include <QString>

class QWidget;

namespace I18n {

enum class Lang { En, Ar };

void   setLang(Lang l);
Lang   lang();
bool   isArabic();

// Translate a stable English phrase (returns it unchanged if no entry).
QString t(const QString& en);

// Remember `en` as the source text of a QLabel / QAbstractButton / QGroupBox /
// QCheckBox and set its text. retranslate() re-applies all of them.
void   bind(QWidget* w, const QString& en);
void   retranslate(QWidget* root);

} // namespace I18n
