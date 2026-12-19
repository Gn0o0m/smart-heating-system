#include "heatingsystem.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <stdexcept>
#include <utility>

namespace {
constexpr double eps = 1e-8;

int wrap(int minute, int cycle) {
    const int rest = minute % cycle;
    return rest < 0 ? rest + cycle : rest;
}

double timeFactor(int minute) {
    const int hour = wrap(minute, Day) / 60;
    if (hour < 6) return 1.5;
    if (hour >= 12 && hour < 18) return 0.7;
    return 1.0;
}

// Отдельная последовательность для каждой комнаты и календарной недели.
// Отбрасывание неполного остатка даёт равные вероятности на всём отрезке
// и одинаковые последовательности на разных реализациях стандартной библиотеки.
std::array<int, 7> dailyShifts(std::uint32_t seed, std::size_t room,
                               std::int64_t week, int limit) {
    std::seed_seq key{seed, static_cast<std::uint32_t>(room),
                      static_cast<std::uint32_t>(week)};
    std::mt19937 rng(key);
    const auto count = static_cast<std::uint32_t>(2 * limit + 1);
    const auto reject = (0u - count) % count;
    std::array<int, 7> shifts{};
    for (int& shift : shifts) {
        std::uint32_t x;
        do { x = rng(); } while (x < reject);
        shift = static_cast<int>(x % count) - limit;
    }
    return shifts;
}

ValveState regulate(const Room& room, int n) {
    if (room.mode == Mode::Off) return ValveState::CLOSED;
    const double deficit = room.targetTemp - room.currentTemp;
    if (deficit >= n - eps) return ValveState::FULL_OPEN;
    if (deficit <= -n + eps) return ValveState::CLOSED;

    // В пределах порога продолжаем начатую коррекцию до пересечения цели.
    // Плановый прогрев разрешён и при M < N.
    if (deficit > eps && (room.mode == Mode::Preheat || room.valve == ValveState::FULL_OPEN))
        return ValveState::FULL_OPEN;
    if (deficit < -eps && room.valve == ValveState::CLOSED)
        return ValveState::CLOSED;
    return ValveState::HALF_OPEN;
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

HeatingSystem HeatingSystem::example() {
    HeatingSystem home;
    Room living("Гостиная", 25, 0.12, 22, 19);
    Room office("Кабинет", 15, 0.10, 21, 18);
    Room kitchen("Кухня", 12, 0.15, 20, 18.5);
    Room bath("Ванная", 6, 0.20, 24, 21);
    for (int d = 0; d < 7; ++d) {
        const bool weekend = d >= 5;
        living.schedule.setRange(d, (weekend ? 11 : 18) * 60, 23 * 60);
        if (!weekend) office.schedule.setRange(d, 9 * 60, 17 * 60);
        const int morning = (weekend ? 9 : 7) * 60;
        kitchen.schedule.setRange(d, morning, morning + 120);
        kitchen.schedule.setRange(d, 19 * 60, 21 * 60);
        bath.schedule.setRange(d, morning, morning + 60);
        bath.schedule.setRange(d, 22 * 60, 22 * 60 + 30);
    }
    for (const auto* room : {&living, &office, &kitchen, &bath})
        home.addRoom(*room);
    return home;
}

void HeatingSystem::addRoom(const Room& room) {
    rooms.push_back(room);
    presence.emplace_back();
    simulatePresence(rooms.size() - 1);
    updateControlLogic();
}

void HeatingSystem::setEnabled(bool value) {
    if (enabled == value) return;
    enabled = value;
    if (enabled)
        for (auto& room : rooms) room.valve = ValveState::HALF_OPEN;
    updateControlLogic();
}

void HeatingSystem::setParameters(int m, int n) {
    paramM = std::clamp(m, 1, 5);
    paramN = std::clamp(n, 1, 5);
    updateControlLogic();
}

void HeatingSystem::setWorkTemp(std::size_t i, double degrees) {
    if (!std::isfinite(degrees)) throw std::invalid_argument("Invalid temperature");
    rooms.at(i).workTemp = degrees;
    updateControlLogic();
}

void HeatingSystem::setSchedule(std::size_t i, const Schedule& value) {
    rooms.at(i).schedule = value;
    simulatePresence(i);
    updateControlLogic();
}

void HeatingSystem::setSensorOptions(std::uint32_t seed, int deviationMinutes) {
    randomSeed = seed;
    maxShift = std::clamp(deviationMinutes, 0, 60);
    for (std::size_t i = 0; i < rooms.size(); ++i) simulatePresence(i);
    updateControlLogic();
}

void HeatingSystem::simulatePresence(std::size_t index) {
    const Schedule& plan = rooms[index].schedule;
    auto& actual = presence[index];
    actual.reset();
    if (plan.alwaysOccupied()) {
        actual.set();
        return;
    }
    if (plan.periods().empty()) return;

    // Сдвиг задаётся днём начала периода. Соседние недели нужны для
    // воскресных ночей и ранних приходов в понедельник.
    // У почти непрерывной занятости положительный сдвиг может перенести
    // хвост самого длинного периода даже через две границы недели.
    const int first = plan.periods().back().end + maxShift > 2 * Week ? -2 : -1;
    for (int offset = first; offset <= 1; ++offset) {
        const auto shifts = dailyShifts(randomSeed, index, weekNumber() + offset, maxShift);
        for (const Period p : plan.periods()) {
            const int delta = offset * Week + shifts[p.start / Day];
            const int end = std::min(Week, p.end + delta);
            for (int t = std::max(0, p.start + delta); t < end; ++t)
                actual.set(t);
        }
    }
}

double HeatingSystem::heatingRate(int minute) { return 0.08 / timeFactor(minute); }
double HeatingSystem::coolingRate(int minute) { return 0.02 * timeFactor(minute); }

double HeatingSystem::heatingCapacity(int minute, int duration) {
    if (duration <= 0) return 0;
    // Префиксные суммы учитывают переход через 06:00, 12:00, 18:00 и полночь.
    static const auto sum = [] {
        std::array<double, Day + 1> values{};
        for (int t = 0; t < Day; ++t) values[t + 1] = values[t] + heatingRate(t);
        return values;
    }();
    const int start = wrap(minute, Day);
    const auto end = static_cast<std::int64_t>(start) + duration;
    return (end / Day) * sum[Day] + sum[end % Day] - sum[start];
}

bool HeatingSystem::needsPreheat(const Room& room) const {
    const int t = getCurrentWeekMinute();
    const int until = room.schedule.minutesToArrival(t);
    if (!until) return false;
    // Можно ли отложить пуск ещё на минуту даже при остывании?
    const double deficit = room.workTemp - room.currentTemp + coolingRate(t);
    return deficit > heatingCapacity(t + 1, until - 1) + eps;
}

void HeatingSystem::updateControlLogic() {
    for (std::size_t i = 0; i < rooms.size(); ++i) {
        Room& room = rooms[i];
        room.peoplePresent = presence[i][getCurrentWeekMinute()];
        if (!enabled) room.mode = Mode::Off;
        else if (room.peoplePresent) room.mode = Mode::Occupied;
        else if (needsPreheat(room)) room.mode = Mode::Preheat;
        else room.mode = Mode::Standby;
        room.targetTemp = room.workTemp - (room.mode == Mode::Standby ? paramM : 0);
        room.valve = regulate(room, paramN);
    }
}

double HeatingSystem::fuelPerMinute() const {
    double rate = 0;
    for (const Room& room : rooms) rate += room.fuelPerMinute();
    return rate;
}

void HeatingSystem::reset() {
    elapsed = 0;
    totals = {};
    for (std::size_t i = 0; i < rooms.size(); ++i) {
        auto& room = rooms[i];
        room.currentTemp = room.initialTemp;
        room.fuel = 0.0;
        room.valve = ValveState::HALF_OPEN;
        simulatePresence(i);
    }
    updateControlLogic();
}

void HeatingSystem::stepMinute() {
    // Клапан, датчик и показанная скорость расхода относятся к одному [t, t+1).
    const int t = getCurrentWeekMinute();
    const double heat = heatingRate(t);
    const double cool = coolingRate(t);
    for (auto& room : rooms) {
        if (room.peoplePresent) {
            ++totals.occupiedMinutes;
            if (std::abs(room.currentTemp - room.workTemp) > 1.0 + eps)
                ++totals.outsideOneDegree;
        }
        if (room.mode == Mode::Preheat) ++totals.preheatMinutes;
        const double cost = room.fuelPerMinute();
        room.fuel += cost;
        totals.fuel += cost;
        if (room.valve == ValveState::CLOSED) room.currentTemp -= cool;
        if (room.valve == ValveState::FULL_OPEN) room.currentTemp += heat;
    }
    ++elapsed;
    if (getCurrentWeekMinute() == 0)
        for (std::size_t i = 0; i < rooms.size(); ++i) simulatePresence(i);
    updateControlLogic();
}

void HeatingSystem::advance(int minutes) {
    for (int i = 0; i < minutes; ++i) stepMinute();
}
