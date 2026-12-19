import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts

Page {
    id: page
    objectName: "Downloads"

    readonly property int designWidth: 600

    property var tabList: []
    property var currentModel: null
    property string selectedTab: ""
    property bool isTabRunning: false
    property bool isTabCompleted: false
    readonly property bool isEffectivelyRunning: isTabRunning && !isTabCompleted

    function refresh() {
        tabList = backend.tabIds();
        if (tabList.length === 0) {
            currentModel = null;
            selectedTab = "";
            isTabRunning = false;
            isTabCompleted = false;
            return;
        }
        var idx = tabList.indexOf(selectedTab);
        if (idx < 0) idx = tabList.length - 1; // newest tab
        selectedTab = tabList[idx];
        tabCombo.currentIndex = idx;
        currentModel = backend.modelForTab(selectedTab);

        isTabRunning = backend.isTabRunning(selectedTab);
        isTabCompleted = backend.isTabCompleted(selectedTab);
    }

    Connections {
        target: backend
        function onTabChanged() { page.refresh(); }
    }

    onVisibleChanged: if (visible) page.refresh();

    function fmtBytes(b) {
        b = Number(b) || 0;
        if (b >= 1073741824) return (b / 1073741824).toFixed(2) + " GB";
        if (b >= 1048576) return (b / 1048576).toFixed(2) + " MB";
        if (b >= 1024) return (b / 1024).toFixed(1) + " KB";
        return b + " B";
    }

    function fmtDuration(ms) {
        var s = Math.max(0, Math.floor(Number(ms) / 1000));
        var h = Math.floor(s / 3600), m = Math.floor((s % 3600) / 60), sec = s % 60;
        return h + ":" + (m < 10 ? "0" : "") + m + ":" + (sec < 10 ? "0" : "") + sec;
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8
		anchors.bottomMargin: 148
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Button {
                id: loadBtn
                text: "Load .sfdl"
                onClicked: fileDialog.open()

                background: Rectangle {
                    implicitWidth: 110
                    implicitHeight: 36
                    radius: 6
                    color: loadBtn.down ? "#2b2b2b" : "#3a3a3a"
                    border.color: "#555555"
                    border.width: 1
                }

                contentItem: Text {
                    text: loadBtn.text
                    color: "#ffffff"
                    font.bold: true
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }

            Button {
                id: startStopBtn
                enabled: page.selectedTab !== "" && !page.isTabCompleted
                text: page.isEffectivelyRunning ? "Stop" : "Start"
                opacity: enabled ? 1.0 : 0.45

                background: Rectangle {
                    implicitWidth: 96
                    implicitHeight: 36
                    radius: 6
                    color: !startStopBtn.enabled ? "#444444"
                         : (startStopBtn.down ? (page.isEffectivelyRunning ? "#6d1b1b" : "#1b5e20")
                                              : (page.isEffectivelyRunning ? "#8e2424" : "#2e7d32"))
                }

                contentItem: RowLayout {
                    spacing: 6
                    Item { Layout.fillWidth: true }

                    Canvas {
                        id: iconCanvas
                        Layout.preferredWidth: 12
                        Layout.preferredHeight: 12
                        property bool running: page.isEffectivelyRunning
                        property color iconColor: startStopBtn.enabled ? "#ffffff" : "#999999"

                        onRunningChanged: requestPaint()
                        onIconColorChanged: requestPaint()

                        onPaint: {
                            var ctx = getContext("2d");
                            ctx.clearRect(0, 0, width, height);
                            ctx.fillStyle = iconColor;
                            if (running) {
                                ctx.fillRect(1, 1, width - 2, height - 2);
                            } else {
                                ctx.beginPath();
                                ctx.moveTo(2, 1);
                                ctx.lineTo(width - 1, height / 2);
                                ctx.lineTo(2, height - 1);
                                ctx.closePath();
                                ctx.fill();
                            }
                        }
                    }

                    Text {
                        text: startStopBtn.text
                        color: startStopBtn.enabled ? "#ffffff" : "#999999"
                        font.bold: true
                    }

                    Item { Layout.fillWidth: true }
                }

                onClicked: {
                    if (page.isEffectivelyRunning) {
                        backend.stopTab(page.selectedTab)
                    } else {
                        backend.startTab(page.selectedTab)
                    }
                    page.refresh()
                }
            }
        }

        ComboBox {
            id: tabCombo
            Layout.fillWidth: true
            model: page.tabList
            onActivated: { page.selectedTab = currentText; page.refresh(); }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: page.currentModel
            spacing: 1
            ScrollBar.vertical: ScrollBar {}

            delegate: Rectangle {
                id: rowDelegate
                required property int index
                required property string fileName
                required property var sizeBytes
                required property var bytesRead
                required property int progress
                required property string statusMsg
                required property int statusId
                required property var timeStart
                required property var timeLast
                required property bool isChecked

                readonly property bool canToggle: !page.isTabCompleted
                                                  && rowDelegate.statusId !== 1
                                                  && rowDelegate.statusId !== 10

                width: ListView.view.width
                height: 32
                color: rowDelegate.index % 2 === 0 ? "#2a2a2a" : "#242424"

                property bool hasError: rowDelegate.statusId === 2 || rowDelegate.statusId === 3

                Rectangle {
                    visible: rowDelegate.hasError || rowDelegate.progress > 0
                    width: rowDelegate.hasError ? parent.width : parent.width * (rowDelegate.progress / 100)
                    height: parent.height
                    color: rowDelegate.hasError ? "#7a1010" : "#1b5e20"
                    z: 1
                }

                MouseArea {
                    anchors.fill: parent
                    enabled: rowDelegate.canToggle
                    onClicked: {
                        var m = list.model;
                        var idx = m.index(rowDelegate.index, 0);
                        var cur = m.data(idx, Qt.CheckStateRole);
                        m.setData(idx, cur === Qt.Checked ? Qt.Unchecked : Qt.Checked, Qt.CheckStateRole);
                        page.refresh();
                    }
                }

                RowLayout {
                    id: rowLayout
                    anchors.fill: parent
                    anchors.leftMargin: 6
                    anchors.rightMargin: 6
                    spacing: 10
                    z: 2

                    opacity: (rowDelegate.isChecked || rowDelegate.statusId === 10) ? 1.0 : 0.4

                    Text {
                        id: fileNameText
                        text: rowDelegate.fileName
                        color: (rowDelegate.isChecked || rowDelegate.statusId === 10) ? "#e6e6e6" : "#888888"
                        font.strikeout: !rowDelegate.isChecked && rowDelegate.statusId !== 10
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                        Layout.minimumWidth: 50
                        horizontalAlignment: Text.AlignLeft
                    }

                    Text {
                        text: page.fmtBytes(rowDelegate.bytesRead) + " / " + page.fmtBytes(rowDelegate.sizeBytes)
                        color: "#aaaaaa"
                        Layout.fillWidth: false
                        Layout.preferredWidth: 100
                        horizontalAlignment: Text.AlignRight
                    }

                    Text {
                        text: (rowDelegate.isChecked || rowDelegate.statusId === 10) ? rowDelegate.statusMsg : "Überspr."
                        color: (rowDelegate.isChecked || rowDelegate.statusId === 10) ? "#cccccc" : "#888888"
                        Layout.fillWidth: false
                        Layout.preferredWidth: 62
                        elide: Text.ElideRight
                        horizontalAlignment: Text.AlignRight
                    }

                    Text {
                        text: {
                            var start = Number(rowDelegate.timeStart) || 0;
                            var last = Number(rowDelegate.timeLast) || 0;
                            var elapsed = (start > 0 && last >= start) ? (last - start) : 0;
                            var total = Number(rowDelegate.sizeBytes) || 0;
                            var loaded = Number(rowDelegate.bytesRead) || 0;
                            var remain = (elapsed > 0 && loaded > 0 && total > loaded)
                                         ? Math.round(elapsed * (total - loaded) / loaded) : 0;
                            return page.fmtDuration(elapsed) + " / " + page.fmtDuration(remain);
                        }
                        color: "#aaaaaa"
                        visible: page.width >= page.designWidth
                        Layout.fillWidth: false
                        Layout.preferredWidth: 95
                        horizontalAlignment: Text.AlignRight
                    }
                }
            }
        }
    }

    FileDialog {
        id: fileDialog
        nameFilters: ["*.sfdl", "*"]
        onAccepted: backend.loadSFDL(downloadPath.urlToLocalPath(selectedFile))
    }

    function toLocalPath(u) {
        var s = u.toString();
        return decodeURIComponent(s.replace(/^file:\/\/\/?/, ""));
    }

    function currentTab() { return tabCombo.currentText }
}