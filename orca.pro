TEMPLATE = app
TARGET = orca
QT += widgets webenginewidgets svg dbus network sql webchannel printsupport
CONFIG += link_pkgconfig
PKGCONFIG += libsecret-1 libcrypto
CONFIG += c++20
# The same as pkgver in pkgbuild/PKGBUILD. Sites see it in the user agent and Sec-CH-UA.
VERSION = 0.1.0
DEFINES += ORCA_VERSION=\\\"$$VERSION\\\"
DESTDIR = .
OBJECTS_DIR = obj
MOC_DIR = moc
RCC_DIR = rcc
SOURCES += $$files(src/*.cpp)
HEADERS += $$files(src/*.h)
RESOURCES += $$files(src/*.qrc)
