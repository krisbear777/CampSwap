import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: page

    signal chatRequested(string peerId, int productId)

    property var filteredOrders: []

    function rebuild() {
        var out = []
        var source = backend.myOrders
        for (var i = 0; i < source.length; ++i) {
            var item = source[i]
            if (filterCombo.currentIndex === 0
                    || (filterCombo.currentIndex === 1 && item.role === "buyer")
                    || (filterCombo.currentIndex === 2 && item.role === "seller")) {
                out.push(item)
            }
        }
        filteredOrders = out
    }

    function statusColor(status) {
        return status === 0 ? "#2c6fbb" : (status === 1 ? "#2f7d5a" : "#7b8c83")
    }

    function statusBackground(status) {
        return status === 0 ? "#eaf1fa" : (status === 1 ? "#eaf5ee" : "#f2f5f3")
    }

    Component.onCompleted: rebuild()

    Connections {
        target: backend
        function onMyOrdersChanged() {
            page.rebuild()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 16

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Text {
                text: "我的订单"
                font.pixelSize: 24
                font.bold: true
                color: "#173a2a"
            }
            Text {
                text: "共 " + backend.myOrders.length + " 条交易记录"
                font.pixelSize: 12
                color: "#7b8c83"
                Layout.alignment: Qt.AlignBottom
                Layout.bottomMargin: 3
            }
            Item { Layout.fillWidth: true }
            ComboBox {
                id: filterCombo
                Layout.preferredWidth: 140
                Layout.preferredHeight: 40
                model: ["全部订单", "我买到的", "我卖出的"]
                onActivated: page.rebuild()
            }
            Button {
                text: "刷新"
                flat: true
                onClicked: backend.refreshMyOrders()
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ListView {
                id: orderList
                anchors.fill: parent
                clip: true
                spacing: 12
                model: page.filteredOrders
                ScrollBar.vertical: ScrollBar { }

                delegate: Rectangle {
                    width: orderList.width
                    height: orderRow.implicitHeight + 28
                    radius: 14
                    color: "#ffffff"
                    border.color: "#e1eae4"

                    RowLayout {
                        id: orderRow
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
                            spacing: 7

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
                                    maximumLineCount: 1
                                }

                                Rectangle {
                                    implicitWidth: orderStatusText.implicitWidth + 18
                                    implicitHeight: 24
                                    radius: 12
                                    color: page.statusBackground(modelData.status)
                                    Text {
                                        id: orderStatusText
                                        anchors.centerIn: parent
                                        text: modelData.statusText || ""
                                        font.pixelSize: 11
                                        color: page.statusColor(modelData.status)
                                    }
                                }

                                Rectangle {
                                    implicitWidth: roleText.implicitWidth + 18
                                    implicitHeight: 24
                                    radius: 12
                                    color: modelData.role === "buyer" ? "#eef4ef" : "#fdf1e3"
                                    Text {
                                        id: roleText
                                        anchors.centerIn: parent
                                        text: modelData.roleText || ""
                                        font.pixelSize: 11
                                        color: modelData.role === "buyer" ? "#2f7d5a" : "#b56b1d"
                                    }
                                }
                            }

                            RowLayout {
                                spacing: 14
                                Text {
                                    text: modelData.priceText || ""
                                    font.pixelSize: 18
                                    font.bold: true
                                    color: "#d35400"
                                }
                                Text {
                                    text: "订单号 #" + (modelData.orderId || "")
                                    font.pixelSize: 11
                                    color: "#8b9a91"
                                }
                                Text {
                                    text: "创建于 " + (modelData.createdAt || "-")
                                    font.pixelSize: 11
                                    color: "#8b9a91"
                                }
                            }

                            Text {
                                Layout.fillWidth: true
                                text: (modelData.role === "buyer" ? "卖家：" : "买家：")
                                      + (modelData.counterpartName || "")
                                      + "  ·  联系方式：" + (modelData.counterpartContact || "未填写")
                                font.pixelSize: 12
                                color: "#4f6258"
                                wrapMode: Text.WordWrap
                            }

                            Text {
                                visible: modelData.status === 1
                                text: "完成时间：" + (modelData.completedAt || "-")
                                font.pixelSize: 11
                                color: "#7b8c83"
                            }
                        }

                        ColumnLayout {
                            Layout.alignment: Qt.AlignTop
                            spacing: 8

                            Button {
                                text: "确认收货完成"
                                visible: modelData.canComplete === true
                                Layout.preferredWidth: 118
                                Layout.preferredHeight: 34
                                highlighted: true
                                onClicked: confirmDialog.openFor("complete", modelData)
                            }
                            Button {
                                text: "取消订单"
                                visible: modelData.canCancel === true
                                Layout.preferredWidth: 118
                                Layout.preferredHeight: 34
                                flat: true
                                onClicked: confirmDialog.openFor("cancel", modelData)
                            }
                            Button {
                                text: "私信对方"
                                Layout.preferredWidth: 118
                                Layout.preferredHeight: 34
                                flat: true
                                onClicked: page.chatRequested(
                                    modelData.role === "buyer"
                                        ? modelData.sellerId : modelData.buyerId,
                                    modelData.productId)
                            }
                            Button {
                                text: "删除订单"
                                enabled: modelData.canDelete ?? (modelData.status === 1 || modelData.status === 2)
                                Layout.preferredWidth: 118
                                Layout.preferredHeight: 34
                                Material.foreground: enabled ? "#b33026" : "#7b8c83"
                                Material.background: enabled ? "#fcece9" : "#f2f5f3"
                                topInset: 0
                                bottomInset: 0
                                onClicked: confirmDialog.openFor("delete", modelData)
                            }
                            Text {
                                visible: modelData.status === 0
                                text: "完成或取消后可删除"
                                Layout.alignment: Qt.AlignHCenter
                                font.pixelSize: 11
                                color: "#6d8076"
                            }
                        }
                    }
                }
            }

            ColumnLayout {
                anchors.centerIn: parent
                spacing: 8
                visible: page.filteredOrders.length === 0

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: filterCombo.currentIndex === 0 ? "还没有订单记录" : "当前筛选下没有订单"
                    font.pixelSize: 17
                    color: "#6d8076"
                }
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: "在首页找到心仪商品后，点击“我想要”即可生成预订单"
                    font.pixelSize: 13
                    color: "#95a49c"
                }
            }
        }
    }

    Dialog {
        id: confirmDialog
        property string action: ""
        property var order: ({})
        property string dialogTitle: ""

        function openFor(act, item) {
            action = act
            order = item
            dialogTitle = act === "complete" ? "确认完成交易"
                        : act === "delete" ? "删除订单" : "取消订单"
            open()
        }

        title: dialogTitle
        modal: true
        anchors.centerIn: Overlay.overlay
        width: 400
        standardButtons: Dialog.Ok | Dialog.Cancel

        onAccepted: {
            if (action === "complete")
                backend.completeOrder(order.orderId)
            else if (action === "cancel")
                backend.cancelOrder(order.orderId)
            else if (action === "delete")
                backend.deleteOrder(order.orderId)
        }

        contentItem: Text {
            text: confirmDialog.action === "complete"
                  ? "请确认已与卖家完成线下当面交易并收到商品。确认后订单将完成，商品状态变为“已售出”。"
                  : confirmDialog.action === "delete"
                  ? "确定删除订单 #" + confirmDialog.order.orderId + " 吗？删除后无法恢复，不影响对方的订单记录。"
                  : "确定取消该预订单吗？取消后商品将恢复为“在售”。"
            font.pixelSize: 14
            color: "#40544a"
            wrapMode: Text.WordWrap
        }
    }
}
