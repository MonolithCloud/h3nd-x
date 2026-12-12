QT += core gui qml quick quickcontrols2 dbus multimedia

CONFIG += c++17 release
TARGET = h3nd-x
TEMPLATE = app

HEADERS += \
    src/backend.h \
    src/fft.h \
    src/filepicker.h \
    src/mpris.h \
    src/playlist.h \
    src/portalfilepicker.h \
    src/rhythm.h \
    src/spectrum.h \
    src/theme.h \
    src/translator.h \
    src/waveform.h \
    src/wavering.h

SOURCES += \
    src/main.cpp \
    src/backend.cpp \
    src/mpris.cpp \
    src/playlist.cpp \
    src/portalfilepicker.cpp \
    src/rhythm.cpp \
    src/spectrum.cpp \
    src/theme.cpp \
    src/translator.cpp \
    src/waveform.cpp \
    src/wavering.cpp

RESOURCES += src/resources.qrc
