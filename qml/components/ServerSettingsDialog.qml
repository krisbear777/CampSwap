import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: dialog
    property bool busy: false
    property string feedback: ""
    property bool feedbackOk: false

    title: "连接设置"
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(500, Overlay.overlay.width - 40)
    closePolicy: busy ? Popup.NoAutoClose : Popup.CloseOnEscape
    standardButtons: Dialog.NoButton

    onOpened: {
        addressField.text = backend.remoteMode ? backend.serverAddress : ""
        feedback = ""
        feedbackOk = false
    }

    function testConnection() {
        if (busy)
            return
        busy = true
        const result = backend.testServerConnection(addressField.text)
        busy = false
        feedbackOk = result.ok
        feedback = result.message
    }

    function discoverServer() {
        if (busy)
            return
        busy = true
        const result = backend.discoverServers()
        busy = false
        feedbackOk = result.ok
        feedback = result.message
        if (result.ok && result.address)
            addressField.text = result.address
    }

    function connectServer() {
        if (busy)
            return
        busy = true
        const ok = backend.connectToServer(addressField.text)
        busy = false
        if (ok)
            close()
    }

    function switchLocal() {
        if (busy)
            return
        busy = true
        const ok = backend.useLocalMode()
        busy = false
        if (ok)
            close()
    }

    contentItem: ColumnLayout {
        spacing: 10

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: statusColumn.implicitHeight + 20
            radius: 10
            color: backend.remoteMode ? "#eaf5ee" : "#f4f8f5"

            ColumnLayout {
                id: statusColumn
                anchors.fill: parent
                anchors.margins: 10
                spacing: 3
                Text {
                    text: backend.remoteMode ? "当前：局域网模式" : "当前：单机模式"
                    font.bold: true
                    color: "#173a2a"
                    font.pixelSize: 13
                }
                Text {
                    Layout.fillWidth: true
                    text: backend.remoteMode
                          ? backend.serverAddress
                          : "使用本机数据库，无需启动服务端"
                    font.pixelSize: 11
                    color: "#72837a"
                    wrapMode: Text.Wrap
                }
            }
        }

        Text {
            Layout.fillWidth: true
            text: "输入服务端电脑的局域网地址，或点击“搜索局域网服务器”自动发现；端口未填写时默认使用 8080。"
            font.pixelSize: 12
            color: "#4f6258"
            wrapMode: Text.Wrap
        }

        TextField {
            id: addressField
            Layout.fillWidth: true
            placeholderText: "例如 192.168.1.20:8080"
            selectByMouse: true
            enabled: !dialog.busy
            onAccepted: dialog.testConnection()
        }

        Text {
            Layout.fillWidth: true
            visible: dialog.feedback.length > 0
            text: dialog.feedback
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            font.pixelSize: 12
            color: dialog.feedbackOk ? "#2f7d5a" : "#c0392b"
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Button {
                text: "搜索局域网服务器"
                flat: true
                enabled: !dialog.busy
                onClicked: dialog.discoverServer()
            }
            Button {
                text: dialog.busy ? "请稍候..." : "测试连接"
                flat: true
                enabled: !dialog.busy && addressField.text.trim().length > 0
                onClicked: dialog.testConnection()
            }
            Item { Layout.fillWidth: true }
            Button {
                text: "切换为单机"
                flat: true
                visible: backend.remoteMode
                enabled: !dialog.busy
                onClicked: dialog.switchLocal()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Item { Layout.fillWidth: true }
            Button {
                text: "取消"
                flat: true
                enabled: !dialog.busy
                onClicked: dialog.close()
            }
            Button {
                text: "连接服务器"
                highlighted: true
                enabled: !dialog.busy && addressField.text.trim().length > 0
                onClicked: dialog.connectServer()
            }
        }

        Text {
            Layout.fillWidth: true
            text: "提示：切换连接模式会退出当前登录；服务端需先在另一台电脑运行 --server，且防火墙放行端口。"
            font.pixelSize: 11
            color: "#8b9a91"
            wrapMode: Text.Wrap
        }
    }
}
