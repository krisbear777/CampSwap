import QtQuick
import QtQuick.Controls

Rectangle {
    id: root
    property string message: ""
    property bool success: true
    property int hideDelay: 3200

    width: Math.min(parent ? parent.width - 64 : 420,
                    Math.max(280, label.implicitWidth + 56))
    height: 48
    radius: 24
    color: success ? "#1f7a5a" : "#c0392b"
    opacity: 0
    visible: opacity > 0
    z: 1000
    anchors.horizontalCenter: parent ? parent.horizontalCenter : undefined
    anchors.bottom: parent ? parent.bottom : undefined
    anchors.bottomMargin: 30

    function show(text, ok) {
        message = text
        success = ok !== false
        opacity = 1
        hideTimer.restart()
    }

    Text {
        id: label
        anchors.centerIn: parent
        width: parent.width - 40
        text: root.message
        color: "#ffffff"
        font.pixelSize: 14
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
        maximumLineCount: 1
    }

    Timer {
        id: hideTimer
        interval: root.hideDelay
        onTriggered: root.opacity = 0
    }

    Behavior on opacity {
        NumberAnimation { duration: 180 }
    }
}
