import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    objectName: "aboutPage"
    allowedOrientations: Orientation.All

    // Текстовые блоки вынесены в свойства, чтобы:
    // 1) не показывались плейсхолдеры вида "#licenseText";
    // 2) было проще позже подключить переводы.
    property string appDescription: "" +
        "GroundControl — прототип наземной станции управления БПЛА.\n" +
        "Поддерживается подключение по UDP и обмен MAVLink (в разработке)."

    property string licenseText: "" +
        "BSD 3-Clause License\n\n" +
        "Copyright (c) 2026, GroundControl\n" +
        "All rights reserved.\n\n" +
        "Redistribution and use in source and binary forms, with or without\n" +
        "modification, are permitted provided that the following conditions are met:\n\n" +
        "1. Redistributions of source code must retain the above copyright notice,\n" +
        "   this list of conditions and the following disclaimer.\n" +
        "2. Redistributions in binary form must reproduce the above copyright notice,\n" +
        "   this list of conditions and the following disclaimer in the documentation\n" +
        "   and/or other materials provided with the distribution.\n" +
        "3. Neither the name of the copyright holder nor the names of its contributors\n" +
        "   may be used to endorse or promote products derived from this software\n" +
        "   without specific prior written permission.\n\n" +
        "THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS \"AS IS\"\n" +
        "AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE\n" +
        "IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE\n" +
        "ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE\n" +
        "LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR\n" +
        "CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF\n" +
        "SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS\n" +
        "INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN\n" +
        "CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)\n" +
        "ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE\n" +
        "POSSIBILITY OF SUCH DAMAGE."

    SilicaFlickable {
        objectName: "flickable"
        anchors.fill: parent
        contentHeight: layout.height + Theme.paddingLarge

        Column {
            id: layout
            objectName: "layout"
            width: parent.width

            PageHeader {
                objectName: "pageHeader"
                title: qsTr("About Application")
            }

            Label {
                objectName: "descriptionText"
                anchors { left: parent.left; right: parent.right; margins: Theme.horizontalPageMargin }
                color: palette.highlightColor
                font.pixelSize: Theme.fontSizeSmall
                textFormat: Text.PlainText
                wrapMode: Text.WordWrap
                text: appDescription
            }

            SectionHeader {
                objectName: "licenseHeader"
                text: qsTr("3-Clause BSD License")
            }

            Label {
                objectName: "licenseText"
                anchors { left: parent.left; right: parent.right; margins: Theme.horizontalPageMargin }
                color: palette.highlightColor
                font.pixelSize: Theme.fontSizeSmall
                textFormat: Text.PlainText
                wrapMode: Text.WordWrap
                text: licenseText
            }
        }
    }
}
