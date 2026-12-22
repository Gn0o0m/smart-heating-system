#pragma once

#include <QIcon>
#include <QString>
#include <QWidget>

class QFrame;
class QLabel;
class QPushButton;
class QComboBox;
class HeatingSystem;

namespace Ui {
enum class Icon { House, Start, Pause, Reset, Power, Save, Open };

void configureApplication();
QIcon icon(Icon kind, const QColor& color);
QString number(double value, int decimals = 1);
QString time(int minute);
QString dayName(int day);
QString dayShort(int day);
QLabel* label(const QString& text, const char* role = "normal");
QPushButton* button(const QString& text, const char* name, const char* role = "plain");
QFrame* panel();
QFrame* divider(bool vertical = false);
QComboBox* roomSelector(const HeatingSystem& home, const char* name);
} // namespace Ui
