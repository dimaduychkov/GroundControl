TARGET = ru.auroraos.GroundControl

CONFIG += auroraapp

GCC_INFO = $$system($$QMAKE_CXX -dumpmachine)
contains(GCC_INFO, .*aarch64.*) {
    MFW_LIB_FOLDER = aarch64
} else {
    contains(GCC_INFO, .*armv7hl.*) {
        MFW_LIB_FOLDER = armv7hl
    } else {
        contains(GCC_INFO, .*i486.*) {
            MFW_LIB_FOLDER = i486
        } else {
            MFW_LIB_FOLDER = x86_64
        }
    }
}

LIBS += -L$$IN_PWD/../mfw/ru.auroraos/qml/$${MFW_LIB_FOLDER}/MfwMap \
    -lMfwMap

INCLUDEPATH += $$IN_PWD/../mavlink

PKGCONFIG += \
    Qt5Positioning \
    Qt5Network \
    Qt5Multimedia \
    streamcamera \
    streamcamera-qt5

SOURCES += \
    src/AppState.cpp \
    src/FlightLogger.cpp \
    src/LinkManager.cpp \
    src/RouteStorage.cpp \
    src/main.cpp \
    src/video/DroneVideoStream.cpp \
    src/video/H264StreamDecoder.cpp \
    src/video/RtpH264Receiver.cpp

HEADERS += \
    src/AppState.h \
    src/FlightLogger.h \
    src/LinkManager.h \
    src/RouteStorage.h \
    src/video/DroneVideoStream.h \
    src/video/H264StreamDecoder.h \
    src/video/RtpH264Receiver.h

AURORAAPP_ICONS = 86x86 108x108 128x128 172x172

CONFIG += auroraapp_i18n

DISTFILES += \
    qml/GroundControl.qml \
    qml/pages/MainPage.qml \
    qml/pages/AboutPage.qml \
    qml/pages/StartPage.qml \
    qml/cover/DefaultCoverPage.qml \
    translations/ru.auroraos.GroundControl.ts \
    translations/ru.auroraos.GroundControl-ru.ts
