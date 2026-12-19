import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Basic
import QtQuick.Layouts

Page {
    objectName: "About"

    ColumnLayout {
        anchors.centerIn: parent
        spacing: 12

        Image {
            source: "qrc:/gfx/icon.png"
            Layout.preferredWidth: 96
            Layout.preferredHeight: 96
            Layout.alignment: Qt.AlignHCenter
            fillMode: Image.PreserveAspectFit
            mipmap: true
        }

        Label { text: "SFDLSauger Pro (Mobile)"; font.pixelSize: 24; font.bold: true; Layout.alignment: Qt.AlignHCenter }
        Label { text: "Version " + Qt.application.version; opacity: 0.7 }
        Label { text: "GrafSauger"; opacity: 0.5 }
    }
}