import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

Item {
    id: page

    signal navigateRequested(int index)

    property var categoryModel: {
        var list = ["请选择分类"]
        var cats = backend.categories
        for (var i = 0; i < cats.length; ++i)
            list.push(cats[i])
        return list
    }

    function statusColor(status) {
        switch (status) {
        case 0: return "#b56b1d"
        case 1: return "#2f7d5a"
        case 2: return "#c0392b"
        case 3: return "#2c6fbb"
        case 4: return "#6b7d73"
        default: return "#7b8c83"
        }
    }

    function statusBackground(status) {
        switch (status) {
        case 0: return "#fdf1e3"
        case 1: return "#eaf5ee"
        case 2: return "#fbeceb"
        case 3: return "#eaf1fa"
        case 4: return "#eef1ef"
        default: return "#f2f5f3"
        }
    }

    function categoryIndex(name) {
        var cats = backend.categories
        for (var i = 0; i < cats.length; ++i) {
            if (cats[i] === name)
                return i + 1
        }
        return 0
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 16

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Text {
                text: "我的商品"
                font.pixelSize: 24
                font.bold: true
                color: "#173a2a"
            }
            Text {
                text: "共 " + backend.myProducts.length + " 件"
                font.pixelSize: 12
                color: "#7b8c83"
                Layout.alignment: Qt.AlignBottom
                Layout.bottomMargin: 3
            }
            Item { Layout.fillWidth: true }
            Button {
                text: "发布新商品"
                highlighted: true
                onClicked: page.navigateRequested(1)
            }
            Button {
                text: "刷新"
                flat: true
                onClicked: backend.refreshMyProducts()
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ListView {
                id: productList
                anchors.fill: parent
                clip: true
                spacing: 12
                model: backend.myProducts
                ScrollBar.vertical: ScrollBar { }

                delegate: Rectangle {
                    id: productCard
                    width: productList.width
                    height: contentRow.implicitHeight + 28
                    radius: 14
                    color: "#ffffff"
                    border.color: "#e1eae4"

                    RowLayout {
                        id: contentRow
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 16

                        Rectangle {
                            Layout.preferredWidth: 112
                            Layout.preferredHeight: 112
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
                                text: (modelData.thumbUrl || modelData.imageUrl) ? "" : (modelData.category || "闲置")
                                font.pixelSize: 13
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
                                    implicitWidth: statusText.implicitWidth + 18
                                    implicitHeight: 24
                                    radius: 12
                                    color: page.statusBackground(modelData.status)
                                    Text {
                                        id: statusText
                                        anchors.centerIn: parent
                                        text: modelData.statusText || ""
                                        font.pixelSize: 11
                                        color: page.statusColor(modelData.status)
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
                                    text: modelData.category || ""
                                    font.pixelSize: 12
                                    color: "#4d7761"
                                }
                                Text {
                                    text: "发布于 " + (modelData.createdAt || "-")
                                    font.pixelSize: 11
                                    color: "#8b9a91"
                                }
                            }

                            Text {
                                visible: modelData.status === 2 && modelData.rejectReason
                                Layout.fillWidth: true
                                text: "驳回理由：" + (modelData.rejectReason || "")
                                font.pixelSize: 12
                                color: "#c0392b"
                                wrapMode: Text.WordWrap
                            }
                        }

                        ColumnLayout {
                            Layout.alignment: Qt.AlignTop
                            spacing: 6

                            Button {
                                text: "编辑"
                                visible: modelData.status === 0
                                         || modelData.status === 2
                                         || modelData.status === 5
                                Layout.preferredWidth: 96
                                Layout.preferredHeight: 32
                                onClicked: editDialog.openFor(modelData)
                            }
                            Button {
                                text: "重新提交"
                                visible: modelData.status === 2 || modelData.status === 5
                                Layout.preferredWidth: 96
                                Layout.preferredHeight: 32
                                onClicked: confirmDialog.openFor("resubmit", modelData)
                            }
                            Button {
                                text: "下架"
                                visible: modelData.status === 1
                                Layout.preferredWidth: 96
                                Layout.preferredHeight: 32
                                onClicked: confirmDialog.openFor("offline", modelData)
                            }
                            Button {
                                text: "删除"
                                visible: modelData.status !== 3 && modelData.status !== 4
                                Layout.preferredWidth: 96
                                Layout.preferredHeight: 32
                                flat: true
                                onClicked: confirmDialog.openFor("delete", modelData)
                            }
                        }
                    }
                }
            }

            ColumnLayout {
                anchors.centerIn: parent
                spacing: 8
                visible: backend.myProducts.length === 0
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: "你还没有发布过商品"
                    font.pixelSize: 17
                    color: "#6d8076"
                }
                Button {
                    Layout.alignment: Qt.AlignHCenter
                    text: "去发布闲置"
                    highlighted: true
                    onClicked: page.navigateRequested(1)
                }
            }
        }
    }

    Dialog {
        id: editDialog
        title: "编辑商品"
        modal: true
        width: Math.min(580, page.width - 60)
        anchors.centerIn: Overlay.overlay
        closePolicy: Popup.CloseOnEscape
        standardButtons: Dialog.NoButton

        property var item: ({})
        property string newImage: ""

        function openFor(product) {
            item = product
            editTitle.text = product.title || ""
            editPrice.text = String(product.price || "")
            editCategory.currentIndex = page.categoryIndex(product.category)
            editDescription.text = product.description || ""
            newImage = ""
            open()
        }

        function submit() {
            if (editCategory.currentIndex <= 0)
                return
            var category = backend.categories[editCategory.currentIndex - 1]
            if (backend.updateProduct(item.id,
                                      editTitle.text,
                                      editPrice.text,
                                      category,
                                      editDescription.text,
                                      newImage)) {
                close()
            }
        }

        contentItem: ColumnLayout {
            implicitWidth: 500
            spacing: 9

            Text { text: "商品标题"; font.pixelSize: 12; color: "#4f6258" }
            TextField {
                id: editTitle
                Layout.fillWidth: true
                placeholderText: "请输入商品标题"
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Text { text: "价格（元）"; font.pixelSize: 12; color: "#4f6258" }
                    TextField {
                        id: editPrice
                        Layout.fillWidth: true
                        inputMethodHints: Qt.ImhFormattedNumbersOnly
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Text { text: "分类"; font.pixelSize: 12; color: "#4f6258" }
                    ComboBox {
                        id: editCategory
                        Layout.fillWidth: true
                        model: page.categoryModel
                    }
                }
            }

            Text { text: "商品描述"; font.pixelSize: 12; color: "#4f6258" }
            TextArea {
                id: editDescription
                Layout.fillWidth: true
                Layout.preferredHeight: 100
                wrapMode: TextArea.Wrap
            }

            Text { text: "更换图片（不选择则保留原图）"; font.pixelSize: 12; color: "#4f6258" }
            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                Rectangle {
                    Layout.preferredWidth: 140
                    Layout.preferredHeight: 100
                    radius: 10
                    color: "#eef4ef"
                    clip: true

                    Image {
                        anchors.fill: parent
                        source: editDialog.newImage.length > 0
                                ? editDialog.newImage
                                : (editDialog.item.thumbUrl || editDialog.item.imageUrl || "")
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        visible: status === Image.Ready
                    }
                }

                ColumnLayout {
                    spacing: 8
                    Button {
                        text: "选择新图片"
                        onClicked: editImageDialog.open()
                    }
                    Button {
                        text: "移除新图片"
                        flat: true
                        enabled: editDialog.newImage.length > 0
                        onClicked: editDialog.newImage = ""
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                text: "保存后将重新进入待审核状态。"
                font.pixelSize: 11
                color: "#7b8c83"
            }
        }

        footer: RowLayout {
            spacing: 8
            Item { Layout.fillWidth: true }
            Button {
                text: "取消"
                flat: true
                onClicked: editDialog.close()
            }
            Button {
                text: "保存并提交"
                highlighted: true
                onClicked: editDialog.submit()
            }
        }
    }

    FileDialog {
        id: editImageDialog
        title: "选择商品图片"
        nameFilters: ["图片文件 (*.png *.jpg *.jpeg *.bmp *.webp)"]
        onAccepted: editDialog.newImage = selectedFile
    }

    Dialog {
        id: confirmDialog
        property string action: ""
        property var item: ({})
        property string dialogTitle: ""

        function openFor(act, product) {
            action = act
            item = product
            if (act === "delete")
                dialogTitle = "删除商品"
            else if (act === "offline")
                dialogTitle = "下架商品"
            else
                dialogTitle = "重新提交审核"
            open()
        }

        title: dialogTitle
        modal: true
        anchors.centerIn: Overlay.overlay
        standardButtons: Dialog.Ok | Dialog.Cancel

        onAccepted: {
            if (action === "delete")
                backend.deleteProduct(item.id)
            else if (action === "offline")
                backend.setProductOffline(item.id)
            else if (action === "resubmit")
                backend.resubmitProduct(item.id)
        }

        contentItem: ColumnLayout {
            spacing: 8
            Text {
                Layout.fillWidth: true
                text: confirmDialog.action === "delete"
                      ? "确定删除“" + (confirmDialog.item.title || "") + "”吗？删除后无法恢复。"
                      : (confirmDialog.action === "offline"
                         ? "确定下架“" + (confirmDialog.item.title || "") + "”吗？"
                         : "确定将“" + (confirmDialog.item.title || "") + "”重新提交审核吗？")
                font.pixelSize: 14
                color: "#40544a"
                wrapMode: Text.WordWrap
            }
        }
    }
}
