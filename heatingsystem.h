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

struct Statistics {
    double fuel = 0.0;
    std::int64_t occupiedMinutes = 0;    // Каждая комната учитывается отдельно.
    std::int64_t outsideOneDegree = 0;
    std::int64_t preheatMinutes = 0;
};

class HeatingSystem {
public:
    static HeatingSystem example();
    void addRoom(const Room& room);
    const std::vector<Room>& getRooms() const { return rooms; }
    const Room& getRoom(std::size_t i) const { return rooms.at(i); }

    void setEnabled(bool enabled);
    void setParameters(int m, int n);
    void setWorkTemp(std::size_t i, double degrees);
    void setSchedule(std::size_t i, const Schedule& schedule);
    void setSensorOptions(std::uint32_t seed, int deviationMinutes);

    bool isEnabled() const { return enabled; }
    int setback() const { return paramM; }
    int threshold() const { return paramN; }
    std::uint32_t seed() const { return randomSeed; }
    int deviation() const { return maxShift; }
    int getCurrentWeekMinute() const { return static_cast<int>(elapsed % Week); }
    std::int64_t weekNumber() const { return elapsed / Week + 1; }
    double getTotalFuel() const { return totals.fuel; }
    double fuelPerMinute() const;
    const Statistics& statistics() const { return totals; }

    void reset();
    void stepMinute();
    void advance(int minutes);

    static double heatingRate(int minute);
    static double coolingRate(int minute);
    static double heatingCapacity(int minute, int duration);

private:
    std::vector<Room> rooms;
    std::vector<std::bitset<Week>> presence;
    bool enabled = true;
    int paramM = 3;
    int paramN = 1;
    std::uint32_t randomSeed = 7;
    int maxShift = 30;
    std::int64_t elapsed = 0;
    Statistics totals;

    void simulatePresence(std::size_t index);
    void updateControlLogic();
    bool needsPreheat(const Room& room) const;
};
