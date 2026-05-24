TEMPLATE = subdirs

SUBDIRS = \
    mfw \
    app

app.depends = mfw

CONFIG += ordered

DISTFILES += \
    rpm/ru.auroraos.GroundControl.spec
