#include <auroraapp.h>
#include <QQuickView>
#include <QScopedPointer>
#include <QQmlContext>

#include "LinkManager.h"
#include "video/DroneVideoStream.h"
#include "AppState.h"
#include "FlightLogger.h"
#include "RouteStorage.h"

int main(int argc, char *argv[])
{
    QScopedPointer<QGuiApplication> application(Aurora::Application::application(argc, argv));

    application->setOrganizationName(QStringLiteral("ru.auroraos"));
    application->setApplicationName(QStringLiteral("GroundControl"));

    QScopedPointer<QQuickView> view(Aurora::Application::createView());

    // Добавляем путь к QML-плагинам MFW (для импорта "import MfwMap 1.0")
    auto engine = view->engine();
    const QString pluginPath = Aurora::Application::pathTo(QStringLiteral("lib/qmlplugins/")).toString();
    engine->addImportPath(pluginPath);

    // Экспортируем менеджер связи в QML
    LinkManager linkManager;
    engine->rootContext()->setContextProperty(QStringLiteral("linkManager"), &linkManager);

    AppState appState;
    engine->rootContext()->setContextProperty(QStringLiteral("appState"), &appState);

    RouteStorage routeStorage;
    engine->rootContext()->setContextProperty(QStringLiteral("routeStorage"), &routeStorage);

    FlightLogger flightLogger;
    flightLogger.setLinkManager(&linkManager);
    engine->rootContext()->setContextProperty(QStringLiteral("flightLogger"), &flightLogger);

    qmlRegisterType<DroneVideoStream>("DroneVideo", 1, 0, "DroneVideoStream");

    view->setSource(Aurora::Application::pathTo(QStringLiteral("qml/GroundControl.qml")));
    view->show();

    return application->exec();
}
