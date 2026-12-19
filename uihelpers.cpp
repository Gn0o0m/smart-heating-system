#include "uihelpers.h"
#include "heatingsystem.h"

#include <QApplication>
#include <QComboBox>
#include <QFrame>
#include <QLabel>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QStyleFactory>

namespace Ui {

QString number(double value, int decimals) {
    static const QLocale ru(QLocale::Russian, QLocale::Russia);
    return ru.toString(value, 'f', decimals);
}

QString time(int minute) {
    return QString("%1:%2").arg(minute / 60, 2, 10, QChar('0'))
                           .arg(minute % 60, 2, 10, QChar('0'));
}

QString dayName(int day) {
    static const char* names[] = {"Понедельник", "Вторник", "Среда", "Четверг",
                                   "Пятница", "Суббота", "Воскресенье"};
    return QString::fromUtf8(names[day]);
}

QString dayShort(int day) {
    static const char* names[] = {"Пн", "Вт", "Ср", "Чт", "Пт", "Сб", "Вс"};
    return QString::fromUtf8(names[day]);
}

QIcon icon(Icon kind, const QColor& color) {
    QPixmap pix(96, 96);
    pix.fill(Qt::transparent);
    QPainter painter(&pix);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(4, 4);
    painter.setPen(QPen(color, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    switch (kind) {
    case Icon::House: {
        QPainterPath house;
        house.moveTo(2, 10);
        house.lineTo(12, 2);
        house.lineTo(22, 10);
        house.lineTo(22, 21);
        house.lineTo(2, 21);
        house.closeSubpath();
        painter.drawPath(house);
        for (int x : {8, 12, 16}) {
            QPainterPath heat;
            heat.moveTo(x, 17);
            heat.cubicTo(x + 2, 14, x - 2, 13, x, 10);
            painter.drawPath(heat);
        }
        break;
    }
    case Icon::Start:
        painter.setBrush(color);
        painter.drawPolygon(QPolygon() << QPoint(6, 4) << QPoint(19, 12) << QPoint(6, 20));
        break;
    case Icon::Pause:
        painter.setBrush(color);
        for (int x : {6, 15}) painter.drawRoundedRect(QRect(x, 4, 3, 16), 1, 1);
        break;
    case Icon::Reset:
        painter.drawArc(QRectF(3, 3, 18, 18), 168 * 16, -294 * 16);
        painter.drawLine(3, 4, 3, 10);
        painter.drawLine(3, 10, 9, 10);
        break;
    case Icon::Power:
        painter.drawArc(QRectF(3, 3, 18, 18), 132 * 16, 276 * 16);
        painter.drawLine(12, 2, 12, 11);
        break;
    case Icon::Save:
        painter.drawLine(12, 2, 12, 15);
        painter.drawPolyline(QPolygon() << QPoint(7, 10) << QPoint(12, 15) << QPoint(17, 10));
        painter.drawPolyline(QPolygon() << QPoint(3, 15) << QPoint(3, 21)
                                       << QPoint(21, 21) << QPoint(21, 15));
        break;
    case Icon::Open:
        painter.drawPolyline(QPolygon() << QPoint(3, 20) << QPoint(3, 5) << QPoint(10, 5)
                                       << QPoint(13, 8) << QPoint(20, 8) << QPoint(20, 11));
        painter.drawPolygon(QPolygon() << QPoint(3, 20) << QPoint(6, 11)
                                       << QPoint(22, 11) << QPoint(19, 20));
        break;
    }
    return QIcon(pix);
}

QLabel* label(const QString& text, const char* role) {
    auto* l = new QLabel(text);
    l->setProperty("role", role);
    l->setTextFormat(Qt::PlainText);
    return l;
}

QPushButton* button(const QString& text, const char* name, const char* role) {
    auto* b = new QPushButton(text);
    b->setObjectName(name);
    b->setProperty("role", role);
    b->setCursor(Qt::PointingHandCursor);
    b->setMinimumHeight(34);
    return b;
}

QFrame* panel() {
    auto* f = new QFrame;
    f->setObjectName("panel");
    return f;
}

QFrame* divider(bool vertical) {
    auto* line = new QFrame;
    line->setObjectName("divider");
    if (vertical) line->setFixedWidth(1);
    else line->setFixedHeight(1);
    return line;
}

QComboBox* roomSelector(const HeatingSystem& home, const char* name) {
    auto* combo = new QComboBox;
    combo->setObjectName(name);
    for (const Room& r : home.getRooms())
        combo->addItem(QString("%1   ·   %2 м²").arg(QString::fromStdString(r.name))
                       .arg(number(r.area, 0)));
    return combo;
}

void configureApplication() {
    QApplication::setStyle(QStyleFactory::create("Fusion"));
    QLocale::setDefault(QLocale(QLocale::Russian, QLocale::Russia));
    QFont font = QApplication::font();
#ifdef Q_OS_WIN
    font.setFamily("Segoe UI");
#endif
    font.setPixelSize(14);
    QApplication::setFont(font);
    QApplication::setWindowIcon(icon(Icon::House, QColor("#04796b")));
    qApp->setStyleSheet(R"(
        QWidget {color:#192f40;}
        QWidget#canvas, QScrollArea#root {background:#f2f5f7; border:none;}
        QFrame#panel {background:#ffffff; border:1px solid #dce4e8; border-radius:12px;}
        QFrame#header {background:white; border-bottom:1px solid #dce4e8;}
        QFrame#divider {background:#dfe6ea; border:0;}
        QLabel {background:transparent; border:none;}
        QLabel[role="title"] {font-size:20px; font-weight:700; color:#152e3c;}
        QLabel[role="heading"] {font-size:18px; font-weight:600;}
        QLabel[role="subheading"] {font-size:15px; font-weight:600;}
        QLabel[role="value"] {font-weight:600; color:#173644;}
        QLabel[role="muted"] {font-size:13px; color:#51687b;}
        QLabel[role="accent"] {font-size:13px; font-weight:600; color:#006b5d;}
        QLabel[role="clock"] {font-size:31px; font-weight:600; color:#163344;}
        QLabel[role="stat"] {font-size:20px; font-weight:600; color:#143342;}
        QLabel[role="fuel"] {font-size:20px; font-weight:600; color:#006b5d;}
        QPushButton, QComboBox, QSpinBox, QDoubleSpinBox, QTimeEdit {
            background:white; border:1px solid #cbd6dd; border-radius:6px; min-height:32px;
        }
        QPushButton {padding:0 12px; font-weight:600;}
        QComboBox {padding:0 7px;}
        QSpinBox, QDoubleSpinBox, QTimeEdit {padding:0 5px;}
        QComboBox::drop-down {width:23px; border:none;}
        QComboBox::down-arrow {image:url(:/icons/down.svg); width:12px; height:8px;}
        QAbstractSpinBox::up-button, QAbstractSpinBox::down-button {
            subcontrol-origin: border; width:24px;
            border:none; border-left:1px solid #dfe6ea; background:#f6f9fa;
        }
        QAbstractSpinBox::up-button {subcontrol-position:top right; margin:1px 1px 0 0;
            border-top-right-radius:5px;}
        QAbstractSpinBox::down-button {subcontrol-position:bottom right; margin:0 1px 1px 0;
            border-bottom-right-radius:5px;}
        QAbstractSpinBox::up-button:hover, QAbstractSpinBox::down-button:hover {background:#dcece9;}
        QAbstractSpinBox::up-arrow {image:url(:/icons/up.svg); width:11px; height:7px;}
        QAbstractSpinBox::down-arrow {image:url(:/icons/down.svg); width:11px; height:7px;}
        QComboBox QAbstractItemView {background:white; selection-background-color:#ddf0ed;
            selection-color:#075e54; outline:0;}
        QPushButton:hover {background:#eef4f6; border-color:#9cafb9;}
        QPushButton:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus,
        QTimeEdit:focus {border:1px solid #047668;}
        QPushButton:pressed {background:#dce7eb;}
        QPushButton[role="primary"] {color:white; background:#04796b; border:1px solid #04796b;}
        QPushButton[role="primary"]:hover {background:#036357;}
        QPushButton[role="primary"]:pressed {background:#064d46;}
        QPushButton[role="soft"] {background:#e5f4f0; border:1px solid #c6e7dc; color:#006556;}
        QPushButton[role="soft"]:hover {background:#d2ede6;}
        QPushButton[role="nav"] {background:transparent; border:0; border-radius:0;
            color:#51687b; font-size:15px; padding:0 15px; border-bottom:3px solid transparent;}
        QPushButton[role="nav"]:hover {background:#f4f9fa;}
        QPushButton[role="nav"]:checked {color:#00695c; border-bottom:3px solid #04796b;}
        QPushButton[role="power"] {background:#f2f4f6; color:#4c5f6e; border-color:#cdd8dd;}
        QPushButton[role="power"]:checked {background:#e6f5ee; color:#146349; border-color:#cbe8d9;}
        QPushButton[role="power"]:hover {border-color:#799e90;}
        QPushButton:disabled {background:#eff3f5; color:#83929f; border-color:#e4e9ec;}
        QListWidget, QTableWidget {border:1px solid #dbe3e7; border-radius:6px; background:white;
            alternate-background-color:#f6f9fa; selection-background-color:#d7eee8;
            selection-color:#124c44; outline:0;}
        QListWidget::item {padding:5px 9px;}
        QListWidget::item:hover {background:#edf5f6;}
        QHeaderView::section {background:#eef3f6; color:#3e5869; border:none;
            padding:5px 6px; font-weight:600;}
        QTableCornerButton::section {border:0; background:#eef3f6;}
        QToolTip {color:white; background:#243947; padding:4px; border:0;}
    )");
}
} // namespace Ui
