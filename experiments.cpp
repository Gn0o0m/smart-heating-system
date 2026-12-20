#include "experiments.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <locale>
#include <ostream>
#include <stdexcept>

namespace {
HeatingSystem withSchedule(HeatingSystem home, Scenario scenario) {
    home.setEnabled(true);
    for (std::size_t i = 0; i < home.getRooms().size(); ++i) {
        Schedule plan;
        if (scenario == Scenario::Weekdays) {
            plan = home.getRoom(i).schedule;
            plan.setRange(5, 0, Day, false);
            plan.setRange(6, 0, Day, false);
        } else if (scenario == Scenario::Full) {
            for (int d = 0; d < 7; ++d) plan.setRange(d, 0, Day);
        }
        home.setSchedule(i, plan);
    }
    return home;
}

Series run(HeatingSystem home, Scenario scenario, int m, int n, int repetitions) {
    Series result{scenario, m, n, {}};
    const auto firstSeed = home.seed();
    home.setEnabled(true);
    home.setParameters(m, n);
    for (int i = 0; i < repetitions; ++i) {
        home.setSensorOptions(firstSeed + i, home.deviation());
        home.reset();
        home.advance(Week);
        result.trials.push_back(home.statistics());
    }
    return result;
}
} // namespace

const char* scenarioName(Scenario scenario) {
    switch (scenario) {
    case Scenario::Current: return "Текущее расписание";
    case Scenario::Weekdays: return "Только будни";
    case Scenario::Empty: return "Без людей";
    case Scenario::Full: return "Круглосуточно";
    }
    return "";
}

double Series::meanFuel() const {
    double sum = 0;
    for (const auto& trial : trials) sum += trial.fuel;
    return sum / trials.size();
}

double Series::meanOccupiedMinutes() const {
    double sum = 0;
    for (const auto& trial : trials) sum += trial.occupiedMinutes;
    return sum / trials.size();
}

double Series::meanPreheatMinutes() const {
    double sum = 0;
    for (const auto& trial : trials) sum += trial.preheatMinutes;
    return sum / trials.size();
}

double Series::outsidePercent() const {
    double occupied = 0;
    double outside = 0;
    for (const auto& trial : trials) {
        occupied += trial.occupiedMinutes;
        outside += trial.outsideOneDegree;
    }
    return occupied ? 100.0 * outside / occupied : -1;
}

Experiment compareWeeks(const HeatingSystem& source, int repetitions) {
    if (repetitions < 1) throw std::invalid_argument("At least one trial required");
    Experiment result{source.seed(), source.deviation(), source.setback(), source.threshold(), {}};
    for (int m = 1; m <= 5; ++m)
        for (int n = 1; n <= 5; ++n)
            result.series.push_back(run(source, Scenario::Current, m, n, repetitions));

    for (Scenario sc : {Scenario::Weekdays, Scenario::Empty, Scenario::Full})
        result.series.push_back(run(withSchedule(source, sc), sc, result.m, result.n, repetitions));
    return result;
}

const Series& Experiment::find(Scenario scenario, int m, int n) const {
    for (const auto& row : series)
        if (row.scenario == scenario && row.m == m && row.n == n) return row;
    throw std::out_of_range("Unknown series");
}

void Experiment::writeCsv(std::ostream& out) const {
    // Excel с русской локалью. Сохраняем отдельные прогоны, а не только средние.
    out.imbue(std::locale::classic());
    out << "\xEF\xBB\xBF" "Расписание;M;N;Зерно;Сдвиг_мин;Топливо;"
           "Присутствие_мин;Вне_1C_мин;Прогрев_мин\r\n";
    for (const auto& row : series) {
        auto seed = firstSeed;
        for (const auto& t : row.trials) {
            const auto fuel = std::llround(t.fuel * 100);
            out << scenarioName(row.scenario) << ';' << row.m << ';' << row.n << ';'
                << seed++ << ';' << deviation << ';' << fuel / 100 << ','
                << std::setw(2) << std::setfill('0') << fuel % 100 << ';'
                << t.occupiedMinutes << ';' << t.outsideOneDegree << ';'
                << t.preheatMinutes << "\r\n";
        }
    }
}
