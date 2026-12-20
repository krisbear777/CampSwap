import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: page

    function syncFields() {
        nameField.text = backend.currentUser.name || ""
        contactField.text = backend.currentUser.contact || ""
    }

    Component.onCompleted: syncFields()

    Connections {
        target: backend
        function onUserChanged() {
            page.syncFields()
        }
    }

    Flickable {
        anchors.fill: parent
        clip: true
        contentWidth: width
        contentHeight: contentLayout.implicitHeight + 48

        ColumnLayout {
            id: contentLayout
            width: Math.min(1120, page.width - 48)
            x: (page.width - width) / 2
            y: 24
            spacing: 16

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4
                Text {
                    text: "个人中心"
                    font.pixelSize: 24
                    font.bold: true
                    color: "#173a2a"
                }
                Text {
                    text: "完善实名信息和联系方式，方便买卖双方线下交易。"
                    font.pixelSize: 13
                    color: "#7b8c83"
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 16

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: profileCard.implicitHeight + 56
                    radius: 16
                    color: "#ffffff"
                    border.color: "#e1eae4"

                    ColumnLayout {
                        id: profileCard
                        anchors.fill: parent
                        anchors.margins: 28
                        spacing: 12

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 16

                            Rectangle {
                                Layout.preferredWidth: 68
                                Layout.preferredHeight: 68
                                radius: 20
                                color: backend.isAdmin ? "#d9842f" : "#2f7d5a"
                                Text {
                                    anchors.centerIn: parent
                                    text: backend.isAdmin ? "管" : (backend.currentUser.name ? backend.currentUser.name.substring(0, 1) : "生")
                                    color: "#ffffff"
                                    font.pixelSize: 28
                                    font.bold: true
                                }
                            }

                            ColumnLayout {
                                spacing: 4
                                Text {
                                    text: backend.currentUser.name || ""
                                    font.pixelSize: 21
                                    font.bold: true
                                    color: "#173a2a"
                                }
                                Text {
                                    text: "学号：" + (backend.currentUser.studentId || "")
                                    font.pixelSize: 13
                                    color: "#5d7167"
                                }
                                RowLayout {
                                    spacing: 8
                                    Rectangle {
                                        implicitWidth: 74
                                        implicitHeight: 22
                                        radius: 11
                                        color: "#eaf5ee"
                                        Text {
                                            anchors.centerIn: parent
                                            text: "已实名认证"
                                            font.pixelSize: 10
                                            color: "#2f7d5a"
                                        }
                                    }
                                    Rectangle {
                                        implicitWidth: 58
                                        implicitHeight: 22
                                        radius: 11
                                        color: backend.isAdmin ? "#fdf1e3" : "#f0f6f2"
                                        Text {
                                            anchors.centerIn: parent
                                            text: backend.currentUser.roleText || ""
                                            font.pixelSize: 10
                                            color: backend.isAdmin ? "#b56b1d" : "#4d7761"
                                        }
                                    }
                                }
                            }
                            Item { Layout.fillWidth: true }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: 1
                            color: "#e8efe9"
                        }

                        Text { text: "姓名"; font.pixelSize: 12; color: "#4f6258" }
                        TextField {
                            id: nameField
                            Layout.fillWidth: true
                            Layout.preferredHeight: 44
                            placeholderText: "请输入真实姓名"
                        }

                        Text { text: "联系方式（QQ / 微信 / 手机）"; font.pixelSize: 12; color: "#4f6258" }
                        TextField {
                            id: contactField
                            Layout.fillWidth: true
                            Layout.preferredHeight: 44
                            placeholderText: "请填写，便于买家或卖家联系你"
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            Text {
                                Layout.fillWidth: true
                                text: "联系方式会展示在商品详情和订单中，请谨慎填写。"
                                font.pixelSize: 11
                                color: "#8b9a91"
                                wrapMode: Text.WordWrap
                            }
                            Button {
                                text: "保存信息"
                                highlighted: true
                                onClicked: backend.updateProfile(nameField.text, contactField.text)
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: passwordCard.implicitHeight + 56
                    radius: 16
                    color: "#ffffff"
                    border.color: "#e1eae4"

                    ColumnLayout {
                        id: passwordCard
                        anchors.fill: parent
                        anchors.margins: 28
                        spacing: 12

                        Text {
                            text: "修改密码"
                            font.pixelSize: 19
                            font.bold: true
                            color: "#173a2a"
                        }
                        Text {
                            text: "密码将以加盐哈希形式保存在本地数据库中，不会存储明文。"
                            Layout.fillWidth: true
                            font.pixelSize: 12
                            color: "#7b8c83"
                            wrapMode: Text.WordWrap
                        }

                        Text { text: "原密码"; font.pixelSize: 12; color: "#4f6258" }
                        TextField {
                            id: oldPassword
                            Layout.fillWidth: true
                            Layout.preferredHeight: 44
                            placeholderText: "请输入原密码"
                            echoMode: TextInput.Password
                        }

                        Text { text: "新密码"; font.pixelSize: 12; color: "#4f6258" }
                        TextField {
                            id: newPassword
                            Layout.fillWidth: true
                            Layout.preferredHeight: 44
                            placeholderText: "至少 6 位"
                            echoMode: TextInput.Password
                        }

                        Text { text: "确认新密码"; font.pixelSize: 12; color: "#4f6258" }
                        TextField {
                            id: confirmPassword
                            Layout.fillWidth: true
                            Layout.preferredHeight: 44
                            placeholderText: "再次输入新密码"
                            echoMode: TextInput.Password
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Item { Layout.fillWidth: true }
                            Button {
                                text: "修改密码"
                                highlighted: true
                                onClicked: {
                                    if (backend.changePassword(oldPassword.text,
                                                               newPassword.text,
                                                               confirmPassword.text)) {
                                        oldPassword.text = ""
                                        newPassword.text = ""
                                        confirmPassword.text = ""
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: rulesColumn.implicitHeight + 48
                radius: 16
                color: "#f8fbf8"
                border.color: "#e1eae4"

                ColumnLayout {
                    id: rulesColumn
                    anchors.fill: parent
                    anchors.margins: 24
                    spacing: 6
                    Text {
                        text: "校园集市交易规则"
                        font.pixelSize: 16
                        font.bold: true
                        color: "#173a2a"
                    }
                    Text {
                        Layout.fillWidth: true
                        text: "1. 平台仅限本校学生使用，注册需使用真实学号。\n"
                              + "2. 严禁发布管制刀具、违禁电器、代考代写等违规物品或服务。\n"
                              + "3. 平台仅提供信息展示与撮合，不提供在线支付，所有交易请在校内线下当面完成。\n"
                              + "4. 线下交易时请当面验货，注意人身与财产安全。"
                        font.pixelSize: 12
                        color: "#6d7e75"
                        lineHeight: 1.4
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }
    }
}
