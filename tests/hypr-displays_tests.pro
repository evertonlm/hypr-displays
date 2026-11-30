QT += core gui testlib
CONFIG += c++17 testcase
TARGET = hypr-displays_tests
TEMPLATE = app

INCLUDEPATH += ../src

HEADERS += ../src/theme.h ../src/translator.h
SOURCES += main.cpp theme_tests.cpp ../src/theme.cpp ../src/translator.cpp

# The shipped catalogs, so the tests check the real translations.
RESOURCES += ../src/resources.qrc
