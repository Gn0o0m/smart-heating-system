#pragma once

#include <QWidget>
#include <array>

class HeatingSystem;

// Схема четырёх комнат демонстрационного дома.
class HousePlan : public QWidget {
    Q_OBJECT
public:
    explicit HousePlan(const HeatingSystem& home, QWidget* parent = nullptr);
    void selectRoom(int index);
    std::array<QRect, 4> roomRects() const;

signals:
    void roomSelected(int index);

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent*) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    int roomAt(const QPoint& pos) const;
    const HeatingSystem& home;
    int selected = 0;
    int hovered = -1;
};
