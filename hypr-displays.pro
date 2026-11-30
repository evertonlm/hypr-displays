QT += core gui qml quick quickcontrols2

CONFIG += c++17 release
TARGET = hypr-displays
TEMPLATE = app

# One place for the version: main.cpp prints it for --version.
VERSION = 0.3.0
DEFINES += APP_VERSION=\\\"$$VERSION\\\"

HEADERS += \
    src/theme.h \
    src/translator.h

SOURCES += \
    src/main.cpp \
    src/theme.cpp \
    src/translator.cpp

RESOURCES += src/resources.qrc
