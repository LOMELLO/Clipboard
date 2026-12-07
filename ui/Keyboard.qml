import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts

// Remote keyboard (Android): what is typed here appears where the cursor is on the computer.
// The field mirrors what was typed on the computer since the last clear; RemoteKeyboard
// sends the difference after every change, including words still being composed.
Page {
    id: keyboardPage
    background: null

    readonly property string currentMode: ""
    readonly property bool hasBackend: typeof remoteKeyboard !== "undefined"
    readonly property bool ready: hasBackend && remoteKeyboard.ready
    readonly property bool isCurrent: SwipeView.isCurrentItem
    readonly property color fieldColor: Qt.rgba(palette.windowText.r, palette.windowText.g, palette.windowText.b, 0.06)
    readonly property color keyColor: Qt.rgba(palette.windowText.r, palette.windowText.g, palette.windowText.b, 0.08)
    readonly property color keyDownColor: Qt.rgba(palette.windowText.r, palette.windowText.g, palette.windowText.b, 0.18)

    function resetMode() {}

    // The text with the word the keyboard app is still composing (shown underlined)
    function composedText() {
        const preedit = input.preeditText
        if (preedit.length === 0) return input.text
        const position = input.cursorPosition
        return input.text.slice(0, position) + preedit + input.text.slice(position)
    }

    function sync() {
        if (hasBackend) remoteKeyboard.setText(composedText())
    }

    // Starts over without deleting anything on the computer
    function clearField() {
        sync()
        if (hasBackend) remoteKeyboard.resetText("")
        input.clear()
    }

    function pressKey(key) {
        if (!hasBackend) return
        if (key === "backspace" && input.length > 0) {
            // Deleting in the field keeps it in step with the computer
            const end = input.cursorPosition
            if (end === 0) return
            let start = end - 1
            const code = input.text.charCodeAt(start)
            if (start > 0 && code >= 0xDC00 && code <= 0xDFFF) start -= 1
            input.remove(start, end)
            return
        }
        // Other keys move the cursor on the computer away from the end of the typed text,
        // so the field starts over.
        clearField()
        remoteKeyboard.pressKey(key)
    }

    onIsCurrentChanged: {
        if (isCurrent) {
            focusTimer.restart()
        } else {
            focusTimer.stop()
            input.focus = false
        }
    }

    // Opens the keyboard once the page has slid in
    Timer {
        id: focusTimer
        interval: 250
        onTriggered: {
            input.forceActiveFocus()
            Qt.inputMethod.show()
        }
    }

    component KeyButton: AbstractButton {
        id: keyButton
        property string label
        property string iconSource
        property string key
        property bool repeats: false

        // All keys get the same width, whatever their label
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        implicitHeight: 44
        // Keeps the focus, and with it the keyboard, in the input field
        focusPolicy: Qt.NoFocus
        autoRepeat: repeats
        enabled: keyboardPage.ready

        background: Rectangle {
            radius: 12
            color: keyButton.down ? keyboardPage.keyDownColor : keyboardPage.keyColor
        }
        contentItem: Item {
            opacity: keyButton.enabled ? 1 : 0.35

            Text {
                anchors.fill: parent
                visible: keyButton.iconSource.length === 0
                text: keyButton.label
                color: palette.windowText
                font.pixelSize: 16
                font.weight: Font.Medium
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }

            // Android fonts lack ⌫ and ↵: those keys use icons
            IconImage {
                anchors.centerIn: parent
                visible: keyButton.iconSource.length > 0
                source: keyButton.iconSource
                sourceSize.width: 22
                sourceSize.height: 22
                color: palette.windowText
            }
        }
        onClicked: keyboardPage.pressKey(keyButton.key)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        // Room for the bottom navigation, which hides while the keyboard is open
        anchors.bottomMargin: Qt.inputMethod.visible ? 8 : 82
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 10

            Label {
                Layout.fillWidth: true
                text: "Keyboard"
                color: palette.windowText
                font.pixelSize: 24
                font.weight: Font.DemiBold
                elide: Label.ElideRight
            }

            ToolButton {
                text: "Clear"
                focusPolicy: Qt.NoFocus
                enabled: input.length > 0 || input.preeditText.length > 0
                onClicked: keyboardPage.clearField()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 10
            Layout.rightMargin: 10
            spacing: 8

            Rectangle {
                Layout.alignment: Qt.AlignTop
                Layout.topMargin: 5
                Layout.preferredWidth: 8
                Layout.preferredHeight: 8
                radius: 4
                color: keyboardPage.ready ? "#2EA043" : palette.placeholderText
            }

            Label {
                Layout.fillWidth: true
                text: keyboardPage.hasBackend ? remoteKeyboard.status : ""
                color: palette.windowText
                font.pixelSize: 13
                wrapMode: Text.WordWrap
            }
        }

        Label {
            Layout.fillWidth: true
            Layout.leftMargin: 10
            Layout.rightMargin: 10
            visible: !Qt.inputMethod.visible
            text: "Place the cursor where you want to type on the computer. "
                  + "On the computer, turn on Settings → Devices → Typing from phone."
            color: palette.placeholderText
            font.pixelSize: 12
            wrapMode: Text.WordWrap
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 16
            color: keyboardPage.fieldColor

            ScrollView {
                anchors.fill: parent
                anchors.margins: 4

                TextArea {
                    id: input
                    background: null
                    wrapMode: TextEdit.Wrap
                    font.pixelSize: 17
                    color: palette.windowText
                    placeholderText: "Type here"
                    placeholderTextColor: palette.placeholderText

                    // Both change together when a word is committed: send once, afterwards.
                    onTextChanged: Qt.callLater(keyboardPage.sync)
                    onPreeditTextChanged: Qt.callLater(keyboardPage.sync)

                    // Backspace in an empty field still deletes on the computer
                    Keys.onPressed: (event) => {
                        if (event.key === Qt.Key_Backspace && input.length === 0 && input.preeditText.length === 0) {
                            if (keyboardPage.hasBackend) remoteKeyboard.pressKey("backspace")
                            event.accepted = true
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            Repeater {
                model: [
                    { label: "Esc", key: "escape", repeats: false },
                    { label: "Tab", key: "tab", repeats: false },
                    { label: "←", key: "left", repeats: true },
                    { label: "↑", key: "up", repeats: true },
                    { label: "↓", key: "down", repeats: true },
                    { label: "→", key: "right", repeats: true },
                    { label: "", icon: "qrc:/ui/assets/backspace.svg", key: "backspace", repeats: true },
                    { label: "", icon: "qrc:/ui/assets/enter.svg", key: "enter", repeats: false }
                ]

                delegate: KeyButton {
                    required property var modelData
                    label: modelData.label
                    iconSource: modelData.icon || ""
                    key: modelData.key
                    repeats: modelData.repeats
                }
            }
        }
    }
}
