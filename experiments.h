#pragma once

#include "heatingsystem.h"
#include <iosfwd>

enum class Scenario { Current, Weekdays, Empty, Full };

struct Series {
    Scenario scenario;
    int m;
    int n;
    std::vector<Statistics> trials;

    double meanFuel() const;
    double meanOccupiedMinutes() const;
    double meanPreheatMinutes() const;
    double outsidePercent() const; // -1, если все комнаты пустовали
};

struct Experiment {
    std::uint32_t firstSeed;
    int deviation;
    int m;
    int n;
    std::vector<Series> series;

    const Series& find(Scenario scenario, int m, int n) const;
    void writeCsv(std::ostream& out) const;
};

const char* scenarioName(Scenario scenario);
Experiment compareWeeks(const HeatingSystem& source, int repetitions);
