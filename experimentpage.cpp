#include "experimentpage.h"
#include "uihelpers.h"

#include <QFileDialog>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>
#include <cmath>
#include <sstream>

namespace {
QTableWidget* table(int rows, const QStringList& headings, const char* name) {
    auto* t = new QTableWidget(rows, headings.size());
    t->setObjectName(name);
    t->setHorizontalHeaderLabels(headings);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    t->horizontalHeader()->setMinimumHeight(28);
    t->verticalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    t->verticalHeader()->setMinimumSectionSize(24);
    t->setMinimumHeight(30 + rows * 27);
    t->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Ignored);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setShowGrid(false);
    t->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    t->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    return t;
}

QString percent(const Series& s) {
    return s.outsidePercent() < 0 ? "—" : Ui::number(s.outsidePercent(), 2) + " %";
}

QTableWidgetItem* centered(const QString& text) {
    auto* item = new QTableWidgetItem(text);
    item->setTextAlignment(Qt::AlignCenter);
    return item;
}
} // namespace

ExperimentPage::ExperimentPage(const HeatingSystem& model, QWidget* parent)
    : QWidget(parent), home(model) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);
    auto* controls = Ui::panel();
    auto* bar = new QHBoxLayout(controls);
    bar->setContentsMargins(16, 10, 16, 10);
    bar->addWidget(Ui::label("Недельные прогоны", "heading"));
    bar->addSpacing(10);
    bar->addWidget(Ui::label("Повторов"));
    repetitions = new QSpinBox;
    repetitions->setObjectName("repetitions");
    repetitions->setRange(1, 30);
    repetitions->setValue(10);
    repetitions->setFixedWidth(66);
    bar->addWidget(repetitions);
    calculate = Ui::button("Рассчитать", "calculate", "primary");
    bar->addWidget(calculate);
    status = Ui::label("", "muted");
    status->setAlignment(Qt::AlignCenter);
    status->setWordWrap(true);
    status->setFixedHeight(36);
    status->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    bar->addWidget(status, 1);
    save = Ui::button("Сохранить CSV", "saveCsv");
    save->setEnabled(false);
    save->setIcon(Ui::icon(Ui::Icon::Save, QColor("#345565")));
    bar->addWidget(save);
    layout->addWidget(controls);

    auto* middle = new QHBoxLayout;
    middle->setSpacing(14);
    auto* grid = Ui::panel();
    auto* gridBox = new QVBoxLayout(grid);
    gridBox->setContentsMargins(16, 12, 16, 14);
    auto* title = new QHBoxLayout;
    title->addWidget(Ui::label("Средний расход за неделю, у. е.", "subheading"));
    title->addStretch();
    title->addWidget(Ui::label("Темнее — меньше расход", "muted"));
    gridBox->addLayout(title);
    matrix = table(5, {"N = 1", "N = 2", "N = 3", "N = 4", "N = 5"}, "fuelMatrix");
    matrix->setVerticalHeaderLabels({"M = 1", "M = 2", "M = 3", "M = 4", "M = 5"});
    matrix->setStyleSheet("QTableWidget::item:selected {background:#075f56; color:white;}");
    gridBox->addWidget(matrix, 1);
    middle->addWidget(grid, 1);

    auto* detail = Ui::panel();
    detail->setFixedWidth(324);
    auto* detailBox = new QVBoxLayout(detail);
    detailBox->setContentsMargins(18, 12, 18, 14);
    selection = Ui::label("Выберите ячейку", "subheading");
    cost = Ui::label("", "fuel");
    delta = Ui::label("", "muted");
    comfort = Ui::label("", "value");
    preheat = Ui::label("", "normal");
    detailBox->addWidget(selection);
    detailBox->addWidget(cost);
    detailBox->addWidget(delta);
    detailBox->addWidget(Ui::divider());
    detailBox->addWidget(comfort);
    detailBox->addWidget(preheat);
    auto* note = Ui::label("Отклонение от рабочей температуры учитывается только в присутствии людей.", "muted");
    note->setWordWrap(true);
    note->setFixedHeight(38);
    note->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    detailBox->addWidget(note);
    middle->addWidget(detail);
    layout->addLayout(middle, 5);

    auto* bottom = Ui::panel();
    auto* compare = new QVBoxLayout(bottom);
    compare->setContentsMargins(16, 12, 16, 12);
    auto* caption = new QHBoxLayout;
    heading = Ui::label("Влияние расписания", "subheading");
    caption->addWidget(heading);
    caption->addStretch();
    caption->addWidget(Ui::label("Время суммируется по комнатам", "muted"));
    compare->addLayout(caption);
    comparison = table(4, {"Расписание", "Расход, у. е.", "Присутствие, мин",
                           "Прогрев, мин", "Вне ±1 °C"}, "scenarioTable");
    comparison->verticalHeader()->hide();
    comparison->setSelectionMode(QAbstractItemView::NoSelection);
    comparison->setAlternatingRowColors(true);
    comparison->setFocusPolicy(Qt::NoFocus);
    compare->addWidget(comparison, 1);
    layout->addWidget(bottom, 4);

    connect(repetitions, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &ExperimentPage::invalidate);
    connect(calculate, &QPushButton::clicked, this, &ExperimentPage::start);
    connect(save, &QPushButton::clicked, this, &ExperimentPage::exportCsv);
    connect(&worker, &QFutureWatcher<Experiment>::finished, this, &ExperimentPage::finish);
    connect(matrix, &QTableWidget::currentCellChanged, this, &ExperimentPage::showSelection);
}

