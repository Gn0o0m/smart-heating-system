#pragma once

#include <QByteArray>
#include <QString>

class HeatingSystem;

QByteArray encodeSettings(const HeatingSystem& home);
// При ошибке исходная модель не меняется. При успехе возвращается пустая строка.
QString applySettings(HeatingSystem& home, const QByteArray& data);
