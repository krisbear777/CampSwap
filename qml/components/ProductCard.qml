import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: card
    property var product: ({})
    signal clicked()

    radius: 14
    color: mouseArea.containsMouse ? "#fbfdfb" : "#ffffff"
    border.color: mouseArea.containsMouse ? "#bcd8c7" : "#e1eae4"
    border.width: 1
    clip: true

    MouseArea {
        id: mouseArea
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: card.clicked()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 168
            radius: 10
            color: "#eef4ef"
            clip: true

            Image {
                anchors.fill: parent
                source: card.product.thumbUrl || card.product.imageUrl || ""
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                cache: true
                visible: status === Image.Ready
            }

            Text {
                anchors.centerIn: parent
                text: (card.product.thumbUrl || card.product.imageUrl) ? "" : (card.product.category || "闲置好物")
                font.pixelSize: 18
                color: "#9bb1a3"
                font.bold: true
            }

            Rectangle {
                visible: card.product.status !== undefined && card.product.status !== 1
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.margins: 8
                implicitWidth: badgeText.implicitWidth + 16
                implicitHeight: 24
                radius: 12
                color: "#fdf1e3"
                Text {
                    id: badgeText
                    anchors.centerIn: parent
                    text: card.product.statusText || ""
                    font.pixelSize: 11
                    color: "#b56b1d"
                }
            }
        }

        Text {
            Layout.fillWidth: true
            Layout.preferredHeight: 42
            text: card.product.title || ""
            font.pixelSize: 15
            font.bold: true
            color: "#22382c"
            wrapMode: Text.WordWrap
            maximumLineCount: 2
            elide: Text.ElideRight
            verticalAlignment: Text.AlignTop
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Text {
                text: card.product.priceText || ""
                font.pixelSize: 18
                font.bold: true
                color: "#d35400"
            }

            Item { Layout.fillWidth: true }

            Rectangle {
                implicitWidth: categoryText.implicitWidth + 14
                implicitHeight: 22
                radius: 11
                color: "#f0f6f2"
                Text {
                    id: categoryText
                    anchors.centerIn: parent
                    text: card.product.category || ""
                    font.pixelSize: 10
                    color: "#4d7761"
                }
            }
        }

        Text {
            Layout.fillWidth: true
            text: (card.product.sellerName || "同学") + " · " + (card.product.createdAt || "")
            font.pixelSize: 10
            color: "#8b9a91"
            elide: Text.ElideRight
        }
    }
}
