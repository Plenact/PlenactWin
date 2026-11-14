import QtQuick
import QtQuick.Controls.Basic

ApplicationWindow {
    width: 400
    height: 400
    minimumWidth: 400
    maximumWidth: 400
    minimumHeight: 400
    maximumHeight: 400
    visible: true
    title: "Plenact"
    color: "white"

    Text {
        id: welcomeMessage
        objectName: "welcomeMessage"
        anchors.centerIn: parent
        text: "Hello Plenact"
        color: "black"
        font.pixelSize: 24
    }

    Button {
        objectName: "okButton"
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: welcomeMessage.bottom
        anchors.topMargin: 20
        text: "Ok"
        focus: true
        onClicked: Qt.quit()
    }
}
