#include "scheduleeditor.h"
#include "uihelpers.h"

#include <QComboBox>
#include <QGridLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTimeEdit>
#include <QVBoxLayout>

namespace {
constexpr int scaleHeight = 32;

int minutes(const QTimeEdit* field) {
    return field->time().hour() * 60 + field->time().minute();
}

QString periodText(Period p) {
    return Ui::time(p.start) + " – " + Ui::time(p.end);
}
} // namespace

WeekView::WeekView(QWidget* parent) : QWidget(parent), days(7) {
    setMinimumSize(480, 393);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::PointingHandCursor);
    setAccessibleName("Недельное расписание. Выберите день стрелками вверх и вниз");
}

void WeekView::showPlan(const Schedule& schedule, int day) {
    selected = day;
    for (int d = 0; d < 7; ++d) days[d] = schedule.dayPeriods(d);
    update();
}

void WeekView::showTime(int minute) {
    if (minute != now) { now = minute; update(); }
}

void WeekView::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const int left = 57;
    const int w = width() - left - 25;
    const double h = (height() - scaleHeight) / 7.0;
    auto x = [&](int m) { return left + w * m / double(Day); };
    QFont f = font();
    f.setPixelSize(12);
    p.setFont(f);
    p.setPen(QColor("#546c7c"));
    for (int hour = 0; hour <= 24; hour += 4)
        p.drawText(QRectF(x(hour * 60) - 24, 0, 48, scaleHeight - 3),
                   Qt::AlignCenter, Ui::time(hour * 60));

    for (int d = 0; d < 7; ++d) {
        const double y = scaleHeight + h * d;
        p.setPen(Qt::NoPen);
        p.setBrush(d == selected ? QColor("#e6f4f1") :
                   (d % 2 ? QColor("#f6f9fa") : QColor("#ffffff")));
        p.drawRoundedRect(QRectF(1, y + 1, width() - 2, h - 2), 6, 6);
        f.setWeight(QFont::DemiBold);
        f.setPixelSize(15);
        p.setFont(f);
        p.setPen(d == selected ? QColor("#006758") : QColor("#263f4c"));
        p.drawText(QRectF(3, y, left - 6, h), Qt::AlignCenter, Ui::dayShort(d));

        const double barY = y + h / 2 - 16;
        p.fillRect(QRectF(left, barY, w, 13), QColor("#e0e8ed"));
        for (int hour = 4; hour < 24; hour += 4)
            p.fillRect(QRectF(x(hour * 60), barY, 1, 13), QColor("#c1d0da"));

        QStringList ranges;
        for (Period interval : days[d]) {
            p.fillRect(QRectF(x(interval.start), barY,
                              qMax(1.0, x(interval.end) - x(interval.start)), 13),
                       QColor("#138477"));
            ranges << periodText(interval);
        }
        if (d == now / Day) {
            const double mark = x(now % Day);
            p.setPen(QPen(QColor("#c25c1c"), 2));
            p.drawLine(QPointF(mark, barY - 4), QPointF(mark, barY + 16));
        }
        f.setWeight(QFont::Normal);
        f.setPixelSize(13);
        p.setFont(f);
        p.setPen(QColor("#51687b"));
        const QString text = ranges.isEmpty() ? "Нет интервалов" : ranges.join("      ");
        p.drawText(QRectF(left, barY + 15, w, 21), Qt::AlignVCenter,
                   p.fontMetrics().elidedText(text, Qt::ElideRight, w));
    }
}

void WeekView::mousePressEvent(QMouseEvent* e) {
    const int y = e->pos().y() - scaleHeight;
    if (e->button() == Qt::LeftButton && y >= 0)
        emit dayChosen(qMin(6, y * 7 / (height() - scaleHeight)));
}

void WeekView::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Up) emit dayChosen((selected + 6) % 7);
    else if (e->key() == Qt::Key_Down) emit dayChosen((selected + 1) % 7);
    else QWidget::keyPressEvent(e);
}

