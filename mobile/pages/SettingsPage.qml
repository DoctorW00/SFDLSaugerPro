import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts

Page {
    id: settingsPage
    objectName: "Settings"

    // Hilfskomponente für einheitliche dunkle Karten-Boxen
    component SettingsCard: GroupBox {
        Layout.fillWidth: true
        Layout.leftMargin: 10
        Layout.rightMargin: 10
        padding: 12

        label: Label {
            text: parent.title
            color: "#ffffff"
            font.bold: true
            font.pixelSize: 14
            leftPadding: 4
            bottomPadding: 6
        }

        background: Rectangle {
            y: parent.topPadding - parent.bottomPadding
            width: parent.width
            height: parent.height - parent.topPadding + parent.bottomPadding
            color: "#242424"
            border.color: "#3a3a3a"
            border.width: 1
            radius: 8
        }
    }

    // Hilfskomponente für touch-freundliche Schalter über die volle Breite
    component SettingsSwitch: Switch {
        Layout.fillWidth: true
        contentItem: Text {
            text: parent.text
            color: "#e6e6e6"
            font.pixelSize: 13
            verticalAlignment: Text.AlignVCenter
            leftPadding: parent.indicator.width + parent.spacing
            elide: Text.ElideRight
        }
    }

    // Nativer Ordner-Dialog (Desktop, Android, iOS)
    FolderDialog {
        id: folderDialog
        property string targetField: "download" // "download" oder "watch"
        onAccepted: {
            var local = downloadPath.urlToLocalPath(selectedFolder);
            if (targetField === "download") {
                settings.downloadPath = local;
            } else if (targetField === "watch") {
                settings.filewatcherPath = local;
            }
        }
    }

    ScrollView {
        anchors.fill: parent
        anchors.bottomMargin: 148 // Hält den Inhalt sauber über dem Log-Overlay!
        clip: true
        contentWidth: availableWidth // Verhindert horizontales Scrollen & nutzt 100% Breite

        ColumnLayout {
            width: parent.width
            spacing: 12

            Item { height: 2 } // Kleiner Abstand oben zur ToolBar

            // 1. DOWNLOAD
            SettingsCard {
                title: "Download"

                ColumnLayout {
                    width: parent.width
                    spacing: 10

                    Label {
                        text: "Download-Ordner"
                        color: "#aaaaaa"
                        font.pixelSize: 12
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        TextField {
                            id: dlPathField
                            Layout.fillWidth: true
                            placeholderText: "Download-Pfad wählen..."
                            text: settings.downloadPath
                            color: "#ffffff"
                            background: Rectangle {
                                color: "#1a1a1a"
                                border.color: dlPathField.activeFocus ? "#4caf50" : "#444444"
                                radius: 4
                            }
                            onEditingFinished: settings.downloadPath = text
                        }

                        Button {
                            text: "Ordner..."
                            onClicked: {
                                folderDialog.targetField = "download";
                                folderDialog.open();
                            }
                            background: Rectangle {
                                implicitWidth: 76
                                implicitHeight: 34
                                radius: 4
                                color: parent.down ? "#2b2b2b" : "#3a3a3a"
                                border.color: "#555555"
                            }
                            contentItem: Text {
                                text: parent.text
                                color: "#ffffff"
                                font.bold: true
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Label {
                            text: "Max. gleichzeitige Downloads"
                            color: "#e6e6e6"
                            font.pixelSize: 13
                            Layout.fillWidth: true
                        }

                        SpinBox {
                            from: 1
                            to: 10
                            value: settings.maxDownloads
                            onValueModified: settings.maxDownloads = value
                        }
                    }

                    SettingsSwitch {
                        text: "Flache Ordnerstruktur (Flat Downloads)"
                        checked: settings.flatDownloads
                        onToggled: settings.flatDownloads = checked
                    }
                }
            }

            // 2. VERIFICATION
            SettingsCard {
                title: "Verification"

                ColumnLayout {
                    width: parent.width
                    spacing: 6

                    SettingsSwitch {
                        text: "CRC32-Prüfung nach Download"
                        checked: settings.crc32Check
                        onToggled: settings.crc32Check = checked
                    }

                    SettingsSwitch {
                        text: "SFV-Prüfung durchführen"
                        checked: settings.sfvCheck
                        onToggled: settings.sfvCheck = checked
                    }
                }
            }

            // 3. UNRAR (nur internes UnRAR, ohne unrarPath)
            SettingsCard {
                title: "UnRAR (Intern)"

                ColumnLayout {
                    width: parent.width
                    spacing: 6

                    SettingsSwitch {
                        text: "Archive automatisch entpacken"
                        checked: settings.unrarAutoExtract
                        onToggled: settings.unrarAutoExtract = checked
                    }

                    SettingsSwitch {
                        text: "RAR-Dateien nach Entpacken löschen"
                        checked: settings.unrarAutoDelete
                        onToggled: settings.unrarAutoDelete = checked
                    }
                }
            }

            // 4. MISC
            SettingsCard {
                title: "Sonstiges"

                ColumnLayout {
                    width: parent.width
                    spacing: 10

                    SettingsSwitch {
                        text: "Downloads automatisch starten"
                        checked: settings.autoDownloads
                        onToggled: settings.autoDownloads = checked
                    }
                }
            }

            Item { height: 12 } // Luft nach unten beim Scrollen
        }
    }
}
