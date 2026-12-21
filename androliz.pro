QT += widgets concurrent network
CONFIG += c++17 release
TARGET = androliz
SOURCES = main.cpp
HEADERS = setup.h library.h display.h style.h
win32-msvc*: QMAKE_CXXFLAGS += /utf-8
HEADERS += eclipse.h
exists($$PWD/eclipse.apk): RESOURCES += wallpaper.qrc
