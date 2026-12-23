#include "MainWindow.h"
#include "configuration.h"
#include "experimentpage.h"
#include "houseplan.h"
#include "scheduleeditor.h"
#include "uihelpers.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QGridLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QScreen>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QApplication>

namespace {
QSpinBox* integer(const char* name, int min, int max, const QString& suffix = {}) {
    auto* box = new QSpinBox;
    box->setObjectName(name);
    box->setRange(min, max);
    box->setSuffix(suffix);
    box->setFixedWidth(108);
    box->setKeyboardTracking(false);
    return box;
}

void pair(QGridLayout* layout, int row, const QString& text, QWidget* value) {
    auto* caption = Ui::label(text);
    caption->setBuddy(value);
    layout->addWidget(caption, row, 0);
    layout->addWidget(value, row, 1, Qt::AlignRight);
    layout->setColumnStretch(0, 1);
}
} // namespace

MainWindow::MainWindow(QWidget* parent) : QWidget(parent) {
    setWindowTitle("Модельная система регулирования домашнего отопления");
    setMinimumSize(720, 500);
    const QSize screenSize = QApplication::primaryScreen()->availableGeometry().size();
    resize(QSize(1230, 830).boundedTo(screenSize - QSize(40, 70)));

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    auto* scroll = new QScrollArea;
    scroll->setObjectName("root");
    scroll->setWidgetResizable(true);
    root->addWidget(scroll);
    auto* canvas = new QWidget;
    canvas->setObjectName("canvas");
    auto* box = new QVBoxLayout(canvas);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(0);
    timer = new QTimer(this);
    timer->setTimerType(Qt::PreciseTimer);
    pages = new QStackedWidget;
    pages->setObjectName("pages");
    box->addWidget(header());
    auto* contents = new QVBoxLayout;
    contents->setContentsMargins(20, 14, 20, 18);
    contents->setSpacing(14);
    contents->addWidget(timeline());
    pages->addWidget(planPage());
    editor = new ScheduleEditor(home);
    experiments = new ExperimentPage(home);
    pages->addWidget(editor);
    pages->addWidget(experiments);
    contents->addWidget(pages, 1);
    box->addLayout(contents, 1);
    scroll->setWidget(canvas);

    connect(editor, &ScheduleEditor::roomSelected, this, &MainWindow::selectRoom);
    connect(editor, &ScheduleEditor::scheduleChanged, this, &MainWindow::settingsChanged);
    connect(editor, &ScheduleEditor::saveRequested, this, &MainWindow::saveSettings);
    connect(editor, &ScheduleEditor::openRequested, this, &MainWindow::loadSettings);
    connect(timer, &QTimer::timeout, this, [this] {
        advance(qMax(1, speed->currentData().toInt() / 10));
    });
    syncInputs();
    setPlaying(false);
    refresh();
}

QWidget* MainWindow::header() {
    auto* bar = new QFrame;
    bar->setObjectName("header");
    bar->setFixedHeight(64);
    auto* row = new QHBoxLayout(bar);
    row->setContentsMargins(24, 0, 22, 0);
    row->setSpacing(8);
    auto* logo = Ui::label("");
    logo->setPixmap(Ui::icon(Ui::Icon::House, QColor("#04796b")).pixmap(32, 32));
    row->addWidget(logo);
    row->addWidget(Ui::label("Отопление дома", "title"));
    row->addStretch();
    auto* group = new QButtonGroup(this);
    auto addTab = [&](const QString& text, const char* name, int index) {
        auto* button = Ui::button(text, name, "nav");
        button->setCheckable(true);
        button->setChecked(index == 0);
        button->setFixedHeight(63);
        group->addButton(button, index);
        row->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, index] {
            pages->setCurrentIndex(index);
            if (index == 2) experiments->ensureResults();
            refresh();
        });
        return button;
    };
    addTab("План дома", "planTab", 0);
    scheduleTab = addTab("Расписание", "scheduleTab", 1);
    addTab("Эксперименты", "experimentTab", 2);
    row->addStretch();
    power = Ui::button("", "power", "power");
    power->setCheckable(true);
    power->setChecked(true);
    power->setFixedWidth(240);
    power->setToolTip("Выключение закрывает все клапаны. Часы и датчики продолжают работать.");
    auto updatePower = [this](bool on) {
        power->setText(on ? "Регулирование включено" : "Регулирование выключено");
        power->setIcon(Ui::icon(Ui::Icon::Power, QColor(on ? "#12654a" : "#51687b")));
    };
    updatePower(true);
    connect(power, &QPushButton::toggled, this, [this, updatePower](bool on) {
        home.setEnabled(on);
        updatePower(on);
        refresh();
    });
    row->addWidget(power);
    return bar;
}

