import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: page

    function peerInitial(name) {
        return name && name.length > 0 ? name.substring(0, 1) : "同"
    }

    function sendCurrent() {
        if (!backend.activePeerId)
            return
        var text = inputArea.text.trim()
        if (text.length === 0)
            return
        if (backend.sendMessage(backend.activePeerId, text)) {
            inputArea.text = ""
            inputArea.forceActiveFocus()
        }
    }

    Connections {
        target: backend
        function onActiveMessagesChanged() {
            Qt.callLater(function() {
                if (messageList.count > 0)
                    messageList.positionViewAtEnd()
            })
        }
        function onActiveConversationChanged() {
            inputArea.text = ""
            Qt.callLater(function() {
                if (messageList.count > 0)
                    messageList.positionViewAtEnd()
            })
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 16

        Rectangle {
            Layout.preferredWidth: 320
            Layout.fillHeight: true
            radius: 14
            color: "#ffffff"
            border.color: "#e1eae4"

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 14
                spacing: 12

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Text {
                        text: "私信"
                        font.pixelSize: 20
                        font.bold: true
                        color: "#173a2a"
                    }
                    Text {
                        visible: backend.unreadMessageCount > 0
                        text: backend.unreadMessageCount + " 条未读"
                        font.pixelSize: 12
                        color: "#c0392b"
                    }
                    Item { Layout.fillWidth: true }
                    Button {
                        text: "刷新"
                        flat: true
                        onClicked: backend.refreshConversations()
                    }
                }

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ListView {
                        id: conversationList
                        anchors.fill: parent
                        clip: true
                        spacing: 8
                        model: backend.conversations
                        ScrollBar.vertical: ScrollBar { }

                        delegate: Rectangle {
                            width: conversationList.width
                            height: modelData.contextTitle ? 118 : 98
                            radius: 10
                            color: modelData.peerId === backend.activePeerId
                                   ? "#eaf5ee"
                                   : (convMouse.containsMouse ? "#f5faf6" : "transparent")
                            border.color: modelData.peerId === backend.activePeerId
                                          ? "#b9d7c5" : "transparent"

                            MouseArea {
                                id: convMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                acceptedButtons: Qt.LeftButton | Qt.RightButton
                                cursorShape: Qt.PointingHandCursor
                                onClicked: (mouse) => {
                                    if (mouse.button === Qt.RightButton)
                                        conversationMenu.popup()
                                    else
                                        backend.openConversation(modelData.peerId, 0)
                                }
                            }

                            Menu {
                                id: conversationMenu
                                MenuItem {
                                    text: "删除聊天"
                                    onTriggered: deleteDialog.openForConversation(modelData)
                                }
                            }

                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 10

                                Rectangle {
                                    Layout.preferredWidth: 42
                                    Layout.preferredHeight: 42
                                    radius: 21
                                    color: "#2f7d5a"
                                    Text {
                                        anchors.centerIn: parent
                                        text: page.peerInitial(modelData.peerName)
                                        color: "#ffffff"
                                        font.pixelSize: 16
                                        font.bold: true
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 3

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 6
                                        Text {
                                            Layout.fillWidth: true
                                            text: modelData.peerName || modelData.peerId
                                            font.pixelSize: 14
                                            font.bold: true
                                            color: "#263c30"
                                            elide: Text.ElideRight
                                        }
                                        Text {
                                            text: modelData.lastTime || ""
                                            font.pixelSize: 10
                                            color: "#95a49c"
                                        }
                                    }

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 6
                                        Text {
                                            Layout.fillWidth: true
                                            text: (modelData.lastFromMe ? "我：" : "")
                                                  + (modelData.lastMessage || "")
                                            font.pixelSize: 12
                                            color: "#7b8c83"
                                            elide: Text.ElideRight
                                            maximumLineCount: 1
                                        }
                                        Rectangle {
                                            visible: modelData.unread > 0
                                            implicitWidth: Math.max(20, unreadText.implicitWidth + 10)
                                            implicitHeight: 20
                                            radius: 10
                                            color: "#c0392b"
                                            Text {
                                                id: unreadText
                                                anchors.centerIn: parent
                                                text: modelData.unread > 99
                                                      ? "99+" : String(modelData.unread)
                                                color: "#ffffff"
                                                font.pixelSize: 10
                                            }
                                        }
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        visible: !!modelData.contextTitle
                                        text: "咨询商品：《" + (modelData.contextTitle || "") + "》"
                                        font.pixelSize: 11
                                        color: "#b56b1d"
                                        elide: Text.ElideRight
                                        maximumLineCount: 1
                                    }

                                    Button {
                                        id: deleteChatButton
                                        text: "删除聊天"
                                        Accessible.description: "仅对自己生效，无法恢复"
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 28
                                        Material.background: "#fcece9"
                                        padding: 0
                                        leftPadding: 0
                                        rightPadding: 0
                                        topInset: 0
                                        bottomInset: 0
                                        contentItem: Text {
                                            text: deleteChatButton.text
                                            font.pixelSize: 12
                                            color: "#b33026"
                                            horizontalAlignment: Text.AlignHCenter
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                        onClicked: deleteDialog.openForConversation(modelData)
                                    }
                                }
                            }
                        }
                    }

                    ColumnLayout {
                        anchors.centerIn: parent
                        width: parent.width - 40
                        spacing: 6
                        visible: backend.conversations.length === 0
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "还没有私信"
                            font.pixelSize: 15
                            color: "#6d8076"
                        }
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            horizontalAlignment: Text.AlignHCenter
                            text: "在商品详情或订单中点击“私信”开始交流"
                            font.pixelSize: 12
                            color: "#95a49c"
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 14
            color: "#ffffff"
            border.color: "#e1eae4"

            ColumnLayout {
                anchors.centerIn: parent
                spacing: 8
                visible: !backend.activePeerId
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: "选择一个会话"
                    font.pixelSize: 18
                    color: "#6d8076"
                }
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: "与买家/卖家私信沟通交易细节"
                    font.pixelSize: 13
                    color: "#95a49c"
                }
            }

            ColumnLayout {
                anchors.fill: parent
                visible: !!backend.activePeerId
                spacing: 0

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 64
                    color: "transparent"

                    Rectangle {
                        anchors.bottom: parent.bottom
                        width: parent.width
                        height: 1
                        color: "#e8efe9"
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 18
                        anchors.rightMargin: 18
                        spacing: 10

                        Rectangle {
                            Layout.preferredWidth: 38
                            Layout.preferredHeight: 38
                            radius: 19
                            color: "#2f7d5a"
                            Text {
                                anchors.centerIn: parent
                                text: page.peerInitial(backend.activePeer.name)
                                color: "#ffffff"
                                font.pixelSize: 15
                                font.bold: true
                            }
                        }

                        ColumnLayout {
                            spacing: 0
                            Text {
                                text: backend.activePeer.name || backend.activePeerId
                                font.pixelSize: 16
                                font.bold: true
                                color: "#173a2a"
                            }
                            Text {
                                text: "学号：" + (backend.activePeer.studentId || backend.activePeerId)
                                font.pixelSize: 11
                                color: "#7b8c83"
                            }
                        }

                        Item { Layout.fillWidth: true }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 42
                    visible: !!backend.activeContext.productId
                    color: "#fdf7ee"

                    Rectangle {
                        anchors.bottom: parent.bottom
                        width: parent.width
                        height: 1
                        color: "#f0e2cd"
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 18
                        anchors.rightMargin: 18
                        spacing: 8

                        Text {
                            text: backend.currentUser.studentId === backend.activeContext.sellerId
                                  ? "对方咨询您发布的闲置："
                                  : "您咨询的闲置："
                            font.pixelSize: 12
                            color: "#8a6a3b"
                        }
                        Text {
                            Layout.fillWidth: true
                            text: "《" + (backend.activeContext.title || "") + "》  "
                                  + (backend.activeContext.priceText || "")
                                  + " · " + (backend.activeContext.statusText || "")
                            font.pixelSize: 12
                            font.bold: true
                            color: "#5c4524"
                            elide: Text.ElideRight
                            maximumLineCount: 1
                        }
                    }
                }

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ListView {
                        id: messageList
                        anchors.fill: parent
                        clip: true
                        spacing: 12
                        model: backend.activeMessages
                        ScrollBar.vertical: ScrollBar { }

                        onCountChanged: {
                            if (count > 0)
                                Qt.callLater(function() { messageList.positionViewAtEnd() })
                        }

                        delegate: Item {
                            width: messageList.width
                            height: bubbleRow.implicitHeight + 12

                            TextMetrics {
                                id: bubbleMetrics
                                font.pixelSize: 13
                                text: modelData.content || ""
                            }

                            RowLayout {
                                id: bubbleRow
                                anchors.left: modelData.isMine ? undefined : parent.left
                                anchors.right: modelData.isMine ? parent.right : undefined
                                anchors.leftMargin: 18
                                anchors.rightMargin: 18
                                spacing: 8
                                layoutDirection: modelData.isMine
                                                 ? Qt.RightToLeft : Qt.LeftToRight

                                Rectangle {
                                    Layout.alignment: Qt.AlignBottom
                                    Layout.preferredWidth: 32
                                    Layout.preferredHeight: 32
                                    radius: 16
                                    color: modelData.isMine ? "#2f7d5a" : "#dfe8e2"
                                    Text {
                                        anchors.centerIn: parent
                                        text: modelData.isMine
                                              ? (backend.currentUser.name
                                                 ? backend.currentUser.name.substring(0, 1)
                                                 : "我")
                                              : page.peerInitial(backend.activePeer.name)
                                        color: modelData.isMine ? "#ffffff" : "#4f6258"
                                        font.pixelSize: 12
                                        font.bold: true
                                    }
                                }

                                ColumnLayout {
                                    spacing: 3
                                    layoutDirection: Qt.LeftToRight

                                    Rectangle {
                                        Layout.alignment: modelData.isMine
                                                          ? Qt.AlignRight : Qt.AlignLeft
                                        radius: 12
                                        color: modelData.isMine ? "#2f7d5a" : "#f0f6f2"
                                        border.color: modelData.isMine
                                                      ? "#2f7d5a" : "#e1eae4"
                                        implicitWidth: bubbleText.width + 24
                                        implicitHeight: bubbleText.implicitHeight + 18

                                        Text {
                                            id: bubbleText
                                            anchors.centerIn: parent
                                            width: Math.min(bubbleMetrics.advanceWidth + 2, 420)
                                            text: modelData.content || ""
                                            wrapMode: Text.Wrap
                                            font.pixelSize: 13
                                            color: modelData.isMine ? "#ffffff" : "#263c30"
                                            lineHeight: 1.35
                                        }
                                    }

                                    RowLayout {
                                        Layout.alignment: modelData.isMine
                                                          ? Qt.AlignRight : Qt.AlignLeft
                                        spacing: 4
                                        Text {
                                            text: modelData.timeText || ""
                                            font.pixelSize: 10
                                            color: "#95a49c"
                                        }
                                        ToolButton {
                                            text: "删除"
                                            font.pixelSize: 11
                                            Material.foreground: "#b33026"
                                            padding: 0
                                            Layout.preferredHeight: 22
                                            onClicked: deleteDialog.openForMessage(modelData.id)
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 112
                    color: "transparent"

                    Rectangle {
                        anchors.top: parent.top
                        width: parent.width
                        height: 1
                        color: "#e8efe9"
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 10

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            radius: 10
                            color: "#f7faf8"
                            border.color: inputArea.activeFocus ? "#2f7d5a" : "#dfe8e2"

                            TextArea {
                                id: inputArea
                                anchors.fill: parent
                                anchors.margins: 8
                                placeholderText: "输入消息，按 Enter 发送，Shift+Enter 换行"
                                wrapMode: TextArea.Wrap
                                font.pixelSize: 13
                                color: "#263c30"
                                background: null
                                Keys.onPressed: (event) => {
                                    if ((event.key === Qt.Key_Return
                                         || event.key === Qt.Key_Enter)
                                            && !(event.modifiers & Qt.ShiftModifier)) {
                                        page.sendCurrent()
                                        event.accepted = true
                                    }
                                }
                            }
                        }

                        Button {
                            Layout.preferredWidth: 96
                            Layout.preferredHeight: 44
                            Layout.alignment: Qt.AlignBottom
                            text: "发送"
                            highlighted: true
                            enabled: backend.activePeerId.length > 0
                                     && inputArea.text.trim().length > 0
                            onClicked: page.sendCurrent()
                        }
                    }
                }
            }
        }
    }

    Dialog {
        id: deleteDialog
        property string peerId: ""
        property string peerName: ""
        property int messageId: 0

        function openForMessage(id) {
            peerId = ""
            messageId = id
            open()
        }

        function openForConversation(item) {
            peerId = item.peerId
            peerName = item.peerName || item.peerId
            messageId = item.lastMessageId || 0
            open()
        }

        title: peerId ? "删除聊天" : "删除私信"
        modal: true
        anchors.centerIn: Overlay.overlay
        width: 380
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: {
            if (peerId)
                backend.deleteConversation(peerId, messageId)
            else
                backend.deleteMessage(messageId)
        }

        contentItem: Text {
            text: (deleteDialog.peerId
                   ? "确定删除与“" + deleteDialog.peerName + "”的全部聊天记录吗？"
                   : "确定删除这条私信吗？") + "删除后无法恢复，不影响对方的聊天记录。"
            textFormat: Text.PlainText
            font.pixelSize: 14
            color: "#40544a"
            wrapMode: Text.Wrap
        }
    }
}
