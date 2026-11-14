/**************************************************************************************************/
/** @file       main.cpp
 *  @brief      Plenact desktop application entry point
 *  @details    Loads the bundled read-only synthetic workspace and starts the Qt Quick interface
 *
 *  @author     Justin Reina
 *  @created    11/14/26
 *  @last rev   11/14/26
 *
 *  @section    Legal Disclaimer
 *      (c) 2026 Justin Reina. All rights reserved. All contents of this source file and related
 *      source files are the explicit property of Justin Reina. Do not distribute. Do not copy.
 */
/**************************************************************************************************/

//Standard Library Includes
#include <cstdlib>

//Library Includes
#include <QCoreApplication>
#include <QDir>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

//Project Includes
#include "DemoWorkspace.h"


//File Constants
static constexpr char APPLICATION_NAME[]    = "Plenact";
static constexpr char APPLICATION_VERSION[] = "1.0.0";
static constexpr char DEMO_FIXTURE_DIRECTORY[] = "demo-data";
static constexpr char DEMO_FIXTURE_FILE[]      = "complete-workspace.json";


/**************************************************************************************************/
/** @fn         int main(int argc, char *argv[])
 *  @brief      Starts the Plenact desktop application
 *  @details    Loads the bundled read-only synthetic workspace and starts the Qt Quick interface
 *
 *  @param    [in]  argc    Number of command-line arguments
 *  @param    [in]  argv    Command-line argument strings
 *
 *  @return   (int) Qt event-loop exit code, or EXIT_FAILURE if the interface cannot be created
 */
/**************************************************************************************************/
int main(int argc, char *argv[]) {

    //Local Variables
    QGuiApplication       application(argc, argv);      /* Qt GUI application instance     */
    DemoWorkspace         workspace;                    /* Local synthetic workspace       */
    QQmlApplicationEngine engine;                       /* QML application engine instance */


    //Initialize
    QCoreApplication::setApplicationName(QString::fromLatin1(APPLICATION_NAME));
    QCoreApplication::setApplicationVersion(QString::fromLatin1(APPLICATION_VERSION));

    //Configure
    QQuickStyle::setStyle(QStringLiteral("Basic"));
    workspace.loadFromFile(
        QDir(QCoreApplication::applicationDirPath())
            .filePath(QStringLiteral("%1/%2")
                          .arg(QString::fromLatin1(DEMO_FIXTURE_DIRECTORY),
                               QString::fromLatin1(DEMO_FIXTURE_FILE))));

    engine.rootContext()->setContextProperty(QStringLiteral("workspace"), &workspace);

    //Setup
    QObject::connect(
                     &engine, 
                     &QQmlApplicationEngine::objectCreationFailed,
                     &application, 
                     []() { QCoreApplication::exit(EXIT_FAILURE); },
                     Qt::QueuedConnection
                    );

    //Launch
    engine.loadFromModule("Plenact", "Main");

    return application.exec();
}