QWidget* MainWindow::timeline() {
    auto* bar = Ui::panel();
    auto* row = new QHBoxLayout(bar);
    row->setSpacing(8);
    row->setContentsMargins(18, 12, 18, 12);
    clock = Ui::label("", "clock");
    clock->setObjectName("clock");
    row->addWidget(clock);
    auto* calendar = new QVBoxLayout;
    calendar->setSpacing(0);
    weekday = Ui::label("", "value");
    weekday->setMinimumWidth(101);
    week = Ui::label("", "muted");
    calendar->addWidget(weekday);
    calendar->addWidget(week);
    row->addLayout(calendar);
    row->addStretch();
    play = Ui::button("Пуск", "play", "primary");
    play->setFixedWidth(96);
    row->addWidget(play);
    connect(play, &QPushButton::clicked, this, [this] { setPlaying(!timer->isActive()); });

    auto step = [&](const QString& text, const char* name, int count) {
        auto* b = Ui::button(text, name);
        connect(b, &QPushButton::clicked, this, [this, count] { advance(count); });
        row->addWidget(b);
    };
    step("+1 мин", "stepMinute", 1);
    step("+1 ч", "stepHour", 60);
    step("+1 день", "stepDay", Day);
    speed = new QComboBox;
    speed->setObjectName("speed");
    speed->setToolTip("Скорость модельного времени");
    speed->addItem("1 мин/с", 1);
    speed->addItem("10 мин/с", 10);
    speed->addItem("30 мин/с", 30);
    speed->addItem("1 ч/с", 60);
    speed->addItem("6 ч/с", 360);
    speed->addItem("1 день/с", Day);
    speed->setCurrentIndex(2);
    connect(speed, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this] { if (timer->isActive()) setPlaying(true); });
    row->addWidget(speed);
    auto* reset = Ui::button("", "reset");
    reset->setIcon(Ui::icon(Ui::Icon::Reset, QColor("#345565")));
    reset->setFixedWidth(39);
    reset->setToolTip("Сначала. Сбросить время, температуры и счётчики, сохранив настройки");
    reset->setAccessibleName("Сначала");
    connect(reset, &QPushButton::clicked, this, [this] {
        setPlaying(false);
        home.reset();
        refresh();
    });
    row->addWidget(reset);
    row->addStretch();
    row->addWidget(Ui::divider(true));
    row->addSpacing(8);
    auto metric = [&](const QString& caption, const char* role, const char* name, int width) {
        auto* column = new QVBoxLayout;
        column->setSpacing(0);
        column->addWidget(Ui::label(caption, "muted"));
        auto* value = Ui::label("", role);
        value->setObjectName(name);
        value->setMinimumWidth(width);
        column->addWidget(value);
        row->addLayout(column);
        return value;
    };
    rate = metric("Расход, у. е./мин", "stat", "fuelRate", 110);
    total = metric("Всего, у. е.", "fuel", "fuelTotal", 121);
    return bar;
}

QWidget* MainWindow::planPage() {
    auto* page = new QWidget;
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(16);
    auto* left = Ui::panel();
    auto* house = new QVBoxLayout(left);
    house->setContentsMargins(18, 16, 18, 14);
    auto* heading = new QHBoxLayout;
    heading->addWidget(Ui::label("План дома", "heading"));
    heading->addStretch();
    heading->addWidget(Ui::label("Выберите комнату на плане", "muted"));
    house->addLayout(heading);
    plan = new HousePlan(home);
    plan->setObjectName("housePlan");
    connect(plan, &HousePlan::roomSelected, this, &MainWindow::selectRoom);
    house->addWidget(plan, 1);
    layout->addWidget(left, 1);

    auto* side = new QVBoxLayout;
    side->setSpacing(14);
    auto* room = Ui::panel();
    room->setFixedWidth(334);
    auto* options = new QVBoxLayout(room);
    options->setContentsMargins(18, 15, 18, 15);
    options->setSpacing(8);
    rooms = Ui::roomSelector(home, "room");
    options->addWidget(rooms);
    connect(rooms, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::selectRoom);
    auto* details = new QGridLayout;
    details->setVerticalSpacing(6);
    work = new QDoubleSpinBox;
    work->setObjectName("workTemp");
    work->setRange(10, 35);
    work->setDecimals(1);
    work->setSuffix(" °C");
    work->setSingleStep(0.5);
    work->setFixedWidth(108);
    work->setKeyboardTracking(false);
    connect(work, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double v) {
        home.setWorkTemp(selected, v);
        settingsChanged();
    });
    standby = Ui::label("", "value");
    coefficient = Ui::label("", "value");
    valve = Ui::label("", "value");
    roomRate = Ui::label("", "value");
    roomTotal = Ui::label("", "value");
    pair(details, 0, "Рабочая температура", work);
    pair(details, 1, "В режиме ожидания", standby);
    pair(details, 2, "Коэффициент батарей", coefficient);
    pair(details, 3, "Положение клапана", valve);
    pair(details, 4, "Расход за минуту", roomRate);
    pair(details, 5, "Израсходовано", roomTotal);
    options->addLayout(details, 1);
    auto* edit = Ui::button("Расписание комнаты", "editRoomSchedule", "soft");
    connect(edit, &QPushButton::clicked, scheduleTab, &QPushButton::click);
    options->addWidget(edit);
    side->addWidget(room, 6);

    auto* settings = Ui::panel();
    auto* form = new QGridLayout(settings);
    form->setContentsMargins(18, 13, 18, 15);
    form->setVerticalSpacing(7);
    for (int i = 1; i <= 4; ++i) form->setRowStretch(i, 1);
    form->addWidget(Ui::label("Параметры системы", "heading"), 0, 0, 1, 2);
    m = integer("setback", 1, 5, " °C");
    n = integer("threshold", 1, 5, " °C");
    deviation = integer("deviation", 0, 60, " мин");
    seed = integer("seed", 0, 999999);
    m->setToolTip("M — насколько снизить цель в пустой комнате");
    n->setToolTip("N — отклонение от цели, при котором клапан открывается или закрывается");
    deviation->setToolTip("Максимальный случайный сдвиг расписания. При нуле датчик точно следует плану.");
    seed->setToolTip("Одинаковые зерно и расписание воспроизводят одинаковые показания датчиков");
    pair(form, 1, "M   Понижение", m);
    pair(form, 2, "N   Порог", n);
    pair(form, 3, "Сдвиг графика, ±", deviation);
    pair(form, 4, "Зерно генератора", seed);
    auto parameters = [this] {
        home.setParameters(m->value(), n->value());
        settingsChanged();
    };
    auto sensors = [this] {
        home.setSensorOptions(seed->value(), deviation->value());
        settingsChanged();
    };
    for (auto* field : {m, n})
        connect(field, QOverload<int>::of(&QSpinBox::valueChanged), this, parameters);
    for (auto* field : {seed, deviation})
        connect(field, QOverload<int>::of(&QSpinBox::valueChanged), this, sensors);
    side->addWidget(settings, 5);
    layout->addLayout(side);
    return page;
}

