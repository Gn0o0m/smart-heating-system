#pragma once

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

constexpr int Day = 24 * 60;
constexpr int Week = 7 * Day;

// Полуинтервал в минутах. Конец суток 24:00 задаётся числом 1440.
struct Period {
    int start;
    int end;
};

class Schedule {
public:
    // Если end < start, интервал заканчивается на следующие сутки.
    bool setRange(int day, int start, int end, bool occupied = true);
    bool isScheduled(int minute) const;
    std::vector<Period> dayPeriods(int day) const;
    int minutesToArrival(int minute) const;  // 0, если нет переходов 0 -> 1

    // Соседние периоды объединены, в том числе через границу недели.
    const std::vector<Period>& periods() const { return runs; }
    bool alwaysOccupied() const { return plan.all(); }

private:
    std::bitset<Week> plan;
    std::vector<Period> runs;
    void rebuildPeriods();
};

enum class ValveState { CLOSED = 0, HALF_OPEN = 2, FULL_OPEN = 5 };
enum class Mode { Off, Standby, Preheat, Occupied };

struct Room {
    Room(std::string name, double area, double radiatorConstC,
         double workTemp, double initialTemp);

    std::string name;
    double area;
    double radiatorConstC;
    double workTemp;
    double initialTemp;
    Schedule schedule;

    double currentTemp;
    double targetTemp;
    bool peoplePresent = false;
    ValveState valve = ValveState::HALF_OPEN;
    Mode mode = Mode::Standby;
    double fuel = 0.0;

    double fuelPerMinute() const;
};