ScheduleEditor::ScheduleEditor(HeatingSystem& model, QWidget* parent)
    : QWidget(parent), home(model) {
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(16);
    auto* left = Ui::panel();
    auto* week = new QVBoxLayout(left);
    week->setContentsMargins(20, 16, 20, 14);
    auto* top = new QHBoxLayout;
    top->addWidget(Ui::label("Расписание", "heading"));
    rooms = Ui::roomSelector(home, "scheduleRoom");
    rooms->setMinimumWidth(166);
    top->addWidget(rooms);
    top->addStretch();
    auto* load = Ui::button("Открыть", "loadSettings");
    auto* save = Ui::button("Сохранить", "saveSettings");
    load->setToolTip("Загрузить настройки и графики всех комнат из JSON");
    save->setToolTip("Сохранить параметры и расписания всех комнат в JSON");
    load->setIcon(Ui::icon(Ui::Icon::Open, QColor("#345565")));
    save->setIcon(Ui::icon(Ui::Icon::Save, QColor("#345565")));
    top->addWidget(load);
    top->addWidget(save);
    week->addLayout(top);
    chart = new WeekView;
    chart->setObjectName("weekView");
    week->addWidget(chart, 1);
    auto* legend = Ui::label("Зелёные полосы показывают плановое присутствие, оранжевая метка — время модели.", "muted");
    legend->setWordWrap(true);
    week->addWidget(legend);
    layout->addWidget(left, 1);

    auto* right = Ui::panel();
    right->setFixedWidth(334);
    auto* box = new QVBoxLayout(right);
    box->setContentsMargins(18, 16, 18, 16);
    box->setSpacing(9);
    auto* dayRow = new QHBoxLayout;
    days = new QComboBox;
    days->setObjectName("day");
    for (int d = 0; d < 7; ++d) days->addItem(Ui::dayName(d));
    dayTotal = Ui::label("", "accent");
    dayRow->addWidget(days, 1);
    dayRow->addWidget(dayTotal);
    box->addLayout(dayRow);
    intervals = new QListWidget;
    intervals->setObjectName("periods");
    intervals->setMinimumHeight(72);
    intervals->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Ignored);
    intervals->setAlternatingRowColors(true);
    box->addWidget(intervals, 1);

    auto* times = new QHBoxLayout;
    start = new QTimeEdit(QTime(9, 0));
    end = new QTimeEdit(QTime(17, 0));
    start->setObjectName("startTime");
    end->setObjectName("endTime");
    start->setDisplayFormat("HH:mm");
    end->setDisplayFormat("HH:mm");
    times->addWidget(Ui::label("С"));
    times->addWidget(start, 1);
    times->addWidget(Ui::label("до"));
    times->addWidget(end, 1);
    box->addLayout(times);
    hint = Ui::label("", "muted");
    hint->setWordWrap(true);
    hint->setMinimumHeight(36);
    box->addWidget(hint);
    auto* actions = new QGridLayout;
    auto* add = Ui::button("Добавить", "addPeriod", "primary");
    replace = Ui::button("Изменить", "replacePeriod");
    remove = Ui::button("Удалить", "deletePeriod");
    auto* all = Ui::button("Весь день", "fillDay");
    auto* clear = Ui::button("Очистить день", "clearDay");
    actions->addWidget(add, 0, 0, 1, 3);
    actions->addWidget(replace, 0, 3, 1, 3);
    actions->addWidget(remove, 1, 0, 1, 3);
    actions->addWidget(clear, 1, 3, 1, 3);
    actions->addWidget(all, 2, 0, 1, 6);
    box->addLayout(actions);
    box->addWidget(Ui::divider());
    box->addWidget(Ui::label("Копировать выбранный день", "subheading"));
    auto* copyRow = new QHBoxLayout;
    copyTarget = new QComboBox;
    copyTarget->setObjectName("copyTarget");
    copyTarget->addItems({"На будни", "На выходные", "На всю неделю"});
    auto* copy = Ui::button("Копировать", "copyDay", "soft");
    copy->setToolTip("Заменить интервалы целевых дней графиком выбранного дня");
    copyRow->addWidget(copyTarget, 1);
    copyRow->addWidget(copy);
    box->addLayout(copyRow);
    layout->addWidget(right);

    connect(load, &QPushButton::clicked, this, &ScheduleEditor::openRequested);
    connect(save, &QPushButton::clicked, this, &ScheduleEditor::saveRequested);
    connect(rooms, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ScheduleEditor::roomSelected);
    connect(chart, &WeekView::dayChosen, days, &QComboBox::setCurrentIndex);
    connect(days, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ScheduleEditor::refresh);
    connect(start, &QTimeEdit::timeChanged, this, &ScheduleEditor::displayHint);
    connect(end, &QTimeEdit::timeChanged, this, &ScheduleEditor::displayHint);
    connect(intervals, &QListWidget::currentRowChanged, this, [this](int index) {
        remove->setEnabled(index >= 0);
        replace->setEnabled(index >= 0);
        if (index < 0) return;
        const auto period = schedule().dayPeriods(days->currentIndex()).at(index);
        start->setTime(QTime(0, 0).addSecs(60 * period.start));
        end->setTime(QTime(0, 0).addSecs(60 * period.end));
    });
    connect(add, &QPushButton::clicked, this, [this] { editPeriod(false); });
    connect(replace, &QPushButton::clicked, this, [this] { editPeriod(true); });
    connect(remove, &QPushButton::clicked, this, [this] {
        const int d = days->currentIndex();
        const auto period = schedule().dayPeriods(d).at(intervals->currentRow());
        Schedule plan = schedule();
        plan.setRange(d, period.start, period.end, false);
        commit(plan);
    });
    auto fill = [this](bool full) {
        Schedule plan = schedule();
        plan.setRange(days->currentIndex(), 0, Day, full);
        commit(plan);
    };
    connect(all, &QPushButton::clicked, this, [fill] { fill(true); });
    connect(clear, &QPushButton::clicked, this, [fill] { fill(false); });
    connect(copy, &QPushButton::clicked, this, &ScheduleEditor::copyDay);
    refresh();
}

