/**************************************************************************************************/
/** @file       DemoWorkspaceTest.cpp
 *  @brief      Tests for the local Windows workspace demo
 *  @details    Verifies Model 1.0 record resolution, visible load failures, and Board/List/Card
 *              navigation through the read-only QML interface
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

//Library Includes
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScopedPointer>
#include <QTest>
#include <QUrl>

//Project Includes
#include "DemoWorkspace.h"


namespace {

void clickItem(QQuickWindow *window, QQuickItem *item)
{
    const QPoint globalPosition = item->mapToGlobal(
        QPointF(item->width() / 2, item->height() / 2)).toPoint();
    const QPoint position = window->mapFromGlobal(globalPosition);

    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, position);
}


bool activateButton(QQuickItem *item)
{
    return QMetaObject::invokeMethod(item, "click", Qt::DirectConnection);
}


QQuickItem *findVisualItem(QQuickItem *parent, const QString &objectName)
{
    if (parent == nullptr) {
        return nullptr;
    }

    if (parent->objectName() == objectName) {
        return parent;
    }

    for (QQuickItem *child : parent->childItems()) {
        if (QQuickItem *match = findVisualItem(child, objectName)) {
            return match;
        }
    }

    return nullptr;
}

}


/**************************************************************************************************/
/** @class      DemoWorkspaceTest
 *  @brief      Test harness for the read-only synthetic workspace demo
 *  @details    Exercises the fixture decoder and the QML navigation flow
 */
/**************************************************************************************************/
class DemoWorkspaceTest : public QObject
{
    Q_OBJECT

private slots:

    /**********************************************************************************************/
    /** @fn         void loadsBoardListsCardsAndLabelsFromFixture(void)
     *  @brief      Verify that fixture identities and membership references resolve correctly
     *  @details    Checks the target Board, its ordered List and Card, and supported detail values
     */
    /**********************************************************************************************/
    void loadsBoardListsCardsAndLabelsFromFixture()
    {
        DemoWorkspace workspace;
        QVERIFY2(workspace.loadFromFile(QStringLiteral(PLENACT_DEMO_FIXTURE_PATH)),
                 qPrintable(workspace.errorMessage()));
        QVERIFY(workspace.ready());

        const QVariantMap board = workspace.board();
        QCOMPARE(board.value(QStringLiteral("title")).toString(),
                 QStringLiteral("Synthetic board"));

        const QVariantList lists = board.value(QStringLiteral("lists")).toList();
        QCOMPARE(lists.size(), 1);

        const QVariantMap list = lists.first().toMap();
        QCOMPARE(list.value(QStringLiteral("title")).toString(), QStringLiteral("Today"));

        const QVariantList cards = list.value(QStringLiteral("cards")).toList();
        QCOMPARE(cards.size(), 1);

        const QVariantMap card = cards.first().toMap();
        QCOMPARE(card.value(QStringLiteral("title")).toString(),
                 QStringLiteral("Gym — synthetic sample"));
        QCOMPARE(card.value(QStringLiteral("listTitle")).toString(), QStringLiteral("Today"));

        const QVariantMap start = card.value(QStringLiteral("start")).toMap();
        QCOMPARE(start.value(QStringLiteral("rawValue")).toString(),
                 QStringLiteral("2026-10-24T07:00:00.000"));
        QCOMPARE(start.value(QStringLiteral("timeZone")).toString(),
                 QStringLiteral("America/Chicago"));

        const QVariantMap due = card.value(QStringLiteral("due")).toMap();
        QCOMPARE(due.value(QStringLiteral("rawValue")).toString(), QStringLiteral("2026-10-24"));

        const QVariantList labels = card.value(QStringLiteral("labels")).toList();
        QCOMPARE(labels.size(), 1);
        QCOMPARE(labels.first().toMap().value(QStringLiteral("name")).toString(),
                 QStringLiteral("Example label"));

        const QVariantList checklists = card.value(QStringLiteral("checklists")).toList();
        QCOMPARE(checklists.size(), 1);
        QCOMPARE(checklists.first().toMap().value(QStringLiteral("title")).toString(),
                 QStringLiteral("All four action variants"));
        QCOMPARE(checklists.first().toMap().value(QStringLiteral("items")).toList().size(), 4);
        QCOMPARE(card.value(QStringLiteral("labelsText")).toString(),
                 QStringLiteral("Example label"));
        QVERIFY(card.value(QStringLiteral("checklistsText")).toString()
                    .contains(QStringLiteral("All four action variants")));
    }


