QT += core gui quick quickcontrols2 testlib dbus multimedia
CONFIG += c++17 testcase
TARGET = hay_tests
TEMPLATE = app

INCLUDEPATH += ../src

HEADERS += ../src/backend.h ../src/filepicker.h ../src/playlist.h ../src/theme.h ../src/translator.h
SOURCES += hay_tests.cpp ../src/backend.cpp ../src/playlist.cpp ../src/theme.cpp ../src/translator.cpp
