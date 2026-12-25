import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Controls.Material
import QtQuick.Dialogs
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1080
    height: 740
    minimumWidth: 860
    minimumHeight: 580
    visible: true
    title: "Suzune Simpletune"
    font.family: shell.systemFont ? shell.systemFontFamily : "Roboto"

    // ------------------------------------------------------------ appearance
    // Stored in the app's own QSettings file, group [appearance].
    Settings {
        id: look
        category: "appearance"
        property string theme: "dark"     // dark | light | system
        property string accent: "#8BD8A8" // a colour, or "system" for the desktop's accent
        property string visualizerStyle: "bars" // bars | line | mirror
    }
    // `suzune config theme light` and friends, on this running instance.
    Connections {
        target: shell
        function onAppearanceRequested(key, value) { look[key] = value }
    }
    Settings {
        id: hints
        category: "hints"
        property bool importHelpSeen: false // the AutoEQ "which file?" guide, until ticked off
    }
    SystemPalette { id: sysPalette; colorGroup: SystemPalette.Active }
    readonly property bool dark: look.theme === "system" ? Qt.styleHints.colorScheme !== Qt.ColorScheme.Light
                                                         : look.theme !== "light"
    readonly property color seed: look.accent === "system" ? sysPalette.highlight : look.accent
    readonly property real hue: Math.max(0, seed.hslHue) // grey seeds have hue -1

    // Material 3 style scheme from the seed's hue (tones approximated in HSL; the
    // default green reproduces the original hand-picked dark palette).
    // "xInk" = M3 "on-x" (QML reserves on* names).
    function tone(s, l) { return Qt.hsla(win.hue, s, l, 1) }
    readonly property QtObject m3: QtObject {
        readonly property color primary: win.dark ? win.tone(0.50, 0.70) : win.tone(1.0, 0.24)
        readonly property color primaryInk: win.dark ? win.tone(1.0, 0.11) : "#FFFFFF"
        readonly property color primaryContainer: win.dark ? win.tone(1.0, 0.16) : win.tone(0.75, 0.86)
        readonly property color primaryContainerInk: win.dark ? win.tone(0.75, 0.81) : win.tone(1.0, 0.10)
        readonly property color secondaryContainer: win.dark ? win.tone(0.15, 0.25) : win.tone(0.35, 0.86)
        readonly property color secondaryContainerInk: win.dark ? win.tone(0.30, 0.86) : win.tone(0.30, 0.12)
        readonly property color surface: win.dark ? win.tone(0.17, 0.07) : win.tone(0.30, 0.97)
        readonly property color surfaceContainerLow: win.dark ? win.tone(0.12, 0.10) : win.tone(0.25, 0.95)
        readonly property color surfaceContainer: win.dark ? win.tone(0.10, 0.12) : win.tone(0.20, 0.93)
        readonly property color surfaceContainerHigh: win.dark ? win.tone(0.07, 0.16) : win.tone(0.15, 0.91)
        readonly property color surfaceContainerHighest: win.dark ? win.tone(0.05, 0.20) : win.tone(0.12, 0.88)
        readonly property color surfaceInk: win.dark ? win.tone(0.10, 0.88) : win.tone(0.10, 0.10)
        readonly property color surfaceVariantInk: win.dark ? win.tone(0.08, 0.77) : win.tone(0.08, 0.28)
        readonly property color outline: win.dark ? win.tone(0.05, 0.56) : win.tone(0.05, 0.45)
        // M3 error roles (fixed red, not from the accent): destructive actions.
        readonly property color error: win.dark ? "#F2B8B5" : "#B3261E"
        readonly property color errorInk: win.dark ? "#601410" : "#FFFFFF"
        readonly property color outlineVariant: win.dark ? win.tone(0.07, 0.27) : win.tone(0.08, 0.78)
        readonly property color inverseSurface: win.dark ? win.tone(0.10, 0.88) : win.tone(0.07, 0.19)
        readonly property color inverseSurfaceInk: win.dark ? win.tone(0.07, 0.19) : win.tone(0.10, 0.93)
    }
    function alpha(c, a) { return Qt.rgba(c.r, c.g, c.b, a) }

    // The control a drag/wheel may change. Others need a click first, so a swipe
    // over the page can't nudge a value by accident. Esc lets go.
    property Item armed: null
    Shortcut { sequence: "Esc"; enabled: win.armed !== null; onActivated: win.armed = null }

    Material.theme: dark ? Material.Dark : Material.Light
    Material.background: m3.surface
    Material.primary: m3.primary
    Material.accent: m3.primary
    Material.foreground: m3.surfaceInk
    Material.containerStyle: Material.Outlined
    color: m3.surface

    function toast(msg) { snackLabel.text = msg; snack.open(); snackTimer.restart() }
    function hz(f) { return f >= 1000 ? (f / 1000).toFixed(f % 1000 ? 1 : 0) + "k" : Math.round(f) }
    function db(v) { return (v > 0 ? "+" : "") + v.toFixed(1) }
    function num(t) { return parseFloat(String(t).replace(",", ".").replace(/[^0-9.\-]/g, "")) }
    function kindIcon(k) {
        return {Bluetooth: "bluetooth", Headphones: "headphones", Headset: "headphones", USB: "usb", HDMI: "tv"}[k] ?? "speaker"
    }

    // Closing the window keeps the EQ running in the tray, like EasyEffects.
    onClosing: (close) => {
        if (shell.tray && shell.trayAvailable) { close.accepted = false; win.hide() }
        else Qt.quit()
    }

    // Audio is only captured while it can be seen: the visualizer, or the level meter
    // on the Equalizer page.
    Binding {
        target: spectrum
        property: "active"
        value: (shell.visualizer || pages.currentIndex === 0) && win.visible && win.visibility !== Window.Minimized
    }

    Shortcut { sequences: [StandardKey.Undo]; onActivated: eq.undo() }
    Shortcut { sequences: [StandardKey.Redo, "Ctrl+Shift+Z"]; onActivated: eq.redo() }

    // ------------------------------------------------------- top app bar
    header: ToolBar {
        Material.background: win.m3.surface
        Material.elevation: 0
        height: 64
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 24
            anchors.rightMargin: 16
            spacing: 12
            ColumnLayout {
                Layout.alignment: Qt.AlignVCenter
                spacing: 0
                Label { text: "Suzune Simpletune"; font.pixelSize: 22 }
                // Short tagline under the name, rotating every few seconds with a fade.
                Label {
                    id: tagline
                    readonly property var lines: [
                        // Victorian-flavoured phrases (no full stops: taglines, not sentences)
                        qsTr("Thy sound, most finely tuned"),
                        qsTr("For thine ears of discerning taste"),
                        qsTr("To each apparatus, a most agreeable voice"),
                        qsTr("Each note attended with the utmost care"),
                        qsTr("Treble most splendid, bass most profound, I daresay")
                    ]
                    property int index: 0
                    text: lines[index]
                    font.pixelSize: 12
                    color: win.m3.primary
                    SequentialAnimation {
                        id: swapTagline
                        NumberAnimation { target: tagline; property: "opacity"; to: 0; duration: 300; easing.type: Easing.InOutQuad }
                        ScriptAction { script: tagline.index = (tagline.index + 1) % tagline.lines.length }
                        NumberAnimation { target: tagline; property: "opacity"; to: 1; duration: 300; easing.type: Easing.InOutQuad }
                    }
                    Timer {
                        interval: 8000
                        repeat: true
                        running: win.visible // no point animating in the tray
                        onTriggered: swapTagline.restart()
                    }
                }
            }
            Item { Layout.fillWidth: true }
            // Current preset: plain text, not a button.
            RowLayout {
                spacing: 6
                Layout.rightMargin: 4 // line up with the content cards' right edge
                Layout.alignment: Qt.AlignVCenter
                IconImage {
                    source: "data/icons/star_fill.svg"
                    sourceSize: Qt.size(16, 16)
                    color: win.m3.primary
                    Layout.alignment: Qt.AlignVCenter
                }
                Label {
                    text: qsTr("Preset")
                    font.pixelSize: 14
                    color: win.m3.surfaceVariantInk
                    Layout.alignment: Qt.AlignVCenter
                }
                Label {
                    text: eq.preset + (eq.modified ? qsTr(" (modified)") : "")
                    font.pixelSize: 14
                    font.weight: Font.Medium
                    color: win.m3.surfaceInk
                    elide: Text.ElideRight
                    Layout.maximumWidth: 240
                    Layout.alignment: Qt.AlignVCenter
                }
            }
        }
    }

    // A click on empty space lets go of the selected slider or knob (as Esc does).
    // Controls take their own clicks first, so this only sees the ones nothing used.
    TapHandler { onTapped: win.armed = null }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // ------------------------------------------------ navigation drawer
        ColumnLayout {
            Layout.fillHeight: true
            Layout.preferredWidth: 256
            Layout.maximumWidth: 256
            Layout.minimumWidth: 256
            Layout.margins: 12
            spacing: 6

            NavItem { text: qsTr("Equalizer"); index: 0; iconName: "tune"; iconActive: "tune_fill" }
            // Material Symbols: outlined at rest, filled when active (M3 navigation).
            NavItem { text: qsTr("Presets"); index: 1; iconName: "star"; iconActive: "star_fill" }
            NavItem { text: qsTr("Apps"); index: 2; iconName: "speaker"; iconActive: "speaker_fill" }
            NavItem { text: qsTr("Settings"); index: 3; iconName: "settings"; iconActive: "settings_fill" }
            NavItem { text: qsTr("About"); index: 4; iconName: "info"; iconActive: "info_fill" }
            Item { Layout.fillHeight: true }

            // Current output (detected or pinned).
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: outCol.implicitHeight + 32
                radius: 12
                color: win.m3.surfaceContainer
                RowLayout {
                    id: outCol
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 12
                    Rectangle {
                        Layout.alignment: Qt.AlignTop
                        width: 40; height: 40; radius: 20
                        color: win.m3.secondaryContainer
                        IconImage {
                            anchors.centerIn: parent
                            source: "data/icons/" + win.kindIcon(eq.deviceKind) + ".svg"
                            sourceSize: Qt.size(22, 22)
                            color: win.m3.secondaryContainerInk
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label { text: qsTr("Output"); color: win.m3.primary; font.pixelSize: 12; font.weight: Font.Medium }
                        Label {
                            text: eq.deviceLabel || qsTr("No output found")
                            font.pixelSize: 14
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            maximumLineCount: 3
                        }
                        Label {
                            text: eq.deviceKind + (eq.output ? qsTr(" · pinned") : qsTr(" · automatic"))
                            color: win.m3.surfaceVariantInk
                            font.pixelSize: 12
                        }
                    }
                }
            }
        }

        // ---------------------------------------------------------- content
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: 12
            Layout.bottomMargin: 12 // same as the sidebar, so both bottoms line up
            Layout.rightMargin: 16
            spacing: 12

            Rectangle {
                Layout.fillWidth: true
                visible: shell.visualizer
                implicitHeight: 128
                radius: 12
                color: win.m3.surfaceContainerLow
                SpectrumView { anchors.fill: parent; anchors.margins: 12 }
            }

            // Main pane: pages scroll inside it.
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 12
                color: win.m3.surfaceContainerLow
                clip: true
                StackLayout {
                    id: pages
                    anchors.fill: parent
                    anchors.margins: 12
                    anchors.rightMargin: 4
                    currentIndex: 0
                    onCurrentIndexChanged: win.armed = null
                    EqualizerPage {}
                    PresetsPage {}
                    AppsPage {}
                    SettingsPage {}
                    AboutPage {}
                }
            }
        }
    }

    // ---------------------------------------------------------- components

    component NavItem: ItemDelegate {
        id: nav
        required property int index
        property string iconName
        property string iconActive: iconName
        readonly property bool current: pages.currentIndex === index
        Layout.fillWidth: true
        implicitHeight: 56
        leftPadding: 16
        onClicked: pages.currentIndex = index
        background: Rectangle {
            radius: 28
            color: nav.current ? win.m3.secondaryContainer
                               : nav.hovered ? win.alpha(win.m3.surfaceInk, 0.08) : "transparent"
        }
        contentItem: RowLayout {
            spacing: 12
            IconImage {
                source: "data/icons/" + (nav.current ? nav.iconActive : nav.iconName) + ".svg"
                sourceSize: Qt.size(24, 24)
                color: nav.current ? win.m3.secondaryContainerInk : win.m3.surfaceVariantInk
            }
            Label {
                text: nav.text
                Layout.fillWidth: true
                font.pixelSize: 14
                font.weight: Font.Medium
                color: nav.current ? win.m3.secondaryContainerInk : win.m3.surfaceVariantInk
            }
        }
    }

    // M3 filled card.
    component Card: Pane {
        Layout.fillWidth: true
        padding: 16
        Material.background: win.m3.surfaceContainer
        Material.elevation: 0
        Material.roundedScale: Material.MediumScale
    }

    component Page: Flickable {
        default property alias content: col.data
        contentHeight: col.implicitHeight + 8
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        // Scrollbar in its own gutter at the pane's edge, never over the cards.
        ScrollBar.vertical: ScrollBar { id: vbar }
        // The page's Flickable takes clicks on its empty space, so the
        // "deselect on empty space" handler lives here as well as on the window.
        TapHandler { onTapped: win.armed = null }
        ColumnLayout {
            id: col
            width: parent.width - vbar.width - 6
            spacing: 12
        }
    }

    component SectionLabel: Label {
        Layout.topMargin: 8
        Layout.leftMargin: 4
        color: win.m3.primary
        font.pixelSize: 14
        font.weight: Font.Medium
    }

    // M3 list item: headline, supporting text, trailing control.
    component SettingRow: RowLayout {
        property string title
        property string subtitle
        default property alias control: holder.data
        Layout.fillWidth: true
        spacing: 16
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Label { text: title; font.pixelSize: 16; Layout.fillWidth: true; wrapMode: Text.WordWrap }
            Label { text: subtitle; visible: text; color: win.m3.surfaceVariantInk; font.pixelSize: 14; Layout.fillWidth: true; wrapMode: Text.WordWrap }
        }
        Item { id: holder; implicitWidth: childrenRect.width; implicitHeight: childrenRect.height }
    }

    // M3 segmented button (single select).
    component Segmented: Item {
        id: seg
        property var options: []
        property int current: 0
        signal picked(int index)
        implicitHeight: 40
        implicitWidth: segRowAll.implicitWidth

        Row {
            id: segRowAll
            Repeater {
                model: seg.options
                delegate: AbstractButton {
                    id: segBtn
                    required property string modelData
                    required property int index
                    readonly property bool on: seg.current === index
                    // Opaque colour + layer opacity: the three shapes below overlap, and a
                    // translucent colour would double up where they do (a darker square on hover).
                    readonly property color fill: on ? win.m3.secondaryContainer : win.m3.surfaceInk
                    readonly property real fillOpacity: on ? 1 : hovered ? 0.08 : 0
                    implicitHeight: 40
                    implicitWidth: Math.max(108, segRow.implicitWidth + 32)
                    onClicked: seg.picked(index)
                    background: Item {
                        // Pill fill, squared off on the inner edges.
                        opacity: segBtn.fillOpacity
                        layer.enabled: opacity > 0 && opacity < 1
                        Rectangle { anchors.fill: parent; radius: 20; color: segBtn.fill }
                        Rectangle { visible: segBtn.index > 0; width: parent.width / 2; height: parent.height; color: segBtn.fill }
                        Rectangle { visible: segBtn.index < seg.options.length - 1; x: parent.width / 2; width: parent.width / 2; height: parent.height; color: segBtn.fill }
                    }
                    Rectangle { visible: segBtn.index > 0; width: 1; height: parent.height; color: win.m3.outline } // divider, outside the fill's opacity
                    contentItem: Item {
                        Row {
                            id: segRow
                            anchors.centerIn: parent
                            spacing: 8
                            IconImage {
                                visible: segBtn.on
                                anchors.verticalCenter: parent.verticalCenter
                                source: "data/icons/Check_Icon.svg"
                                sourceSize: Qt.size(18, 18)
                                color: win.m3.secondaryContainerInk
                            }
                            Label {
                                text: segBtn.modelData
                                font.pixelSize: 14
                                font.weight: Font.Medium
                                color: segBtn.on ? win.m3.secondaryContainerInk : win.m3.surfaceInk
                            }
                        }
                    }
                }
            }
        }
        Rectangle { anchors.fill: parent; radius: 20; color: "transparent"; border.color: win.m3.outline }
    }

    // AutoEQ-style knob: value in the middle, label underneath.
    // Wraps a Slider/Dial: click once to select it, then drag or scroll to change it.
    // Ctrl + drag / Ctrl + wheel = fine, 10x slower steps.
    // Never writes control.value (that would break its binding): emits the new value instead.
    component FineDrag: MouseArea {
        required property Item control // Slider or Dial
        property real span: 200        // px for the full range at normal speed
        property bool knob: false // Dial: rotary drag (see knobMove). Ctrl = fine.
        signal adjusted(real value)
        property point start
        property real startVal
        readonly property bool vertical: control.orientation === undefined || control.orientation === Qt.Vertical
        anchors.fill: parent
        // A slider is only a thin track: catch clicks a little to either side of it too,
        // so it doesn't take a pixel-perfect aim to grab one.
        anchors.leftMargin: knob || !vertical ? 0 : -12
        anchors.rightMargin: knob || !vertical ? 0 : -12
        anchors.topMargin: knob || vertical ? 0 : -8
        anchors.bottomMargin: knob || vertical ? 0 : -8
        z: 100 // above the style's handle, which otherwise swallows clicks on the knob/thumb
        preventStealing: true // the page's Flickable must not take over a drag we own
        function emitClamped(v) {
            if (control.stepSize > 0) v = Math.round(v / control.stepSize) * control.stepSize
            v = Math.max(Math.min(control.from, control.to), Math.min(Math.max(control.from, control.to), v))
            if (Math.abs(v - control.value) > 1e-9) adjusted(v)
        }
        // Click to select, then adjust: the first press only selects (and shows the ring).
        readonly property bool isArmed: win.armed === control
        property bool selecting: false
        Rectangle { // selection ring: around the control itself, not the wider hit area
            visible: parent.isArmed
            x: -parent.x - 6; y: -parent.y - 6
            width: control.width + 12; height: control.height + 12
            radius: parent.knob ? width / 2 : 12
            color: win.alpha(win.m3.primary, 0.08)
            border.color: win.m3.primary
            border.width: 2
        }
        onPressed: (m) => {
            if (!isArmed) {
                win.armed = control
                control.forceActiveFocus() // arrow keys work on the selected control too
                selecting = true // a plain click only selects; see onPositionChanged
                start = Qt.point(m.x, m.y)
                return
            }
            // Every drag of the selected control is ours (not the Slider's own), so the
            // page can't steal it halfway and the value follows the pointer 1:1.
            start = Qt.point(m.x, m.y)
            startVal = control.value
            last = start
            acc = control.value
        }
        // Knob drags are rotary: the value follows the angle the pointer sweeps around
        // the centre (clockwise = more, 270° = the whole range), relative, so it never
        // jumps and turning back reverses at once. Close to the centre, where the angle
        // is jittery, it falls back to right/up = more.
        property point last
        property real acc
        function knobMove(m, slow) {
            const cx = width / 2, cy = height / 2, range = control.to - control.from
            const near = Math.hypot(m.x - cx, m.y - cy) < 12 || Math.hypot(last.x - cx, last.y - cy) < 12
            let frac
            if (near) {
                frac = ((m.x - last.x) + (last.y - m.y)) / span
            } else {
                let da = Math.atan2(m.y - cy, m.x - cx) - Math.atan2(last.y - cy, last.x - cx)
                while (da > Math.PI) da -= 2 * Math.PI
                while (da <= -Math.PI) da += 2 * Math.PI
                frac = da / (1.5 * Math.PI)
            }
            last = Qt.point(m.x, m.y)
            // Unrounded and clamped: tiny moves add up, and at a limit the way back is instant.
            acc = Math.max(Math.min(control.from, control.to), Math.min(Math.max(control.from, control.to), acc + frac * range / slow))
            emitClamped(acc)
        }
        onPositionChanged: (m) => {
            if (selecting) {
                // Click-and-drag on an unselected control: once the pointer has clearly moved
                // (8 px along a slider, any way on a knob) it adjusts in the same gesture.
                // Smaller wobbles, or sideways moves across a slider, still change nothing.
                const along = knob ? Math.hypot(m.x - start.x, m.y - start.y)
                                   : Math.abs(vertical ? m.y - start.y : m.x - start.x)
                if (along < 8) return
                selecting = false
                start = Qt.point(m.x, m.y) // count from here: no jump by the threshold
                startVal = control.value
                last = start
                acc = control.value
                lastSlow = 0
            }
            const slow = (m.modifiers & Qt.ControlModifier) ? 10 : 1
            if (knob) { knobMove(m, slow); return }
            if (slow !== lastSlow) { lastSlow = slow; start = Qt.point(m.x, m.y); startVal = control.value } // Ctrl toggled mid-drag: no jump
            const d = vertical ? start.y - m.y : m.x - start.x
            emitClamped(startVal + d * (control.to - control.from) / (span * slow))
        }
        property int lastSlow: 0
        onReleased: { lastSlow = 0; selecting = false }
        onCanceled: { lastSlow = 0; selecting = false }
        // Wheel only changes the selected control (Ctrl = fine); elsewhere it scrolls the page.
        onWheel: (w) => {
            if (!isArmed) { w.accepted = false; return }
            const r = control.to - control.from
            const fine = w.modifiers & Qt.ControlModifier
            emitClamped(control.value + w.angleDelta.y / 120 * Math.max(control.stepSize, r / (fine ? 240 : 48)))
        }
    }

    component Knob: ColumnLayout {
        id: knob
        property string label
        property string unit
        property real from: -12
        property real to: 12
        property real value
        property real step: 0.1
        property int decimals: 1
        property bool logScale: false
        signal moved(real value)
        spacing: 6

        function shown() { return knob.logScale ? Math.exp(dial.value) : dial.value }

        Dial {
            id: dial
            Layout.alignment: Qt.AlignHCenter
            implicitWidth: 96
            implicitHeight: 96
            inputMode: Dial.Vertical
            from: knob.logScale ? Math.log(knob.from) : knob.from
            to: knob.logScale ? Math.log(knob.to) : knob.to
            stepSize: knob.logScale ? 0 : knob.step
            value: knob.logScale ? Math.log(knob.value) : knob.value
            onMoved: knob.moved(knob.shown())
            FineDrag { control: dial; knob: true; onAdjusted: (v) => knob.moved(knob.logScale ? Math.exp(v) : v) }
            Column {
                anchors.centerIn: parent
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: knob.shown().toFixed(knob.decimals)
                    font.pixelSize: 16
                    font.weight: Font.Medium
                }
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: knob.unit
                    visible: text
                    color: win.m3.surfaceVariantInk
                    font.pixelSize: 11
                }
            }
        }
        Label { // click the name to select the knob, like clicking the knob itself
            text: knob.label
            Layout.alignment: Qt.AlignHCenter
            color: win.armed === dial ? win.m3.primary : win.m3.surfaceVariantInk
            font.pixelSize: 12
            font.weight: Font.Medium
            // MouseArea, not TapHandler: it keeps the click, so the window's
            // "click on empty space deselects" handler doesn't see it too.
            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: win.armed = dial }
        }
    }

    component ResponseGraph: Canvas {
        id: graph
        property bool showBands: false
        property int selected: -1
        property string preset: ""   // "" = live curve; a name = that saved preset
        property bool grid: true
        readonly property real range: 15
        Layout.fillWidth: true

        function fx(f) { return Math.log(f / 20) / Math.log(1000) * width }
        function fy(v) { return height / 2 - Math.max(-range, Math.min(range, v)) / range * (height / 2 - 6) }

        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const pts = eq.response(Math.max(2, Math.round(width / 2)), preset)
            if (pts.length < 2) return
            if (grid) {
            ctx.lineWidth = 1
            ctx.strokeStyle = win.alpha(win.m3.outlineVariant, 0.6)
            ctx.fillStyle = win.m3.surfaceVariantInk
            ctx.font = "11px '" + win.font.family + "'"
            for (const f of [50, 100, 200, 500, 1000, 2000, 5000, 10000]) {
                ctx.beginPath(); ctx.moveTo(fx(f), 0); ctx.lineTo(fx(f), height); ctx.stroke()
                ctx.fillText(win.hz(f), fx(f) + 4, height - 4)
            }
            for (const v of [-12, -6, 0, 6, 12]) {
                ctx.beginPath(); ctx.moveTo(0, fy(v)); ctx.lineTo(width, fy(v)); ctx.stroke()
                ctx.fillText((v > 0 ? "+" : "") + v, 4, fy(v) - 4)
            }
            } else {
                ctx.lineWidth = 1
                ctx.strokeStyle = win.alpha(win.m3.outlineVariant, 0.6)
                ctx.beginPath(); ctx.moveTo(0, fy(0)); ctx.lineTo(width, fy(0)); ctx.stroke()
            }

            const path = () => {
                ctx.beginPath()
                ctx.moveTo(0, fy(pts[0]))
                for (let i = 1; i < pts.length; ++i) ctx.lineTo(i / (pts.length - 1) * width, fy(pts[i]))
            }
            path()
            ctx.lineTo(width, height); ctx.lineTo(0, height); ctx.closePath()
            const grad = ctx.createLinearGradient(0, 0, 0, height)
            grad.addColorStop(0, win.alpha(win.m3.primary, 0.38))
            grad.addColorStop(1, win.alpha(win.m3.primary, 0.02))
            ctx.fillStyle = grad
            ctx.fill()
            path()
            ctx.lineWidth = grid ? 3 : 2
            ctx.lineJoin = "round"
            ctx.strokeStyle = win.m3.primary
            ctx.stroke()

            if (!showBands) return
            const bands = eq.bandsNow()
            for (let i = 0; i < bands.length; ++i) {
                ctx.beginPath()
                ctx.arc(fx(bands[i].freq), fy(bands[i].gain + eq.effectivePreamp), i === selected ? 8 : 6, 0, 2 * Math.PI)
                ctx.fillStyle = i === selected ? win.m3.primary : win.m3.surfaceContainerHighest
                ctx.strokeStyle = win.m3.primary
                ctx.lineWidth = 2
                ctx.fill(); ctx.stroke()
            }
        }
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onSelectedChanged: requestPaint()
        onShowBandsChanged: requestPaint()
        readonly property string themeKey: win.m3.primary + win.m3.surfaceVariantInk // repaint on accent/theme change
        onThemeKeyChanged: requestPaint()
        // The live curve follows every tweak; a saved preset's mini graph only changes
        // when presets do (the Presets page stays loaded, so repainting its ~25 cards
        // on every slider step made dragging stutter).
        Connections {
            target: eq
            enabled: graph.preset === ""
            function onResponseChanged() { graph.requestPaint() }
            function onBandsChanged() { graph.requestPaint() }
        }
        Connections {
            target: eq
            function onPresetsChanged() { graph.requestPaint() }
        }
    }

    // CAVA-style bars of what is playing on the output (after the EQ).
    component SpectrumView: Canvas {
        id: spec
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const bars = spectrum.bars
            if (!bars.length) return
            const w = width / bars.length
            const style = look.visualizerStyle
            const grad = style === "mirror" ? ctx.createLinearGradient(0, 0, 0, height)
                                            : ctx.createLinearGradient(0, height, 0, 0)
            if (style === "mirror") { // brightest at both tips, faint in the middle
                grad.addColorStop(0, win.m3.primary)
                grad.addColorStop(0.5, win.alpha(win.m3.primary, 0.30))
                grad.addColorStop(1, win.m3.primary)
            } else {
                grad.addColorStop(0, win.alpha(win.m3.primary, 0.30))
                grad.addColorStop(1, win.m3.primary)
            }
            ctx.fillStyle = grad

            if (style === "line") { // smooth filled curve through the bar tops
                const y = (i) => height - Math.max(2, bars[i] * height)
                ctx.beginPath()
                ctx.moveTo(0, height)
                ctx.lineTo(0, y(0))
                for (let i = 0; i < bars.length - 1; ++i) {
                    const x0 = (i + 0.5) * w, x1 = (i + 1.5) * w
                    ctx.quadraticCurveTo(x0, y(i), (x0 + x1) / 2, (y(i) + y(i + 1)) / 2)
                }
                ctx.lineTo(width, y(bars.length - 1))
                ctx.lineTo(width, height)
                ctx.closePath()
                ctx.globalAlpha = 0.45
                ctx.fill()
                ctx.globalAlpha = 1
                ctx.beginPath()
                ctx.moveTo(0, y(0))
                for (let i = 0; i < bars.length - 1; ++i) {
                    const x0 = (i + 0.5) * w, x1 = (i + 1.5) * w
                    ctx.quadraticCurveTo(x0, y(i), (x0 + x1) / 2, (y(i) + y(i + 1)) / 2)
                }
                ctx.lineTo(width, y(bars.length - 1))
                ctx.lineWidth = 2
                ctx.strokeStyle = win.m3.primary
                ctx.stroke()
                return
            }

            for (let i = 0; i < bars.length; ++i) {
                const x = i * w + 1.5, bw = Math.max(1, w - 3), r = Math.min(bw / 2, 3)
                ctx.beginPath()
                if (style === "mirror") { // grows both ways from the centre line
                    const h = Math.max(3, bars[i] * height)
                    ctx.roundedRect(x, (height - h) / 2, bw, h, r, r)
                } else {
                    const h = Math.max(3, bars[i] * height)
                    ctx.roundedRect(x, height - h, bw, h, r, r)
                }
                ctx.fill()
            }
        }
        onWidthChanged: requestPaint()
        Connections { target: look; function onVisualizerStyleChanged() { spec.requestPaint() } }
        Connections { target: spectrum; function onBarsChanged() { spec.requestPaint() } }
        readonly property string themeKey: String(win.m3.primary)
        onThemeKeyChanged: requestPaint()
    }

    // --------------------------------------------------------------- pages

    // dB scale beside the sliders, lined up with the handle's travel.
    component DbScale: Item {
        id: dbScale
        property bool trailing: false // right-hand side: labels hug the sliders
        property Slider ref: null // the first slider
        width: 30
        visible: ref !== null
        Repeater {
            model: [12, 6, 0, -6, -12]
            delegate: Label {
                required property int modelData
                readonly property real hh: dbScale.ref && dbScale.ref.handle ? dbScale.ref.handle.height : 0
                readonly property real p: (12 - modelData) / 24 // 0 at the top
                x: dbScale.trailing ? 0 : dbScale.width - width
                y: dbScale.ref ? dbScale.ref.y + dbScale.ref.topPadding + hh / 2 + p * (dbScale.ref.availableHeight - hh) - height / 2 : 0
                text: (modelData > 0 ? "+" : modelData < 0 ? "−" : "") + Math.abs(modelData)
                font.pixelSize: 10
                color: win.m3.outline
            }
        }
    }

    // Output level after the EQ (peak, dBFS) with a clip light: shows when the preamp
    // is too high for what's playing.
    component LevelMeter: ColumnLayout {
        id: meter
        readonly property real lo: -48
        readonly property real fill: Math.max(0, Math.min(1, (spectrum.peak - lo) / -lo))
        spacing: 6
        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            implicitWidth: 12
            implicitHeight: 72
            radius: 6
            color: win.alpha(win.m3.surfaceInk, 0.08)
            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: parent.height * meter.fill
                radius: 6
                color: spectrum.clipped ? win.m3.error : spectrum.peak > -6 ? Qt.lighter(win.m3.primary, 1.15) : win.m3.primary
            }
        }
        Label {
            Layout.alignment: Qt.AlignHCenter
            text: spectrum.clipped ? qsTr("Clipping") : spectrum.peak > -89 ? qsTr("%1 dB").arg(spectrum.peak.toFixed(0)) : qsTr("Level")
            color: spectrum.clipped ? win.m3.error : win.m3.surfaceVariantInk
            font.pixelSize: 12
            font.weight: Font.Medium
        }
        HoverHandler { id: meterHover }
        ToolTip.visible: meterHover.hovered
        ToolTip.delay: 400
        ToolTip.text: spectrum.clipped
                      ? (eq.softClip ? qsTr("The output hit 0 dB: lower the preamp.")
                                     : qsTr("The output hit 0 dB and crackles: lower the preamp, turn on Auto preamp, or turn on Soft clip in Settings."))
                      : qsTr("Peak level of what you hear, after the EQ. Red means it clipped.")
    }

    // 10-band graphic EQ (tone keys g31..g16000) with a listening guide.
    component GraphicEq: ColumnLayout {
        id: geq
        readonly property var freqs: [31, 62, 125, 250, 500, 1000, 2000, 4000, 8000, 16000]
        readonly property var keys: freqs.map(f => "g" + f)
        // Regions over the sliders: how many bands each spans, and what it changes.
        readonly property var regions: [
            {name: qsTr("Sub-bass"), n: 2, tip: qsTr("Sub-bass (31–62 Hz): rumble you feel more than hear — kick drums, movie explosions. Boost gently; too much sounds muddy and eats loudness.")},
            {name: qsTr("Bass"), n: 2, tip: qsTr("Bass (125–250 Hz): body and warmth — bass guitar, low vocals. Cut here if the sound is boomy or boxy.")},
            {name: qsTr("Low mids"), n: 1, tip: qsTr("Low mids (500 Hz): fullness. Too much sounds muffled or 'cardboard'; a small cut cleans things up.")},
            {name: qsTr("Mids"), n: 2, tip: qsTr("Mids (1–2 kHz): where voices and instruments live. Boost to bring vocals forward, cut if it sounds nasal or honky.")},
            {name: qsTr("Presence"), n: 1, tip: qsTr("Presence (4 kHz): clarity and detail. Ears are very sensitive here — small boosts go a long way, too much is harsh.")},
            {name: qsTr("Treble"), n: 2, tip: qsTr("Treble (8–16 kHz): air and sparkle — cymbals, breath. Cut if it sounds sharp or sibilant ('s' sounds hiss).")}
        ]
        property int hot: -1 // band being hovered or dragged
        readonly property int colW: 64 // wide enough for one-band region names ("Presence")
        readonly property int gap: 4
        function regionOf(i) { let n = 0; for (let r = 0; r < regions.length; ++r) { n += regions[r].n; if (i < n) return r } return -1 }
        function regionStart(r) { let n = 0; for (let k = 0; k < r; ++k) n += regions[k].n; return n }
        // Reads count, so bindings that use it update once the Repeater has made the sliders.
        function sliderAt(i) { return sliderRep.count > i ? sliderRep.itemAt(i).slider : null }
        // win.armed is read first, so the binding tracks it even before the sliders exist.
        readonly property int armedBand: { const a = win.armed; if (!a) return -1; for (let i = 0; i < freqs.length; ++i) if (a === sliderAt(i)) return i; return -1 }
        // Click a region name: select its first slider; click again for the next one in it.
        function pickRegion(r) {
            const s = regionStart(r), n = regions[r].n
            const i = regionOf(armedBand) === r ? s + (armedBand - s + 1) % n : s
            win.armed = sliderAt(i)
            hot = i
        }
        spacing: 8

        // Keep the last tip while the pointer is anywhere over the EQ (gaps included);
        // fall back to the general hint only a moment after it leaves.
        HoverHandler { onHoveredChanged: hovered ? leave.stop() : leave.restart() }
        Timer { id: leave; interval: 700; onTriggered: geq.hot = -1 }

        Row {
            Layout.alignment: Qt.AlignHCenter
            spacing: geq.gap
            Repeater {
                model: geq.regions
                delegate: Rectangle {
                    required property var modelData
                    required property int index
                    readonly property bool lit: geq.regionOf(geq.hot) === index || geq.regionOf(geq.armedBand) === index
                    width: modelData.n * geq.colW + (modelData.n - 1) * geq.gap
                    height: 24
                    radius: 12
                    color: lit ? win.m3.secondaryContainer : chipHover.hovered ? win.alpha(win.m3.surfaceInk, 0.10) : win.alpha(win.m3.surfaceInk, 0.05)
                    HoverHandler { id: chipHover; cursorShape: Qt.PointingHandCursor }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: geq.pickRegion(parent.index) }
                    Label {
                        anchors.centerIn: parent
                        horizontalAlignment: Text.AlignHCenter
                        text: parent.modelData.name
                        font.pixelSize: 11
                        font.weight: Font.Medium
                        color: parent.lit ? win.m3.secondaryContainerInk : win.m3.surfaceVariantInk
                    }
                }
            }
        }

        Row {
            Layout.alignment: Qt.AlignHCenter
            spacing: geq.gap
        DbScale { ref: geq.sliderAt(0); height: sliderRow.height }
        Row {
            id: sliderRow
            spacing: geq.gap
            Repeater {
                id: sliderRep
                model: geq.freqs
                delegate: Column {
                    id: gcol
                    required property int modelData
                    required property int index
                    readonly property string key: "g" + modelData
                    readonly property Slider slider: gs
                    width: geq.colW
                    spacing: 4
                    HoverHandler { onHoveredChanged: if (hovered) geq.hot = gcol.index }
                    Label {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: win.db(gs.value)
                        font.pixelSize: 12
                        font.weight: Font.Medium
                        color: Math.abs(gs.value) < 0.05 ? win.m3.surfaceVariantInk : win.m3.primary
                    }
                    Slider {
                        id: gs
                        anchors.horizontalCenter: parent.horizontalCenter
                        orientation: Qt.Vertical
                        height: 180
                        from: -12; to: 12; stepSize: 0.1
                        onPressedChanged: if (pressed) geq.hot = gcol.index
                        onMoved: eq.setTone(gcol.key, value)
                        FineDrag { control: gs; span: gs.height; onAdjusted: (v) => eq.setTone(gcol.key, v) }
                        // Follows preset loads / reset, but not while the user drags.
                        Binding on value { value: eq.tone[gcol.key] ?? 0; when: !gs.pressed; restoreMode: Binding.RestoreNone }
                    }
                    Label {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: win.hz(gcol.modelData)
                        font.pixelSize: 12
                    }
                }
            }
        }
        DbScale { trailing: true; ref: geq.sliderAt(0); height: sliderRow.height }
        }

        Label {
            Layout.fillWidth: true
            Layout.topMargin: 4
            Layout.preferredHeight: 3 * guideMetrics.lineSpacing // fixed, so the page doesn't jump as tips change
            FontMetrics { id: guideMetrics; font.pixelSize: 12 }
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignTop
            wrapMode: Text.WordWrap
            color: win.m3.surfaceVariantInk
            font.pixelSize: 12
            text: geq.hot >= 0 ? geq.regions[geq.regionOf(geq.hot)].tip
                               : qsTr("Click a slider to select it, then drag up to boost or down to cut (Ctrl = fine). Point at one to see what it changes.")
        }
    }

    component EqualizerPage: Item {
        id: eqPage
        property int selected: -1

        Connections {
            target: eq
            function onBandsChanged() { if (eqPage.selected >= eq.bands.length) eqPage.selected = eq.bands.length - 1 }
        }

        Page {
            anchors.fill: parent

            Card {
                ResponseGraph {
                    anchors.fill: parent
                    implicitHeight: 210
                    showBands: shell.advanced
                    selected: eqPage.selected
                }
            }

            RowLayout {
                Layout.fillWidth: true
                SectionLabel { text: qsTr("Equalizer"); Layout.fillWidth: true }
                ToolButton {
                    icon.source: "data/icons/undo.svg"
                    enabled: eq.canUndo
                    onClicked: eq.undo()
                    ToolTip.visible: hovered
                    ToolTip.delay: 600
                    ToolTip.text: qsTr("Undo (Ctrl+Z)")
                }
                ToolButton {
                    icon.source: "data/icons/redo.svg"
                    enabled: eq.canRedo
                    onClicked: eq.redo()
                    ToolTip.visible: hovered
                    ToolTip.delay: 600
                    ToolTip.text: qsTr("Redo (Ctrl+Shift+Z)")
                }
                // Save the whole sound (sliders, tone knobs, filters, preamp) as a preset.
                Button {
                    visible: !eq.isBuiltin(eq.preset)
                    enabled: eq.modified
                    text: qsTr("Save")
                    Material.background: win.m3.primaryContainer
                    Material.foreground: win.m3.primaryContainerInk
                    Material.elevation: 0
                    onClicked: if (eq.savePreset(eq.preset)) win.toast(qsTr("Saved \"%1\"").arg(eq.preset))
                    ToolTip.visible: hovered
                    ToolTip.delay: 600
                    ToolTip.text: qsTr("Update \"%1\" with the current sound").arg(eq.preset)
                }
                Button {
                    text: qsTr("Save as…")
                    Material.background: win.m3.primaryContainer
                    Material.foreground: win.m3.primaryContainerInk
                    Material.elevation: 0
                    icon.source: "data/icons/Add_Icon.svg"
                    icon.width: 16; icon.height: 16
                    icon.color: win.m3.primaryContainerInk
                    onClicked: { nameField.text = eq.isBuiltin(eq.preset) ? "" : eq.preset; saveDialog.open() }
                }
                Button {
                    text: qsTr("Reset")
                    Material.background: win.m3.secondaryContainer
                    Material.foreground: win.m3.secondaryContainerInk
                    Material.elevation: 0
                    // Back to the active preset as saved: drops every tweak made since
                    // (sliders, tone, filters, preamp). If that preset is gone, just flatten the sliders.
                    enabled: eq.modified
                    onClicked: { if (!eq.loadPreset(eq.preset)) for (const k of graphic.keys) eq.setTone(k, 0) }
                    ToolTip.visible: hovered
                    ToolTip.delay: 600
                    ToolTip.text: qsTr("Undo your changes: back to \"%1\" as saved").arg(eq.preset)
                }
            }

            // An imported AutoEQ preset lives in the parametric filters, which Simple mode
            // hides: without this, the sliders and knobs sitting at 0 read as "nothing loaded".
            Rectangle {
                visible: !shell.advanced && eq.bands.length > 0
                Layout.fillWidth: true
                implicitHeight: bannerRow.implicitHeight + 24
                radius: 16
                color: win.m3.secondaryContainer
                RowLayout {
                    id: bannerRow
                    anchors.fill: parent
                    anchors.margins: 12
                    anchors.leftMargin: 16
                    spacing: 12
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: win.m3.secondaryContainerInk
                        font.pixelSize: 13
                        // Sliders/knobs at 0: the preset is all filters (an old import, or one
                        // made in Advanced). Otherwise the filters only hold detail the sliders can't draw.
                        readonly property bool controlsShow: Object.keys(eq.tone).some(k => k !== "auto_preamp" && /gain|^g\d/.test(k) && eq.tone[k] !== 0)
                        readonly property string filters: eq.bands.length === 1 ? qsTr("1 filter") : qsTr("%1 filters").arg(eq.bands.length)
                        text: controlsShow
                              ? qsTr("The sliders and knobs show \"%1\". %2 in Advanced keep the narrow details they can't draw, so it sounds exactly as designed.").arg(eq.preset).arg(filters)
                              : qsTr("\"%1\" is shaped by %2, shown in the curve above. The sliders and knobs start at 0 and fine-tune on top of them.").arg(eq.preset).arg(filters)
                    }
                    Button {
                        text: qsTr("Show filters")
                        flat: true
                        Material.foreground: win.m3.secondaryContainerInk
                        onClicked: shell.advanced = true
                    }
                }
            }

            Card {
                GraphicEq { id: graphic; anchors.fill: parent }
            }

            RowLayout {
                Layout.fillWidth: true
                SectionLabel { text: qsTr("Tone"); Layout.fillWidth: true }
                Button {
                    // Like the Equalizer's Reset, but only for the knobs: back to the active
                    // preset's tone as saved; the sliders and filters stay as they are.
                    readonly property var saved: { eq.presets; eq.preset; return eq.presetTone(eq.preset) }
                    readonly property var keys: Object.keys(saved).filter(k => !/^g\d/.test(k))
                    text: qsTr("Reset")
                    Material.background: win.m3.secondaryContainer
                    Material.foreground: win.m3.secondaryContainerInk
                    Material.elevation: 0
                    enabled: keys.some(k => eq.tone[k] !== saved[k])
                    onClicked: { for (const k of keys) eq.setTone(k, saved[k]) }
                    ToolTip.visible: hovered
                    ToolTip.delay: 600
                    ToolTip.text: qsTr("Undo your tone changes: back to \"%1\" as saved").arg(eq.preset)
                }
                Segmented {
                    options: [qsTr("Simple"), qsTr("Advanced")]
                    current: shell.advanced ? 1 : 0
                    onPicked: (i) => shell.advanced = i === 1
                }
            }

            Card {
                ColumnLayout {
                    anchors.fill: parent
                    spacing: 16

                    GridLayout {
                        Layout.alignment: Qt.AlignHCenter
                        columns: shell.advanced ? 3 : 4
                        columnSpacing: 32
                        rowSpacing: 20

                        Knob {
                            label: qsTr("Bass boost"); unit: "dB"
                            value: eq.tone.bass_gain
                            onMoved: (v) => eq.setTone("bass_gain", v)
                        }
                        Knob {
                            visible: shell.advanced
                            label: qsTr("Bass freq"); unit: "Hz"; from: 20; to: 500; logScale: true; decimals: 0
                            value: eq.tone.bass_freq
                            onMoved: (v) => eq.setTone("bass_freq", v)
                        }
                        Knob {
                            visible: shell.advanced
                            label: qsTr("Bass quality"); from: 0.1; to: 3; step: 0.01; decimals: 2
                            value: eq.tone.bass_q
                            onMoved: (v) => eq.setTone("bass_q", v)
                        }
                        Knob {
                            label: qsTr("Treble boost"); unit: "dB"
                            value: eq.tone.treble_gain
                            onMoved: (v) => eq.setTone("treble_gain", v)
                        }
                        Knob {
                            visible: shell.advanced
                            label: qsTr("Treble freq"); unit: "Hz"; from: 1000; to: 20000; logScale: true; decimals: 0
                            value: eq.tone.treble_freq
                            onMoved: (v) => eq.setTone("treble_freq", v)
                        }
                        Knob {
                            visible: shell.advanced
                            label: qsTr("Treble quality"); from: 0.1; to: 3; step: 0.01; decimals: 2
                            value: eq.tone.treble_q
                            onMoved: (v) => eq.setTone("treble_q", v)
                        }
                        Knob {
                            visible: shell.advanced
                            label: qsTr("Tilt"); unit: "dB/oct"; from: -2; to: 2; step: 0.01; decimals: 2
                            value: eq.tone.tilt
                            onMoved: (v) => eq.setTone("tilt", v)
                        }
                        Knob {
                            label: eq.tone.auto_preamp > 0 ? qsTr("Preamp (auto)") : qsTr("Preamp")
                            unit: "dB"; from: -20; to: 20
                            enabled: !(eq.tone.auto_preamp > 0)
                            value: eq.tone.auto_preamp > 0 ? eq.effectivePreamp : eq.preamp
                            onMoved: (v) => eq.preamp = v
                        }
                        // One grid cell: Auto preamp and the level meter belong together, and
                        // a cell of their own would wrap onto a row by itself.
                        RowLayout {
                            Layout.alignment: Qt.AlignVCenter
                            spacing: 20
                            ColumnLayout {
                                Layout.alignment: Qt.AlignVCenter
                                spacing: 6
                                Switch {
                                    Layout.alignment: Qt.AlignHCenter
                                    checked: eq.tone.auto_preamp > 0
                                    onToggled: eq.setTone("auto_preamp", checked ? 1 : 0)
                                }
                                Label { text: qsTr("Auto preamp"); color: win.m3.surfaceVariantInk; font.pixelSize: 12; font.weight: Font.Medium; Layout.alignment: Qt.AlignHCenter }
                            }
                            LevelMeter { Layout.alignment: Qt.AlignVCenter }
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        color: win.m3.surfaceVariantInk
                        font.pixelSize: 12
                        text: shell.advanced
                              ? qsTr("Tone works on top of the filters below. Auto preamp lowers the volume just enough to prevent clipping. Click a knob to select it, then drag or scroll (Ctrl = fine).")
                              : qsTr("Pick a preset or import one from AutoEQ, then season it with bass and treble. Click a knob to select it, then drag or scroll (Ctrl = fine).")
                    }
                }
            }

            // Section title with its own "Add band" button: a floating button would need
            // empty room under the last card, which read as overscroll.
            RowLayout {
                visible: shell.advanced
                Layout.fillWidth: true
                SectionLabel { text: qsTr("Parametric filters"); Layout.fillWidth: true }
                Button {
                    text: qsTr("Add band")
                    Material.background: win.m3.primaryContainer
                    Material.foreground: win.m3.primaryContainerInk
                    Material.elevation: 0
                    icon.source: "data/icons/Add_Icon.svg"
                    icon.width: 16; icon.height: 16
                    icon.color: win.m3.primaryContainerInk
                    onClicked: { eq.addBand("PK", 1000, 0, 1); eqPage.selected = eq.bands.length - 1 }
                }
            }

            Card {
                visible: shell.advanced
                ColumnLayout {
                    anchors.fill: parent
                    spacing: 8

                    Flickable {
                        id: bandFlick
                        Layout.fillWidth: true
                        implicitHeight: bandRow.implicitHeight
                        contentWidth: Math.max(width, bandRow.width)
                        flickableDirection: Flickable.HorizontalFlick
                        boundsBehavior: Flickable.StopAtBounds
                        clip: true
                        ScrollBar.horizontal: ScrollBar { policy: bandRow.width > bandFlick.width ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }

                        Row {
                            id: bandRow
                            x: Math.max(0, (bandFlick.width - width) / 2)
                            spacing: 4

                            Repeater {
                                model: eq.bands
                                delegate: Rectangle {
                                    id: band
                                    required property var modelData
                                    required property int index
                                    readonly property bool isSel: eqPage.selected === index
                                    width: 60
                                    height: col.implicitHeight + 16
                                    radius: 16
                                    color: isSel ? win.m3.secondaryContainer : "transparent"

                                    TapHandler { onTapped: eqPage.selected = band.index }

                                    Column {
                                        id: col
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        y: 8
                                        spacing: 4
                                        Label {
                                            anchors.horizontalCenter: parent.horizontalCenter
                                            text: win.db(gain.value)
                                            font.pixelSize: 12
                                            font.weight: Font.Medium
                                            color: band.isSel ? win.m3.secondaryContainerInk : win.m3.surfaceInk
                                        }
                                        Slider {
                                            id: gain
                                            anchors.horizontalCenter: parent.horizontalCenter
                                            orientation: Qt.Vertical
                                            height: 200
                                            from: -15; to: 15; stepSize: 0.1
                                            value: band.modelData.gain
                                            onPressedChanged: if (pressed) eqPage.selected = band.index
                                            onMoved: eq.setBand(band.index, "gain", value)
                                            FineDrag {
                                                control: gain
                                                span: gain.height
                                                // eq.bands doesn't notify per gain step (so this delegate
                                                // survives the drag): move the slider here. A preset load
                                                // rebuilds the delegate with a fresh binding anyway.
                                                onAdjusted: (v) => { gain.value = v; eqPage.selected = band.index; eq.setBand(band.index, "gain", v) }
                                            }
                                        }
                                        Label {
                                            anchors.horizontalCenter: parent.horizontalCenter
                                            text: win.hz(band.modelData.freq)
                                            font.pixelSize: 12
                                        }
                                        Label {
                                            anchors.horizontalCenter: parent.horizontalCenter
                                            text: band.modelData.type
                                            font.pixelSize: 11
                                            color: win.m3.surfaceVariantInk
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        visible: eq.bands.length === 0
                        text: qsTr("No filters. Pick a preset, import from AutoEQ or add a band.")
                        color: win.m3.surfaceVariantInk
                    }
                }
            }

            Card {
                id: editor
                visible: shell.advanced && eqPage.selected >= 0 && eqPage.selected < eq.bands.length
                readonly property var b: eq.bands[eqPage.selected] ?? ({type: "PK", freq: 1000, q: 1})
                ColumnLayout {
                    anchors.fill: parent
                    spacing: 12
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: qsTr("Band %1").arg(eqPage.selected + 1); font.pixelSize: 16; font.weight: Font.Medium; Layout.fillWidth: true }
                        Button {
                            text: qsTr("Remove")
                            Material.background: win.m3.secondaryContainer
                            Material.foreground: win.m3.secondaryContainerInk
                            Material.elevation: 0
                            icon.source: "data/icons/White_Trash.svg"
                            icon.width: 16; icon.height: 16
                            onClicked: eq.removeBand(eqPage.selected)
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        ComboBox {
                            Layout.fillWidth: true
                            model: [qsTr("Peaking (PK)"), qsTr("Low shelf (LSC)"), qsTr("High shelf (HSC)")]
                            currentIndex: ["PK", "LSC", "HSC"].indexOf(editor.b.type)
                            onActivated: eq.setBand(eqPage.selected, "type", ["PK", "LSC", "HSC"][currentIndex])
                        }
                        TextField {
                            Layout.fillWidth: true
                            placeholderText: qsTr("Frequency")
                            text: Math.round(editor.b.freq) + " Hz"
                            onEditingFinished: if (!isNaN(win.num(text))) eq.setBand(eqPage.selected, "freq", win.num(text))
                        }
                        TextField {
                            Layout.fillWidth: true
                            placeholderText: qsTr("Quality (Q)")
                            text: Number(editor.b.q).toFixed(2)
                            onEditingFinished: if (!isNaN(win.num(text))) eq.setBand(eqPage.selected, "q", win.num(text))
                        }
                    }
                }
            }
        }

    }

    component PresetsPage: Page {
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Button {
                text: qsTr("Save as…")
                // Primary-container fill with its dark ink: stands out without the glare of
                // a light accent fill behind white text.
                Material.background: win.m3.primaryContainer
                Material.foreground: win.m3.primaryContainerInk
                Material.elevation: 0
                icon.color: win.m3.primaryContainerInk
                icon.source: "data/icons/Add_Icon.svg"
                icon.width: 16; icon.height: 16
                onClicked: { nameField.text = eq.isBuiltin(eq.preset) ? "" : eq.preset; saveDialog.open() }
            }
            Button {
                text: qsTr("Import AutoEQ")
                icon.source: "data/icons/search.svg"
                icon.width: 18; icon.height: 18
                onClicked: autoeqDialog.open()
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: qsTr("Find your headphones in AutoEQ, or import a ParametricEQ.txt")
            }
            Button {
                text: qsTr("Export")
                icon.source: "data/icons/ios_share.svg"
                icon.width: 18; icon.height: 18
                onClicked: exportDialog.open()
            }
        }

        // Groups: pinned first (in pin order), then shipped presets, then the user's own.
        Repeater {
            model: ["pinned", "builtin", "user"]
            delegate: ColumnLayout {
                id: group
                required property string modelData
                readonly property bool builtinGroup: modelData === "builtin"
                property bool expanded: false
                readonly property int collapsedCount: 6
                readonly property var all: modelData === "pinned" ? eq.pinned
                    : eq.presets.filter(n => eq.isBuiltin(n) === builtinGroup && !eq.pinned.includes(n))
                // Built-ins fold to the first few (plus the active one) until "More".
                readonly property var shown: builtinGroup && !expanded
                    ? all.filter((n, i) => i < collapsedCount || n === eq.preset) : all
                visible: modelData !== "pinned" || all.length > 0
                Layout.fillWidth: true
                spacing: 8
                RowLayout {
                    Layout.fillWidth: true
                    SectionLabel {
                        Layout.fillWidth: true
                        text: group.modelData === "pinned" ? qsTr("Pinned")
                            : group.builtinGroup ? qsTr("Built-in") : qsTr("Your presets")
                    }
                    Button {
                        visible: group.builtinGroup && group.all.length > group.collapsedCount
                        Material.background: win.m3.secondaryContainer
                        Material.foreground: win.m3.secondaryContainerInk
                        Material.elevation: 0
                        text: group.expanded ? qsTr("Less") : qsTr("More (%1)").arg(group.all.length - group.shown.length)
                        onClicked: group.expanded = !group.expanded
                    }
                }
                Label {
                    visible: group.modelData === "user" && group.all.length === 0 && !eq.presets.some(n => !eq.isBuiltin(n))
                    text: qsTr("Nothing here yet. Save your current curve or import one from AutoEQ.")
                    color: win.m3.surfaceVariantInk
                    font.pixelSize: 14
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
                GridLayout {
                    Layout.fillWidth: true
                    columns: Math.max(1, Math.floor(width / 250))
                    columnSpacing: 8
                    rowSpacing: 8

                    Repeater {
                        model: group.shown
                        delegate: ItemDelegate {
                            id: row
                            required property string modelData
                            readonly property bool active: modelData === eq.preset
                            readonly property bool builtin: eq.isBuiltin(modelData)
                            Layout.fillWidth: true
                            implicitHeight: 128
                            topPadding: 14
                            bottomPadding: 12
                            leftPadding: 16
                            readonly property bool isPinned: eq.pinned.includes(modelData)
                            rightPadding: builtin ? 52 : 88 // room for pin (+ delete)
                            onClicked: eq.loadPreset(modelData)
                            background: Rectangle {
                                radius: 12
                                color: row.active ? win.m3.secondaryContainer
                                                  : row.hovered ? win.m3.surfaceContainerHigh : win.m3.surfaceContainer
                            }
                            contentItem: ColumnLayout {
                              spacing: 10
                              RowLayout {
                                spacing: 12
                                IconImage {
                                    source: row.active ? "data/icons/Check_Icon.svg" : row.builtin ? "data/icons/star_fill.svg" : "data/icons/tune.svg"
                                    sourceSize: Qt.size(20, 20)
                                    color: row.active ? win.m3.secondaryContainerInk : win.m3.surfaceVariantInk
                                }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Label {
                                        text: row.modelData
                                        color: row.active ? win.m3.secondaryContainerInk : win.m3.surfaceInk
                                        font.pixelSize: 16
                                        Layout.fillWidth: true
                                        elide: Text.ElideRight
                                    }
                                    Label {
                                        // A built-in says what it's for (the star icon already marks it built-in).
                                        text: (row.builtin ? (eq.presetHint(row.modelData) || qsTr("Built-in")) : qsTr("Your preset"))
                                              + (row.isPinned ? qsTr(" · pinned") : "")
                                              + (row.active && eq.modified ? qsTr(" · modified") : "")
                                        color: win.m3.surfaceVariantInk
                                        font.pixelSize: 12
                                        Layout.fillWidth: true
                                        elide: Text.ElideRight
                                    }
                                }
                              }
                              ResponseGraph {
                                  preset: row.modelData
                                  grid: false
                                  Layout.fillHeight: true
                                  Layout.rightMargin: 16 - row.rightPadding // span under the buttons too
                              }
                            }
                            ToolButton {
                                anchors.right: parent.right
                                anchors.rightMargin: row.builtin ? 4 : 40
                                anchors.top: parent.top
                                anchors.topMargin: 8
                                icon.source: "data/icons/push_pin.svg"
                                icon.width: 18; icon.height: 18
                                icon.color: row.isPinned ? win.m3.primary : win.m3.surfaceVariantInk
                                opacity: row.isPinned || row.hovered || hovered ? 1 : 0.45
                                onClicked: eq.setPinned(row.modelData, !row.isPinned)
                                ToolTip.visible: hovered
                                ToolTip.delay: 600
                                ToolTip.text: row.isPinned ? qsTr("Unpin") : qsTr("Pin to top")
                            }
                            ToolButton {
                                visible: !row.builtin
                                anchors.right: parent.right
                                anchors.rightMargin: 4
                                anchors.top: parent.top
                                anchors.topMargin: 8
                                icon.source: "data/icons/White_Trash.svg"
                                icon.width: 16; icon.height: 16
                                icon.color: win.m3.surfaceVariantInk
                                onClicked: { deleteDialog.target = row.modelData; deleteDialog.open() }
                            }
                        }
                    }
                }
            }
        }
    }

    // Apps playing right now: volume, mute, and "Exclude" (skip the EQ).
    component AppsPage: Page {
        SectionLabel { text: qsTr("Playing apps") }
        Label {
            visible: streams.ids.length === 0
            text: qsTr("No app is playing audio right now.")
            color: win.m3.surfaceVariantInk
            font.pixelSize: 14
        }
        Repeater {
            model: streams.ids // ids only: delegates survive volume changes, so a drag isn't cut off
            delegate: Card {
                id: app
                required property int modelData
                readonly property var s: streams.list.find(x => x.index === modelData) ?? ({})
                Layout.fillWidth: true
                ColumnLayout {
                    anchors.fill: parent
                    spacing: 8
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        Image {
                            id: appIcon
                            Layout.preferredWidth: 40; Layout.preferredHeight: 40
                            visible: status === Image.Ready
                            source: app.s.icon ? "image://appicon/" + app.s.icon : ""
                            sourceSize: Qt.size(80, 80) // sharp on HiDPI
                            fillMode: Image.PreserveAspectFit
                            smooth: true
                            cache: false // re-read from the icon theme
                        }
                        Rectangle { // no icon found anywhere: first letter
                            visible: !appIcon.visible
                            width: 40; height: 40; radius: 20
                            color: win.m3.secondaryContainer
                            Label {
                                anchors.centerIn: parent
                                text: (app.s.app ?? "?").charAt(0).toUpperCase()
                                color: win.m3.secondaryContainerInk
                                font.pixelSize: 18
                                font.weight: Font.Medium
                            }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Label { text: app.s.app ?? ""; font.pixelSize: 16; font.weight: Font.Medium; Layout.fillWidth: true; elide: Text.ElideRight }
                            Label { text: app.s.title ?? ""; visible: text; font.pixelSize: 13; Layout.fillWidth: true; elide: Text.ElideRight }
                            Label { text: app.s.info ?? ""; color: win.m3.surfaceVariantInk; font.pixelSize: 12 }
                        }
                        CheckBox {
                            Layout.alignment: Qt.AlignTop
                            text: qsTr("Exclude")
                            checked: app.s.excluded ?? false
                            onToggled: streams.setExcluded(app.s.app, checked)
                            ToolTip.visible: hovered
                            ToolTip.delay: 600
                            ToolTip.text: qsTr("Play this app without the equalizer")
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        ToolButton {
                            icon.source: "data/icons/speaker.svg"
                            icon.width: 18; icon.height: 18
                            icon.color: app.s.muted ? win.m3.surfaceVariantInk : win.m3.primary
                            opacity: app.s.muted ? 0.5 : 1
                            onClicked: streams.setMuted(app.modelData, !app.s.muted)
                            ToolTip.visible: hovered
                            ToolTip.delay: 600
                            ToolTip.text: app.s.muted ? qsTr("Unmute") : qsTr("Mute")
                        }
                        Slider {
                            id: vol
                            Layout.fillWidth: true
                            from: 0; to: 100; stepSize: 1
                            onMoved: streams.setVolume(app.modelData, value)
                            Binding on value { value: app.s.volume ?? 100; when: !vol.pressed; restoreMode: Binding.RestoreNone }
                            FineDrag { control: vol; span: vol.width; onAdjusted: (v) => streams.setVolume(app.modelData, v) }
                        }
                        Label { text: Math.round(vol.value) + " %"; font.pixelSize: 13; Layout.preferredWidth: 44; horizontalAlignment: Text.AlignRight }
                    }
                }
            }
        }
    }

    component SettingsPage: Page {
        SectionLabel { text: qsTr("Equalizer") }
        Card {
            ColumnLayout {
                anchors.fill: parent
                spacing: 20
                SettingRow {
                    title: qsTr("Enable equalizer")
                    subtitle: qsTr("Routes your output through Suzune (%1).").arg(eq.backend)
                    Switch {
                        checked: eq.enabled
                        onToggled: {
                            eq.enabled = checked
                            if (checked && !eq.enabled) win.toast(qsTr("Could not start the equalizer"))
                        }
                    }
                }
                SettingRow {
                    title: qsTr("Output device")
                    subtitle: qsTr("Automatic follows the system default. Each output keeps its own EQ.")
                    ComboBox {
                        width: 320
                        textRole: "label"
                        valueRole: "sink"
                        model: [{label: qsTr("Automatic"), sink: ""}].concat(
                                   eq.devices.map(d => ({label: d.label + " (" + d.kind + ")", sink: d.sink}))
                                   .filter((d, i, all) => all.findIndex(o => o.sink === d.sink) === i))
                        currentIndex: { model; return Math.max(0, indexOfValue(eq.output)) }
                        onActivated: eq.output = currentValue
                    }
                }
                SettingRow {
                    title: qsTr("Soft clip")
                    subtitle: qsTr("Rounds off loud peaks instead of letting them crackle, so you can keep the preamp near 0 dB for full loudness. Quiet and normal levels (below -3 dBFS) stay untouched.")
                    Switch {
                        checked: eq.softClip
                        onToggled: eq.softClip = checked
                    }
                }
            }
        }

        // Like EasyEffects' autoload: each output keeps its own preset, switched automatically.
        SectionLabel { text: qsTr("Preset per output") }
        Card {
            ColumnLayout {
                anchors.fill: parent
                spacing: 16
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: win.m3.surfaceVariantInk
                    font.pixelSize: 14
                    text: qsTr("Each output remembers its own preset and tweaks, and Suzune switches to it when that output becomes active (headphones plugged in, Bluetooth connected…). Pick one here to assign it ahead of time.")
                }
                Repeater {
                    model: eq.devicePresets
                    delegate: SettingRow {
                        required property var modelData
                        title: modelData.label
                        subtitle: (modelData.current ? qsTr("In use") : modelData.connected ? qsTr("Connected") : qsTr("Not connected"))
                                  + (modelData.modified ? qsTr(" · %1 with your changes").arg(modelData.preset) : "")
                        Row {
                            spacing: 4
                            ComboBox {
                                width: 240
                                model: eq.presets
                                currentIndex: eq.presets.indexOf(modelData.preset)
                                displayText: currentIndex < 0 ? modelData.preset : currentText
                                onActivated: (i) => eq.setDevicePreset(modelData.group, eq.presets[i])
                                popup.width: 340
                                // Name plus what a built-in is for, as on the Presets page.
                                delegate: ItemDelegate {
                                    required property string modelData
                                    required property int index
                                    width: ListView.view ? ListView.view.width : 340
                                    highlighted: ListView.isCurrentItem
                                    contentItem: ColumnLayout {
                                        spacing: 0
                                        Label { text: modelData; font.pixelSize: 14; Layout.fillWidth: true; elide: Text.ElideRight }
                                        Label {
                                            text: eq.presetHint(modelData) || qsTr("Your preset")
                                            color: win.m3.surfaceVariantInk
                                            font.pixelSize: 12
                                            Layout.fillWidth: true
                                            elide: Text.ElideRight
                                        }
                                    }
                                }
                            }
                            ToolButton { // old outputs only: drop what Suzune remembers about it
                                visible: !modelData.connected
                                anchors.verticalCenter: parent.verticalCenter
                                icon.source: "data/icons/White_Trash.svg"
                                icon.width: 16; icon.height: 16
                                icon.color: win.m3.surfaceVariantInk
                                onClicked: eq.forgetDevice(modelData.group)
                                ToolTip.visible: hovered
                                ToolTip.delay: 600
                                ToolTip.text: qsTr("Forget this output")
                            }
                        }
                    }
                }
            }
        }

        SectionLabel { text: qsTr("Appearance") }
        Card {
            ColumnLayout {
                anchors.fill: parent
                spacing: 20
                SettingRow {
                    title: qsTr("Font")
                    subtitle: shell.systemFont ? qsTr("Using your system font (%1).").arg(shell.systemFontFamily)
                                               : qsTr("Roboto, the Material default.")
                    Segmented {
                        options: [qsTr("Roboto"), qsTr("System")]
                        current: shell.systemFont ? 1 : 0
                        onPicked: (i) => shell.systemFont = i === 1
                    }
                }
                SettingRow {
                    title: qsTr("Theme")
                    subtitle: look.theme === "system" ? qsTr("Follows your desktop's light or dark setting.")
                                                      : qsTr("Colours are built from the accent below.")
                    Segmented {
                        readonly property var values: ["system", "light", "dark"]
                        options: [qsTr("System"), qsTr("Light"), qsTr("Dark")]
                        current: values.indexOf(look.theme)
                        onPicked: (i) => look.theme = values[i]
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Label { text: qsTr("Accent colour"); font.pixelSize: 16 }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: qsTr("The whole palette follows its hue; brightness is tuned for readable contrast.")
                        color: win.m3.surfaceVariantInk
                        font.pixelSize: 12
                    }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 10
                        // "system" = the desktop accent; the rest are hues (stored as colours).
                        Repeater {
                            model: ["system", 143, 175, 205, 230, 262, 295, 330, 355, 22, 45]
                            delegate: AbstractButton {
                                id: sw
                                required property var modelData
                                readonly property bool isSystem: modelData === "system"
                                readonly property color swatch: isSystem ? sysPalette.highlight : Qt.hsla(modelData / 360, 0.5, 0.7, 1)
                                readonly property bool picked: isSystem ? look.accent === "system"
                                    : look.accent !== "system" && Math.abs(Qt.color(look.accent).hslHue * 360 - modelData) < 1
                                // Same 48 px row height as the Material "Custom…" button (36 px + insets),
                                // so the circles and the button share a centre line in the Flow.
                                implicitWidth: 36; implicitHeight: 48
                                topInset: 6; bottomInset: 6
                                onClicked: look.accent = isSystem ? "system" : String(swatch)
                                ToolTip.visible: hovered
                                ToolTip.delay: 500
                                ToolTip.text: isSystem ? qsTr("System accent") : String(swatch)
                                contentItem: Item {}
                                background: Rectangle {
                                    radius: width / 2
                                    color: sw.swatch
                                    border.color: sw.picked ? win.m3.surfaceInk : (sw.isSystem ? win.m3.outline : "transparent")
                                    border.width: sw.picked ? 3 : 1
                                    Label { // marks the desktop-accent swatch
                                        anchors.centerIn: parent
                                        visible: sw.isSystem
                                        text: "A"
                                        font.pixelSize: 14
                                        font.weight: Font.Bold
                                        color: sw.swatch.hslLightness > 0.6 ? "#000000" : "#FFFFFF"
                                    }
                                }
                            }
                        }
                        Button {
                            text: qsTr("Custom…")
                            // M3 tonal button: filled, so it reads as a button next to the swatches.
                            Material.background: win.m3.secondaryContainer
                            Material.foreground: win.m3.secondaryContainerInk
                            Material.elevation: 0
                            onClicked: { accentDialog.selectedColor = win.seed; accentDialog.open() }
                        }
                    }
                    ColorDialog {
                        id: accentDialog
                        title: qsTr("Accent colour")
                        onAccepted: look.accent = String(selectedColor)
                    }
                }
                SettingRow {
                    title: qsTr("Spectrum visualizer")
                    subtitle: qsTr("Shows what is playing. Only runs while the window is visible.")
                    Switch { checked: shell.visualizer; onToggled: shell.visualizer = checked }
                }
                SettingRow {
                    visible: shell.visualizer
                    title: qsTr("Visualizer style")
                    subtitle: qsTr("Bars, a smooth line, or bars mirrored around the centre.")
                    Segmented {
                        readonly property var values: ["bars", "line", "mirror"]
                        options: [qsTr("Bars"), qsTr("Line"), qsTr("Mirror")]
                        current: Math.max(0, values.indexOf(look.visualizerStyle))
                        onPicked: (i) => look.visualizerStyle = values[i]
                    }
                }
            }
        }

        SectionLabel { text: qsTr("Application") }
        Card {
            ColumnLayout {
                anchors.fill: parent
                spacing: 20
                SettingRow {
                    title: qsTr("Start on login")
                    subtitle: qsTr("Starts in the background so your EQ is always on.")
                    Switch { checked: shell.autostart; onToggled: shell.autostart = checked }
                }
                SettingRow {
                    title: qsTr("Keep running in the system tray")
                    subtitle: shell.trayAvailable ? qsTr("Closing the window keeps the equalizer running.")
                                                  : qsTr("No system tray found on this desktop.")
                    Switch { enabled: shell.trayAvailable; checked: shell.tray; onToggled: shell.tray = checked }
                }
            }
        }

    }

    component AboutPage: Page {
        // Hero: everything centred inside a full-width card.
        Card {
            Layout.fillWidth: true
            ColumnLayout {
                anchors.left: parent.left
                anchors.right: parent.right
                spacing: 6
                Image {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 8
                    source: "data/suzune.svg"
                    sourceSize: Qt.size(96, 96)
                }
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 6
                    text: "Suzune Simpletune"
                    font.pixelSize: 28
                }
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: tagline.text // same rotating line as the header
                    color: win.m3.primary
                    font.pixelSize: 14
                    opacity: tagline.opacity
                }
                Rectangle { // version chip
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 6
                    implicitWidth: verLabel.implicitWidth + 24
                    implicitHeight: 28
                    radius: 14
                    color: win.m3.secondaryContainer
                    Label {
                        id: verLabel
                        anchors.centerIn: parent
                        text: qsTr("Version %1").arg(Qt.application.version)
                        color: win.m3.secondaryContainerInk
                        font.pixelSize: 13
                        font.weight: Font.Medium
                    }
                }
                Label {
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: qsTr("A simple output equalizer for Linux: AutoEQ presets, a graphic EQ and tone controls, remembered per output device.")
                    color: win.m3.surfaceVariantInk
                    font.pixelSize: 14
                }
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 4
                    text: qsTr("Developed by <b>%1</b>").arg("Anifyuli")
                    textFormat: Text.StyledText
                    font.pixelSize: 14
                }
                Label { // just the two that matter; the full list is "Copy" under System
                    readonly property var v: {
                        const m = {}
                        for (const i of shell.techStack) m[i.name] = i.version
                        return m
                    }
                    Layout.alignment: Qt.AlignHCenter
                    Layout.bottomMargin: 8
                    text: v.PipeWire ? qsTr("Built with Qt %1 and PipeWire %2").arg(v.Qt).arg(v.PipeWire)
                                     : qsTr("Built with Qt %1").arg(v.Qt)
                    color: win.m3.surfaceVariantInk
                    font.pixelSize: 12
                }
                RowLayout {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.bottomMargin: 8
                    spacing: 8
                    Button {
                        text: qsTr("What's new")
                        icon.source: "data/icons/info.svg"
                        icon.width: 18; icon.height: 18
                        icon.color: win.m3.secondaryContainerInk
                        Material.background: win.m3.secondaryContainer
                        Material.foreground: win.m3.secondaryContainerInk
                        Material.elevation: 0
                        onClicked: changelogDialog.open()
                    }
                    Button {
                        text: qsTr("GitHub")
                        icon.source: "data/icons/github.svg"
                        icon.width: 18; icon.height: 18
                        icon.color: win.m3.secondaryContainerInk
                        Material.background: win.m3.secondaryContainer
                        Material.foreground: win.m3.secondaryContainerInk
                        Material.elevation: 0
                        onClicked: Qt.openUrlExternally("https://github.com/Anifyuli/suzune")
                        ToolTip.visible: hovered
                        ToolTip.delay: 600
                        ToolTip.text: "github.com/Anifyuli/suzune"
                    }
                }
            }
        }

        SectionLabel { text: qsTr("System") }
        Card {
            ColumnLayout {
                anchors.fill: parent
                spacing: 16
                SettingRow { title: qsTr("Audio server"); subtitle: eq.backend }
                SettingRow { title: qsTr("Output in use"); subtitle: eq.deviceLabel || qsTr("None") }
                SettingRow { title: qsTr("Command line"); subtitle: qsTr("Run \"suzune help\" for presets, tone and device control from a terminal.") }
                SettingRow {
                    title: qsTr("Technical details")
                    subtitle: qsTr("Versions of Qt, PipeWire, the compiler and your system, to paste into a bug report.")
                    Button {
                        text: qsTr("Copy")
                        Material.background: win.m3.secondaryContainer
                        Material.foreground: win.m3.secondaryContainerInk
                        Material.elevation: 0
                        onClicked: {
                            shell.copyText(["Suzune Simpletune " + Qt.application.version, "Audio server: " + eq.backend]
                                           .concat(shell.techStack.map(i => i.name + ": " + i.version)).join("\n"))
                            win.toast(qsTr("Technical details copied"))
                        }
                    }
                }
            }
        }

        SectionLabel { text: qsTr("Credits") }
        Card {
            ColumnLayout {
                anchors.fill: parent
                spacing: 16
                SettingRow { title: qsTr("Icons"); subtitle: qsTr("Google Material Icons & Material Symbols — Apache License 2.0") }
                SettingRow { title: qsTr("Font"); subtitle: qsTr("Roboto — SIL Open Font License 1.1") }
                SettingRow { title: qsTr("Inspired by"); subtitle: qsTr("AutoEQ's parametric presets and EasyEffects") }
            }
        }
    }

    // ------------------------------------------------------------- dialogs

    Dialog {
        id: saveDialog
        title: qsTr("Save preset")
        anchors.centerIn: parent
        modal: true
        standardButtons: Dialog.Save | Dialog.Cancel
        // implicitWidth, not width: the dialog sizes itself from its content's implicit
        // size, so a plain width left the field wider than the dialog around it.
        TextField {
            id: nameField
            implicitWidth: 320
            placeholderText: qsTr("Preset name")
            onAccepted: if (text.trim() !== "") saveDialog.accept()
        }
        onOpened: nameField.forceActiveFocus()
        Component.onCompleted: standardButton(Dialog.Save).enabled = Qt.binding(() => nameField.text.trim() !== "")
        onAccepted: if (!eq.savePreset(nameField.text)) win.toast(qsTr("Invalid name, or it belongs to a built-in preset"))
    }

    // Which AutoEQ download Suzune reads: autoeq.app offers a dozen formats and only
    // one of them fits, so say so before the file picker.
    Dialog {
        id: importHelp
        title: qsTr("Import from AutoEQ")
        anchors.centerIn: parent
        modal: true
        ColumnLayout {
            spacing: 12
            Label {
                Layout.preferredWidth: 420
                wrapMode: Text.WordWrap
                textFormat: Text.StyledText
                text: qsTr("1. Open <b>autoeq.app</b> and pick your headphones.<br>"
                         + "2. Under <i>Select equalizer app</i>, choose <b>EqualizerAPO ParametricEq</b>.<br>"
                         + "3. Download the file, then choose it here.")
            }
            Label {
                Layout.preferredWidth: 420
                wrapMode: Text.WordWrap
                color: win.m3.surfaceVariantInk
                font.pixelSize: 13
                text: qsTr("The file is named like \"… ParametricEQ.txt\" and has lines such as \"Filter 1: ON PK Fc 105 Hz Gain 5.5 dB Q 0.70\". GraphicEq, EasyEffects and the other formats can't be read.")
            }
            Label {
                Layout.preferredWidth: 420
                wrapMode: Text.WordWrap
                textFormat: Text.StyledText
                color: win.m3.surfaceVariantInk
                font.pixelSize: 13
                text: qsTr("Other sources in the same format: the parametric EQ export of <b>squig.link</b> graph sites, and the <b>… ParametricEQ.txt</b> files in the AutoEQ repository on GitHub.")
            }
            CheckBox { id: seenBox; text: qsTr("Don't show this again") }
        }
        footer: DialogButtonBox {
            Button {
                text: qsTr("Open autoeq.app")
                flat: true
                DialogButtonBox.buttonRole: DialogButtonBox.HelpRole
                onClicked: Qt.openUrlExternally("https://autoeq.app")
            }
            Button {
                text: qsTr("Cancel")
                flat: true
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
            Button {
                text: qsTr("Choose file…")
                flat: true
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
        }
        onAccepted: { if (seenBox.checked) hints.importHelpSeen = true; importDialog.open() }
    }

    // Find headphones in the AutoEQ repository and import their ParametricEQ in one click.
    Dialog {
        id: autoeqDialog
        title: qsTr("Find your headphones")
        anchors.centerIn: parent
        modal: true
        width: Math.min(520, win.width - 48)
        height: Math.min(560, win.height - 48)
        onOpened: { searchField.forceActiveFocus(); searchField.selectAll() }
        Connections {
            target: autoeq
            function onImported(preset, ok) {
                if (!ok) return // the error shows in the dialog
                autoeqDialog.close()
                win.toast(qsTr("Imported as \"%1\"").arg(preset))
            }
        }
        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            TextField {
                id: searchField
                Layout.fillWidth: true
                placeholderText: qsTr("Headphone or earphone model, e.g. HD 650")
                onTextChanged: searchDelay.restart()
                Timer { id: searchDelay; interval: 250; onTriggered: autoeq.search(searchField.text) }
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                visible: text !== ""
                color: autoeq.error ? win.m3.error : win.m3.surfaceVariantInk
                font.pixelSize: 12
                text: autoeq.error ? autoeq.error
                     : autoeq.busy ? qsTr("Loading…")
                     : searchField.text.trim() === "" ? qsTr("From the AutoEQ repository on GitHub, with its default target. autoeq.app has more targets: download from there and choose the file instead.")
                     : autoeq.results.length === 0 ? qsTr("Nothing found. Try fewer words, or only the model number.")
                     : ""
            }
            ListView {
                id: results
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: autoeq.results
                boundsBehavior: Flickable.StopAtBounds
                delegate: ItemDelegate {
                    required property var modelData
                    width: ListView.view.width
                    enabled: !autoeq.busy
                    onClicked: autoeq.importEntry(modelData.index)
                    contentItem: ColumnLayout {
                        spacing: 0
                        Label { text: modelData.name; font.pixelSize: 14; Layout.fillWidth: true; elide: Text.ElideRight }
                        Label { text: qsTr("by %1").arg(modelData.source); color: win.m3.surfaceVariantInk; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
                    }
                }
                BusyIndicator { anchors.centerIn: parent; running: autoeq.busy; visible: running }
            }
        }
        footer: DialogButtonBox {
            Button {
                text: qsTr("Choose file…")
                flat: true
                DialogButtonBox.buttonRole: DialogButtonBox.HelpRole
                onClicked: { autoeqDialog.close(); hints.importHelpSeen ? importDialog.open() : importHelp.open() }
            }
            Button {
                text: qsTr("Cancel")
                flat: true
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
        }
    }

    Dialog {
        id: changelogDialog
        title: qsTr("What's new")
        anchors.centerIn: parent
        modal: true
        width: Math.min(560, win.width - 48)
        height: Math.min(560, win.height - 48)
        standardButtons: Dialog.Close
        ScrollView {
            anchors.fill: parent
            clip: true
            Label {
                width: changelogDialog.availableWidth - 12
                // The first heading repeats the dialog title: drop it.
                text: shell.changelog().replace(/^# .*\n+/, "")
                textFormat: Text.MarkdownText
                wrapMode: Text.WordWrap
                color: win.m3.surfaceInk
                onLinkActivated: (url) => Qt.openUrlExternally(url)
            }
        }
    }

    Dialog {
        id: deleteDialog
        property string target
        // Outputs set to this preset in Settings > Preset per output.
        readonly property var outputs: eq.devicePresets.filter(d => d.preset === target).map(d => d.label)
        title: qsTr("Delete this preset?")
        anchors.centerIn: parent
        modal: true
        ColumnLayout {
            spacing: 12
            RowLayout {
                spacing: 12
                IconImage {
                    source: "data/icons/tune.svg"
                    sourceSize: Qt.size(22, 22)
                    color: win.m3.surfaceVariantInk
                }
                Label {
                    Layout.preferredWidth: 360
                    text: deleteDialog.target
                    font.pixelSize: 18
                    font.weight: Font.Medium
                    elide: Text.ElideRight
                }
            }
            Label {
                Layout.preferredWidth: 400
                wrapMode: Text.WordWrap
                color: win.m3.surfaceVariantInk
                text: qsTr("It's removed from your presets for good. This can't be undone, but you can import or save it again.")
            }
            Label {
                visible: deleteDialog.target === eq.preset
                Layout.preferredWidth: 400
                wrapMode: Text.WordWrap
                color: win.m3.surfaceVariantInk
                text: qsTr("It's the preset in use: the sound stays as it is until you pick another one.")
            }
            Label {
                visible: deleteDialog.outputs.length > 0
                Layout.preferredWidth: 400
                wrapMode: Text.WordWrap
                color: win.m3.surfaceVariantInk
                text: qsTr("Used by: %1").arg(deleteDialog.outputs.join(", "))
            }
        }
        footer: DialogButtonBox {
            Button {
                text: qsTr("Cancel")
                flat: true
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
            Button {
                text: qsTr("Delete")
                icon.source: "data/icons/White_Trash.svg"
                icon.width: 16; icon.height: 16
                icon.color: win.m3.errorInk
                Material.background: win.m3.error
                Material.foreground: win.m3.errorInk
                Material.elevation: 0
                DialogButtonBox.buttonRole: DialogButtonBox.DestructiveRole
                onClicked: { eq.deletePreset(deleteDialog.target); deleteDialog.close() }
            }
        }
    }

    FileDialog {
        id: importDialog
        title: qsTr("Import an AutoEQ ParametricEQ.txt")
        nameFilters: [qsTr("AutoEQ ParametricEQ (*.txt)"), qsTr("All files (*)")]
        onAccepted: win.toast(eq.importFile(selectedFile) ? qsTr("Imported as \"%1\"").arg(eq.preset)
                                                          : qsTr("Not a ParametricEQ file: on autoeq.app, choose \"EqualizerAPO ParametricEq\""))
    }

    FileDialog {
        id: exportDialog
        title: qsTr("Export preset")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "txt"
        nameFilters: [qsTr("AutoEQ ParametricEQ (*.txt)")]
        onAccepted: win.toast(eq.exportFile(selectedFile) ? qsTr("Preset exported") : qsTr("Could not write the file"))
    }

    // M3 snackbar.
    Popup {
        id: snack
        x: (win.width - width) / 2
        y: win.height - height - 24
        padding: 16
        background: Rectangle { radius: 4; color: win.m3.inverseSurface }
        Label { id: snackLabel; color: win.m3.inverseSurfaceInk; font.pixelSize: 14 }
        Timer { id: snackTimer; interval: 3000; onTriggered: snack.close() }
    }
}
