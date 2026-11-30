QT += core gui testlib
CONFIG += c++17 testcase
TARGET = hypr-displays_tests
TEMPLATE = app

INCLUDEPATH += ../src

HEADERS += ../src/answer.h ../src/backend.h ../src/configfile.h ../src/hyprland.h ../src/layout.h ../src/luaconfig.h ../src/theme.h ../src/translator.h
SOURCES += main.cpp backend_tests.cpp configfile_tests.cpp hyprland_tests.cpp layout_tests.cpp luaconfig_tests.cpp theme_tests.cpp ../src/backend.cpp ../src/configfile.cpp ../src/hyprland.cpp ../src/layout.cpp ../src/luaconfig.cpp ../src/theme.cpp ../src/translator.cpp

# The shipped catalogs, so the tests check the real translations.
RESOURCES += ../src/resources.qrc
