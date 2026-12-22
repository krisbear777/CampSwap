import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CampSwap

Item {
    id: page

    component StatCard: Rectangle {
        id: statCard
        property string label: ""
        property var value: 0
        property color accent: "#2f7d5a"

        Layout.fillWidth: true
        Layout.preferredHeight: 86
        radius: 14
        color: "#ffffff"
        border.color: "#e1eae4"

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 14
            spacing: 2
            Text {
                text: String(statCard.value)
                font.pixelSize: 26
                font.bold: true
                color: statCard.accent
            }
            Text {
                text: statCard.label
                font.pixelSize: 11
                color: "#7b8c83"
            }
        }
    }

    Component.onCompleted: backend.refreshAdmin()

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 16

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            ColumnLayout {
                spacing: 2
                Text {
                    text: "管理后台"
                    font.pixelSize: 24
                    font.bold: true
                    color: "#173a2a"
                }
                Text {
                    text: "欢迎您，管理员。审核商品、维护用户，保障校园集市健康运行。"
                    font.pixelSize: 12
                    color: "#7b8c83"
                }
            }
            Item { Layout.fillWidth: true }
            Button {
                text: "刷新数据"
                flat: true
                onClicked: backend.refreshAdmin()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            StatCard { label: "注册学生"; value: backend.stats.userCount || 0; accent: "#2f7d5a" }
            StatCard { label: "在售商品"; value: backend.stats.onSaleCount || 0; accent: "#2c6fbb" }
            StatCard { label: "待审核"; value: backend.stats.pendingCount || 0; accent: "#d9842f" }
            StatCard { label: "交易中"; value: backend.stats.tradingCount || 0; accent: "#7b5bb5" }
            StatCard { label: "已售出"; value: backend.stats.soldCount || 0; accent: "#6b7d73" }
            StatCard { label: "已封禁"; value: backend.stats.bannedCount || 0; accent: "#c0392b" }
        }

        TabBar {
            id: tabBar
            Layout.fillWidth: true
            TabButton {
                text: "待审核商品 (" + backend.pendingProducts.length + ")"
            }
            TabButton {
                text: "用户管理 (" + backend.allUsers.length + ")"
            }
            TabButton {
                text: "密码找回 (" + backend.passwordResets.length + ")"
                onClicked: backend.refreshAdmin()
            }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: tabBar.currentIndex

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                ListView {
                    id: pendingList
                    anchors.fill: parent
                    clip: true
                    spacing: 12
                    model: backend.pendingProducts
                    ScrollBar.vertical: ScrollBar { }

                    delegate: Rectangle {
                        width: pendingList.width
                        height: pendingRow.implicitHeight + 28
                        radius: 14
                        color: "#ffffff"
                        border.color: "#e1eae4"

                        RowLayout {
                            id: pendingRow
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 16

                            Rectangle {
                                Layout.preferredWidth: 104
                                Layout.preferredHeight: 104
                                radius: 10
                                color: "#eef4ef"
                                clip: true

                                Image {
                                    anchors.fill: parent
                                    source: modelData.thumbUrl || modelData.imageUrl || ""
                                    fillMode: Image.PreserveAspectCrop
                                    asynchronous: true
                                    visible: status === Image.Ready
                                }
                                Text {
                                    anchors.centerIn: parent
                                    text: (modelData.thumbUrl || modelData.imageUrl) ? "" : (modelData.category || "商品")
                                    font.pixelSize: 12
                                    color: "#9bb1a3"
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 10
                                    Text {
                                        Layout.fillWidth: true
                                        text: modelData.title || ""
                                        font.pixelSize: 17
                                        font.bold: true
                                        color: "#22382c"
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        text: modelData.priceText || ""
                                        font.pixelSize: 18
                                        font.bold: true
                                        color: "#d35400"
                                    }
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: "卖家：" + (modelData.sellerName || "")
                                          + "（" + (modelData.sellerId || "") + "）  ·  联系方式："
                                          + (modelData.sellerContact || "未填写")
                                    font.pixelSize: 12
                                    color: "#4f6258"
                                    wrapMode: Text.WordWrap
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: "分类：" + (modelData.category || "")
                                          + "  ·  提交于 " + (modelData.createdAt || "-")
                                    font.pixelSize: 11
                                    color: "#8b9a91"
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: (modelData.description || "卖家未填写描述")
                                    font.pixelSize: 12
                                    color: "#6d7e75"
                                    wrapMode: Text.WordWrap
                                    maximumLineCount: 2
                                    elide: Text.ElideRight
                                }
                            }

                            ColumnLayout {
                                Layout.alignment: Qt.AlignTop
                                spacing: 8

                                Button {
                                    text: "通过审核"
                                    Layout.preferredWidth: 108
                                    Layout.preferredHeight: 34
                                    highlighted: true
                                    onClicked: actionDialog.openFor("approve", modelData)
                                }
                                Button {
                                    text: "驳回"
                                    Layout.preferredWidth: 108
                                    Layout.preferredHeight: 34
                                    flat: true
                                    onClicked: rejectDialog.openFor(modelData)
                                }
                            }
                        }
                    }
                }

                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 8
                    visible: backend.pendingProducts.length === 0
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "暂时没有待审核商品"
                        font.pixelSize: 17
                        color: "#6d8076"
                    }
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "同学们发布的新商品会出现在这里"
                        font.pixelSize: 13
                        color: "#95a49c"
                    }
                }
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 12

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        TextField {
                            id: userSearch
                            Layout.fillWidth: true
                            Layout.preferredHeight: 44
                            placeholderText: "按学号或姓名搜索学生"
                            onAccepted: backend.searchAdminUsers(text)
                        }
                        Button {
                            text: "搜索"
                            Layout.preferredWidth: 88
                            Layout.preferredHeight: 44
                            highlighted: true
                            onClicked: backend.searchAdminUsers(userSearch.text)
                        }
                        Button {
                            text: "显示全部"
                            flat: true
                            Layout.preferredHeight: 44
                            onClicked: {
                                userSearch.text = ""
                                backend.searchAdminUsers("")
                            }
                        }
                    }

                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        ListView {
                            id: userList
                            anchors.fill: parent
                            clip: true
                            spacing: 10
                            model: backend.allUsers
                            ScrollBar.vertical: ScrollBar { }

                            delegate: Rectangle {
                                width: userList.width
                                height: userRow.implicitHeight + 24
                                radius: 12
                                color: "#ffffff"
                                border.color: "#e1eae4"

                                RowLayout {
                                    id: userRow
                                    anchors.fill: parent
                                    anchors.margins: 12
                                    spacing: 14

                                    Rectangle {
                                        Layout.preferredWidth: 44
                                        Layout.preferredHeight: 44
                                        radius: 12
                                        color: modelData.banned ? "#fbeceb" : "#f0f6f2"
                                        Text {
                                            anchors.centerIn: parent
                                            text: modelData.name ? modelData.name.substring(0, 1) : "生"
                                            font.pixelSize: 17
                                            font.bold: true
                                            color: modelData.banned ? "#c0392b" : "#2f7d5a"
                                        }
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 3
                                        RowLayout {
                                            spacing: 8
                                            Text {
                                                text: modelData.name || ""
                                                font.pixelSize: 15
                                                font.bold: true
                                                color: "#22382c"
                                            }
                                            Text {
                                                text: modelData.studentId || ""
                                                font.pixelSize: 12
                                                color: "#7b8c83"
                                            }
                                            Rectangle {
                                                implicitWidth: banState.implicitWidth + 16
                                                implicitHeight: 21
                                                radius: 10
                                                color: modelData.banned ? "#fbeceb" : "#eaf5ee"
                                                Text {
                                                    id: banState
                                                    anchors.centerIn: parent
                                                    text: modelData.bannedText || ""
                                                    font.pixelSize: 10
                                                    color: modelData.banned ? "#c0392b" : "#2f7d5a"
                                                }
                                            }
                                        }
                                        Text {
                                            text: "联系方式：" + (modelData.contact || "未填写")
                                            font.pixelSize: 11
                                            color: "#6d7e75"
                                        }
                                        Text {
                                            text: "发布商品 " + (modelData.productCount || 0)
                                                  + " 件  ·  在售 " + (modelData.onSaleCount || 0)
                                                  + " 件  ·  注册于 " + (modelData.createdAt || "-")
                                            font.pixelSize: 11
                                            color: "#8b9a91"
                                        }
                                    }

                                    Button {
                                        text: modelData.banned ? "解除封禁" : "封禁账号"
                                        Layout.preferredWidth: 100
                                        Layout.preferredHeight: 34
                                        flat: modelData.banned
                                        onClicked: actionDialog.openFor(modelData.banned ? "unban" : "ban", modelData)
                                    }
                                }
                            }
                        }

                        ColumnLayout {
                            anchors.centerIn: parent
                            spacing: 8
                            visible: backend.allUsers.length === 0
                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                text: "没有找到匹配的学生"
                                font.pixelSize: 17
                                color: "#6d8076"
                            }
                        }
                    }
                }
            }
            PasswordResetReviews { }
        }
    }

    Dialog {
        id: actionDialog
        property string action: ""
        property var item: ({})
        property string dialogTitle: ""

        function openFor(act, target) {
            action = act
            item = target
            if (act === "approve")
                dialogTitle = "审核通过"
            else if (act === "ban")
                dialogTitle = "封禁账号"
            else
                dialogTitle = "解除封禁"
            open()
        }

        title: dialogTitle
        modal: true
        anchors.centerIn: Overlay.overlay
        standardButtons: Dialog.Ok | Dialog.Cancel

        onAccepted: {
            if (action === "approve")
                backend.approveProduct(item.id)
            else if (action === "ban")
                backend.setUserBanned(item.studentId, true)
            else if (action === "unban")
                backend.setUserBanned(item.studentId, false)
        }

        contentItem: Text {
            width: 380
            text: actionDialog.action === "approve"
                  ? "确定通过“" + (actionDialog.item.title || "") + "”的审核吗？通过后商品将在首页展示。"
                  : (actionDialog.action === "ban"
                     ? "确定封禁“" + (actionDialog.item.name || "") + "”吗？封禁后该用户无法登录，其在售商品将全部下架。"
                     : "确定解除“" + (actionDialog.item.name || "") + "”的封禁吗？")
            font.pixelSize: 14
            color: "#40544a"
            wrapMode: Text.WordWrap
        }
    }

    Dialog {
        id: rejectDialog
        property var item: ({})

        function openFor(product) {
            item = product
            rejectReason.text = ""
            open()
        }

        title: "驳回商品"
        modal: true
        width: Math.min(500, page.width - 60)
        anchors.centerIn: Overlay.overlay
        closePolicy: Popup.CloseOnEscape
        standardButtons: Dialog.NoButton

        contentItem: ColumnLayout {
            implicitWidth: 440
            spacing: 10

            Text {
                Layout.fillWidth: true
                text: "正在驳回：“" + (rejectDialog.item.title || "") + "”。请填写驳回理由，卖家会在“我的商品”中看到该理由。"
                font.pixelSize: 13
                color: "#40544a"
                wrapMode: Text.WordWrap
            }

            TextArea {
                id: rejectReason
                Layout.fillWidth: true
                Layout.preferredHeight: 100
                placeholderText: "例如：图片不清晰，请重新上传；商品描述不完整……"
                wrapMode: TextArea.Wrap
            }
        }

        footer: RowLayout {
            spacing: 8
            Item { Layout.fillWidth: true }
            Button {
                text: "取消"
                flat: true
                onClicked: rejectDialog.close()
            }
            Button {
                text: "确认驳回"
                highlighted: true
                onClicked: {
                    if (backend.rejectProduct(rejectDialog.item.id, rejectReason.text))
                        rejectDialog.close()
                }
            }
        }
    }
}
