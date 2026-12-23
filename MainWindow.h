#pragma once

#include <QWidget>
#include "heatingsystem.h"

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QTimer;
class ExperimentPage;
class HousePlan;
class ScheduleEditor;

class MainWindow : public QWidget {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    const HeatingSystem& model() const { return home; }

private:
    HeatingSystem home = HeatingSystem::example();
    int selected = 0;
    QTimer* timer;
    QStackedWidget* pages;
    HousePlan* plan;
    ScheduleEditor* editor;
    ExperimentPage* experiments;
    QPushButton* power;
    QPushButton* play;
    QPushButton* scheduleTab;
    QComboBox* speed;
    QComboBox* rooms;
    QDoubleSpinBox* work;
    QSpinBox* m;
    QSpinBox* n;
    QSpinBox* seed;
    QSpinBox* deviation;
    QLabel* clock;
    QLabel* weekday;
    QLabel* week;
    QLabel* total;
    QLabel* rate;
    QLabel* standby;
    QLabel* coefficient;
    QLabel* valve;
    QLabel* roomRate;
    QLabel* roomTotal;

    QWidget* header();
    QWidget* timeline();
    QWidget* planPage();
    void selectRoom(int index);
    void refresh();
    void settingsChanged();
    void syncInputs();
    void setPlaying(bool on);
    void advance(int minutes);
    void saveSettings();
    void loadSettings();
};
