#include "LanguageManager.h"

#include <QGuiApplication>
#include <QIcon>
#include <QLocale>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QSettings>
#include <QTranslator>

#ifdef Q_OS_MACOS
#include <Rask/Updater/Updater.h>
#endif

#include <utility>

namespace
{
// The light/dark choice moved to Rask.Platform's key; versions up to 2.0.0 kept a Material theme (0 light, 1 dark).
void migrateColorScheme()
{
    QSettings settings;
    static const QString key{QStringLiteral("appearance/colorScheme")};
    static const QString previousKey{QStringLiteral("colorScheme")};
    static const QString materialThemeKey{QStringLiteral("theme")};
    if (settings.contains(materialThemeKey)) {
        const qint32 theme{settings.value(materialThemeKey).toInt()};
        const Qt::ColorScheme scheme{
            theme == 0   ? Qt::ColorScheme::Light
            : theme == 1 ? Qt::ColorScheme::Dark
                         : Qt::ColorScheme::Unknown
        };
        settings.setValue(key, std::to_underlying(scheme));
        settings.remove(materialThemeKey);
        return;
    }
    if (settings.contains(previousKey)) {
        settings.setValue(key, settings.value(previousKey));
        settings.remove(previousKey);
    }
}
} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication::setOrganizationDomain(QStringLiteral("rask-project.github.io"));
    QCoreApplication::setOrganizationName(QStringLiteral("rask-project"));
    QCoreApplication::setApplicationName(QStringLiteral("Metronom"));
    QCoreApplication::setApplicationVersion(
        QStringLiteral(METRONOM_VERSION) + QStringLiteral(" (") + QStringLiteral(METRONOM_GIT_COMMIT) +
        QStringLiteral(")")
    );

    QGuiApplication app(argc, argv);
    migrateColorScheme();
    QGuiApplication::setWindowIcon(QIcon(":/resources/logo.png"));

    const QString chosenLanguage{QSettings().value("language").toString()};
    QLocale::setDefault(chosenLanguage.isEmpty() ? QLocale::system() : QLocale(chosenLanguage));

    // English is the source language: it has no translation to load.
    QTranslator translator;
    const QString language{LanguageManager::appliedLanguage()};
    if (language != QStringLiteral("en")) {
        if (translator.load(QStringLiteral(":/i18n/metronom_%1.qm").arg(language))) {
            app.installTranslator(&translator);
        } else {
            qWarning().noquote() << "Missing translation:" << language;
        }
    }

    // Set before any QML import: the Material import used for its attached theme must not select the style.
#ifdef Q_OS_MACOS
    QQuickStyle::setStyle(QStringLiteral("MacStyle"));
    // Explicit, so the macOS style plugin initialises the theme and follows the system palette.
    QQuickStyle::setFallbackStyle(QStringLiteral("macOS"));
#else
    QQuickStyle::setStyle(QStringLiteral("Material"));
#endif

    QQmlApplicationEngine engine;

    QIcon::setThemeSearchPaths({":/icons"});
    QIcon::setThemeName(QStringLiteral("metronom"));

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection
    );
    engine.loadFromModule("App", "Splash");

#ifdef Q_OS_MACOS
    rask::Updater::shared().start();
#endif

    return QGuiApplication::exec();
}