    /**********************************************************************************************/
    /** @fn         void reportsMissingLocalFixture(void)
     *  @brief      Keep fixture failures visible instead of falling back silently
     */
    /**********************************************************************************************/
    void reportsMissingLocalFixture()
    {
        DemoWorkspace workspace;
        QVERIFY(!workspace.loadFromFile(QStringLiteral("missing-demo-workspace.json")));
        QVERIFY(!workspace.ready());
        QVERIFY(!workspace.errorMessage().isEmpty());
    }


    /**********************************************************************************************/
    /** @fn         void opensCardAndReturnsToItsList(void)
     *  @brief      Verify the demo's Board-to-Card smoke path and return navigation
     */
    /**********************************************************************************************/
    void opensCardAndReturnsToItsList()
    {
        DemoWorkspace workspace;
        QVERIFY2(workspace.loadFromFile(QStringLiteral(PLENACT_DEMO_FIXTURE_PATH)),
                 qPrintable(workspace.errorMessage()));

        QQmlEngine engine;
        engine.rootContext()->setContextProperty(QStringLiteral("workspace"), &workspace);

        QQmlComponent component(&engine);
        component.loadUrl(QUrl::fromLocalFile(QStringLiteral(PLENACT_MAIN_QML_PATH)));
        QScopedPointer<QObject> root(component.create());
        QVERIFY2(root, qPrintable(component.errorString()));

        auto *window = qobject_cast<QQuickWindow *>(root.data());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));

        auto *boardButton = findVisualItem(window->contentItem(),
                                            QStringLiteral("workspaceBoardButton"));
        QVERIFY(boardButton);
        clickItem(window, boardButton);

        QTRY_VERIFY(findVisualItem(window->contentItem(), QStringLiteral("boardPageTitle")));
        QTest::qWait(180);
        auto *listButton = findVisualItem(window->contentItem(),
                                          QStringLiteral("openListButton"));
        QVERIFY(listButton);
        QVERIFY(listButton->isVisible());
        QVERIFY(listButton->isEnabled());
        QVERIFY(listButton->width() > 0);
        QVERIFY(listButton->height() > 0);
        QVERIFY(activateButton(listButton));

        QTRY_VERIFY(findVisualItem(window->contentItem(), QStringLiteral("listPageTitle")));
        QTest::qWait(180);
        auto *cardButton = findVisualItem(window->contentItem(),
                                          QStringLiteral("openCardButton"));
        QVERIFY(cardButton);
        QVERIFY(activateButton(cardButton));

        QTRY_VERIFY(findVisualItem(window->contentItem(), QStringLiteral("cardPageTitle")));
        QTest::qWait(180);
        QCOMPARE(findVisualItem(window->contentItem(),
                                QStringLiteral("cardPageTitle"))->property("text").toString(),
                 QStringLiteral("Gym — synthetic sample"));
        auto *startValue = findVisualItem(window->contentItem(), QStringLiteral("cardStartValue"));
        QVERIFY(startValue);
        QVERIFY(startValue->property("text").toString().contains(QStringLiteral("America/Chicago")));
        QCOMPARE(findVisualItem(window->contentItem(),
                                QStringLiteral("cardBody"))->property("text").toString(),
                 QStringLiteral("No additional notes in this sample."));
        QCOMPARE(findVisualItem(window->contentItem(),
                                QStringLiteral("cardLabels"))->property("text").toString(),
                 QStringLiteral("Example label"));
        QVERIFY(findVisualItem(window->contentItem(),
                               QStringLiteral("cardChecklist"))->property("text").toString()
                   .contains(QStringLiteral("All four action variants")));

        auto *backButton = findVisualItem(window->contentItem(), QStringLiteral("cardBackButton"));
        QVERIFY(backButton);
        QVERIFY(activateButton(backButton));

        QTRY_VERIFY(findVisualItem(window->contentItem(), QStringLiteral("listPageTitle")));
        QTest::qWait(180);
        QCOMPARE(findVisualItem(window->contentItem(),
                                QStringLiteral("listPageTitle"))->property("text").toString(),
                 QStringLiteral("Today"));
        QVERIFY(findVisualItem(window->contentItem(), QStringLiteral("openCardButton")));
    }
};


/**************************************************************************************************/
/** @fn         int main(int argc, char *argv[])
 *  @brief      Run the Windows demo test suite
 *
 *  @param    [in]  argc    Number of command-line arguments
 *  @param    [in]  argv    Command-line argument strings
 *
 *  @return   (int) QtTest execution result
 */
/**************************************************************************************************/
int main(int argc, char *argv[])
{
    QGuiApplication application(argc, argv);
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    DemoWorkspaceTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "DemoWorkspaceTest.moc"
