QT += core gui qml quick quickcontrols2

CONFIG += c++17 release
TARGET = hypr-displays
TEMPLATE = app

# One place for the version: main.cpp prints it for --version.
VERSION = 0.3.0
DEFINES += APP_VERSION=\\\"$$VERSION\\\"

HEADERS += \
    src/answer.h \
    src/backend.h \
    src/configfile.h \
    src/hyprland.h \
    src/layout.h \
    src/luaconfig.h \
    src/theme.h \
    src/translator.h

SOURCES += \
    src/main.cpp \
    src/backend.cpp \
    src/configfile.cpp \
    src/hyprland.cpp \
    src/layout.cpp \
    src/luaconfig.cpp \
    src/theme.cpp \
    src/translator.cpp

RESOURCES += src/resources.qrc
