#include "configuration.h"
#include "heatingsystem.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <cmath>

QByteArray encodeSettings(const HeatingSystem& home) {
    QJsonArray rooms;
    for (const Room& room : home.getRooms()) {
        QJsonArray week;
        for (int d = 0; d < 7; ++d) {
            QJsonArray periods;
            for (const auto& p : room.schedule.dayPeriods(d))
                periods.append(QJsonArray{p.start, p.end});
            week.append(periods);
        }
        rooms.append(QJsonObject{{"name", QString::fromStdString(room.name)},
                                 {"workTemp", room.workTemp}, {"week", week}});
    }
    const QJsonObject root{{"format", "heating-1"}, {"M", home.setback()},
                           {"N", home.threshold()}, {"seed", static_cast<int>(home.seed())},
                           {"deviation", home.deviation()}, {"rooms", rooms}};
    return QJsonDocument(root).toJson();
}

QString applySettings(HeatingSystem& home, const QByteArray& data) {
    QJsonParseError error;
    const auto doc = QJsonDocument::fromJson(data, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
        return "Не удалось прочитать данные JSON.";
    const auto root = doc.object();
    const auto rooms = root.value("rooms").toArray();
    if (root.value("format").toString() != "heating-1" ||
        rooms.size() != static_cast<int>(home.getRooms().size()))
        return "Этот файл не соответствует плану дома.";
    const int m = root.value("M").toInt(-1);
    const int n = root.value("N").toInt(-1);
    const int seed = root.value("seed").toInt(-1);
    const int shift = root.value("deviation").toInt(-1);
    if (m < 1 || m > 5 || n < 1 || n > 5 || seed < 0 || seed > 999999 ||
        shift < 0 || shift > 60)
        return "Значения M, N, зерна или сдвига выходят за допустимые пределы.";

    HeatingSystem updated = home;
    updated.setParameters(m, n);
    updated.setSensorOptions(seed, shift);
    for (int i = 0; i < rooms.size(); ++i) {
        const auto room = rooms.at(i).toObject();
        const auto week = room.value("week").toArray();
        const double temp = room.value("workTemp").toDouble();
        const QString name = QString::fromStdString(home.getRoom(i).name);
        const QString problem = QString("Проверьте температуру и расписание комнаты «%1».").arg(name);
        if (room.value("name").toString() != name || week.size() != 7 ||
            temp < 10 || temp > 35 || std::abs(temp * 10 - std::round(temp * 10)) > 1e-8)
            return problem;
        Schedule plan;
        for (int day = 0; day < 7; ++day) {
            if (!week.at(day).isArray()) return problem;
            int lastEnd = 0;
            for (auto item : week.at(day).toArray()) {
                const auto range = item.toArray();
                if (range.size() != 2) return problem;
                int start = range.at(0).toInt(-1), end = range.at(1).toInt(-1);
                if (start < lastEnd || end <= start || !plan.setRange(day, start, end))
                    return problem;
                lastEnd = end;
            }
        }
        updated.setWorkTemp(i, temp);
        updated.setSchedule(i, plan);
    }
    home = std::move(updated);
    return {};
}
