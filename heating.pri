QT += core gui widgets concurrent
CONFIG += c++17
# MinGW передаёт абсолютный путь к moc_predefs.h в локальной кодировке.
# В каталоге с кириллицей передаём встроенные макросы прямо в moc.
win32-g++: CONFIG += no_moc_predefs
RESOURCES += $$PWD/icons.qrc
win32-g++ {
    # При наличии кириллицы в пути запуск rcc -list из qmake может
    # завершиться ошибкой. Укажем зависимости ресурсов явно.
    load(resources)
    rcc.depend_command =
    rcc.depends += $$PWD/icons/up.svg $$PWD/icons/down.svg
}
msvc: QMAKE_CXXFLAGS += /utf-8
gcc: QMAKE_CXXFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8

SOURCES += \
    $$PWD/MainWindow.cpp \
    $$PWD/heatingsystem.cpp \
    $$PWD/experiments.cpp \
    $$PWD/houseplan.cpp \
    $$PWD/scheduleeditor.cpp \
    $$PWD/experimentpage.cpp \
    $$PWD/configuration.cpp \
    $$PWD/uihelpers.cpp

HEADERS += \
    $$PWD/MainWindow.h \
    $$PWD/heatingsystem.h \
    $$PWD/experiments.h \
    $$PWD/houseplan.h \
    $$PWD/scheduleeditor.h \
    $$PWD/experimentpage.h \
    $$PWD/configuration.h \
    $$PWD/uihelpers.h
