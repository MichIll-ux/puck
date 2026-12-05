QT += core gui network quick quickcontrols2 testlib dbus
CONFIG += c++17 testcase
TARGET = puck_tests
TEMPLATE = app

INCLUDEPATH += ../src
DEFINES += PUCK_TEST_DATA=\\\"$$PWD/data\\\"

HEADERS += ../src/backend.h ../src/theme.h ../src/translator.h
SOURCES += puck_tests.cpp ../src/backend.cpp ../src/theme.cpp ../src/translator.cpp
