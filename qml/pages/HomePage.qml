import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CampSwap

Item {
    id: page

    signal chatRequested(string peerId, int productId)

    property var categoryModel: {
        var list = ["全部分类"]
        var cats = backend.categories
        for (var i = 0; i < cats.length; ++i)
            list.push(cats[i])
        return list
    }

    function doSearch(targetPage) {
        backend.searchHome(keywordField.text,
                           categoryCombo.currentIndex,
                           sortCombo.currentIndex,
                           targetPage || 1)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 16

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 74
            radius: 14
            color: "#ffffff"
            border.color: "#e1eae4"

            RowLayout {
                anchors.fill: parent
                anchors.margins: 14
                spacing: 12

                TextField {
                    id: keywordField
                    Layout.fillWidth: true
                    Layout.preferredHeight: 44
                    placeholderText: "搜索教材、数码、生活用品……"
                    onAccepted: page.doSearch(1)
                }

                ComboBox {
                    id: categoryCombo
                    Layout.preferredWidth: 142
                    Layout.preferredHeight: 44
                    model: page.categoryModel
                    onActivated: page.doSearch(1)
                }

                ComboBox {
                    id: sortCombo
                    Layout.preferredWidth: 150
                    Layout.preferredHeight: 44
                    model: backend.sortOptions
                    onActivated: page.doSearch(1)
                }

                Button {
                    Layout.preferredWidth: 92
                    Layout.preferredHeight: 44
                    text: "搜索"
                    highlighted: true
                    onClicked: page.doSearch(1)
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Text {
                text: "校园好物"
                font.pixelSize: 22
                font.bold: true
                color: "#173a2a"
            }
            Text {
                text: backend.homeTotal > 0 ? ("共 " + backend.homeTotal + " 件在售") : "暂无在售商品"
                font.pixelSize: 12
                color: "#7b8c83"
                Layout.alignment: Qt.AlignBottom
                Layout.bottomMargin: 3
            }
            Item { Layout.fillWidth: true }
            Button {
                text: "刷新"
                flat: true
                onClicked: backend.refreshHome()
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            GridView {
                id: grid
                anchors.fill: parent
                clip: true
                cellWidth: Math.max(220, width / 4)
                cellHeight: 316
                model: backend.homeProducts
                ScrollBar.vertical: ScrollBar { }

                delegate: ProductCard {
                    width: grid.cellWidth - 14
                    height: grid.cellHeight - 14
                    product: modelData
                    onClicked: detailDialog.openFor(modelData)
                }
            }

            ColumnLayout {
                anchors.centerIn: parent
                spacing: 8
                visible: backend.homeProducts.length === 0

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: "暂时没有找到符合条件的商品"
                    font.pixelSize: 17
                    color: "#6d8076"
                }
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: backend.isAdmin
                         ? "管理员可在“管理后台”审核同学们发布的商品"
                         : "换个关键词，或者去发布你的第一件闲置好物吧"
                    font.pixelSize: 13
                    color: "#95a49c"
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 42
            spacing: 12
            visible: backend.homeTotal > 0

            Item { Layout.fillWidth: true }

            Button {
                text: "上一页"
                enabled: backend.homePage > 1
                onClicked: page.doSearch(backend.homePage - 1)
            }

            Text {
                text: "第 " + backend.homePage + " / " + backend.homePageCount + " 页"
                font.pixelSize: 13
                color: "#5d7167"
            }

            Button {
                text: "下一页"
                enabled: backend.homePage < backend.homePageCount
                onClicked: page.doSearch(backend.homePage + 1)
            }

            Item { Layout.fillWidth: true }
        }
    }

    ProductDetailDialog {
        id: detailDialog
        onChatRequested: (peerId, productId) => page.chatRequested(peerId, productId)
    }
}
