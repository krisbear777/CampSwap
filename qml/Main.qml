import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import CampSwap

ApplicationWindow {
    id: window
    width: 1280
    height: 820
    minimumWidth: 1024
    minimumHeight: 680
    visible: true
    title: qsTr("校园集市 · 二手交易平台")
    color: "#f4f7f4"

    Material.theme: Material.Light
    Material.accent: "#2f7d5a"
    Material.primary: "#2f7d5a"

    Loader {
        anchors.fill: parent
        sourceComponent: backend.loggedIn ? mainComponent : loginComponent
    }

    Component {
        id: loginComponent
        LoginPage { }
    }

    Component {
        id: mainComponent
        MainPage { }
    }

    Toast {
        id: toast
    }

    Connections {
        target: backend
        function onMessage(success, text) {
            toast.show(text, success)
        }
    }
}
