QT += core gui testlib
CONFIG += c++17 testcase
TARGET = hypr-displays_tests
TEMPLATE = app

INCLUDEPATH += ../src

HEADERS += ../src/hyprland.h ../src/layout.h ../src/luaconfig.h ../src/theme.h ../src/translator.h
SOURCES += main.cpp hyprland_tests.cpp layout_tests.cpp luaconfig_tests.cpp theme_tests.cpp ../src/hyprland.cpp ../src/layout.cpp ../src/luaconfig.cpp ../src/theme.cpp ../src/translator.cpp

# The shipped catalogs, so the tests check the real translations.
RESOURCES += ../src/resources.qrc
