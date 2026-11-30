TEMPLATE = app
TARGET = orca_tests
QT += widgets webenginewidgets svg dbus network sql webchannel printsupport testlib
CONFIG += link_pkgconfig
PKGCONFIG += libsecret-1 libcrypto
CONFIG += c++20 testcase
DEFINES += ORCA_VERSION=\\\"0.1.0\\\"
DESTDIR = .
OBJECTS_DIR = obj
MOC_DIR = moc
RCC_DIR = rcc
INCLUDEPATH += ../src
SOURCES += tst_orca.cpp $$files(../src/*.cpp)
SOURCES -= ../src/main.cpp
HEADERS += $$files(../src/*.h)
RESOURCES += $$files(../src/*.qrc)
