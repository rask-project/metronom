import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

// Scrolls sideways when the meter offers more note values than fit.
ListView {
    id: root

    required property Metronome metronome

    readonly property var noteValues: ({
            [Metronome.Half]: {
                iconName: "half-note",
                label: qsTr("Half")
            },
            [Metronome.DottedQuarter]: {
                iconName: "dotted-quarter-note",
                label: qsTr("Dotted Quarter")
            },
            [Metronome.Quarter]: {
                iconName: "quarter-note",
                label: qsTr("Quarter")
            },
            [Metronome.Eighth]: {
                iconName: "eighth-note",
                label: qsTr("Eighth")
            },
            [Metronome.Sixteenth]: {
                iconName: "sixteenth-note",
                label: qsTr("Sixteenth")
            },
            [Metronome.ThirtySecond]: {
                iconName: "thirty-second-note",
                label: qsTr("Thirty Second")
            },
            [Metronome.DottedEighth]: {
                iconName: "dotted-eighth-note",
                label: qsTr("Dotted Eighth")
            },
            [Metronome.Duplet]: {
                iconName: "duplet",
                label: qsTr("Duplet")
            },
            [Metronome.Triplet]: {
                iconName: "triplet",
                label: qsTr("Triplet")
            },
            [Metronome.Quartuplet]: {
                iconName: "quartuplet",
                label: qsTr("Quartuplet")
            },
            [Metronome.Quintuplet]: {
                iconName: "quintuplet",
                label: qsTr("Quintuplet")
            },
            [Metronome.Sextuplet]: {
                iconName: "sextuplet",
                label: qsTr("Sextuplet")
            }
        })
    readonly property int buttonWidth: 64

    implicitWidth: Math.min(contentWidth, 4 * buttonWidth + 3 * spacing)
    implicitHeight: 92

    orientation: ListView.Horizontal
    spacing: 4
    clip: true
    boundsBehavior: Flickable.StopAtBounds

    model: root.metronome.availableNoteValues
    currentIndex: root.metronome.availableNoteValues.indexOf(root.metronome.noteValue)
    highlightFollowsCurrentItem: false
    highlightRangeMode: ListView.ApplyRange
    preferredHighlightBegin: buttonWidth
    preferredHighlightEnd: width - buttonWidth

    delegate: NoteValueButton {
        required property int modelData

        iconName: root.noteValues[modelData].iconName
        label: root.noteValues[modelData].label
        highlighted: root.metronome.noteValue === modelData

        onClicked: root.metronome.noteValue = modelData
    }

    component NoteValueButton: Column {
        id: control

        required property string iconName
        required property string label
        required property bool highlighted

        signal clicked

        width: root.buttonWidth
        spacing: 5

        Button {
            id: noteButton

            height: 48
            icon.name: control.iconName

            anchors.horizontalCenter: parent.horizontalCenter

            flat: true
            highlighted: control.highlighted
            onClicked: control.clicked()
        }

        Label {
            id: noteLabel

            width: parent.width
            text: control.label
            color: control.highlighted ? Theme.accent : Theme.foreground

            font.weight: Font.Light
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
        }
    }
}
