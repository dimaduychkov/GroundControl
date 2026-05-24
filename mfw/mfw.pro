TARGET = mfw
TEMPLATE = aux

SOURCE_DIR = $$IN_PWD/ru.auroraos/qml

CONFIG += no_default_target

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


MfwMap_install.path = /usr/share/ru.auroraos.GroundControl/lib/qmlplugins/MfwMap
MfwMap_install.files = \
    $${SOURCE_DIR}/$${MFW_LIB_FOLDER}/MfwMap/qmldir \
    $${SOURCE_DIR}/$${MFW_LIB_FOLDER}/MfwMap/libMfwMap.so

INSTALLS += MfwMap_install
