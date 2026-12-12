QT += core gui quick quickcontrols2 testlib dbus multimedia
CONFIG += c++17 testcase
TARGET = h3ndx_tests
TEMPLATE = app

INCLUDEPATH += ../src

HEADERS += ../src/backend.h ../src/fft.h ../src/filepicker.h ../src/playlist.h ../src/rhythm.h ../src/spectrum.h ../src/theme.h ../src/translator.h ../src/waveform.h ../src/wavering.h
SOURCES += h3ndx_tests.cpp ../src/backend.cpp ../src/playlist.cpp ../src/rhythm.cpp ../src/spectrum.cpp ../src/theme.cpp ../src/translator.cpp ../src/waveform.cpp ../src/wavering.cpp
