pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Templates as T

import Metronom

Dialog {
    id: control

    required property Metronome metronome

    padding: 0
    topPadding: 6
    bottomPadding: 16

    modal: true
    focus: true

    title: qsTr("Rhythm")

    header: Label {
        text: control.title

        font.bold: true
        font.pixelSize: 18
        padding: 16

        elide: Label.ElideRight
        verticalAlignment: Label.AlignVCenter
    }

    // Scrolls when the dialog is capped to a short window (landscape on phones).
    contentItem: ScrollView {
        id: scrollView

        contentWidth: availableWidth

        ColumnLayout {
            width: scrollView.availableWidth
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 16

                visible: control.metronome.groupings.length > 1

                Label {
                    Layout.fillWidth: true

                    text: qsTr("Grouping")
                }

                ComboBox {
                    Layout.preferredWidth: 180

                    model: control.metronome.groupings
                    currentIndex: control.metronome.groupings.indexOf(control.metronome.grouping)

                    onActivated: index => control.metronome.grouping = control.metronome.groupings[index]
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 16

                visible: control.metronome.subdivisionPattern.length > (control.metronome.beatPattern ? 1 : 0)
                spacing: 6

                Label {
                    text: qsTr("Subdivisions")
                }

                RowLayout {
                    Layout.fillWidth: true

                    spacing: 4

                    Repeater {
                        model: control.metronome.subdivisionPattern

                        Button {
                            id: subdivisionButton

                            required property bool modelData
                            required property int index

                            Layout.fillWidth: true
                            Layout.preferredWidth: 1

                            // The first tick of a beat follows the beat's accent.
                            enabled: subdivisionButton.index > 0 || !control.metronome.beatPattern
                            text: subdivisionButton.index + 1
                            flat: true
                            highlighted: subdivisionButton.modelData
                            font.bold: subdivisionButton.modelData

                            onClicked: control.metronome.toggleSubdivision(subdivisionButton.index)
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 16

                enabled: control.metronome.swingAvailable

                Label {
                    text: qsTr("Swing")
                }

                Slider {
                    Layout.fillWidth: true

                    from: 50
                    to: 75
                    stepSize: 1
                    value: control.metronome.swing

                    onMoved: control.metronome.swing = value
                }

                Label {
                    Layout.minimumWidth: 70

                    text: control.metronome.swing === 50 ? qsTr("Straight") : control.metronome.swing + "%"
                    horizontalAlignment: Text.AlignRight
                    font.bold: true
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 16

                Label {
                    Layout.fillWidth: true

                    text: qsTr("Polyrhythm")
                }

                SpinBox {
                    from: 0
                    to: control.metronome.maxPolyrhythm
                    value: control.metronome.polyrhythm

                    textFromValue: value => value === 0 ? qsTr("Off") : value + ":" + control.metronome.beatsPerMeasure

                    onValueModified: control.metronome.polyrhythm = value
                }
            }

            SwitchDelegate {
                Layout.fillWidth: true

                text: qsTr("Count-in bar")

                checked: control.metronome.countIn
                onToggled: control.metronome.countIn = checked
            }

            SwitchDelegate {
                Layout.fillWidth: true

                text: qsTr("Silent bars")

                checked: control.metronome.gapTrainer
                onToggled: control.metronome.gapTrainer = checked
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 32
                Layout.rightMargin: 16

                visible: control.metronome.gapTrainer

                Label {
                    Layout.fillWidth: true

                    text: qsTr("Play")
                    opacity: 0.6
                }

                SpinBox {
                    from: 1
                    to: control.metronome.maxBars
                    value: control.metronome.playBars

                    onValueModified: control.metronome.playBars = value
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 32
                Layout.rightMargin: 16

                visible: control.metronome.gapTrainer

                Label {
                    Layout.fillWidth: true

                    text: qsTr("Silent")
                    opacity: 0.6
                }

                SpinBox {
                    from: 1
                    to: control.metronome.maxBars
                    value: control.metronome.muteBars

                    onValueModified: control.metronome.muteBars = value
                }
            }

            Label {
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 16

                text: qsTr("Tap a beat in the bar to change its accent: strong, normal or muted.")
                wrapMode: Text.WordWrap
                opacity: 0.6
            }
        }
    }

    background: DialogBackground {}

    T.Overlay.modal: BlurOverlay {}
}
