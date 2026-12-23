import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: dialog

    signal chatRequested(string peerId, int productId)

    property var currentProduct: ({})
    property bool canBuy: currentProduct.status === 1
                           && !backend.isAdmin
                           && currentProduct.sellerId !== backend.currentUser.studentId
    property bool isOwn: currentProduct.sellerId === backend.currentUser.studentId

    function openFor(product) {
        currentProduct = backend.productDetail(product.id)
        open()
    }

    function statusColor(status) {
        switch (status) {
        case 1: return "#2f7d5a"
        case 0: return "#b56b1d"
        case 2: return "#c0392b"
        case 3: return "#2c6fbb"
        case 4: return "#6b7d73"
        default: return "#7b8c83"
        }
    }

    modal: true
    padding: 0
    closePolicy: Popup.CloseOnEscape
    width: Math.min(820, (Overlay.overlay ? Overlay.overlay.width : 900) - 80)
    height: Math.min(560, (Overlay.overlay ? Overlay.overlay.height : 700) - 80)
    anchors.centerIn: Overlay.overlay

    background: Rectangle {
        color: "#ffffff"
        radius: 18
        border.color: "#dfe8e2"
    }

    contentItem: Item {
        implicitWidth: 780
        implicitHeight: 520

        RowLayout {
            anchors.fill: parent
            anchors.margins: 20
            spacing: 20

            Rectangle {
                Layout.preferredWidth: 310
                Layout.fillHeight: true
                radius: 12
                color: "#eef4ef"
                clip: true

                Image {
                    anchors.fill: parent
                    source: dialog.currentProduct.imageUrl || ""
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    visible: status === Image.Ready
                }

                Text {
                    anchors.centerIn: parent
                    width: parent.width - 30
                    text: dialog.currentProduct.imageUrl ? "" : (dialog.currentProduct.category || "闲置好物")
                    font.pixelSize: 22
                    font.bold: true
                    color: "#9bb1a3"
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                }

                Rectangle {
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.margins: 12
                    implicitWidth: statusLabel.implicitWidth + 18
                    implicitHeight: 26
                    radius: 13
                    color: dialog.statusColor(dialog.currentProduct.status)
                    Text {
                        id: statusLabel
                        anchors.centerIn: parent
                        text: dialog.currentProduct.statusText || ""
                        font.pixelSize: 11
                        color: "#ffffff"
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 9

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Text {
                        Layout.fillWidth: true
                        text: dialog.currentProduct.title || ""
                        font.pixelSize: 22
                        font.bold: true
                        color: "#173a2a"
                        wrapMode: Text.WordWrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }

                    Button {
                        text: "关闭"
                        flat: true
                        onClicked: dialog.close()
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    Text {
                        text: dialog.currentProduct.priceText || ""
                        font.pixelSize: 26
                        font.bold: true
                        color: "#d35400"
                    }
                    Rectangle {
                        implicitWidth: catLabel.implicitWidth + 16
                        implicitHeight: 24
                        radius: 12
                        color: "#f0f6f2"
                        Text {
                            id: catLabel
                            anchors.centerIn: parent
                            text: dialog.currentProduct.category || ""
                            font.pixelSize: 11
                            color: "#4d7761"
                        }
                    }
                    Item { Layout.fillWidth: true }
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: sellerColumn.implicitHeight + 20
                    radius: 10
                    color: "#f7faf8"

                    ColumnLayout {
                        id: sellerColumn
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 4
                        Text {
                            text: "发布者：" + (dialog.currentProduct.sellerName || "")
                                  + "（" + (dialog.currentProduct.sellerId || "") + "）"
                            font.pixelSize: 12
                            color: "#4f6258"
                        }
                        Text {
                            text: "联系方式：" + (dialog.currentProduct.sellerContact || "卖家暂未填写")
                            font.pixelSize: 12
                            color: "#4f6258"
                            wrapMode: Text.WordWrap
                        }
                        Text {
                            text: "发布于 " + (dialog.currentProduct.createdAt || "-")
                            font.pixelSize: 11
                            color: "#8b9a91"
                        }
                    }
                }

                Text {
                    text: "商品描述"
                    font.pixelSize: 13
                    font.bold: true
                    color: "#40544a"
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 10
                    color: "#f7faf8"
                    clip: true

                    Flickable {
                        anchors.fill: parent
                        anchors.margins: 10
                        contentHeight: descriptionText.implicitHeight
                        clip: true
                        ScrollBar.vertical: ScrollBar { }

                        Text {
                            id: descriptionText
                            width: parent.width
                            text: dialog.currentProduct.description || "卖家暂时没有填写商品描述。"
                            font.pixelSize: 13
                            color: "#4f6258"
                            wrapMode: Text.WordWrap
                            lineHeight: 1.4
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 1
                    color: "#e8efe9"
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Text {
                        Layout.fillWidth: true
                        text: backend.isAdmin
                              ? "管理员账号不参与交易，可在管理后台审核商品"
                              : (dialog.isOwn
                                 ? "这是您发布的商品"
                                 : (dialog.currentProduct.status === 1
                                    ? "线下当面交易，请先与卖家联系确认"
                                    : "当前商品状态：" + (dialog.currentProduct.statusText || "")))
                        font.pixelSize: 11
                        color: "#7b8c83"
                        wrapMode: Text.WordWrap
                    }

                    Button {
                        text: "私信卖家"
                        visible: !backend.isAdmin && !dialog.isOwn
                        flat: true
                        Layout.preferredWidth: 110
                        Layout.preferredHeight: 40
                        onClicked: {
                            dialog.chatRequested(dialog.currentProduct.sellerId,
                                                 dialog.currentProduct.id)
                            dialog.close()
                        }
                    }

                    Button {
                        text: "我想要"
                        visible: dialog.canBuy
                        highlighted: true
                        Layout.preferredWidth: 110
                        Layout.preferredHeight: 40
                        onClicked: {
                            if (backend.createOrder(dialog.currentProduct.id))
                                dialog.close()
                        }
                    }
                }
            }
        }
    }
}
