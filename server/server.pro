QT += core network widgets

CONFIG += c++17
TEMPLATE = app
TARGET = ChatServer

INCLUDEPATH += ../common
DEPENDPATH  += ../common

SOURCES += \
    main.cpp \
    chatserver.cpp \
    serverwindow.cpp

HEADERS += \
    chatserver.h \
    serverwindow.h \
    ../common/protocol.h
    ../common/lighttitlebar.h

win32: LIBS += -ldwmapi
