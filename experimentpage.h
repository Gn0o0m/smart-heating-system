#pragma once

#include "experiments.h"
#include <QFutureWatcher>
#include <QWidget>

class QLabel;
class QPushButton;
class QSpinBox;
class QTableWidget;

class ExperimentPage : public QWidget {
    Q_OBJECT
public:
    explicit ExperimentPage(const HeatingSystem& home, QWidget* parent = nullptr);
    void invalidate();
    void ensureResults();

private:
    const HeatingSystem& home;
    QFutureWatcher<Experiment> worker;
    Experiment results{};
    bool changed = true;
    bool running = false;
    QSpinBox* repetitions;
    QLabel* status;
    QPushButton* calculate;
    QPushButton* save;
    QTableWidget* matrix;
    QTableWidget* comparison;
    QLabel* heading;
    QLabel* selection;
    QLabel* cost;
    QLabel* delta;
    QLabel* comfort;
    QLabel* preheat;

    void start();
    void finish();
    void showSelection(int row, int column);
    void exportCsv();
};
