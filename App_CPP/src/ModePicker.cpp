#include "ModePicker.h"
#include "Theme.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Theme;

ModePicker::ModePicker(QWidget* parent) : QDialog(parent)
{
    setWindowTitle("INJECTOR PRO");
    setModal(true);
    setFixedSize(620, 360);
    setWindowFlag(Qt::FramelessWindowHint);

    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    auto* header = new QWidget;
    header->setFixedHeight(76);
    header->setStyleSheet(QString("background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 #071427, stop:1 #0E1F3E);"
                                  "border-bottom:1px solid %1;").arg(Theme::rgba(BLUE, 85)));
    auto* hv = new QVBoxLayout(header);
    hv->setContentsMargins(28, 14, 28, 12);
    hv->setSpacing(2);
    auto* brand = new QLabel("INJECTOR  PRO");
    brand->setStyleSheet(QString("color:%1;font-size:20px;font-weight:800;letter-spacing:6px;border:none;background:transparent;").arg(GREEN));
    auto* sub = new QLabel("SELECT OPERATING SYSTEM");
    sub->setStyleSheet(QString("color:%1;font-size:10px;font-weight:600;letter-spacing:3px;border:none;background:transparent;").arg(TXT_DIM));
    hv->addWidget(brand);
    hv->addWidget(sub);
    outer->addWidget(header);

    auto* body = new QWidget;
    body->setStyleSheet(QString("background:%1;").arg(BG));
    auto* v = new QVBoxLayout(body);
    v->setContentsMargins(24, 22, 24, 20);
    v->setSpacing(14);
    auto* row = new QHBoxLayout;
    row->setSpacing(16);
    v->addLayout(row, 1);

    auto option = [this](const QString& title, const QString& subtitle, const QString& meta,
                         const QString& colour, Choice c) {
        auto* b = new QPushButton;
        b->setCursor(Qt::PointingHandCursor);
        b->setMinimumHeight(200);
        auto* inner = new QVBoxLayout(b);
        inner->setContentsMargins(18, 18, 18, 18);
        inner->setSpacing(6);
        auto* t = new QLabel(title);
        t->setAlignment(Qt::AlignCenter);
        t->setStyleSheet(QString("color:%1;font-size:22px;font-weight:800;letter-spacing:3px;border:none;background:transparent;").arg(colour));
        auto* s = new QLabel(subtitle);
        s->setAlignment(Qt::AlignCenter);
        s->setStyleSheet(QString("color:%1;font-size:11px;font-weight:600;letter-spacing:1px;border:none;background:transparent;").arg(TXT_PRI));
        auto* m = new QLabel(meta);
        m->setAlignment(Qt::AlignCenter);
        m->setStyleSheet(QString("color:%1;font-size:9px;font-family:monospace;letter-spacing:2px;border:none;background:transparent;").arg(TXT_DIM));
        for (QLabel* l : {t, s, m}) l->setAttribute(Qt::WA_TransparentForMouseEvents);
        inner->addStretch();
        inner->addWidget(t);
        inner->addSpacing(4);
        inner->addWidget(s);
        inner->addWidget(m);
        inner->addStretch();
        b->setStyleSheet(QString("QPushButton {background:#0A1424;border:1px solid %2;border-radius:12px;}"
                                 "QPushButton:hover {background:#132244;border:1px solid %1;}"
                                 "QPushButton:pressed {background:#050C18;}").arg(colour, Theme::rgba(colour, 85)));
        connect(b, &QPushButton::clicked, this, [this, c] { m_choice = c; accept(); });
        return b;
    };
    row->addWidget(option("CAMBOX", "Cam-Synchronised Injection", "EUI  ·  GPIO 23", PURPLE, CamBox));
    row->addWidget(option("COMMON RAIL", "PID Pressure Control", "SCV  ·  GPIO 18", BLUE, CommonRail));

    auto* foot = new QHBoxLayout;
    foot->addStretch();
    auto* exitBtn = new QPushButton("EXIT");
    exitBtn->setCursor(Qt::PointingHandCursor);
    exitBtn->setFixedHeight(28);
    exitBtn->setStyleSheet(QString("QPushButton {background:transparent;color:%1;border:1px solid %2;border-radius:6px;"
                                   "padding:2px 22px;font-size:10px;letter-spacing:3px;font-weight:600;}"
                                   "QPushButton:hover {color:%3;border-color:%3;}").arg(TXT_DIM, BORDER2, RED));
    connect(exitBtn, &QPushButton::clicked, this, &QDialog::reject);
    foot->addWidget(exitBtn);
    v->addLayout(foot);
    outer->addWidget(body, 1);
    setStyleSheet(QString("QDialog {background:%1;border:1px solid %2;}").arg(BG, BORDER2));
}