const Schedule& ScheduleEditor::schedule() const {
    return home.getRoom(rooms->currentIndex()).schedule;
}

void ScheduleEditor::selectRoom(int room) {
    QSignalBlocker block(rooms);
    rooms->setCurrentIndex(room);
    refresh();
}

void ScheduleEditor::refresh() {
    const int d = days->currentIndex();
    chart->showPlan(schedule(), d);
    showTime();
    intervals->clear();
    int total = 0;
    for (const Period p : schedule().dayPeriods(d)) {
        intervals->addItem(periodText(p));
        total += p.end - p.start;
    }
    dayTotal->setText(QString("%1 ч %2 мин").arg(total / 60).arg(total % 60));
    remove->setEnabled(false);
    replace->setEnabled(false);
    if (intervals->count()) intervals->setCurrentRow(0);
    else {
        start->setTime(QTime(9, 0));
        end->setTime(QTime(17, 0));
    }
    displayHint();
}

void ScheduleEditor::showTime() { chart->showTime(home.getCurrentWeekMinute()); }

void ScheduleEditor::displayHint() {
    const int from = minutes(start), to = minutes(end);
    if (from == to && from != 0)
        hint->setText("Укажите разное время начала и конца.");
    else if (to == 0)
        hint->setText("Конец в 00:00 означает полночь в конце выбранного дня.");
    else if (to < from)
        hint->setText("Интервал продолжится на следующие сутки и разделится в полночь.");
    else
        hint->setText("Пересекающиеся интервалы объединяются. Изменения действуют сразу.");
}

void ScheduleEditor::commit(const Schedule& plan) {
    home.setSchedule(rooms->currentIndex(), plan);
    refresh();
    emit scheduleChanged();
}

void ScheduleEditor::editPeriod(bool replaceSelected) {
    const int d = days->currentIndex();
    Schedule plan = schedule();
    if (replaceSelected) {
        const Period old = plan.dayPeriods(d).at(intervals->currentRow());
        plan.setRange(d, old.start, old.end, false);
    }
    const int to = minutes(end);
    if (plan.setRange(d, minutes(start), to == 0 ? Day : to)) commit(plan);
    else start->setFocus();
}

void ScheduleEditor::copyDay() {
    Schedule plan = schedule();
    const auto source = plan.dayPeriods(days->currentIndex());
    const int group = copyTarget->currentIndex();
    for (int d = 0; d < 7; ++d) {
        if ((group == 0 && d >= 5) || (group == 1 && d < 5)) continue;
        plan.setRange(d, 0, Day, false);
        for (Period p : source) plan.setRange(d, p.start, p.end);
    }
    commit(plan);
}
