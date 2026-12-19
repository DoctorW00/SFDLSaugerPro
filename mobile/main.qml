import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Basic
import QtQuick.Layouts

ApplicationWindow {
    id: root
    visible: true
    width: 420
    height: 720
    title: "SFDLSauger Pro (Mobile)"

    header: ToolBar {
        RowLayout {
            anchors.fill: parent
            anchors.rightMargin: 12
            spacing: 8

            ToolButton {
                text: "☰"
                onClicked: drawer.open()
            }

            Image {
                source: "qrc:/gfx/icon.png"
                Layout.preferredWidth: 26
                Layout.preferredHeight: 26
                fillMode: Image.PreserveAspectFit
                mipmap: true
            }

            Label {
                text: "SFDLSauger Pro"
                font.bold: true
                elide: Label.ElideRight
            }

            Label {
                text: root.currentTitle ? "• " + root.currentTitle : ""
                opacity: 0.7
                elide: Label.ElideRight
                Layout.fillWidth: true
            }
        }
    }

    property string currentTitle: stack.currentItem ? stack.currentItem.objectName : ""

    Drawer {
        id: drawer
        width: Math.min(0.7 * root.width, 300)
        height: root.height

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 8

            RowLayout {
                Layout.fillWidth: true
                Layout.bottomMargin: 8
                spacing: 12

                Image {
                    source: "qrc:/gfx/icon.png"
                    Layout.preferredWidth: 48
                    Layout.preferredHeight: 48
                    fillMode: Image.PreserveAspectFit
                    mipmap: true
                }

                ColumnLayout {
                    spacing: 2
                    Label {
                        text: "SFDLSauger Pro"
                        font.bold: true
                        font.pixelSize: 16
                    }
                    Label {
                        text: "v1.6.5"
                        opacity: 0.6
                        font.pixelSize: 12
                    }
                }
            }

            MenuSeparator { Layout.fillWidth: true }

            ToolButton {
                text: "Downloads"
                Layout.fillWidth: true
                onClicked: { stack.goTo("Downloads"); drawer.close() }
            }
            ToolButton {
                text: "Settings"
                Layout.fillWidth: true
                onClicked: { stack.goTo("Settings"); drawer.close() }
            }

            Item { Layout.fillHeight: true }

            MenuSeparator { Layout.fillWidth: true }

            ToolButton {
                text: "About"
                Layout.fillWidth: true
                onClicked: { stack.goTo("About"); drawer.close() }
            }
        }
    }

    StackView {
        id: stack
        anchors.fill: parent
        initialItem: "qrc:/pages/DownloadsPage.qml"

        readonly property var pageUrls: {
            "Downloads": "qrc:/pages/DownloadsPage.qml",
            "About": "qrc:/pages/AboutPage.qml",
            "Settings": "qrc:/pages/SettingsPage.qml"
        }

        function goTo(objectName) {
            for (var i = 0; i < depth; ++i) {
                var item = get(i);
                if (item && item.objectName === objectName) {
                    while (depth > i + 1) pop();
                    return;
                }
            }
            push(pageUrls[objectName]); // first time: create it
        }

        onCurrentItemChanged: {
            if (currentItem && currentItem.objectName !== "")
                root.currentTitle = currentItem.objectName
        }
    }

    Rectangle {
        id: logOverlay
        color: "#141414"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: logExpanded ? parent.height * 0.65 : 140
        property bool logExpanded: false
        Behavior on height { NumberAnimation { duration: 150 } }

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            Rectangle {
                Layout.fillWidth: true
                height: 26
                color: "#222222"

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    Label {
                        text: "Log (" + (logOverlay.logExpanded ? "▼" : "▲") + ")"
                        color: "#aaaaaa"
                        font.pixelSize: 11
                        Layout.fillWidth: true
                    }
                    Label {
                        text: "Tippen zum Vergrößern"
                        color: "#777777"
                        font.pixelSize: 10
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: logOverlay.logExpanded = !logOverlay.logExpanded
                }
            }

            ScrollView {
                id: logScroll
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true

                TextArea {
                    id: logView
                    readOnly: true
                    textFormat: TextEdit.RichText // Ermöglicht wechselnde Farben pro Log-Eintrag
                    wrapMode: TextArea.Wrap
                    color: "#e0e0e0"
                    font.pixelSize: 11
                    background: null
                    padding: 6

                    property string logBuffer: ""
                    property bool altColor: false

                    Timer {
                        interval: 300
                        running: true
                        repeat: true
                        onTriggered: {
                            if (logView.logBuffer.length > 0) {
                                if (logView.length > 15000) {
                                    logView.remove(0, 5000);
                                }
                                logView.append(logView.logBuffer);
                                logView.logBuffer = "";
                                logView.cursorPosition = logView.length;
                            }
                        }
                    }

                    Connections {
                        target: backend
                        function onLogText(text) {
                            var cleanText = text.replace(/[\r\n]+$/, "");
                            if (cleanText.length > 0) {
                                var escaped = cleanText.replace(/&/g, "&amp;")
                                                       .replace(/</g, "&lt;")
                                                       .replace(/>/g, "&gt;");

                                var textColor = logView.altColor ? "#a8c7fa" : "#e6e6e6";
                                logView.altColor = !logView.altColor;

                                var formatted = escaped.replace(/^(\[[^\]]+\])/, "<font color='#777777'>$1</font>");

                                var line = "<font color='" + textColor + "'>" + formatted + "</font>";
                                logView.logBuffer += (logView.logBuffer.length > 0 ? "<br/>" : "") + line;
                            }
                        }
                    }
                }
            }
        }
    }
}