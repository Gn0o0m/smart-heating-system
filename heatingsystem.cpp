#include "heatingsystem.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace {
int wrap(int minute, int cycle) {
    const int rest = minute % cycle;
    return rest < 0 ? rest + cycle : rest;
}
} // namespace

bool Schedule::setRange(int day, int start, int end, bool occupied) {
    if (day < 0 || day >= 7 || start < 0 || start >= Day ||
        end < 0 || end > Day || start == end)
        return false;
    if (end < start) end += Day;
    for (int m = start; m < end; ++m)
        plan.set((day * Day + m) % Week, occupied);
    rebuildPeriods();
    return true;
}

bool Schedule::isScheduled(int minute) const {
    return plan[wrap(minute, Week)];
}

std::vector<Period> Schedule::dayPeriods(int day) const {
    std::vector<Period> result;
    if (day < 0 || day >= 7) return result;
    int m = 0;
    while (m < Day) {
        if (!plan[day * Day + m]) {
            ++m;
            continue;
        }
        int start = m;
        while (m < Day && plan[day * Day + m]) ++m;
        result.push_back({start, m});
    }
    return result;
}

void Schedule::rebuildPeriods() {
    runs.clear();
    if (plan.none() || plan.all()) return;
    for (int t = 0; t < Week; ++t) {
        if (!plan[t] || isScheduled(t - 1)) continue;
        int end = t + 1;
        while (isScheduled(end)) ++end;
        runs.push_back({t, end});
        t = end - 1;
    }
}

int Schedule::minutesToArrival(int minute) const {
    if (runs.empty()) return 0;
    const int t = wrap(minute, Week);
    auto next = std::upper_bound(runs.begin(), runs.end(), t,
                                 [](int m, Period p) { return m < p.start; });
    return (next == runs.end() ? Week + runs.front().start : next->start) - t;
}

Room::Room(std::string label, double a, double c, double work, double initial)
    : name(std::move(label)), area(a), radiatorConstC(c), workTemp(work),
      initialTemp(initial), currentTemp(initial), targetTemp(work) {
    if (!(a > 0) || !(c > 0) || !std::isfinite(a) || !std::isfinite(c) ||
        !std::isfinite(work) || !std::isfinite(initial))
        throw std::invalid_argument("Invalid room parameters");
}

double Room::fuelPerMinute() const {
    return area * radiatorConstC * static_cast<int>(valve);
}
