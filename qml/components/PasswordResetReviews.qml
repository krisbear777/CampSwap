import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    spacing: 12
    Text {
        Layout.fillWidth: true
        text: "请通过注册联系方式或当面核验学生证，确认本人提交的申请编号。无需索取找回凭证。"
        wrapMode: Text.Wrap
        color: "#4f6258"
        font.pixelSize: 13
    }
    ListView {
        id: requests
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        spacing: 10
        model: backend.passwordResets
        ScrollBar.vertical: ScrollBar { }

        Text {
            anchors.centerIn: parent
            visible: requests.count === 0
            text: "暂无待审核的密码找回申请"
            color: "#6d8076"
            font.pixelSize: 16
        }

        delegate: Rectangle {
            required property var modelData
            width: requests.width
            height: row.implicitHeight + 28
            color: "#ffffff"
            radius: 12
            border.color: "#e1eae4"
            RowLayout {
                id: row
                anchors.fill: parent
                anchors.margins: 14
                spacing: 12
                ColumnLayout {
                    Layout.fillWidth: true
                    Text {
                        Layout.fillWidth: true
                        text: "申请 #" + modelData.id + "　" + modelData.name + "（" + modelData.studentId + "）"
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        font.bold: true
                        color: "#173a2a"
                    }
                    Text {
                        Layout.fillWidth: true
                        text: "注册联系方式：" + (modelData.contact || "未填写，请当面核验")
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        color: "#4f6258"
                    }
                    Text {
                        text: "申请时间：" + modelData.createdAt
                        color: "#7b8c83"
                        font.pixelSize: 12
                    }
                }
                Button {
                    text: "驳回"
                    flat: true
                    onClicked: review.openFor(modelData, false)
                }
                Button {
                    text: "通过审核"
                    highlighted: true
                    onClicked: review.openFor(modelData, true)
                }
            }
        }
    }

    Dialog {
        id: review
        property int requestId: 0
        property string studentId: ""
        property bool approve: false

        function openFor(item, allow) {
            requestId = item.id
            studentId = item.studentId
            approve = allow
            open()
        }

        title: approve ? "确认通过申请" : "确认驳回申请"
        width: 410
        anchors.centerIn: Overlay.overlay
        modal: true
        footer: DialogButtonBox {
            Button {
                text: "取消"
                flat: true
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
            Button {
                text: review.approve ? "确认通过" : "确认驳回"
                highlighted: true
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
        }
        contentItem: Text {
            text: "学号 " + review.studentId + "，申请 #" + review.requestId + "。\n"
                  + (review.approve ? "已核实是本人申请？通过后，凭证持有人可在 30 分钟内重置该账号密码。"
                                    : "确定驳回此次申请吗？学生可以重新申请。")
            wrapMode: Text.Wrap
            color: "#40544a"
        }
        onAccepted: backend.reviewPasswordReset(requestId, approve)
    }
}