void MainWindow::selectRoom(int index) {
    selected = index;
    const QSignalBlocker blockRoom(rooms), blockWork(work);
    rooms->setCurrentIndex(index);
    work->setValue(home.getRoom(index).workTemp);
    plan->selectRoom(index);
    editor->selectRoom(index);
    refresh();
}

void MainWindow::syncInputs() {
    const QSignalBlocker blockM(m), blockN(n), blockSeed(seed), blockDeviation(deviation);
    m->setValue(home.setback());
    n->setValue(home.threshold());
    seed->setValue(static_cast<int>(home.seed()));
    deviation->setValue(home.deviation());
    selectRoom(selected);
}

void MainWindow::settingsChanged() {
    experiments->invalidate();
    refresh();
}

void MainWindow::setPlaying(bool on) {
    if (on) timer->start(speed->currentData().toInt() == 1 ? 1000 : 100);
    else timer->stop();
    play->setText(on ? "Пауза" : "Пуск");
    play->setIcon(Ui::icon(on ? Ui::Icon::Pause : Ui::Icon::Start, Qt::white));
}

void MainWindow::advance(int minutes) {
    home.advance(minutes);
    refresh();
}

void MainWindow::refresh() {
    const int minute = home.getCurrentWeekMinute();
    clock->setText(Ui::time(minute % Day));
    weekday->setText(Ui::dayName(minute / Day));
    week->setText(QString("Неделя %1").arg(home.weekNumber()));
    rate->setText(Ui::number(home.fuelPerMinute(), 2));
    total->setText(Ui::number(home.getTotalFuel(), 2));
    const auto& r = home.getRoom(selected);
    standby->setText(Ui::number(r.workTemp - home.setback()) + " °C");
    coefficient->setText("C = " + Ui::number(r.radiatorConstC, 2));
    valve->setText(QString("K = %1").arg(static_cast<int>(r.valve)));
    roomRate->setText(Ui::number(r.fuelPerMinute(), 2) + " у. е.");
    roomTotal->setText(Ui::number(r.fuel, 2) + " у. е.");
    plan->update();
    editor->showTime();
}

void MainWindow::saveSettings() {
    const QString name = QFileDialog::getSaveFileName(this, "Настройки всех комнат",
                                                      "heating.json", "JSON (*.json)");
    if (name.isEmpty()) return;
    QSaveFile file(name);
    const auto data = encodeSettings(home);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
        QMessageBox::warning(this, "Не удалось сохранить настройки", file.errorString());
}

void MainWindow::loadSettings() {
    const QString name = QFileDialog::getOpenFileName(this, "Загрузить настройки",
                                                      {}, "JSON (*.json)");
    if (name.isEmpty()) return;
    QFile file(name);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, "Не удалось открыть файл", file.errorString());
        return;
    }
    const QString message = applySettings(home, file.readAll());
    if (!message.isEmpty()) {
        QMessageBox::warning(this, "Не удалось загрузить настройки", message);
        return;
    }
    syncInputs();
    settingsChanged();
}
