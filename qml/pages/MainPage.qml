import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: mainPage
    property int currentIndex: 0

    function navigate(index) {
        if (index === 6 && !backend.isAdmin)
            return
        if (currentIndex === 4 && index !== 4)
            backend.closeConversation()
        currentIndex = index
        if (index === 0)
            backend.refreshHome()
        else if (index === 2)
            backend.refreshMyProducts()
        else if (index === 3)
            backend.refreshMyOrders()
        else if (index === 4)
            backend.refreshConversations()
        else if (index === 6)
            backend.refreshAdmin()
    }

    function openChat(peerId, productId) {
        if (backend.isAdmin || !peerId)
            return
        if (currentIndex !== 4)
            currentIndex = 4
        backend.openConversation(peerId, productId || 0)
    }

    component NavButton: Button {
        property int pageIndex: 0
        property string label: ""
        property int badge: 0
        text: badge > 0
              ? label + (badge > 99 ? " (99+)" : " (" + badge + ")")
              : label
        checkable: true
        checked: mainPage.currentIndex === pageIndex
        flat: true
        font.pixelSize: 14
        Layout.preferredHeight: 38
        Layout.minimumWidth: 76
        onClicked: mainPage.navigate(pageIndex)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 72
            color: "#ffffff"

            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 1
                color: "#e1e9e3"
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 24
                anchors.rightMargin: 24
                spacing: 16

                RowLayout {
                    spacing: 10
                    Rectangle {
                        Layout.preferredWidth: 42
                        Layout.preferredHeight: 42
                        radius: 12
                        color: "#2f7d5a"
                        Text {
                            anchors.centerIn: parent
                            text: "集"
                            color: "#ffffff"
                            font.pixelSize: 22
                            font.bold: true
                        }
                    }
                    ColumnLayout {
                        spacing: 0
                        Text {
                            text: "校园集市"
                            font.pixelSize: 20
                            font.bold: true
                            color: "#173a2a"
                        }
                        Text {
                            text: "二手交易平台"
                            font.pixelSize: 11
                            color: "#7b8c83"
                        }
                    }
                }

                Item { Layout.preferredWidth: 18 }

                NavButton { pageIndex: 0; label: "首页" }
                NavButton {
                    pageIndex: 1
                    label: "发布闲置"
                    visible: !backend.isAdmin
                }
                NavButton {
                    pageIndex: 2
                    label: "我的商品"
                    visible: !backend.isAdmin
                }
                NavButton {
                    pageIndex: 3
                    label: "我的订单"
                    visible: !backend.isAdmin
                }
                NavButton {
                    pageIndex: 4
                    label: "私信"
                    badge: backend.unreadMessageCount
                    visible: !backend.isAdmin
                }
                NavButton { pageIndex: 5; label: "个人中心" }
                NavButton {
                    pageIndex: 6
                    label: "管理后台"
                    visible: backend.isAdmin
                }

                Item { Layout.fillWidth: true }

                Rectangle {
                    Layout.preferredHeight: 44
                    implicitWidth: userRow.implicitWidth + 24
                    radius: 22
                    color: backend.isAdmin ? "#fdf1e3" : "#f0f6f2"

                    RowLayout {
                        id: userRow
                        anchors.centerIn: parent
                        spacing: 9
                        Rectangle {
                            Layout.preferredWidth: 30
                            Layout.preferredHeight: 30
                            radius: 15
                            color: backend.isAdmin ? "#d9842f" : "#2f7d5a"
                            Text {
                                anchors.centerIn: parent
                                text: backend.isAdmin ? "管" : (backend.currentUser.name ? backend.currentUser.name.substring(0, 1) : "生")
                                color: "#ffffff"
                                font.pixelSize: 13
                                font.bold: true
                            }
                        }
                        ColumnLayout {
                            spacing: 0
                            Text {
                                text: backend.isAdmin ? "欢迎您，管理员" : (backend.currentUser.name || "同学")
                                font.pixelSize: 13
                                font.bold: true
                                color: "#263c30"
                            }
                            Text {
                                text: backend.currentUser.studentId || ""
                                font.pixelSize: 10
                                color: "#7b8c83"
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.preferredHeight: 28
                    implicitWidth: modeBadge.implicitWidth + 18
                    radius: 14
                    color: backend.remoteMode ? "#eaf5ee" : "#f4f8f5"

                    Text {
                        id: modeBadge
                        anchors.centerIn: parent
                        text: backend.remoteMode ? "局域网模式" : "单机模式"
                        font.pixelSize: 11
                        color: backend.remoteMode ? "#2f7d5a" : "#72837a"
                    }
                }

                Button {
                    text: "退出"
                    flat: true
                    Layout.preferredHeight: 38
                    onClicked: logoutDialog.open()
                }
            }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: mainPage.currentIndex

            HomePage {
                onChatRequested: (peerId, productId) => mainPage.openChat(peerId, productId)
            }
            PublishPage {
                onPublished: mainPage.navigate(2)
            }
            MyProductsPage {
                onNavigateRequested: mainPage.navigate(index)
            }
            OrdersPage {
                onChatRequested: (peerId, productId) => mainPage.openChat(peerId, productId)
            }
            MessagesPage { }
            ProfilePage { }
            AdminPage { }
        }
    }

    Dialog {
        id: logoutDialog
        title: "退出登录"
        width: 380
        modal: true
        anchors.centerIn: Overlay.overlay
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: backend.logout()

        contentItem: Text {
            text: "确定要退出当前账号吗？"
            font.pixelSize: 14
            color: "#40544a"
        }
    }
}
