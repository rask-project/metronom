import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

ColumnLayout {
    id: root

    required property Metronome metronome

    signal timeSignatureClicked
    signal rhythmClicked

    spacing: 8

    RowLayout {
        Layout.alignment: Qt.AlignHCenter

        spacing: 8

        Button {
            height: 48
            icon.name: root.metronome.running ? "pause" : "play"
            flat: true
            highlighted: true

            onClicked: root.metronome.toggle()
        }

        Button {
            Accessible.name: qsTr("Time signature")

            text: root.metronome.numerator + "/" + root.metronome.denominator
            flat: true
            font.pixelSize: 18
            font.bold: true

            onClicked: root.timeSignatureClicked()
        }

        Button {
            Accessible.name: qsTr("Rhythm")

            height: 48
            icon.name: "rhythm"
            flat: true

            ToolTip.text: qsTr("Rhythm")
            ToolTip.visible: hovered
            ToolTip.delay: 500

            onClicked: root.rhythmClicked()
        }

        Button {
            Accessible.name: qsTr("Tap tempo")

            height: 48
            icon.name: "tap"
            flat: true

            ToolTip.text: qsTr("Tap tempo")
            ToolTip.visible: hovered
            ToolTip.delay: 500

            onPressed: root.metronome.tap()
        }
    }

    // Each beat is as wide as it lasts; gaps are fractions of each cell, so long measures shrink the marks instead
    // of losing them. Tapping a beat changes its accent.
    RowLayout {
        Layout.fillWidth: true

        spacing: 0

        Repeater {
            model: root.metronome.beatsPerMeasure

            Item {
                id: beat

                required property int index
                readonly property bool active: root.metronome.running && index === root.metronome.currentBeat
                readonly property int accent: root.metronome.accents[index] ?? Metronome.Normal
                readonly property int cycle: Math.max(root.metronome.subdivisionPattern.length, 1)

                Layout.fillWidth: true
                Layout.preferredWidth: root.metronome.beatLengths[index] ?? 1
                Layout.preferredHeight: 28

                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Beat %1").arg(index + 1)

                TapHandler {
                    onTapped: root.metronome.cycleAccent(beat.index)
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: beat.width * 0.08 / (root.metronome.beatLengths[beat.index] ?? 1)
                    anchors.rightMargin: anchors.leftMargin

                    spacing: 0

                    Repeater {
                        model: root.metronome.beatSubdivisions[beat.index] ?? 1

                        Item {
                            id: subdivision

                            required property int index
                            readonly property bool sounding: index === 0 ? beat.accent !== Metronome.Muted : root.metronome.subdivisionPattern[index % beat.cycle] ?? true

                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.preferredWidth: 1

                            Rectangle {
                                anchors.centerIn: parent
                                width: (root.metronome.beatSubdivisions[beat.index] ?? 1) > 1 ? parent.width * 0.7 : parent.width
                                height: subdivision.index === 0 ? 12 : (subdivision.index % beat.cycle === 0 ? 9 : 6)

                                radius: Math.min(width, height) / 2
                                color: beat.accent === Metronome.Strong ? Theme.accent : Theme.primary
                                opacity: {
                                    if (!subdivision.sounding) {
                                        return 0.1;
                                    }
                                    return beat.active && subdivision.index <= root.metronome.currentSubdivision ? 1.0 : 0.3;
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    Label {
        Layout.alignment: Qt.AlignHCenter

        text: root.metronome.silentBar ? qsTr("Silent bar") : qsTr("Count-in")
        opacity: root.metronome.running && (root.metronome.countingIn || root.metronome.silentBar) ? 0.6 : 0.0
    }
}
