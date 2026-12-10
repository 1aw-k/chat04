QT += core gui widgets network

CONFIG += c++11
TEMPLATE = app
TARGET = QtChatServer

DEFINES += QT_DEPRECATED_WARNINGS

SOURCES += \
    main.cpp \
    messageparser.cpp \
    serverwindow.cpp

HEADERS += \
    messageparser.h \
    serverwindow.h