void ExperimentPage::invalidate() {
    changed = true;
    save->setEnabled(false);
    if (!running) status->setText("Настройки изменились. Обновите расчёт.");
}

void ExperimentPage::ensureResults() {
    if (changed && !running) start();
}

void ExperimentPage::start() {
    if (running) return;
    running = true;
    changed = false;
    save->setEnabled(false);
    calculate->setEnabled(false);
    repetitions->setEnabled(false);
    status->setText("Расчёт на копии модели…");
    // У потока собственный снимок. Во время эксперимента главное окно остаётся доступным.
    worker.setFuture(QtConcurrent::run([copy = home, count = repetitions->value()] {
        return compareWeeks(copy, count);
    }));
}

void ExperimentPage::finish() {
    running = false;
    calculate->setEnabled(true);
    repetitions->setEnabled(true);
    if (changed) {
        if (isVisible()) start();
        return;
    }
    results = worker.result();
    save->setEnabled(true);
    const int count = repetitions->value();
    status->setText(QString("Прогонов %1   ·   Зерно %2   ·   Сдвиг ±%3 мин")
                    .arg(28 * count).arg(results.firstSeed).arg(results.deviation));
    double lo = results.series.front().meanFuel(), hi = lo;
    for (const Series& s : results.series) {
        if (s.scenario != Scenario::Current) continue;
        lo = std::min(lo, s.meanFuel());
        hi = std::max(hi, s.meanFuel());
    }
    for (int m = 1; m <= 5; ++m) {
        for (int n = 1; n <= 5; ++n) {
            const auto& s = results.find(Scenario::Current, m, n);
            auto* item = centered(Ui::number(s.meanFuel(), 2));
            const double level = hi > lo ? (hi - s.meanFuel()) / (hi - lo) : 0;
            item->setBackground(QColor(246 - qRound(107 * level),
                                       249 - qRound(39 * level), 249 - qRound(53 * level)));
            item->setToolTip(QString("M = %1, N = %2\nВне ±1 °C при людях: %3")
                             .arg(m).arg(n).arg(percent(s)));
            matrix->setItem(m - 1, n - 1, item);
        }
    }
    matrix->setCurrentCell(results.m - 1, results.n - 1);
    showSelection(results.m - 1, results.n - 1);
    heading->setText(QString("Влияние расписания    ·    M = %1, N = %2")
                     .arg(results.m).arg(results.n));
    int row = 0;
    for (Scenario scenario : {Scenario::Current, Scenario::Weekdays, Scenario::Empty, Scenario::Full}) {
        const auto& s = results.find(scenario, results.m, results.n);
        const QStringList line{QString::fromUtf8(scenarioName(scenario)), Ui::number(s.meanFuel(), 2),
                               Ui::number(s.meanOccupiedMinutes()), Ui::number(s.meanPreheatMinutes()),
                               percent(s)};
        for (int i = 0; i < line.size(); ++i)
            comparison->setItem(row, i, centered(line[i]));
        ++row;
    }
}

void ExperimentPage::showSelection(int row, int col) {
    if (row < 0 || col < 0 || results.series.empty()) return;
    const auto& s = results.find(Scenario::Current, row + 1, col + 1);
    const auto& base = results.find(Scenario::Current, results.m, results.n);
    selection->setText(QString("Выбрано    ·    M = %1, N = %2").arg(s.m).arg(s.n));
    cost->setText(Ui::number(s.meanFuel(), 2) + " у. е.");
    const double change = s.meanFuel() - base.meanFuel();
    delta->setText(QString("К текущим M и N    %1%2 у. е.")
                   .arg(change > 0 ? "+" : "").arg(Ui::number(change, 2)));
    comfort->setText("Вне ±1 °C    " + percent(s));
    preheat->setText("Прогрев    " + Ui::number(s.meanPreheatMinutes()) + " мин");
}

void ExperimentPage::exportCsv() {
    const QString fileName = QFileDialog::getSaveFileName(this, "Сохранить все прогоны",
                                                           "experiments.csv", "CSV (*.csv)");
    if (fileName.isEmpty()) return;
    std::ostringstream data;
    results.writeCsv(data);
    QSaveFile file(fileName);
    const auto bytes = QByteArray::fromStdString(data.str());
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        QMessageBox::warning(this, "Не удалось записать CSV", file.errorString());
}
