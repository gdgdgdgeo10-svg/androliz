QT += widgets
CONFIG += c++17 release
TARGET = orbit
SOURCES = main.cpp
win32-msvc*: QMAKE_CXXFLAGS += /utf-8
