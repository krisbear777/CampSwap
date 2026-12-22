import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CampSwap

Item {
    id: page

    function doLogin() {
        loginError.text = ""
        if (loginId.text.trim().length === 0 || loginPassword.text.length === 0) {
            loginError.text = "请输入学号和密码"
            return
        }
        backend.login(loginId.text, loginPassword.text)
    }

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#e7f2ea" }
            GradientStop { position: 0.55; color: "#f7faf7" }
            GradientStop { position: 1.0; color: "#fdf6ec" }
        }
    }

    Rectangle {
        width: 360
        height: 360
        radius: 180
        color: "#2f7d5a"
        opacity: 0.07
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.leftMargin: -120
        anchors.topMargin: -100
    }

    Rectangle {
        width: 420
        height: 420
        radius: 210
        color: "#d9842f"
        opacity: 0.06
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: -140
        anchors.bottomMargin: -150
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: Math.min(72, page.width * 0.05, page.height * 0.05)
        spacing: Math.min(64, page.width * 0.04)

        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.alignment: Qt.AlignVCenter
            spacing: 18

            RowLayout {
                spacing: 14
                Rectangle {
                    Layout.preferredWidth: 56
                    Layout.preferredHeight: 56
                    radius: 16
                    color: "#2f7d5a"
                    Text {
                        anchors.centerIn: parent
                        text: "集"
                        color: "#ffffff"
                        font.pixelSize: 28
                        font.bold: true
                    }
                }
                ColumnLayout {
                    spacing: 2
                    Text {
                        text: "校园集市"
                        font.pixelSize: 32
                        font.bold: true
                        color: "#173a2a"
                    }
                    Text {
                        text: "二手校园交易系统"
                        font.pixelSize: 15
                        color: "#5d7167"
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                Layout.maximumWidth: 520
                text: "让闲置物品在校园里重新流动。实名学号认证、管理员审核、线下当面交易，安心又环保。"
                font.pixelSize: 19
                lineHeight: 1.5
                wrapMode: Text.WordWrap
                color: "#40544a"
            }

            RowLayout {
                spacing: 26
                ColumnLayout {
                    spacing: 3
                    Text { text: "实名认证"; font.pixelSize: 17; font.bold: true; color: "#2f7d5a" }
                    Text { text: "仅限本校学生"; font.pixelSize: 13; color: "#6b7d73" }
                }
                ColumnLayout {
                    spacing: 3
                    Text { text: "人工审核"; font.pixelSize: 17; font.bold: true; color: "#2f7d5a" }
                    Text { text: "维护集市秩序"; font.pixelSize: 13; color: "#6b7d73" }
                }
                ColumnLayout {
                    spacing: 3
                    Text { text: "线下交易"; font.pixelSize: 17; font.bold: true; color: "#2f7d5a" }
                    Text { text: "当面验货更放心"; font.pixelSize: 13; color: "#6b7d73" }
                }
            }
        }

        Rectangle {
            Layout.preferredWidth: 430
            Layout.maximumWidth: 430
            Layout.alignment: Qt.AlignVCenter
            implicitHeight: loginCard.implicitHeight + 2 * loginCard.anchors.margins
            radius: 20
            color: "#ffffff"
            border.color: "#dfe8e2"
            border.width: 1

            ColumnLayout {
                id: loginCard
                anchors.fill: parent
                anchors.margins: page.height < 750 ? 22 : 34
                spacing: page.height < 750 ? 9 : 14

                Text {
                    text: "账号登录"
                    font.pixelSize: 25
                    font.bold: true
                    color: "#173a2a"
                }
                Text {
                    Layout.fillWidth: true
                    text: "使用校园学号登录，开启你的闲置交易"
                    font.pixelSize: 13
                    color: "#7b8c83"
                    wrapMode: Text.WordWrap
                }

                Item { Layout.preferredHeight: 6 }

                Text { text: "学号"; font.pixelSize: 13; color: "#4f6258" }
                TextField {
                    id: loginId
                    Layout.fillWidth: true
                    Layout.preferredHeight: 46
                    placeholderText: "请输入学号或管理员账号"
                    onAccepted: doLogin()
                }

                Text { text: "密码"; font.pixelSize: 13; color: "#4f6258" }
                TextField {
                    id: loginPassword
                    Layout.fillWidth: true
                    Layout.preferredHeight: 46
                    placeholderText: "请输入密码"
                    echoMode: showPassword.checked ? TextInput.Normal : TextInput.Password
                    onAccepted: doLogin()
                }

                RowLayout {
                    Layout.fillWidth: true
                    CheckBox {
                        id: showPassword
                        text: "显示密码"
                        font.pixelSize: 12
                    }
                    Item { Layout.fillWidth: true }
                    Button {
                        text: "忘记密码？"
                        flat: true
                        font.pixelSize: 13
                        onClicked: recovery.openFor(loginId.text)
                    }
                }

                Text {
                    id: loginError
                    Layout.fillWidth: true
                    text: ""
                    color: "#c0392b"
                    font.pixelSize: 12
                    wrapMode: Text.WordWrap
                    visible: text.length > 0
                }

                Button {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 46
                    text: "登  录"
                    font.pixelSize: 16
                    highlighted: true
                    onClicked: doLogin()
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Item { Layout.fillWidth: true }
                    Text {
                        text: "还没有账号？"
                        font.pixelSize: 12
                        color: "#7b8c83"
                    }
                    Button {
                        text: "立即注册"
                        flat: true
                        font.pixelSize: 12
                        onClicked: registerDialog.open()
                    }
                    Item { Layout.fillWidth: true }
                }

                Rectangle {
                    id: connectionBar
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    Layout.preferredHeight: Math.max(46, connectionRow.implicitHeight + 16)
                    radius: 10
                    color: "#f4f8f5"
                    border.color: "#e1ebe5"
                    border.width: 1
                    clip: true

                    RowLayout {
                        id: connectionRow
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.leftMargin: 12
                        anchors.rightMargin: 8
                        spacing: 8

                        Rectangle {
                            Layout.preferredWidth: 8
                            Layout.preferredHeight: 8
                            Layout.alignment: Qt.AlignVCenter
                            radius: 4
                            color: backend.remoteMode ? "#2f7d5a" : "#c2a26b"
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.alignment: Qt.AlignVCenter
                            spacing: 1

                            Text {
                                id: modeTitle
                                Layout.fillWidth: true
                                text: backend.remoteMode ? "局域网模式" : "单机模式"
                                font.pixelSize: 12
                                font.bold: true
                                color: "#2d4a3b"
                                elide: Text.ElideRight
                            }
                            Text {
                                id: modeHint
                                Layout.fillWidth: true
                                text: backend.remoteMode
                                      ? "服务器：" + backend.serverAddress
                                      : "使用本机数据库，点击右侧切换连接方式"
                                font.pixelSize: 10
                                color: "#72837a"
                                wrapMode: Text.NoWrap
                                elide: Text.ElideMiddle
                            }
                        }

                        Button {
                            id: connectionButton
                            Layout.alignment: Qt.AlignVCenter
                            Layout.preferredHeight: 32
                            text: "连接设置"
                            flat: true
                            font.pixelSize: 12
                            padding: 8
                            onClicked: serverSettings.open()
                        }
                    }
                }
            }
        }
    }

    ServerSettingsDialog {
        id: serverSettings
    }

    PasswordRecoveryDialog {
        id: recovery
        onPasswordReset: function(studentId) {
            loginId.text = studentId
            loginPassword.clear()
            loginError.text = ""
            showPassword.checked = false
            loginPassword.forceActiveFocus()
        }
    }

    Dialog {
        id: registerDialog
        modal: true
        title: "注册校园账号"
        width: Math.min(460, page.width - 60)
        anchors.centerIn: Overlay.overlay
        closePolicy: Popup.CloseOnEscape
        standardButtons: Dialog.NoButton

        function submit() {
            if (backend.registerUser(regId.text,
                                     regName.text,
                                     regPassword.text,
                                     regConfirm.text,
                                     regContact.text)) {
                loginId.text = regId.text.trim()
                regId.text = ""
                regName.text = ""
                regPassword.text = ""
                regConfirm.text = ""
                regContact.text = ""
                close()
            }
        }

        contentItem: ColumnLayout {
            implicitWidth: 380
            spacing: 10

            Text {
                Layout.fillWidth: true
                text: "学号将作为登录账号，请如实填写。注册后即可发布和购买闲置物品。"
                font.pixelSize: 12
                color: "#6d7e75"
                wrapMode: Text.WordWrap
            }

            Text { text: "学号 *"; font.pixelSize: 12; color: "#4f6258" }
            TextField {
                id: regId
                Layout.fillWidth: true
                placeholderText: "6-12 位数字学号"
                inputMethodHints: Qt.ImhDigitsOnly
            }

            Text { text: "姓名 *"; font.pixelSize: 12; color: "#4f6258" }
            TextField {
                id: regName
                Layout.fillWidth: true
                placeholderText: "请输入真实姓名"
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Text { text: "密码 *"; font.pixelSize: 12; color: "#4f6258" }
                    TextField {
                        id: regPassword
                        Layout.fillWidth: true
                        placeholderText: "至少 6 位"
                        echoMode: TextInput.Password
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Text { text: "确认密码 *"; font.pixelSize: 12; color: "#4f6258" }
                    TextField {
                        id: regConfirm
                        Layout.fillWidth: true
                        placeholderText: "再次输入"
                        echoMode: TextInput.Password
                    }
                }
            }

            Text { text: "联系方式（QQ / 微信 / 手机）"; font.pixelSize: 12; color: "#4f6258" }
            TextField {
                id: regContact
                Layout.fillWidth: true
                placeholderText: "用于买卖双方线下联系"
            }
        }

        footer: RowLayout {
            spacing: 8
            Item { Layout.fillWidth: true }
            Button {
                text: "取消"
                flat: true
                onClicked: registerDialog.close()
            }
            Button {
                text: "注册"
                highlighted: true
                onClicked: registerDialog.submit()
            }
        }
    }
}
