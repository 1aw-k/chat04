QT += core gui widgets network

CONFIG += c++11
TEMPLATE = app
TARGET = Qt-ctt

DEFINES += QT_DEPRECATED_WARNINGS

SOURCES += \
    main.cpp \
    client/clientwindow.cpp \
    server/messageparser.cpp \
    server/serverwindow.cpp

HEADERS += \
    client/clientwindow.h \
    server/messageparser.h \
    server/serverwindow.h
