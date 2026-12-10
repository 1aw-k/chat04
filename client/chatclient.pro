QT += core gui widgets network

CONFIG += c++11
TEMPLATE = app
TARGET = QtChatClient

DEFINES += QT_DEPRECATED_WARNINGS

SOURCES += \
    main.cpp \
    clientwindow.cpp

HEADERS += \
    clientwindow.h
