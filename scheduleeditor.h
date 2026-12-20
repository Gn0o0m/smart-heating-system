#pragma once

#include <QWidget>
#include "heatingsystem.h"

class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;
class QTimeEdit;

class WeekView : public QWidget {
    Q_OBJECT
public:
    explicit WeekView(QWidget* parent = nullptr);
    void showPlan(const Schedule& schedule, int day);
    void showTime(int minute);
signals:
    void dayChosen(int day);
protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
private:
    int selected = 0;
    int now = 0;
    std::vector<std::vector<Period>> days;
};

class ScheduleEditor : public QWidget {
    Q_OBJECT
public:
    explicit ScheduleEditor(HeatingSystem& home, QWidget* parent = nullptr);
    void selectRoom(int room);
    void refresh();
    void showTime();

signals:
    void roomSelected(int room);
    void scheduleChanged();
    void saveRequested();
    void openRequested();

private:
    HeatingSystem& home;
    QComboBox* rooms;
    WeekView* chart;
    QComboBox* days;
    QListWidget* intervals;
    QTimeEdit* start;
    QTimeEdit* end;
    QPushButton* replace;
    QPushButton* remove;
    QLabel* hint;
    QComboBox* copyTarget;
    QLabel* dayTotal;

    const Schedule& schedule() const;
    void commit(const Schedule& plan);
    void editPeriod(bool replaceSelected);
    void copyDay();
    void displayHint();
};
