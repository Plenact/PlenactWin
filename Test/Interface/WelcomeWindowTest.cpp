/**************************************************************************************************/
/** @file       WelcomeWindowTest.cpp
 *  @brief      Welcome window interface test
 *  @details    Verifies the welcome window geometry, content, layout, and quit-on-Ok behavior
 */
/**************************************************************************************************/

//Library Includes
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScopedPointer>
#include <QSignalSpy>
#include <QTest>
#include <QUrl>


/**************************************************************************************************/
/** @class      WelcomeWindowTest
 *  @brief      Qt Quick test harness for the welcome window
 *  @details    Loads the main QML interface and exercises the welcome window end to end
 */
/**************************************************************************************************/
class WelcomeWindowTest : public QObject
{
    Q_OBJECT

private slots:

    /**********************************************************************************************/
    /** @fn         void showsWelcomeAndQuitsWhenClicked(void)
     *  @brief      Validates the welcome window and its quit behavior
     *  @details    Checks window size and color, message and button content and placement, then
     *              clicks Ok and confirms a quit request is emitted
     */
    /**********************************************************************************************/
    void showsWelcomeAndQuitsWhenClicked() {

        //Local Variables
        QUrl qmlUrl = QUrl::fromLocalFile(QStringLiteral(PLENACT_MAIN_QML_PATH)); /* Welcome interface URL */

        // Qt Variables
        QQmlEngine    engine;                       /* QML engine instance                        */
        QQmlComponent component(&engine, qmlUrl);   /* Welcome interface component                */


        //Load
        QScopedPointer<QObject> root(component.create());
        QVERIFY2(root, qPrintable(component.errorString()));

        //Prepare
        auto *window = qobject_cast<QQuickWindow *>(root.data());
        QVERIFY(window);

        //Validate Window
        QCOMPARE(window->size(),        QSize(400, 400));
        QCOMPARE(window->minimumSize(), QSize(400, 400));
        QCOMPARE(window->maximumSize(), QSize(400, 400));
        QCOMPARE(window->color(),       QColor(Qt::white));
        QVERIFY(QTest::qWaitForWindowExposed(window));

        //Locate Items
        auto *message = root->findChild<QQuickItem *>("welcomeMessage");
        auto *button  = root->findChild<QQuickItem *>("okButton");
        QVERIFY(message);
        QVERIFY(button);

        //Validate Content
        QCOMPARE(message->property("text").toString(), QStringLiteral("Hello Plenact"));
        QCOMPARE(button->property("text").toString(),  QStringLiteral("Ok"));

        //Validate Layout
        QCOMPARE(message->mapToScene(QPointF(message->width() / 2, message->height() / 2)), QPointF(200, 200));
        QCOMPARE(button->mapToScene(QPointF(button->width() / 2, 0)).x(), 200.0);
        QVERIFY(button->y() > message->y() + message->height());

        //Click Ok & Confirm Quit
        QSignalSpy quitRequested(&engine, &QQmlEngine::quit);

        QTest::mouseClick(window, 
                          Qt::LeftButton, 
                          Qt::NoModifier,
                          button->mapToScene(QPointF(button->width() / 2, 
                          button->height() / 2)).toPoint()
                         );

        QCOMPARE(quitRequested.count(), 1);

        return;
    }
};

/**************************************************************************************************/
/** @fn         int main(int argc, char *argv[])
 *  @brief      Runs the welcome window test suite
 *  @details    Uses the Basic controls style to match the application configuration
 *
 *  @param    [in]  argc    Number of command-line arguments
 *  @param    [in]  argv    Command-line argument strings
 *
 *  @return   (int) QtTest execution result
 */
/**************************************************************************************************/
int main(int argc, char *argv[]) {

    //Local Variables
    QGuiApplication   application(argc, argv);      /* Qt GUI application instance */
    WelcomeWindowTest test;                         /* Welcome window test suite   */


    //Configure
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    return QTest::qExec(&test, argc, argv);
}


//************************************************************************************************//
//                                      QT META-OBJECT CODE                                       //
//************************************************************************************************//
#include "WelcomeWindowTest.moc"
