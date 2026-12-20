import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: dialog
    signal passwordReset(string studentId)
    property string step: "apply"
    property bool busy: false
    property int requestId: 0
    property bool issued: false
    property string feedback: ""
    property bool failed: false

    title: "找回密码"
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(490, Overlay.overlay.width - 40)
    closePolicy: busy || issued ? Popup.NoAutoClose : Popup.CloseOnEscape

    function openFor(id) {
        student.text = id.trim()
        step = "apply"
        open()
    }

    onClosed: {
        student.clear()
        realName.clear()
        contact.clear()
        ticket.clear()
        password.clear()
        confirmation.clear()
        feedback = ""
        issued = false
        requestId = 0
    }

    function submit() {
        if (busy)
            return
        const id = student.text.trim()
        busy = true
        let result
        if (step === "apply")
            result = backend.requestPasswordReset(id, realName.text, contact.text)
        else if (step === "query")
            result = backend.passwordResetStatus(id, ticket.text)
        else
            result = backend.resetPassword(id, ticket.text, password.text, confirmation.text)
        busy = false
        failed = !result.ok
        feedback = result.message
        if (!result.ok)
            return

        if (step === "apply") {
            issued = true
            requestId = result.id
            ticket.text = result.ticket
            step = "query"
        } else if (step === "query") {
            requestId = result.id
            if (result.status === "approved") {
                step = "reset"
                issued = false
                password.forceActiveFocus()
            } else if (result.status === "rejected") {
                issued = false
                failed = true
            }
        } else {
            step = "done"
            password.clear()
            confirmation.clear()
            ticket.clear()
        }
    }

    contentItem: ColumnLayout {
        enabled: !dialog.busy
        spacing: 10
        Text {
            Layout.fillWidth: true
            visible: dialog.step !== "done"
            text: dialog.step === "apply"
                  ? "请填写注册时的资料。管理员核实身份后，你可以凭找回凭证设置新密码。"
                  : dialog.step === "reset" ? "请设置 6–64 位新密码。重置成功后，原密码及找回凭证立即失效。"
                  : dialog.issued ? "请立即保存下方凭证，关闭后无法再次查看。请向管理员核对申请编号，不要透露凭证。申请有效期 24 小时，审核通过后请在 30 分钟内重置密码。"
                                  : "请输入申请时的学号和私密凭证。审核通过后即可设置新密码。"
            wrapMode: Text.Wrap
            font.pixelSize: 13
            color: "#4f6258"
        }
        TextField {
            id: student
            Layout.fillWidth: true
            visible: dialog.step !== "done"
            readOnly: dialog.issued || dialog.step === "reset"
            placeholderText: "学号（6–12 位数字）"
            maximumLength: 12
            inputMethodHints: Qt.ImhDigitsOnly
        }
        TextField {
            id: realName
            visible: dialog.step === "apply"
            Layout.fillWidth: true
            placeholderText: "注册时的姓名"
            maximumLength: 30
        }
        TextField {
            id: contact
            visible: dialog.step === "apply"
            Layout.fillWidth: true
            placeholderText: "注册时的联系方式（未填写请留空）"
            maximumLength: 100
        }
        Text {
            visible: dialog.requestId > 0 && dialog.step !== "done"
            text: "申请编号：#" + dialog.requestId
            color: "#173a2a"
            font.bold: true
        }
        RowLayout {
            visible: dialog.step === "query"
            Layout.fillWidth: true
            TextField {
                id: ticket
                Layout.fillWidth: true
                readOnly: dialog.issued
                selectByMouse: true
                echoMode: dialog.issued ? TextInput.Normal : TextInput.Password
                placeholderText: "找回凭证"
                font.pixelSize: 14
                maximumLength: 64
                onAccepted: dialog.submit()
            }
            Button {
                visible: dialog.issued
                text: "复制凭证"
                flat: true
                onClicked: {
                    ticket.selectAll()
                    ticket.copy()
                    dialog.failed = false
                    dialog.feedback = "已复制凭证，请妥善保存"
                }
            }
        }
        TextField {
            id: password
            visible: dialog.step === "reset"
            Layout.fillWidth: true
            echoMode: TextInput.Password
            placeholderText: "新密码"
        }
        TextField {
            id: confirmation
            visible: dialog.step === "reset"
            Layout.fillWidth: true
            echoMode: TextInput.Password
            placeholderText: "再次输入新密码"
            onAccepted: dialog.submit()
        }
        Text {
            visible: text.length > 0
            Layout.fillWidth: true
            text: dialog.feedback
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: dialog.failed ? "#c0392b" : "#2f7d5a"
        }
        Button {
            Layout.fillWidth: true
            visible: dialog.step !== "done"
            highlighted: true
            text: dialog.step === "apply" ? "提交找回申请"
                  : dialog.step === "query" ? "查询审核结果" : "确认重置密码"
            onClicked: dialog.submit()
        }
        RowLayout {
            Layout.fillWidth: true
            Button {
                visible: !dialog.issued && dialog.step !== "done"
                flat: true
                text: dialog.step === "apply" ? "已有凭证，查询进度" : "重新申请"
                onClicked: {
                    dialog.step = dialog.step === "apply" ? "query" : "apply"
                    dialog.feedback = ""
                    dialog.requestId = 0
                    ticket.clear()
                    password.clear()
                    confirmation.clear()
                }
            }
            Item { Layout.fillWidth: true }
            Button {
                text: dialog.issued ? "已保存，稍后查询" : "返回登录"
                flat: true
                onClicked: {
                    const id = student.text.trim()
                    dialog.close()
                    if (dialog.step === "done")
                        dialog.passwordReset(id)
                }
            }
        }
    }
}
