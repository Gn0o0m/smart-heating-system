#include "houseplan.h"
#include "heatingsystem.h"
#include "uihelpers.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <algorithm>
#include <cmath>

namespace {
const QColor ink("#182f40");
const QColor muted("#546c7c");
const QColor teal("#04796b");

void setText(QPainter& p, int px, bool bold, const QColor& color) {
    QFont f = p.font();
    f.setPixelSize(px);
    f.setWeight(bold ? QFont::DemiBold : QFont::Normal);
    p.setFont(f);
    p.setPen(color);
}

void person(QPainter& p, int x, int y, bool present) {
    p.save();
    p.translate(x, y);
    const QColor color = present ? teal : QColor("#768a98");
    p.setPen(QPen(color, 1.7, Qt::SolidLine, Qt::RoundCap));
    if (present) p.setBrush(color);
    p.drawEllipse(QPointF(0, -4.5), 3.2, 3.2);
    p.drawArc(QRectF(-6, 1, 12, 12), 0, 180 * 16);
    p.restore();
}

void radiator(QPainter& p, int x, int y, ValveState valve, const QColor& color) {
    p.save();
    p.translate(x, y);
    p.setPen(QPen(color, 1.5, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(-2, -3, 0, -3);
    p.drawLine(18, 3, 20, 3);
    for (int i = 0; i < 4; ++i) {
        const bool hot = valve == ValveState::FULL_OPEN ||
                         (valve == ValveState::HALF_OPEN && i < 2);
        p.setBrush(hot ? QBrush(color) : Qt::NoBrush);
        p.drawRoundedRect(QRectF(i * 5, -6.5, 3, 13), 1.4, 1.4);
    }
    p.restore();
}

// Контуры мебели в координатах 100 x 76.
void furniture(QPainter& p, int index, QRectF bounds) {
    const double scale = std::min(bounds.width() / 100, bounds.height() / 76);
    if (scale < 0.53) return;
    p.save();
    p.translate(bounds.center());
    p.scale(scale, scale);
    p.translate(-50, -38);
    p.setPen(QPen(QColor("#b1c3c9"), 1.65 / scale));
    p.setBrush(QColor(255, 255, 255, 164));
    auto box = [&](int x, int y, int w, int h, int r) {
        p.drawRoundedRect(QRectF(x, y, w, h), r, r);
    };
    if (index == 0) {
        box(6, 3, 88, 34, 6);
        for (int x : {13, 38, 63}) box(x, 12, 24, 24, 3);
        box(5, 8, 8, 30, 3);
        box(87, 8, 8, 30, 3);
        box(27, 51, 46, 22, 10);
        p.drawEllipse(QPoint(61, 62), 4, 4);
    } else if (index == 1) {
        box(7, 3, 86, 39, 3);
        box(28, 9, 44, 6, 2);
        box(34, 25, 32, 9, 2);
        box(73, 24, 5, 9, 2);
        box(34, 45, 32, 24, 7);
        box(33, 63, 34, 8, 4);
        p.drawLine(30, 48, 30, 59);
        p.drawLine(70, 48, 70, 59);
    } else if (index == 2) {
        box(18, 10, 19, 17, 5);
        box(63, 10, 19, 17, 5);
        box(18, 50, 19, 17, 5);
        box(63, 50, 19, 17, 5);
        box(8, 22, 84, 33, 6);
        for (int x : {28, 72}) p.drawEllipse(QPoint(x, 38), 9, 9);
        p.drawLine(50, 31, 50, 45);
    } else {
        box(6, 13, 88, 50, 5);
        box(12, 19, 76, 38, 18);
        p.drawEllipse(QPoint(26, 38), 3, 3);
        p.drawLine(6, 38, 17, 38);
        p.drawLine(9, 32, 9, 44);
        p.drawLine(70, 19, 70, 57);
    }
    p.restore();
}

void drawRoom(QPainter& p, const QRect& rect, int index, const Room& room,
              bool selected, bool hovered, bool small) {
    p.save();
    p.setClipRect(rect);
    const int pad = small ? 15 : 22;
    const int left = rect.left() + pad;
    const int right = rect.right() - pad;
    const int upper = rect.top() + pad + 11;
    const int lower = rect.bottom() - pad - 11;
    const int center = (upper + lower) / 2;
    QColor background = room.peoplePresent ? QColor("#fff9ee") : QColor("#f6f9fa");
    if (hovered) background = QColor("#edf5f5");
    if (selected) background = QColor("#e6f5f0");
    p.fillRect(rect, background);
    if (selected) {
        p.setPen(QPen(teal, 2));
        p.drawRect(rect.adjusted(6, 6, -6, -6));
    }
    setText(p, small ? 16 : 19, true, ink);
    p.drawText(QRect(left, upper - 15, right - left, 30), Qt::AlignVCenter,
               QString::fromStdString(room.name));
    const QString occupied = room.peoplePresent ? "Есть люди" : "Пусто";
    setText(p, small ? 12 : 13, room.peoplePresent, room.peoplePresent ? teal : muted);
    p.drawText(QRect(left, upper - 12, right - left, 24),
               Qt::AlignRight | Qt::AlignVCenter, occupied);
    person(p, right - p.fontMetrics().horizontalAdvance(occupied) - 13, upper,
           room.peoplePresent);

    const int tempSize = small ? 28 : (rect.height() > 235 ? 38 : 32);
    setText(p, tempSize, true, ink);
    const QString temp = Ui::number(room.currentTemp);
    const int endTemp = left + p.fontMetrics().horizontalAdvance(temp) + 4;
    p.drawText(QRect(left, center - tempSize - 1, right - left, tempSize + 10),
               Qt::AlignVCenter, temp);
    setText(p, small ? 16 : 19, false, muted);
    p.drawText(QRect(endTemp, center - tempSize, 45, tempSize + 6), Qt::AlignVCenter, "°C");
    setText(p, small ? 12 : 14, false, muted);
    p.drawText(QRect(left, center + 6, right - left, 24), Qt::AlignVCenter,
               room.mode == Mode::Off ? "Нет регулирования" :
               QString("Цель %1 °C").arg(Ui::number(room.targetTemp)));
    const int furnitureLeft = std::max(endTemp + 46, left + (small ? 119 : 151));
    const int furnitureRight = index == 0 ? right - 35 : right;
    furniture(p, index, QRectF(furnitureLeft, upper + 22, furnitureRight - furnitureLeft,
                               lower - upper - 44));

    QString valve;
    QColor color;
    switch (room.valve) {
    case ValveState::CLOSED: valve = "Закрыт"; color = muted; break;
    case ValveState::HALF_OPEN: valve = "Полуоткрыт"; color = QColor("#8a5a0b"); break;
    case ValveState::FULL_OPEN: valve = "Открыт"; color = QColor("#b34716"); break;
    }
    radiator(p, left + 2, lower, room.valve, color);
    setText(p, small ? 12 : 14, true, color);
    p.drawText(QRect(left + 30, lower - 13, right - left - 30, 26), Qt::AlignVCenter, valve);
    QString mode;
    switch (room.mode) {
    case Mode::Standby: mode = "Ожидание"; break;
    case Mode::Occupied: mode = "Рабочий"; break;
    case Mode::Preheat: mode = "Прогрев"; break;
    case Mode::Off: mode = "Выкл."; break;
    }
    setText(p, small ? 12 : 13, room.mode == Mode::Preheat,
            room.mode == Mode::Preheat ? QColor("#b34716") : muted);
    p.drawText(QRect(left, lower - 13, right - left, 26),
               Qt::AlignRight | Qt::AlignVCenter, mode);
    p.restore();
}

void drawWindow(QPainter& p, const QPoint& center, int width, bool vertical = false) {
    p.save();
    p.translate(center);
    if (vertical) p.rotate(90);
    p.setPen(QPen(QColor("#557580"), 1.6));
    p.setBrush(QColor("#deeff7"));
    p.drawRect(QRectF(-width / 2.0, -3, width, 6));
    p.drawLine(0, -3, 0, 3);
    p.restore();
}

void door(QPainter& p, int x, int y, int width) {
    p.save();
    p.translate(x, y);
    p.setPen(QPen(Qt::white, 6.5));
    p.drawLine(3, 0, width - 3, 0);
    p.setPen(QPen(QColor("#82959b"), 1.2));
    p.drawArc(QRectF(-width, -width, 2 * width, 2 * width), 0, 90 * 16);
    p.setPen(QPen(QColor("#688089"), 2.3));
    p.drawLine(0, 0, 0, -width);
    p.restore();
}
} // namespace

HousePlan::HousePlan(const HeatingSystem& model, QWidget* parent)
    : QWidget(parent), home(model) {
    setMinimumSize(580, 386);
    setMouseTracking(true);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    setAccessibleName("План дома. Выбор комнаты стрелками");
}

std::array<QRect, 4> HousePlan::roomRects() const {
    const QRect b = rect().adjusted(9, 9, -9, -9);
    const int y = b.top() + qRound(b.height() * 0.54);
    const int a = b.left() + qRound(b.width() * 0.552);
    const int c = b.left() + qRound(b.width() * 0.59);
    return {{QRect(b.topLeft(), QPoint(a, y)), QRect(QPoint(a, b.top()), QPoint(b.right(), y)),
             QRect(QPoint(b.left(), y), QPoint(c, b.bottom())), QRect(QPoint(c, y), b.bottomRight())}};
}

void HousePlan::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    auto cells = roomRects();
    for (int i = 0; i < 4; ++i)
        drawRoom(p, cells[i], i, home.getRoom(i), i == selected, i == hovered,
                 width() < 710 || height() < 475);
    const QRect b(cells[0].topLeft(), cells[3].bottomRight());
    const int y = cells[0].bottom();
    p.setPen(QPen(QColor("#425c68"), 6, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin));
    p.drawRect(b);
    p.drawLine(b.left(), y, b.right(), y);
    p.drawLine(cells[0].topRight(), cells[0].bottomRight());
    p.drawLine(cells[2].topRight(), cells[2].bottomRight());
    for (int i = 0; i < 4; ++i)
        drawWindow(p, QPoint(cells[i].center().x(), i < 2 ? b.top() : b.bottom()),
               qRound(cells[i].width() * 0.35));
    drawWindow(p, QPoint(b.left(), cells[0].center().y()), 74, true);
    drawWindow(p, QPoint(b.right(), cells[1].center().y()), 62, true);
    const int span = std::clamp(b.width() / 21, 25, 42);
    for (int i : {0, 1})
        door(p, cells[i].left() + qRound(cells[i].width() * 0.56) - span / 2, y, span);
    p.translate(cells[0].right(), cells[0].center().y() + span / 2);
    p.rotate(-90);
    door(p, 0, 0, span);
}

int HousePlan::roomAt(const QPoint& pos) const {
    const auto cells = roomRects();
    for (int i = 0; i < 4; ++i)
        if (cells[i].contains(pos)) return i;
    return -1;
}

void HousePlan::selectRoom(int index) {
    selected = index;
    update();
}

void HousePlan::mousePressEvent(QMouseEvent* event) {
    int index = roomAt(event->pos());
    if (event->button() == Qt::LeftButton && index >= 0)
        emit roomSelected(index);
}

void HousePlan::mouseMoveEvent(QMouseEvent* event) {
    const int index = roomAt(event->pos());
    if (hovered != index) { hovered = index; update(); }
}

void HousePlan::leaveEvent(QEvent*) {
    hovered = -1;
    update();
}

void HousePlan::keyPressEvent(QKeyEvent* event) {
    switch (event->key()) {
    case Qt::Key_Left: emit roomSelected(selected & 2); break;
    case Qt::Key_Right: emit roomSelected(selected | 1); break;
    case Qt::Key_Up: emit roomSelected(selected & 1); break;
    case Qt::Key_Down: emit roomSelected(selected | 2); break;
    default: QWidget::keyPressEvent(event); break;
    }
}
