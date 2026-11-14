import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

ApplicationWindow {
    id: window

    width: 1180
    height: 800
    minimumWidth: 960
    minimumHeight: 640
    visible: true
    title: "Plenact"
    color: "#F4F2ED"

    readonly property color ink: "#203330"
    readonly property color mutedInk: "#66736F"
    readonly property color accent: "#32675D"
    readonly property color paper: "#FFFEFB"
    readonly property color outline: "#DCE2DD"

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 76
            color: window.paper
            border.color: window.outline

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 34
                anchors.rightMargin: 34
                spacing: 12

                Rectangle {
                    Layout.preferredWidth: 38
                    Layout.preferredHeight: 38
                    radius: 12
                    color: window.accent

                    Text {
                        anchors.centerIn: parent
                        text: "P"
                        color: "white"
                        font.pixelSize: 21
                        font.weight: Font.DemiBold
                    }
                }

                ColumnLayout {
                    spacing: 1

                    Text {
                        text: "Plenact"
                        color: window.ink
                        font.pixelSize: 19
                        font.weight: Font.DemiBold
                    }

                    Text {
                        text: "A calm place for your plans"
                        color: window.mutedInk
                        font.pixelSize: 12
                    }
                }

                Item {
                    Layout.fillWidth: true
                }

                Rectangle {
                    Layout.preferredWidth: 142
                    Layout.preferredHeight: 30
                    radius: 15
                    color: "#E8F0EC"

                    Text {
                        anchors.centerIn: parent
                        text: "LOCAL DEMO · READ ONLY"
                        color: window.accent
                        font.pixelSize: 10
                        font.weight: Font.DemiBold
                    }
                }
            }
        }

        StackView {
            id: navigation
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            initialItem: workspace.ready ? workspacePage : errorPage

            pushEnter: Transition {
                NumberAnimation {
                    property: "opacity"
                    from: 0.4
                    to: 1
                    duration: 140
                }
            }
        }
    }

    Component {
        id: workspacePage

        Item {
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 48
                spacing: 24

                ColumnLayout {
                    spacing: 8

                    Text {
                        text: "Your workspace"
                        color: window.ink
                        font.pixelSize: 32
                        font.weight: Font.DemiBold
                    }

                    Text {
                        text: "Keep the next step clear, and the rest can wait."
                        color: window.mutedInk
                        font.pixelSize: 16
                    }
                }

                Button {
                    id: workspaceBoardButton
                    objectName: "workspaceBoardButton"
                    Layout.preferredWidth: 420
                    Layout.preferredHeight: 190
                    focusPolicy: Qt.StrongFocus
                    onClicked: navigation.push(boardPage)

                    background: Rectangle {
                        radius: 18
                        color: workspaceBoardButton.down ? "#F1F5F2"
                              : workspaceBoardButton.hovered ? "#FBFCFA" : window.paper
                        border.color: workspaceBoardButton.activeFocus
                                      ? window.accent : window.outline
                        border.width: workspaceBoardButton.activeFocus ? 2 : 1
                    }

                    contentItem: RowLayout {
                        anchors.fill: parent
                        anchors.margins: 24
                        spacing: 18

                        Rectangle {
                            Layout.preferredWidth: 54
                            Layout.preferredHeight: 54
                            radius: 16
                            color: "#E8F0EC"

                            Text {
                                anchors.centerIn: parent
                                text: "▤"
                                color: window.accent
                                font.pixelSize: 25
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 7

                            Text {
                                text: workspace.board.title
                                color: window.ink
                                font.pixelSize: 21
                                font.weight: Font.DemiBold
                            }

                            Text {
                                text: workspace.board.lists.length
                                      + (workspace.board.lists.length === 1 ? " list" : " lists")
                                color: window.mutedInk
                                font.pixelSize: 14
                            }

                            Text {
                                text: "Open Board  ›"
                                color: window.accent
                                font.pixelSize: 14
                                font.weight: Font.DemiBold
                            }
                        }
                    }
                }

                Item {
                    Layout.fillHeight: true
                }

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: "Sample content stays on this device. Nothing is sent or saved."
                    color: window.mutedInk
                    font.pixelSize: 12
                }
            }
        }
    }

    Component {
        id: boardPage

        Item {
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 40
                spacing: 22

                Button {
                    text: "‹   Your workspace"
                    Layout.preferredHeight: 40
                    contentItem: Text {
                        text: parent.text
                        color: window.accent
                        font.pixelSize: 14
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        color: "transparent"
                    }
                    onClicked: navigation.pop()
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 16

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Text {
                            objectName: "boardPageTitle"
                            text: workspace.board.title
                            color: window.ink
                            font.pixelSize: 30
                            font.weight: Font.DemiBold
                        }

                        Text {
                            text: "Your plans, gathered in one Board."
                            color: window.mutedInk
                            font.pixelSize: 15
                        }
                    }

                    Text {
                        text: workspace.board.lists.length + " LIST"
                        color: window.mutedInk
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                    }
                }

                Button {
                    id: boardListButton
                    objectName: "openListButton"
                    property var listRecord: workspace.board.lists.length > 0
                                             ? workspace.board.lists[0] : null
                    visible: listRecord !== null
                    Layout.preferredWidth: 420
                    Layout.preferredHeight: 190
                    focusPolicy: Qt.StrongFocus
                    onClicked: navigation.push(listPage, {"selectedList": listRecord})

                    background: Rectangle {
                        radius: 16
                        color: boardListButton.down ? "#F1F5F2"
                              : boardListButton.hovered ? "#FBFCFA" : window.paper
                        border.color: boardListButton.activeFocus ? window.accent : window.outline
                        border.width: boardListButton.activeFocus ? 2 : 1
                    }

                    contentItem: RowLayout {
                        anchors.fill: parent
                        anchors.margins: 22
                        spacing: 16

                        Rectangle {
                            Layout.preferredWidth: 48
                            Layout.preferredHeight: 48
                            radius: 14
                            color: "#E8F0EC"

                            Text {
                                anchors.centerIn: parent
                                text: "▤"
                                color: window.accent
                                font.pixelSize: 23
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 7

                            Text {
                                text: boardListButton.listRecord.title
                                color: window.ink
                                font.pixelSize: 20
                                font.weight: Font.DemiBold
                            }

                            Text {
                                text: boardListButton.listRecord.cards.length
                                      + (boardListButton.listRecord.cards.length === 1
                                         ? " card" : " cards")
                                color: window.mutedInk
                                font.pixelSize: 14
                            }

                            Text {
                                text: "Open list  ›"
                                color: window.accent
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                            }
                        }
                    }
                }

                Text {
                    visible: workspace.board.lists.length === 0
                    text: "This Board has no active lists in the sample."
                    color: window.mutedInk
                    font.pixelSize: 14
                }

                Item {
                    Layout.fillHeight: true
                }
            }
        }
    }

    Component {
        id: listPage

        Item {
            required property var selectedList

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 40
                spacing: 22

                Button {
                    text: "‹   " + workspace.board.title
                    Layout.preferredHeight: 40
                    contentItem: Text {
                        text: parent.text
                        color: window.accent
                        font.pixelSize: 14
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        color: "transparent"
                    }
                    onClicked: navigation.pop()
                }

                ColumnLayout {
                    spacing: 6

                    Text {
                        objectName: "listPageTitle"
                        text: selectedList.title
                        color: window.ink
                        font.pixelSize: 30
                        font.weight: Font.DemiBold
                    }

                    Text {
                        text: selectedList.cards.length
                              + (selectedList.cards.length === 1
                                 ? " card in this list" : " cards in this list")
                        color: window.mutedInk
                        font.pixelSize: 15
                    }
                }

                Button {
                    id: listCardButton
                    objectName: "openCardButton"
                    property var cardRecord: selectedList.cards.length > 0
                                             ? selectedList.cards[0] : null
                    visible: cardRecord !== null
                    Layout.fillWidth: true
                    Layout.preferredHeight: 116
                    focusPolicy: Qt.StrongFocus
                    onClicked: navigation.push(cardPage, {"selectedCard": cardRecord})

                    background: Rectangle {
                        radius: 15
                        color: listCardButton.down ? "#F1F5F2"
                              : listCardButton.hovered ? "#FBFCFA" : window.paper
                        border.color: listCardButton.activeFocus ? window.accent : window.outline
                        border.width: listCardButton.activeFocus ? 2 : 1
                    }

                    contentItem: RowLayout {
                        anchors.fill: parent
                        anchors.margins: 20
                        spacing: 16

                        Rectangle {
                            Layout.preferredWidth: 4
                            Layout.fillHeight: true
                            radius: 2
                            color: window.accent
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            Text {
                                text: listCardButton.cardRecord.title
                                color: window.ink
                                font.pixelSize: 18
                                font.weight: Font.DemiBold
                            }

                            RowLayout {
                                spacing: 8

                                Text {
                                    text: listCardButton.cardRecord.start.display
                                          || "Unscheduled"
                                    color: window.mutedInk
                                    font.pixelSize: 13
                                }

                                Text {
                                    visible: listCardButton.cardRecord.labelsText.length > 0
                                    text: listCardButton.cardRecord.labelsText
                                    color: window.accent
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                }
                            }
                        }

                        Text {
                            text: "Open  ›"
                            color: window.accent
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                        }
                    }
                }

                Text {
                    visible: selectedList.cards.length === 0
                    text: "This list is ready for its first card."
                    color: window.mutedInk
                    font.pixelSize: 14
                }

                Item {
                    Layout.fillHeight: true
                }
            }
        }
    }

    Component {
        id: cardPage

        Item {
            required property var selectedCard

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 40
                spacing: 22

                Button {
                    objectName: "cardBackButton"
                    text: "‹   " + selectedCard.listTitle
                    Layout.preferredHeight: 40
                    contentItem: Text {
                        text: parent.text
                        color: window.accent
                        font.pixelSize: 14
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        color: "transparent"
                    }
                    onClicked: navigation.pop()
                }

                ScrollView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true

                    ColumnLayout {
                        width: parent.width
                        spacing: 20

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            Text {
                                objectName: "cardPageTitle"
                                Layout.fillWidth: true
                                text: selectedCard.title
                                color: window.ink
                                font.pixelSize: 30
                                font.weight: Font.DemiBold
                                wrapMode: Text.Wrap
                            }

                            Text {
                                text: "Card  ·  " + selectedCard.listTitle
                                color: window.mutedInk
                                font.pixelSize: 14
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            color: window.outline
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            Text {
                                text: "DESCRIPTION"
                                color: window.mutedInk
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                            }

                            Text {
                                objectName: "cardBody"
                                Layout.fillWidth: true
                                text: selectedCard.body.length > 0
                                      ? selectedCard.body : "No additional notes in this sample."
                                color: selectedCard.body.length > 0 ? window.ink : window.mutedInk
                                font.pixelSize: 15
                                wrapMode: Text.Wrap
                            }
                        }

                        GridLayout {
                            Layout.fillWidth: true
                            columns: 2
                            rowSpacing: 12
                            columnSpacing: 18

                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 92
                                radius: 12
                                color: window.paper
                                border.color: window.outline

                                ColumnLayout {
                                    anchors.fill: parent
                                    anchors.margins: 14
                                    spacing: 7

                                    Text {
                                        text: "START"
                                        color: window.mutedInk
                                        font.pixelSize: 10
                                        font.weight: Font.DemiBold
                                    }

                                    Text {
                                        objectName: "cardStartValue"
                                        Layout.fillWidth: true
                                        text: selectedCard.start.display
                                              ? selectedCard.start.display
                                                + (selectedCard.start.timeZone
                                                   ? " · " + selectedCard.start.timeZone : "")
                                              : "Not scheduled"
                                        color: window.ink
                                        font.pixelSize: 14
                                        wrapMode: Text.Wrap
                                    }
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 92
                                radius: 12
                                color: window.paper
                                border.color: window.outline

                                ColumnLayout {
                                    anchors.fill: parent
                                    anchors.margins: 14
                                    spacing: 7

                                    Text {
                                        text: "DUE"
                                        color: window.mutedInk
                                        font.pixelSize: 10
                                        font.weight: Font.DemiBold
                                    }

                                    Text {
                                        objectName: "cardDueValue"
                                        Layout.fillWidth: true
                                        text: selectedCard.due.display || "No due date"
                                        color: window.ink
                                        font.pixelSize: 14
                                        wrapMode: Text.Wrap
                                    }
                                }
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            visible: selectedCard.location.length > 0

                            Text {
                                text: "PLACE"
                                color: window.mutedInk
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                            }

                            Text {
                                Layout.fillWidth: true
                                text: selectedCard.location
                                color: window.ink
                                font.pixelSize: 14
                                wrapMode: Text.Wrap
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            visible: selectedCard.labelsText.length > 0

                            Text {
                                text: "LABELS"
                                color: window.mutedInk
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                            }

                            Text {
                                objectName: "cardLabels"
                                Layout.fillWidth: true
                                text: selectedCard.labelsText
                                color: window.accent
                                font.pixelSize: 14
                                wrapMode: Text.Wrap
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 12
                            visible: selectedCard.checklistsText.length > 0

                            Text {
                                text: "CHECKLISTS"
                                color: window.mutedInk
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                            }

                            Text {
                                objectName: "cardChecklist"
                                Layout.fillWidth: true
                                text: selectedCard.checklistsText
                                color: window.ink
                                font.pixelSize: 14
                                lineHeight: 1.35
                                wrapMode: Text.Wrap
                            }
                        }
                    }
                }
            }
        }
    }

    Component {
        id: errorPage

        Item {
            ColumnLayout {
                anchors.centerIn: parent
                width: Math.min(parent.width - 80, 520)
                spacing: 12

                Text {
                    text: "The demo workspace could not be opened"
                    color: window.ink
                    font.pixelSize: 24
                    font.weight: Font.DemiBold
                    wrapMode: Text.Wrap
                }

                Text {
                    Layout.fillWidth: true
                    text: workspace.errorMessage
                    color: window.mutedInk
                    font.pixelSize: 14
                    wrapMode: Text.Wrap
                }

                Text {
                    text: "Check that the local demo-data folder is beside the application."
                    color: window.mutedInk
                    font.pixelSize: 13
                    wrapMode: Text.Wrap
                }
            }
        }
    }
}
