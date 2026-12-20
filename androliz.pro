QT += widgets concurrent
CONFIG += c++17 release
TARGET = androliz
SOURCES = main.cpp
HEADERS = setup.h
win32-msvc*: QMAKE_CXXFLAGS += /utf-8
