import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

Item {
    id: page

    signal published()

    property string selectedImage: ""
    property string titleError: ""
    property string priceError: ""
    property string categoryError: ""

    property var categoryModel: {
        var list = ["请选择分类"]
        var cats = backend.categories
        for (var i = 0; i < cats.length; ++i)
            list.push(cats[i])
        return list
    }

    function validateForm() {
        titleError = ""
        priceError = ""
        categoryError = ""
        var ok = true
        if (titleField.text.trim().length === 0) {
            titleError = "请填写商品标题"
            ok = false
        }
        if (priceField.text.trim().length === 0) {
            priceError = "请填写商品价格"
            ok = false
        }
        if (categoryCombo.currentIndex <= 0) {
            categoryError = "请选择商品分类"
            ok = false
        }
        return ok
    }

    function resetForm() {
        titleField.text = ""
        priceField.text = ""
        categoryCombo.currentIndex = 0
        descriptionField.text = ""
        selectedImage = ""
        titleError = ""
        priceError = ""
        categoryError = ""
    }

    function submitForm() {
        if (!validateForm())
            return
        confirmDialog.open()
    }

    function doPublish() {
        var category = backend.categories[categoryCombo.currentIndex - 1]
        if (backend.publishProduct(titleField.text,
                                   priceField.text,
                                   category,
                                   descriptionField.text,
                                   selectedImage)) {
            resetForm()
            published()
        }
    }

    Flickable {
        anchors.fill: parent
        clip: true
        contentWidth: width
        contentHeight: formColumn.implicitHeight + 48

        ColumnLayout {
            id: formColumn
            width: Math.min(860, page.width - 48)
            x: (page.width - width) / 2
            y: 24
            spacing: 16

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4
                Text {
                    text: "发布闲置"
                    font.pixelSize: 24
                    font.bold: true
                    color: "#173a2a"
                }
                Text {
                    text: "填写商品信息并提交审核，审核通过后将在首页展示。请务必留下真实联系方式。"
                    font.pixelSize: 13
                    color: "#7b8c83"
                    wrapMode: Text.WordWrap
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: formBody.implicitHeight + 56
                radius: 16
                color: "#ffffff"
                border.color: "#e1eae4"

                ColumnLayout {
                    id: formBody
                    anchors.fill: parent
                    anchors.margins: 28
                    spacing: 14

                    Text { text: "商品标题 *"; font.pixelSize: 13; color: "#40544a" }
                    TextField {
                        id: titleField
                        Layout.fillWidth: true
                        Layout.preferredHeight: 46
                        placeholderText: "例如：高等数学教材（九成新）"
                        onTextChanged: if (text.trim().length > 0) page.titleError = ""
                    }
                    Text {
                        visible: page.titleError.length > 0
                        text: page.titleError
                        font.pixelSize: 12
                        color: "#c0392b"
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 16

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            Text { text: "价格（元） *"; font.pixelSize: 13; color: "#40544a" }
                            TextField {
                                id: priceField
                                Layout.fillWidth: true
                                Layout.preferredHeight: 46
                                placeholderText: "例如：15.00"
                                inputMethodHints: Qt.ImhFormattedNumbersOnly
                                validator: DoubleValidator {
                                    bottom: 0.01
                                    top: 10000000
                                    decimals: 2
                                    notation: DoubleValidator.StandardNotation
                                }
                                onTextChanged: if (text.trim().length > 0) page.priceError = ""
                            }
                            Text {
                                visible: page.priceError.length > 0
                                text: page.priceError
                                font.pixelSize: 12
                                color: "#c0392b"
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            Text { text: "商品分类 *"; font.pixelSize: 13; color: "#40544a" }
                            ComboBox {
                                id: categoryCombo
                                Layout.fillWidth: true
                                Layout.preferredHeight: 46
                                model: page.categoryModel
                                onActivated: if (currentIndex > 0) page.categoryError = ""
                            }
                            Text {
                                visible: page.categoryError.length > 0
                                text: page.categoryError
                                font.pixelSize: 12
                                color: "#c0392b"
                            }
                        }
                    }

                    Text { text: "商品描述"; font.pixelSize: 13; color: "#40544a" }
                    TextArea {
                        id: descriptionField
                        Layout.fillWidth: true
                        Layout.preferredHeight: 140
                        placeholderText: "描述一下新旧程度、购买时间、使用情况等，让买家更放心。"
                        wrapMode: TextArea.Wrap
                    }

                    Text { text: "商品图片"; font.pixelSize: 13; color: "#40544a" }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 18

                        Rectangle {
                            Layout.preferredWidth: 240
                            Layout.preferredHeight: 168
                            radius: 12
                            color: "#eef4ef"
                            clip: true

                            Image {
                                anchors.fill: parent
                                source: page.selectedImage
                                fillMode: Image.PreserveAspectCrop
                                asynchronous: true
                                visible: status === Image.Ready
                            }

                            Text {
                                anchors.centerIn: parent
                                width: parent.width - 30
                                text: page.selectedImage.length > 0 ? "" : "未选择图片"
                                font.pixelSize: 14
                                color: "#9bb1a3"
                                horizontalAlignment: Text.AlignHCenter
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            Text {
                                Layout.fillWidth: true
                                text: "可上传 jpg / png / bmp / webp 图片。C++ 模块会自动将图片压缩至原图 50% 以下，减少存储占用。"
                                font.pixelSize: 12
                                color: "#7b8c83"
                                wrapMode: Text.WordWrap
                            }
                            RowLayout {
                                spacing: 10
                                Button {
                                    text: "选择图片"
                                    onClicked: imageDialog.open()
                                }
                                Button {
                                    text: "移除"
                                    flat: true
                                    enabled: page.selectedImage.length > 0
                                    onClicked: page.selectedImage = ""
                                }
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
                        spacing: 12
                        Text {
                            Layout.fillWidth: true
                            text: "提交后商品状态为“待审核”，管理员审核通过后才会出现在首页。"
                            font.pixelSize: 12
                            color: "#7b8c83"
                            wrapMode: Text.WordWrap
                        }
                        Button {
                            text: "重置"
                            flat: true
                            onClicked: page.resetForm()
                        }
                        Button {
                            text: "提交审核"
                            highlighted: true
                            Layout.preferredWidth: 130
                            Layout.preferredHeight: 42
                            onClicked: page.submitForm()
                        }
                    }
                }
            }
        }
    }

    FileDialog {
        id: imageDialog
        title: "选择商品图片"
        nameFilters: ["图片文件 (*.png *.jpg *.jpeg *.bmp *.webp)"]
        onAccepted: page.selectedImage = selectedFile
    }

    Dialog {
        id: confirmDialog
        title: "确认发布"
        width: 480
        modal: true
        anchors.centerIn: Overlay.overlay
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: page.doPublish()

        contentItem: ColumnLayout {
            spacing: 8
            Text {
                text: "确定提交以下商品进行审核吗？"
                font.pixelSize: 14
                color: "#40544a"
            }
            Text {
                Layout.fillWidth: true
                text: titleField.text + "  ·  ￥" + priceField.text
                      + "  ·  " + (categoryCombo.currentIndex > 0
                                    ? backend.categories[categoryCombo.currentIndex - 1] : "")
                font.pixelSize: 13
                color: "#7b8c83"
                wrapMode: Text.WordWrap
            }
        }
    }
}
