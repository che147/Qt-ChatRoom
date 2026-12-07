QT += core network widgets

CONFIG += c++17
TEMPLATE = app
TARGET = ChatClient

INCLUDEPATH += ../common
DEPENDPATH  += ../common

SOURCES += \
    main.cpp \
    clientcore.cpp \
    loginwindow.cpp \
    chatwindow.cpp

HEADERS += \
    clientcore.h \
    loginwindow.h \
    chatwindow.h \
    ../common/protocol.h
    ../common/lighttitlebar.h

win32: LIBS += -ldwmapi
