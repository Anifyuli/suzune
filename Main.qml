import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Controls.Material
import QtQuick.Dialogs
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: Math.min(sp(1080), Screen.desktopAvailableWidth || 1080)
    height: Math.min(sp(740), Screen.desktopAvailableHeight || 740)
    minimumWidth: Math.min(sp(980), Screen.desktopAvailableWidth || 980)
    minimumHeight: 580
    visible: true
    title: "Suzune Simpletune"
    font.family: shell.systemFont ? shell.systemFontFamily : "Roboto"
    font.pixelSize: sp(14)
    // Text, icons and the boxes that hold them follow the desktop's font size, as far as
    // the screen has room for the whole layout.
    readonly property real textScale: Math.min(shell.fontScale, Math.max(1, (Screen.desktopAvailableWidth || 980) / 980))
    function sp(n) { return Math.round(n * textScale) }

    // ------------------------------------------------------------ appearance
    // Stored in the app's own QSettings file, group [appearance].
    Settings {
        id: look
        category: "appearance"
        property string theme: "system"   // dark | light | system | desktop (its whole colour scheme)
        property string accent: "#8BD8A8" // a colour, or "system" for the desktop's accent
        property string visualizerStyle: "bars" // bars | peaks | mirror | dots | line | wave
    }
    // `suzune config theme light` and friends, on this running instance.
    Connections {
        target: shell
        function onAppearanceRequested(key, value) { look[key] = value }
    }
    Settings {
        id: hints
        category: "hints"
        property bool guideSeen: false
        property bool importHelpSeen: false // the AutoEQ "which file?" guide, until ticked off
    }
    SystemPalette { id: sysPalette; colorGroup: SystemPalette.Active }
    readonly property bool desktopColors: look.theme === "desktop"
    readonly property bool dark: desktopColors ? luminance(sysPalette.window) < 0.18
                               : look.theme === "system" ? shell.desktopDark
                                                         : look.theme !== "light"
    readonly property color seed: look.accent === "system" ? sysPalette.highlight : look.accent
    readonly property real hue: Math.max(0, seed.hslHue) // grey seeds have hue -1

    // Material 3 style scheme from the seed's hue (tones approximated in HSL; the
    // default green reproduces the original hand-picked dark palette).
    // "xInk" = M3 "on-x" (QML reserves on* names).
    function tone(s, l) { return Qt.hsla(win.hue, s, l, 1) }
    readonly property QtObject m3: desktopColors ? desktopScheme : accentScheme
    readonly property QtObject accentScheme: QtObject {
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
    // The same roles from the desktop's own colours. Those come in any contrast, so what has
    // to be read is moved towards the text colour until it can be.
    readonly property QtObject desktopScheme: QtObject {
        readonly property color ink: sysPalette.windowText
        readonly property color primary: win.legible(sysPalette.highlight, surfaceContainerHighest, ink)
        readonly property color primaryInk: win.contrast(primary, "#FFFFFF") >= win.contrast(primary, "#000000") ? "#FFFFFF" : "#000000"
        readonly property color primaryContainer: win.mix(surfaceContainerLow, sysPalette.highlight, 0.3)
        readonly property color primaryContainerInk: win.legible(ink, primaryContainer, primaryContainerEnd)
        readonly property color primaryContainerEnd: win.dark ? "#FFFFFF" : "#000000"
        readonly property color secondaryContainer: win.mix(sysPalette.window, sysPalette.highlight, 0.22)
        readonly property color secondaryContainerInk: win.legible(ink, secondaryContainer, primaryContainerEnd)
        readonly property color surface: sysPalette.window
        // Many schemes use one colour for windows and lists: the pane still has to show.
        readonly property color surfaceContainerLow: win.contrast(sysPalette.base, sysPalette.window) > 1.04 ? sysPalette.base : win.mix(sysPalette.window, ink, 0.03)
        readonly property color surfaceContainer: win.mix(surfaceContainerLow, ink, 0.04)
        readonly property color surfaceContainerHigh: win.mix(surfaceContainerLow, ink, 0.07)
        readonly property color surfaceContainerHighest: win.mix(surfaceContainerLow, ink, 0.1)
        readonly property color surfaceInk: ink
        readonly property color surfaceVariantInk: win.legible(win.mix(ink, sysPalette.window, 0.3), surfaceContainerHighest, ink)
        readonly property color outline: win.mix(sysPalette.window, ink, 0.5)
        readonly property color outlineVariant: win.mix(sysPalette.window, ink, 0.2)
        readonly property color error: win.accentScheme.error
        readonly property color errorInk: win.accentScheme.errorInk
        readonly property color inverseSurface: ink
        readonly property color inverseSurfaceInk: sysPalette.window
    }
    function alpha(c, a) { return Qt.rgba(c.r, c.g, c.b, a) }
    function mix(a, b, t) { return Qt.rgba(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, 1) }
    function luminance(c) { // WCAG
        const f = (v) => v <= 0.03928 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4)
        return 0.2126 * f(c.r) + 0.7152 * f(c.g) + 0.0722 * f(c.b)
    }
    function contrast(a, b) {
        const x = luminance(Qt.color(a)), y = luminance(Qt.color(b))
        return (Math.max(x, y) + 0.05) / (Math.min(x, y) + 0.05)
    }
    function legible(c, back, end) {
        for (let t = 0; t < 1; t += 0.1) if (contrast(mix(c, end, t), back) >= 4.5) return mix(c, end, t)
        return end
    }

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

    readonly property int tipDelay: 1200 // ms of resting on a control before its tooltip shows
    Timer { running: true; interval: 500; onTriggered: {
        if (eq.takeRestored()) win.toast(qsTr("Backup restored"))
        else if (!hints.guideSeen && eq.neverUsed()) guide.start()
    } }
    onVisibleChanged: if (!visible) eq.comparing = false // don't leave the EQ bypassed unseen
    function toast(msg) {
        snackLabel.text = msg; snack.open(); snackTimer.restart()
        if (snackLabel.Accessible.announce) snackLabel.Accessible.announce(msg) // Qt 6.8+
    }
    function setTip(button, text) { // a dialog's standard button
        button.ToolTip.text = text
        button.ToolTip.delay = win.tipDelay
        button.ToolTip.visible = Qt.binding(() => button.hovered)
    }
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

    property alias page: pages.currentIndex // main.cpp puts it back after an unload
    readonly property bool visualizing: shell.visualizer && pages.currentIndex !== 4 // not on About
    // Audio is only captured while it can be seen: the visualizer, or the level meter
    // on the Equalizer page.
    Binding {
        target: spectrum
        property: "active"
        value: (win.visualizing || pages.currentIndex === 0) && win.visible && win.visibility !== Window.Minimized
    }

    Shortcut { sequences: [StandardKey.Undo]; onActivated: eq.undo() }
    Shortcut { sequences: [StandardKey.Redo, "Ctrl+Shift+Z"]; onActivated: eq.redo() }

    Shortcut { sequence: "Ctrl+E"; onActivated: eq.comparing = !eq.comparing }

    // The tagline, penned letter by letter; after a while the letters drift off the same way
    // and the next line is written. Every Tagline shows this one state.
    QtObject {
        id: quill
        readonly property var lines: [
            // Victorian-flavoured phrases (no full stops: taglines, not sentences)
            qsTr("Thy sound, most finely tuned"),
            qsTr("For thine ears of discerning taste"),
            qsTr("To each apparatus, a most agreeable voice"),
            qsTr("Each note attended with the utmost care"),
            qsTr("Treble most splendid, bass most profound, I daresay"),
            qsTr("Come, lend thine ear to a gentler harmony"),
            qsTr("A most harmonious contrivance, upon my word")
        ]
        property int index: 0
        readonly property string line: lines[index]
        readonly property int trail: 6 // letters on the move at once
        readonly property int span: Math.max(...lines.map(l => l.length)) + trail
        property real pen: 0           // how far along the line it is, in letters
        property bool leaving: false
        // 0 = not written yet (or gone again), 1 = in place
        function ink(i) {
            const p = Math.max(0, Math.min(1, (pen - i) / trail)), e = p * p * (3 - 2 * p)
            return leaving ? 1 - e : e
        }
    }
    SequentialAnimation {
        running: win.visible // no point animating in the tray
        loops: Animation.Infinite
        ScriptAction { script: { quill.pen = 0; quill.leaving = false } }
        NumberAnimation { target: quill; property: "pen"; from: 0; to: quill.span; duration: quill.span * 38 } // 38 ms a letter
        PauseAnimation { duration: 6000 }
        ScriptAction { script: { quill.pen = 0; quill.leaving = true } }
        NumberAnimation { target: quill; property: "pen"; from: 0; to: quill.span; duration: quill.span * 16 }
        ScriptAction { script: { quill.pen = 0; quill.index = (quill.index + 1) % quill.lines.length; quill.leaving = false } }
    }

    // ------------------------------------------------------- top app bar
    header: ToolBar {
        Material.background: win.m3.surface
        Material.elevation: 0
        height: win.sp(64)
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 24
            anchors.rightMargin: 16
            spacing: 12
            ColumnLayout {
                Layout.alignment: Qt.AlignVCenter
                spacing: 0
                Label { text: "Suzune Simpletune"; font.pixelSize: win.sp(22); font.weight: Font.DemiBold }
                Tagline { font.pixelSize: win.sp(13) }
            }
            Item { Layout.fillWidth: true }
            // Current preset: plain text, not a button.
            RowLayout {
                spacing: 6
                Layout.rightMargin: 12 // line up with the content cards' right edge
                Layout.alignment: Qt.AlignVCenter
                IconImage {
                    source: "data/icons/star_fill.svg"
                    sourceSize: Qt.size(win.sp(16), win.sp(16))
                    color: win.m3.primary
                    Layout.alignment: Qt.AlignVCenter
                }
                Label {
                    text: qsTr("Preset")
                    font.pixelSize: win.sp(14)
                    color: win.m3.surfaceVariantInk
                    Layout.alignment: Qt.AlignVCenter
                }
                Label {
                    text: eq.presetTitle(eq.preset) + (eq.modified ? qsTr(" (modified)") : "")
                    font.pixelSize: win.sp(14)
                    font.weight: Font.Medium
                    color: win.m3.surfaceInk
                    elide: Text.ElideRight
                    Layout.maximumWidth: win.sp(240)
                    Layout.alignment: Qt.AlignVCenter
                }
            }
        }
    }

    // Every "ToolTip.text" shares one tooltip: dress it in the accent colour.
    Item {
        id: tipStyle
        readonly property ToolTip shared: ToolTip.toolTip
        Component.onCompleted: {
            const popup = shared.background.parent // the item that moves with the tooltip: both parts live in it
            shared.background = tipBack.createObject(popup)
            shared.contentItem = tipText.createObject(popup)
        }
        Component { id: tipBack; Rectangle { implicitHeight: 32; radius: 8; color: win.m3.primary } }
        Component {
            id: tipText
            Text {
                text: tipStyle.shared.text
                font.family: win.font.family
                font.pixelSize: win.sp(12)
                font.weight: Font.Medium
                color: win.m3.primaryInk
                wrapMode: Text.WordWrap
                verticalAlignment: Text.AlignVCenter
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
            Layout.preferredWidth: win.sp(256)
            Layout.maximumWidth: win.sp(256)
            Layout.minimumWidth: win.sp(256)
            Layout.margins: 12
            spacing: 6

            NavItem { text: qsTr("Equalizer"); tip: qsTr("Sliders, tone knobs and filters"); index: 0; iconName: "tune"; iconActive: "tune_fill" }
            // Material Symbols: outlined at rest, filled when active (M3 navigation).
            NavItem { text: qsTr("Presets"); tip: qsTr("Pick, save, import and export presets"); index: 1; iconName: "star"; iconActive: "star_fill" }
            NavItem { text: qsTr("Apps"); tip: qsTr("Volume, mute and exclude for each app"); index: 2; iconName: "speaker"; iconActive: "speaker_fill" }
            NavItem { text: qsTr("Settings"); tip: qsTr("Output, startup and appearance"); index: 3; iconName: "settings"; iconActive: "settings_fill" }
            NavItem { text: qsTr("About"); tip: qsTr("Version, credits and technical details"); index: 4; iconName: "info"; iconActive: "info_fill" }
            Item { Layout.fillHeight: true }

            Compare { Layout.fillWidth: true; Layout.bottomMargin: 6 }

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
                        width: win.sp(40); height: width; radius: width / 2
                        color: win.m3.secondaryContainer
                        IconImage {
                            anchors.centerIn: parent
                            source: "data/icons/" + win.kindIcon(eq.deviceKind) + ".svg"
                            sourceSize: Qt.size(win.sp(22), win.sp(22))
                            color: win.m3.secondaryContainerInk
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label { text: qsTr("Output"); color: win.m3.primary; font.pixelSize: win.sp(12); font.weight: Font.Medium }
                        Label {
                            text: eq.deviceLabel || qsTr("No output found")
                            font.pixelSize: win.sp(14)
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            maximumLineCount: 3
                        }
                        Label {
                            text: eq.deviceKind + (eq.output ? qsTr(" · pinned") : qsTr(" · automatic"))
                            color: win.m3.surfaceVariantInk
                            font.pixelSize: win.sp(12)
                        }
                    }
                }
            }
        }

        // ---------------------------------------------------------- content
        ColumnLayout {
            id: contentCol
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: 12
            Layout.bottomMargin: 12 // same as the sidebar, so both bottoms line up
            Layout.rightMargin: 16
            spacing: 12

            Rectangle {
                Layout.fillWidth: true
                visible: win.visualizing
                implicitHeight: 128
                radius: 12
                color: win.m3.surfaceContainerLow
                SpectrumView { anchors.fill: parent; anchors.margins: 12 }
            }

            Rectangle {
                visible: shell.updated
                Layout.fillWidth: true
                implicitHeight: updateRow.implicitHeight + 16
                radius: 12
                color: win.m3.secondaryContainer
                RowLayout {
                    id: updateRow
                    anchors.fill: parent
                    anchors.margins: 8
                    anchors.leftMargin: 16
                    spacing: 12
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: win.m3.secondaryContainerInk
                        font.pixelSize: win.sp(13)
                        text: qsTr("Suzune was updated. Restart it to use the new version; the sound pauses for a moment.")
                    }
                    TextButton {
                        text: qsTr("Restart")
                        tip: qsTr("Close Suzune and open the new version")
                        Material.foreground: win.m3.secondaryContainerInk
                        onClicked: shell.restartRequested()
                    }
                }
            }

            // Main pane: pages scroll inside it.
            Rectangle {
                id: pane
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 12
                color: win.m3.surfaceContainerLow
                clip: true
                StackLayout {
                    id: pages
                    anchors.fill: parent
                    anchors.margins: 12
                    currentIndex: 0
                    onCurrentIndexChanged: win.armed = null
                    LazyPage { sourceComponent: Component { EqualizerPage {} } }
                    LazyPage { sourceComponent: Component { PresetsPage {} } }
                    LazyPage { sourceComponent: Component { AppsPage {} } }
                    LazyPage { sourceComponent: Component { SettingsPage {} } }
                    LazyPage { sourceComponent: Component { AboutPage {} } }
                }
            }
        }
    }

    // ---------------------------------------------------------- components

    // Built on the first visit, then kept: pages nobody opens cost no memory.
    component LazyPage: Loader {
        readonly property bool current: StackLayout.isCurrentItem
        active: false
        onCurrentChanged: if (current) active = true
        Component.onCompleted: if (current) active = true
    }

    component Tagline: Item {
        id: tag
        property font font
        font.family: "serif" // book lettering, whatever the interface font is
        font.italic: true
        Accessible.role: Accessible.StaticText
        Accessible.name: quill.line
        implicitWidth: metrics.advanceWidth(quill.line)
        implicitHeight: metrics.height
        FontMetrics { id: metrics; font: tag.font }
        Repeater {
            model: Array.from(quill.line)
            delegate: Label {
                required property string modelData
                required property int index
                readonly property real ink: quill.ink(index)
                text: modelData
                x: metrics.advanceWidth(quill.line.slice(0, index)) // as spaced in the whole line
                font: tag.font
                color: win.m3.primary
                opacity: ink
                transform: Translate { y: (quill.leaving ? -7 : 7) * (1 - ink) } // up from below, off upwards
                Accessible.ignored: true
            }
        }
    }

    component NavItem: ItemDelegate {
        id: nav
        required property int index
        property string iconName
        property string iconActive: iconName
        property string tip
        ToolTip.visible: hovered && tip !== ""
        ToolTip.delay: win.tipDelay
        ToolTip.text: tip
        Accessible.description: tip
        readonly property bool current: pages.currentIndex === index
        Layout.fillWidth: true
        implicitHeight: win.sp(56)
        leftPadding: 16
        focusPolicy: Qt.StrongFocus // list items skip Tab by default
        onClicked: pages.currentIndex = index
        Accessible.role: Accessible.PageTab
        Accessible.selectable: true
        Accessible.selected: current
        background: Rectangle {
            radius: height / 2
            color: nav.current ? win.m3.secondaryContainer
                               : nav.hovered ? win.alpha(win.m3.surfaceInk, 0.08) : "transparent"
            FocusRing { control: nav }
        }
        contentItem: RowLayout {
            spacing: 12
            IconImage {
                source: "data/icons/" + (nav.current ? nav.iconActive : nav.iconName) + ".svg"
                sourceSize: Qt.size(win.sp(24), win.sp(24))
                color: nav.current ? win.m3.secondaryContainerInk : win.m3.surfaceVariantInk
            }
            Label {
                text: nav.text
                Layout.fillWidth: true
                font.pixelSize: win.sp(14)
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

    // Qt's Material style dims with white in a dark theme, which washes the window out.
    component ModalDialog: Dialog {
        modal: true
        Material.background: win.m3.surfaceContainerHigh // apart from the dimmed window
        Overlay.modal: Rectangle {
            color: Qt.rgba(0, 0, 0, win.dark ? 0.6 : 0.4)
            Behavior on opacity { NumberAnimation { duration: 150 } }
        }
    }

    // A slim pill with no track: the style's own bar is 15 px of grey.
    component ThinBar: ScrollBar {
        id: bar
        padding: 2
        minimumSize: 0.08
        background: Item {}
        contentItem: Rectangle {
            implicitWidth: 4; implicitHeight: 4
            radius: 2
            visible: bar.size < 1
            color: win.alpha(win.m3.surfaceInk, bar.pressed ? 0.6 : bar.hovered ? 0.45 : 0.25)
        }
    }

    component Page: Flickable {
        id: page
        default property alias content: col.data
        contentHeight: col.implicitHeight + 8
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        // In the empty margin between the pane and the window's edge, clear of the content.
        ScrollBar.vertical: ThinBar {
            parent: win.contentItem
            visible: page.visible
            x: contentCol.x + contentCol.width + (16 - width) / 2
            y: contentCol.y + pane.y
            height: pane.height
        }
        // The page's Flickable takes clicks on its empty space, so the
        // "deselect on empty space" handler lives here as well as on the window.
        TapHandler { onTapped: win.armed = null }
        // Tab brings the control it lands on into view.
        Connections {
            target: win
            function onActiveFocusItemChanged() { Qt.callLater(page.reveal) }
        }
        function reveal() {
            const it = win.activeFocusItem
            if (!it || ![Qt.TabFocusReason, Qt.BacktabFocusReason].includes(it.focusReason)) return
            let p = it
            while (p && p !== col) p = p.parent
            if (!p) return
            const top = it.mapToItem(col, 0, 0).y - 24, bottom = top + it.height + 48
            if (top < contentY) contentY = Math.max(0, top)
            else if (bottom > contentY + height) contentY = Math.max(0, Math.min(contentHeight, bottom) - height)
        }
        ColumnLayout {
            id: col
            width: parent.width
            spacing: 12
        }
    }

    // Every labelled button on a page: one shape, one icon size. "tonal" for what the page is
    // for (save, add), "outline" for the rest, "danger" for what can't be undone. Dialogs use
    // flat text buttons.
    // A wide button with a title and a line under it, and a magnifier: it opens a search.
    component FindCard: Button {
        id: find
        property string subtitle
        Layout.fillWidth: true
        Layout.fillHeight: true // as tall as its neighbour
        padding: 16
        topInset: 0; bottomInset: 0
        Accessible.description: subtitle
        contentItem: RowLayout {
            spacing: 16
            IconImage {
                source: find.icon.source
                sourceSize: Qt.size(win.sp(28), win.sp(28))
                color: win.m3.primary
            }
            ColumnLayout {
                spacing: 2
                Label { text: find.text; font.pixelSize: win.sp(16); font.weight: Font.Medium; Layout.fillWidth: true; elide: Text.ElideRight }
                Label { text: find.subtitle; color: win.m3.surfaceVariantInk; font.pixelSize: win.sp(12); Layout.fillWidth: true; wrapMode: Text.WordWrap }
            }
            IconImage {
                source: "data/icons/search.svg"
                sourceSize: Qt.size(win.sp(20), win.sp(20))
                color: win.m3.surfaceVariantInk
            }
        }
        background: Rectangle {
            radius: 16
            color: win.m3.surfaceContainerHigh
            border.width: find.visualFocus ? 2 : 0
            border.color: win.m3.primary
            Rectangle { // hover, press
                anchors.fill: parent
                radius: parent.radius
                color: win.alpha(win.m3.surfaceInk, find.down ? 0.12 : find.hovered ? 0.08 : 0)
            }
        }
    }

    component ActionButton: Button {
        id: action
        property string tip
        ToolTip.visible: hovered && tip !== ""
        ToolTip.delay: win.tipDelay
        ToolTip.text: tip
        Accessible.description: tip
        property string kind: "tonal"
        readonly property color ink: kind === "tonal" ? win.m3.primaryContainerInk : kind === "danger" ? win.m3.errorInk : win.m3.primary
        icon.width: win.sp(18); icon.height: win.sp(18)
        icon.color: enabled ? ink : Material.hintTextColor
        leftPadding: icon.source.toString() ? 16 : 24
        rightPadding: 24
        // Not through Material.foreground: a dialog's button box puts its own over it when
        // the theme changes, which left green on red.
        contentItem: IconLabel {
            spacing: action.spacing
            mirrored: action.mirrored
            display: action.display
            icon: action.icon
            text: action.text
            font: action.font
            color: action.icon.color
        }
        background: Rectangle {
            implicitWidth: 64
            implicitHeight: win.sp(action.Material.buttonHeight)
            radius: height / 2
            color: action.kind === "outline" ? "transparent"
                 : !action.enabled ? win.alpha(win.m3.surfaceInk, 0.12)
                 : action.kind === "danger" ? win.m3.error : win.m3.primaryContainer
            border.width: action.kind === "outline" ? 1 : 0
            border.color: action.enabled ? win.m3.outline : win.alpha(win.m3.surfaceInk, 0.12)
            Rectangle { // hover, keyboard focus, press
                anchors.fill: parent
                radius: parent.radius
                color: action.ink
                opacity: action.down ? 0.16 : action.visualFocus ? 0.12 : action.hovered ? 0.08 : 0
                Behavior on opacity { NumberAnimation { duration: 100 } }
            }
        }
    }

    component TextButton: Button { // dialogs and banners
        property string tip
        flat: true
        ToolTip.visible: hovered && tip !== ""
        ToolTip.delay: win.tipDelay
        ToolTip.text: tip
        Accessible.description: tip
    }

    component IconButton: ToolButton {
        implicitWidth: win.sp(48)
        implicitHeight: win.sp(48)
        property string tip // tooltip, and what a screen reader says
        Accessible.name: tip
        ToolTip.visible: hovered || visualFocus
        ToolTip.delay: win.tipDelay
        ToolTip.text: tip
    }

    // Where the keyboard is, for controls that draw their own background.
    component FocusRing: Rectangle {
        required property Item control
        anchors.fill: parent
        radius: height / 2
        visible: control.visualFocus
        color: "transparent"
        border.color: win.m3.primary
        border.width: 2
    }

    component SectionLabel: Label {
        id: section
        property string iconName // on Settings and About, to find a section at a glance
        Accessible.role: Accessible.Heading
        Layout.topMargin: 8
        Layout.leftMargin: 4
        leftPadding: iconName ? win.sp(22) + 10 : 0
        color: win.m3.primary
        font.pixelSize: win.sp(iconName ? 16 : 14)
        font.weight: Font.Medium
        IconImage {
            visible: section.iconName !== ""
            anchors.verticalCenter: parent.verticalCenter
            source: section.iconName ? "data/icons/" + section.iconName + ".svg" : ""
            sourceSize: Qt.size(win.sp(22), win.sp(22))
            color: section.color
        }
    }

    // M3 list item: headline, supporting text, trailing control.
    component SettingRow: GridLayout {
        property string title
        property string subtitle
        default property alias control: holder.data
        Component.onCompleted: { // a screen reader says the row's title for its switch or list
            const c = holder.children[0]
            if (!c || c.text || c instanceof Row) return
            c.Accessible.name = Qt.binding(() => title)
            c.Accessible.description = Qt.binding(() => subtitle)
        }
        Layout.fillWidth: true
        // A wide control goes below its text when the window is too narrow for both.
        columns: width - holder.implicitWidth < win.sp(160) ? 1 : 2
        columnSpacing: 16
        rowSpacing: 8
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Label { text: title; font.pixelSize: win.sp(16); Layout.fillWidth: true; wrapMode: Text.WordWrap }
            Label { text: subtitle; visible: text; color: win.m3.surfaceVariantInk; font.pixelSize: win.sp(14); Layout.fillWidth: true; wrapMode: Text.WordWrap }
        }
        Item { id: holder; implicitWidth: childrenRect.width; implicitHeight: childrenRect.height }
    }

    // M3 segmented button (single select).
    component Segmented: Item {
        id: seg
        property var options: []
        property var tips: [] // one per option
        property int current: 0
        property bool fill: false // share the whole width
        signal picked(int index)
        Accessible.role: Accessible.Grouping
        implicitHeight: win.sp(40)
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
                    implicitHeight: win.sp(40)
                    width: seg.fill ? seg.width / seg.options.length : implicitWidth
                    implicitWidth: Math.max(win.sp(108), segRow.implicitWidth + 32)
                    onClicked: seg.picked(index)
                    ToolTip.visible: hovered
                    ToolTip.delay: win.tipDelay
                    ToolTip.text: seg.tips[index] ?? ""
                    Accessible.description: ToolTip.text
                    Accessible.role: Accessible.RadioButton
                    Accessible.name: modelData
                    Accessible.checkable: true
                    Accessible.checked: on
                    background: Item {
                        // Pill fill, squared off on the inner edges.
                        opacity: segBtn.fillOpacity
                        layer.enabled: opacity > 0 && opacity < 1
                        Rectangle { anchors.fill: parent; radius: height / 2; color: segBtn.fill }
                        Rectangle { visible: segBtn.index > 0; width: parent.width / 2; height: parent.height; color: segBtn.fill }
                        Rectangle { visible: segBtn.index < seg.options.length - 1; x: parent.width / 2; width: parent.width / 2; height: parent.height; color: segBtn.fill }
                    }
                    FocusRing { control: segBtn }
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
                                sourceSize: Qt.size(win.sp(18), win.sp(18))
                                color: win.m3.secondaryContainerInk
                            }
                            Label {
                                text: segBtn.modelData
                                font.pixelSize: win.sp(14)
                                font.weight: Font.Medium
                                color: segBtn.on ? win.m3.secondaryContainerInk : win.m3.surfaceInk
                            }
                        }
                    }
                }
            }
        }
        Rectangle { anchors.fill: parent; radius: height / 2; color: "transparent"; border.color: win.m3.outline }
    }

    // AutoEQ-style knob: value in the middle, label underneath.
    // Wraps a Slider/Dial: click once to select it, then drag or scroll to change it.
    // Ctrl + drag / Ctrl + wheel = fine, 10x slower steps.
    // Never writes control.value (that would break its binding): emits the new value instead.
    // A/B: the sound without Suzune and with it, equally loud.
    component Compare: Segmented {
        enabled: eq.enabled
        opacity: enabled ? 1 : 0.5
        layer.enabled: !enabled // fade it as one picture, or the overlapping shapes show
        fill: true
        options: [qsTr("Original"), qsTr("With EQ")]
        tips: [qsTr("The sound without Suzune, just as loud, for a fair comparison (Ctrl+E)"),
               qsTr("The sound with your settings (Ctrl+E)")]
        current: eq.comparing ? 0 : 1
        onPicked: (i) => eq.comparing = i === 0
        Accessible.name: qsTr("Compare")
    }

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
            visible: parent.isArmed || control.visualFocus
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
            implicitWidth: win.sp(96)
            implicitHeight: win.sp(96)
            inputMode: Dial.Vertical
            from: knob.logScale ? Math.log(knob.from) : knob.from
            to: knob.logScale ? Math.log(knob.to) : knob.to
            stepSize: knob.logScale ? 0 : knob.step
            value: knob.logScale ? Math.log(knob.value) : knob.value
            onMoved: knob.moved(knob.shown())
            Accessible.name: knob.label
            Accessible.description: knob.shown().toFixed(knob.decimals) + " " + knob.unit
            FineDrag { control: dial; knob: true; onAdjusted: (v) => knob.moved(knob.logScale ? Math.exp(v) : v) }
            Column {
                anchors.centerIn: parent
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: knob.shown().toFixed(knob.decimals)
                    font.pixelSize: win.sp(16)
                    font.weight: Font.Medium
                }
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: knob.unit
                    visible: text
                    color: win.m3.surfaceVariantInk
                    font.pixelSize: win.sp(11)
                }
            }
        }
        Label { // click the name to select the knob, like clicking the knob itself
            text: knob.label
            Layout.alignment: Qt.AlignHCenter
            color: win.armed === dial ? win.m3.primary : win.m3.surfaceVariantInk
            font.pixelSize: win.sp(12)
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
        Accessible.role: Accessible.Graphic
        Accessible.name: qsTr("Frequency response")
        opacity: preset === "" && eq.comparing ? 0.35 : 1 // not what you hear right now
        Accessible.ignored: preset !== "" // part of a preset's button

        // The numbers have margins of their own, so the curve never runs over them.
        readonly property real plotLeft: grid ? win.sp(32) : 0
        readonly property real plotHeight: height - (grid ? win.sp(20) : 0)
        function fx(f) { return plotLeft + Math.log(f / 20) / Math.log(1000) * (width - plotLeft) }
        function fy(v) { return plotHeight / 2 - Math.max(-range, Math.min(range, v)) / range * (plotHeight / 2 - 6) }

        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const pts = eq.response(Math.max(2, Math.round((width - plotLeft) / 2)), preset)
            if (pts.length < 2) return
            if (grid) {
            ctx.lineWidth = 1
            ctx.strokeStyle = win.alpha(win.m3.outlineVariant, 0.6)
            ctx.fillStyle = win.m3.surfaceVariantInk
            ctx.font = win.sp(11) + "px '" + win.font.family + "'"
            for (const f of [50, 100, 200, 500, 1000, 2000, 5000, 10000]) {
                ctx.beginPath(); ctx.moveTo(fx(f), 0); ctx.lineTo(fx(f), plotHeight); ctx.stroke()
                ctx.textAlign = "center"
                ctx.fillText(win.hz(f), fx(f), height - 4)
            }
            for (const v of [-12, -6, 0, 6, 12]) {
                ctx.beginPath(); ctx.moveTo(plotLeft, fy(v)); ctx.lineTo(width, fy(v)); ctx.stroke()
                ctx.textAlign = "right"
                ctx.fillText((v > 0 ? "+" : v < 0 ? "−" : "") + Math.abs(v), plotLeft - 8, fy(v) + win.sp(4))
            }
            } else {
                ctx.lineWidth = 1
                ctx.strokeStyle = win.alpha(win.m3.outlineVariant, 0.6)
                ctx.beginPath(); ctx.moveTo(0, fy(0)); ctx.lineTo(width, fy(0)); ctx.stroke()
            }

            const path = () => {
                ctx.beginPath()
                ctx.moveTo(plotLeft, fy(pts[0]))
                for (let i = 1; i < pts.length; ++i) ctx.lineTo(plotLeft + i / (pts.length - 1) * (width - plotLeft), fy(pts[i]))
            }
            path()
            ctx.lineTo(width, plotHeight); ctx.lineTo(plotLeft, plotHeight); ctx.closePath()
            const grad = ctx.createLinearGradient(0, 0, 0, plotHeight)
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
        readonly property string themeKey: win.m3.primary + win.m3.surfaceVariantInk + win.font.family + plotLeft // repaint on accent, theme or font change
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
    // Material 3: flat theme colours, chunky pills that rest as dots and turn from the
    // container tone to primary as they get louder.
    component SpectrumView: Canvas {
        id: spec
        // "peaks": where each bar's marker is, how long it still rests, how fast it falls.
        property var caps: []
        function dropCaps() {
            caps = spectrum.bars.map((v, i) => {
                const c = caps[i]
                if (!c || v >= c.at) return { at: v, rest: 12, speed: 0 }
                if (c.rest > 0) return { at: c.at, rest: c.rest - 1, speed: 0 }
                return { at: Math.max(v, c.at - c.speed), rest: 0, speed: c.speed + 0.002 }
            })
        }
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const all = spectrum.bars
            // Neighbours share a pill (the louder one counts) until there is room for each.
            const group = width / all.length < 18 ? 2 : 1
            const grouped = (list) => {
                const out = []
                for (let i = 0; i < list.length; i += group) out.push(Math.max(...list.slice(i, i + group)))
                return out
            }
            const bars = grouped(all)
            if (!bars.length) return
            const w = width / bars.length

            if (look.visualizerStyle === "wave") { // a ribbon around the centre line, a brighter one inside
                const pts = [0, ...bars, 0], step = width / (pts.length - 1) // pointed at both ends
                for (const [size, color] of [[1, win.m3.secondaryContainer], [0.55, win.m3.primary]]) {
                    const y = (i, side) => height / 2 + side * (1 + pts[i] * size * (height / 2 - 1))
                    ctx.beginPath()
                    ctx.moveTo(0, height / 2)
                    for (let i = 1; i < pts.length - 1; ++i)
                        ctx.quadraticCurveTo(i * step, y(i, -1), (i + 0.5) * step, (y(i, -1) + y(i + 1, -1)) / 2)
                    ctx.lineTo(width, height / 2)
                    for (let i = pts.length - 2; i > 0; --i)
                        ctx.quadraticCurveTo(i * step, y(i, 1), (i - 0.5) * step, (y(i, 1) + y(i - 1, 1)) / 2)
                    ctx.closePath()
                    ctx.fillStyle = color
                    ctx.fill()
                }
                return
            }

            if (look.visualizerStyle === "dots") { // an LED panel: unlit dots stay faintly visible
                const rows = Math.max(3, Math.floor(height / 13)), pitch = height / rows
                const d = Math.min(w, pitch) * 0.7, dw = Math.max(d, w * 0.64)
                for (let i = 0; i < bars.length; ++i) {
                    const lit = Math.round(bars[i] * rows)
                    for (let r = 0; r < rows; ++r) {
                        ctx.fillStyle = r < lit ? win.mix(win.m3.secondaryContainer, win.m3.primary, 0.45 + 0.55 * r / (rows - 1))
                                                : win.alpha(win.m3.secondaryContainer, 0.45)
                        ctx.beginPath()
                        ctx.roundedRect(i * w + (w - dw) / 2, height - (r + 0.5) * pitch - d / 2, dw, d, d / 2, d / 2)
                        ctx.fill()
                    }
                }
                return
            }

            if (look.visualizerStyle === "line") { // smooth curve through the bar tops
                const y = (i) => height - 2 - bars[i] * (height - 4)
                const curve = () => {
                    ctx.beginPath()
                    ctx.moveTo(2, y(0))
                    for (let i = 0; i < bars.length - 1; ++i)
                        ctx.quadraticCurveTo((i + 0.5) * w, y(i), (i + 1) * w, (y(i) + y(i + 1)) / 2)
                    ctx.lineTo(width - 2, y(bars.length - 1))
                }
                curve()
                ctx.lineTo(width - 2, height); ctx.lineTo(2, height); ctx.closePath()
                ctx.fillStyle = win.m3.secondaryContainer
                ctx.fill()
                curve()
                ctx.lineWidth = 4
                ctx.lineCap = ctx.lineJoin = "round"
                ctx.strokeStyle = win.m3.primary
                ctx.stroke()
                return
            }

            const mirror = look.visualizerStyle === "mirror" // grows both ways from the centre line
            const bw = w * 0.64
            const tops = look.visualizerStyle === "peaks" ? grouped(caps.map(c => c.at)) : []
            const capRoom = tops.length ? 8 : 0 // the marker floats above its bar
            for (let i = 0; i < bars.length; ++i) {
                const h = bw + bars[i] * (height - bw - capRoom)
                if (capRoom) {
                    ctx.fillStyle = win.m3.primary
                    ctx.beginPath()
                    ctx.roundedRect(i * w + (w - bw) / 2, (1 - tops[i]) * (height - bw - capRoom), bw, 4, 2, 2)
                    ctx.fill()
                }
                ctx.fillStyle = win.mix(win.m3.secondaryContainer, win.m3.primary, Math.min(1, bars[i] * 1.6))
                ctx.beginPath()
                ctx.roundedRect(i * w + (w - bw) / 2, mirror ? (height - h) / 2 : height - h, bw, h, bw / 2, bw / 2)
                ctx.fill()
            }
        }
        onWidthChanged: requestPaint()
        Connections { target: look; function onVisualizerStyleChanged() { spec.caps = []; spec.requestPaint() } }
        Connections { target: spectrum; function onBarsChanged() { if (look.visualizerStyle === "peaks") spec.dropCaps(); spec.requestPaint() } }
        readonly property string themeKey: win.m3.primary + win.m3.secondaryContainer
        onThemeKeyChanged: requestPaint()
    }

    // --------------------------------------------------------------- pages

    // dB scale beside the sliders, lined up with the handle's travel.
    component DbScale: Item {
        id: dbScale
        property bool trailing: false // right-hand side: labels hug the sliders
        property Slider ref: null // the first slider
        width: win.sp(30)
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
                font.pixelSize: win.sp(10)
                color: win.m3.outline
                Accessible.ignored: true // the sliders say their own value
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
            // As wide as its widest text: the knobs beside it must not move with the level.
            Layout.preferredWidth: Math.ceil(Math.max(...[qsTr("Clipping"), qsTr("%1 dB").arg(-88), qsTr("Level")].map(t => meterText.advanceWidth(t)))) + 2
            horizontalAlignment: Text.AlignHCenter
            FontMetrics { id: meterText; font.family: win.font.family; font.pixelSize: win.sp(12); font.weight: Font.Medium }
            Layout.alignment: Qt.AlignHCenter
            text: spectrum.clipped ? qsTr("Clipping") : spectrum.peak > -89 ? qsTr("%1 dB").arg(spectrum.peak.toFixed(0)) : qsTr("Level")
            color: spectrum.clipped ? win.m3.error : win.m3.surfaceVariantInk
            font.pixelSize: win.sp(12)
            font.weight: Font.Medium
        }
        HoverHandler { id: meterHover }
        ToolTip.visible: meterHover.hovered
        ToolTip.delay: win.tipDelay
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
        readonly property int gap: 4
        // Wide enough for one-band region names ("Presence"), narrower in a small window.
        readonly property int colW: Math.max(win.sp(40), Math.min(win.sp(64), (width - 2 * win.sp(30) - 11 * gap) / 10))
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
                    height: win.sp(24)
                    radius: height / 2
                    color: lit ? win.m3.secondaryContainer : chipHover.hovered ? win.alpha(win.m3.surfaceInk, 0.10) : win.alpha(win.m3.surfaceInk, 0.05)
                    HoverHandler { id: chipHover; cursorShape: Qt.PointingHandCursor }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: geq.pickRegion(parent.index) }
                    Label {
                        anchors.centerIn: parent
                        horizontalAlignment: Text.AlignHCenter
                        text: parent.modelData.name
                        font.pixelSize: win.sp(11)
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
                        font.pixelSize: win.sp(12)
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
                        onActiveFocusChanged: if (activeFocus) geq.hot = gcol.index
                        Accessible.name: gcol.modelData + " Hz"
                        Accessible.description: win.db(value) + " dB"
                        FineDrag { control: gs; span: gs.height; onAdjusted: (v) => eq.setTone(gcol.key, v) }
                        // Follows preset loads / reset, but not while the user drags.
                        Binding on value { value: eq.tone[gcol.key] ?? 0; when: !gs.pressed; restoreMode: Binding.RestoreNone }
                    }
                    Label {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: win.hz(gcol.modelData)
                        font.pixelSize: win.sp(12)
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
            FontMetrics { id: guideMetrics; font.pixelSize: win.sp(12) }
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignTop
            wrapMode: Text.WordWrap
            color: win.m3.surfaceVariantInk
            font.pixelSize: win.sp(12)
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
                SectionLabel { text: qsTr("Equalizer"); Layout.fillWidth: true; elide: Text.ElideRight }
                IconButton {
                    icon.source: "data/icons/undo.svg"
                    icon.width: win.sp(24); icon.height: win.sp(24)
                    enabled: eq.canUndo
                    onClicked: eq.undo()
                    tip: qsTr("Undo (Ctrl+Z)")
                }
                IconButton {
                    icon.source: "data/icons/redo.svg"
                    icon.width: win.sp(24); icon.height: win.sp(24)
                    enabled: eq.canRedo
                    onClicked: eq.redo()
                    tip: qsTr("Redo (Ctrl+Shift+Z)")
                }
                // Save the whole sound (sliders, tone knobs, filters, preamp) as a preset.
                ActionButton {
                    visible: !eq.isBuiltin(eq.preset)
                    enabled: eq.modified
                    text: qsTr("Save")
                    onClicked: if (eq.savePreset(eq.preset)) win.toast(qsTr("Saved \"%1\"").arg(eq.preset))
                    tip: qsTr("Update \"%1\" with the current sound").arg(eq.preset)
                }
                ActionButton {
                    text: qsTr("Save as…")
                    tip: qsTr("Save the current sound as a new preset")
                    icon.source: "data/icons/Add_Icon.svg"
                    onClicked: { nameField.text = eq.isBuiltin(eq.preset) ? "" : eq.preset; saveDialog.open() }
                }
                ActionButton {
                    kind: "outline"
                    text: qsTr("Reset")
                    // Back to the active preset as saved: drops every tweak made since
                    // (sliders, tone, filters, preamp). If that preset is gone, just flatten the sliders.
                    enabled: eq.modified
                    onClicked: { if (!eq.loadPreset(eq.preset)) for (const k of graphic.keys) eq.setTone(k, 0) }
                    tip: qsTr("Undo your changes: back to \"%1\" as saved").arg(eq.presetTitle(eq.preset))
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
                        font.pixelSize: win.sp(13)
                        // Sliders/knobs at 0: the preset is all filters (an old import, or one
                        // made in Advanced). Otherwise the filters only hold detail the sliders can't draw.
                        readonly property bool controlsShow: Object.keys(eq.tone).some(k => k !== "auto_preamp" && /gain|^g\d/.test(k) && eq.tone[k] !== 0)
                        readonly property string filters: eq.bands.length === 1 ? qsTr("1 filter") : qsTr("%1 filters").arg(eq.bands.length)
                        text: controlsShow
                              ? qsTr("The sliders and knobs show \"%1\". %2 in Advanced keep the narrow details they can't draw, so it sounds exactly as designed.").arg(eq.presetTitle(eq.preset)).arg(filters)
                              : qsTr("\"%1\" is shaped by %2, shown in the curve above. The sliders and knobs start at 0 and fine-tune on top of them.").arg(eq.presetTitle(eq.preset)).arg(filters)
                    }
                    TextButton {
                        text: qsTr("Show filters")
                        tip: qsTr("Switch to Advanced to see and edit the filters")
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
                ActionButton {
                    kind: "outline"
                    // Like the Equalizer's Reset, but only for the knobs: back to the active
                    // preset's tone as saved; the sliders and filters stay as they are.
                    readonly property var saved: { eq.presets; eq.preset; return eq.presetTone(eq.preset) }
                    readonly property var keys: Object.keys(saved).filter(k => !/^g\d/.test(k))
                    text: qsTr("Reset")
                    enabled: keys.some(k => eq.tone[k] !== saved[k])
                    onClicked: { for (const k of keys) eq.setTone(k, saved[k]) }
                    tip: qsTr("Undo your tone changes: back to \"%1\" as saved").arg(eq.presetTitle(eq.preset))
                }
                Segmented {
                    options: [qsTr("Simple"), qsTr("Advanced")]
                    tips: [qsTr("Only the knobs you need most"),
                           qsTr("Every tone knob, plus the parametric filters")]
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
                                    Accessible.name: qsTr("Auto preamp")
                                    Accessible.description: ToolTip.text
                                    ToolTip.visible: hovered
                                    ToolTip.delay: win.tipDelay
                                    ToolTip.text: qsTr("Lowers the volume just enough to prevent clipping")
                                    onToggled: eq.setTone("auto_preamp", checked ? 1 : 0)
                                }
                                Label { text: qsTr("Auto preamp"); color: win.m3.surfaceVariantInk; font.pixelSize: win.sp(12); font.weight: Font.Medium; Layout.alignment: Qt.AlignHCenter }
                            }
                            LevelMeter { Layout.alignment: Qt.AlignVCenter }
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        color: win.m3.surfaceVariantInk
                        font.pixelSize: win.sp(12)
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
                ActionButton {
                    text: qsTr("Add band")
                    tip: qsTr("Add a filter, starting at 1 kHz")
                    icon.source: "data/icons/Add_Icon.svg"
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
                        visible: eq.bands.length > 0 // empty, it would push the hint below off centre
                        Layout.fillWidth: true
                        implicitHeight: bandRow.implicitHeight + 12 // room for the bar
                        contentWidth: Math.max(width, bandRow.width)
                        flickableDirection: Flickable.HorizontalFlick
                        boundsBehavior: Flickable.StopAtBounds
                        clip: true
                        ScrollBar.horizontal: ThinBar {}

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
                                    width: win.sp(60)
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
                                            font.pixelSize: win.sp(12)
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
                                            onActiveFocusChanged: if (activeFocus) {
                                                eqPage.selected = band.index
                                                bandFlick.contentX = Math.max(0, Math.min(bandFlick.contentWidth - bandFlick.width, Math.max(band.x + band.width - bandFlick.width, Math.min(bandFlick.contentX, band.x))))
                                            }
                                            Accessible.name: qsTr("Band %1").arg(band.index + 1) + ", " + band.modelData.type + " " + Math.round(band.modelData.freq) + " Hz"
                                            Accessible.description: win.db(value) + " dB"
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
                                            font.pixelSize: win.sp(12)
                                        }
                                        Label {
                                            anchors.horizontalCenter: parent.horizontalCenter
                                            text: band.modelData.type
                                            font.pixelSize: win.sp(11)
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
                        Label { text: qsTr("Band %1").arg(eqPage.selected + 1); font.pixelSize: win.sp(16); font.weight: Font.Medium; Layout.fillWidth: true }
                        ActionButton {
                            kind: "outline"
                            text: qsTr("Remove")
                            tip: qsTr("Remove this filter")
                            icon.source: "data/icons/White_Trash.svg"
                            onClicked: eq.removeBand(eqPage.selected)
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        ComboBox {
                            Layout.fillWidth: true
                            font.pixelSize: win.sp(16)
                            Accessible.name: qsTr("Filter type")
                            model: [qsTr("Peaking (PK)"), qsTr("Low shelf (LSC)"), qsTr("High shelf (HSC)")]
                            currentIndex: ["PK", "LSC", "HSC"].indexOf(editor.b.type)
                            onActivated: eq.setBand(eqPage.selected, "type", ["PK", "LSC", "HSC"][currentIndex])
                        }
                        TextField {
                            Layout.fillWidth: true
                            placeholderText: qsTr("Frequency")
                            font.pixelSize: win.sp(16)
                            Accessible.name: placeholderText
                            text: Math.round(editor.b.freq) + " Hz"
                            onEditingFinished: if (!isNaN(win.num(text))) eq.setBand(eqPage.selected, "freq", win.num(text))
                        }
                        TextField {
                            Layout.fillWidth: true
                            placeholderText: qsTr("Quality (Q)")
                            font.pixelSize: win.sp(16)
                            Accessible.name: placeholderText
                            text: Number(editor.b.q).toFixed(2)
                            onEditingFinished: if (!isNaN(win.num(text))) eq.setBand(eqPage.selected, "q", win.num(text))
                        }
                    }
                }
            }
        }

    }

    component PresetsPage: Page {
        GridLayout { // the two places to find a preset, side by side if they fit
            Layout.fillWidth: true
            columns: width > win.sp(520) ? 2 : 1
            uniformCellWidths: true
            columnSpacing: 8; rowSpacing: 8
            FindCard {
                icon.source: "data/icons/headphones.svg"
                text: qsTr("Headphones")
                subtitle: qsTr("Find your model in AutoEQ or squig.link")
                onClicked: autoeqDialog.open()
            }
            FindCard {
                icon.source: "data/icons/laptop.svg"
                text: qsTr("Laptop speakers")
                subtitle: qsTr("Find the preset made for your laptop")
                onClicked: laptopDialog.open()
            }
        }

        GridLayout {
            Layout.fillWidth: true
            columns: width > win.sp(520) ? 3 : 1
            uniformCellWidths: true
            columnSpacing: 8; rowSpacing: 8
            ActionButton {
                Layout.fillWidth: true
                text: qsTr("Save as…")
                tip: qsTr("Save the current sound as a new preset")
                icon.source: "data/icons/Add_Icon.svg"
                onClicked: { nameField.text = eq.isBuiltin(eq.preset) ? "" : eq.preset; saveDialog.open() }
            }
            ActionButton {
                Layout.fillWidth: true
                kind: "outline"
                text: qsTr("Import file…")
                tip: qsTr("Import an EQ file")
                icon.source: "data/icons/file_open.svg"
                onClicked: importDialog.open()
            }
            ActionButton {
                Layout.fillWidth: true
                kind: "outline"
                text: qsTr("Export")
                tip: qsTr("Save the current sound as a ParametricEQ file")
                icon.source: "data/icons/ios_share.svg"
                onClicked: exportDialog.open()
            }
        }

        Label {
            Layout.fillWidth: true
            Layout.leftMargin: 4
            wrapMode: Text.WordWrap
            color: win.m3.surfaceVariantInk
            font.pixelSize: win.sp(12)
            text: qsTr("Import file reads AutoEQ and Equalizer APO presets (.txt) and convolver impulse responses (.irs, .wav), which become filters you can edit.")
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
                    ActionButton {
                        kind: "outline"
                        visible: group.builtinGroup && group.all.length > group.collapsedCount
                        text: group.expanded ? qsTr("Less") : qsTr("More (%1)").arg(group.all.length - group.shown.length)
                        tip: group.expanded ? qsTr("Show fewer presets") : qsTr("Show all built-in presets")
                        onClicked: group.expanded = !group.expanded
                    }
                }
                Label {
                    visible: group.modelData === "user" && group.all.length === 0 && !eq.presets.some(n => !eq.isBuiltin(n))
                    text: qsTr("Nothing here yet. Save your current curve or import one from AutoEQ.")
                    color: win.m3.surfaceVariantInk
                    font.pixelSize: win.sp(14)
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
                GridLayout {
                    Layout.fillWidth: true
                    columns: Math.max(1, Math.floor(width / win.sp(250)))
                    columnSpacing: 8
                    rowSpacing: 8

                    Repeater {
                        model: group.shown
                        delegate: ItemDelegate {
                            id: row
                            required property string modelData
                            readonly property bool active: modelData === eq.preset
                            readonly property bool builtin: eq.isBuiltin(modelData)
                            readonly property string name: eq.presetTitle(modelData)
                            Layout.fillWidth: true
                            implicitHeight: win.sp(128)
                            topPadding: 14
                            bottomPadding: 12
                            leftPadding: 16
                            readonly property bool isPinned: eq.pinned.includes(modelData)
                            rightPadding: builtin ? win.sp(48) + 4 : win.sp(84) + 4 // room for pin (+ delete)
                            focusPolicy: Qt.StrongFocus
                            onClicked: eq.loadPreset(modelData)
                            Accessible.name: name
                            Accessible.description: about.text
                            ToolTip.visible: hovered && (title.truncated || about.truncated) // what doesn't fit
                            ToolTip.delay: win.tipDelay
                            ToolTip.text: name + "\n" + about.text
                            Accessible.checkable: true
                            Accessible.checked: active
                            background: Rectangle {
                                radius: 12
                                color: row.active ? win.m3.secondaryContainer
                                                  : row.hovered ? win.m3.surfaceContainerHigh : win.m3.surfaceContainer
                                FocusRing { control: row; radius: 12 }
                            }
                            contentItem: ColumnLayout {
                              spacing: 10
                              RowLayout {
                                spacing: 12
                                IconImage {
                                    source: row.active ? "data/icons/Check_Icon.svg" : row.builtin ? "data/icons/star_fill.svg" : "data/icons/tune.svg"
                                    sourceSize: Qt.size(win.sp(20), win.sp(20))
                                    color: row.active ? win.m3.secondaryContainerInk : win.m3.surfaceVariantInk
                                }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Label {
                                        id: title
                                        text: row.name
                                        color: row.active ? win.m3.secondaryContainerInk : win.m3.surfaceInk
                                        font.pixelSize: win.sp(16)
                                        Layout.fillWidth: true
                                        elide: Text.ElideRight
                                    }
                                    Label {
                                        id: about
                                        // A built-in says what it's for (the star icon already marks it built-in).
                                        text: ((eq.presets, eq.presetHint(row.modelData)) || (row.builtin ? qsTr("Built-in") : qsTr("Your preset")))
                                              + (row.isPinned ? qsTr(" · pinned") : "")
                                              + (row.active && eq.modified ? qsTr(" · modified") : "")
                                        color: win.m3.surfaceVariantInk
                                        font.pixelSize: win.sp(12)
                                        Layout.fillWidth: true
                                        wrapMode: Text.WordWrap
                                        maximumLineCount: 3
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
                            IconButton {
                                anchors.right: parent.right
                                anchors.rightMargin: row.builtin ? 4 : win.sp(36) + 4
                                anchors.top: parent.top
                                anchors.topMargin: 8
                                icon.source: "data/icons/push_pin.svg"
                                icon.width: win.sp(18); icon.height: win.sp(18)
                                icon.color: row.isPinned ? win.m3.primary : win.m3.surfaceVariantInk
                                opacity: row.isPinned || row.hovered || hovered ? 1 : 0.45
                                onClicked: eq.setPinned(row.modelData, !row.isPinned)
                                tip: row.isPinned ? qsTr("Unpin") : qsTr("Pin to top")
                                Accessible.description: row.name
                            }
                            IconButton {
                                visible: !row.builtin
                                anchors.right: parent.right
                                anchors.rightMargin: 4
                                anchors.top: parent.top
                                anchors.topMargin: 8
                                icon.source: "data/icons/more_vert.svg"
                                icon.width: win.sp(18); icon.height: win.sp(18)
                                icon.color: win.m3.surfaceVariantInk
                                tip: qsTr("Edit or delete")
                                Accessible.description: row.name
                                onClicked: presetMenu.open()
                                Menu {
                                    id: presetMenu
                                    y: parent.height
                                    x: parent.width - width
                                    MenuItem {
                                        implicitHeight: win.sp(48)
                                        text: qsTr("Edit…")
                                        icon.source: "data/icons/edit.svg"
                                        icon.width: win.sp(18); icon.height: win.sp(18)
                                        onTriggered: renameDialog.ask(row.modelData)
                                    }
                                    MenuItem {
                                        implicitHeight: win.sp(48)
                                        text: qsTr("Delete")
                                        icon.source: "data/icons/White_Trash.svg"
                                        icon.width: win.sp(18); icon.height: win.sp(18)
                                        onTriggered: { deleteDialog.target = row.modelData; deleteDialog.open() }
                                    }
                                }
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
            font.pixelSize: win.sp(14)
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
                            Layout.preferredWidth: win.sp(40); Layout.preferredHeight: win.sp(40)
                            visible: status === Image.Ready
                            source: app.s.icon ? "image://appicon/" + app.s.icon : ""
                            sourceSize: Qt.size(win.sp(80), win.sp(80)) // sharp on HiDPI
                            fillMode: Image.PreserveAspectFit
                            smooth: true
                            cache: false // re-read from the icon theme
                        }
                        Rectangle { // no icon found anywhere: first letter
                            visible: !appIcon.visible
                            width: win.sp(40); height: width; radius: width / 2
                            color: win.m3.secondaryContainer
                            Label {
                                anchors.centerIn: parent
                                text: (app.s.app ?? "?").charAt(0).toUpperCase()
                                color: win.m3.secondaryContainerInk
                                font.pixelSize: win.sp(18)
                                font.weight: Font.Medium
                            }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Label { text: app.s.app ?? ""; font.pixelSize: win.sp(16); font.weight: Font.Medium; Layout.fillWidth: true; elide: Text.ElideRight }
                            Label { text: app.s.title ?? ""; visible: text; font.pixelSize: win.sp(13); Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 2 }
                            Label { text: app.s.info ?? ""; color: win.m3.surfaceVariantInk; font.pixelSize: win.sp(12) }
                        }
                        CheckBox {
                            Layout.alignment: Qt.AlignTop
                            text: qsTr("Exclude")
                            Accessible.description: app.s.app ?? ""
                            checked: app.s.excluded ?? false
                            onToggled: streams.setExcluded(app.s.app, checked)
                            ToolTip.visible: hovered
                            ToolTip.delay: win.tipDelay
                            ToolTip.text: qsTr("Play this app without the equalizer")
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        IconButton {
                            icon.source: "data/icons/speaker.svg"
                            icon.width: win.sp(18); icon.height: win.sp(18)
                            icon.color: app.s.muted ? win.m3.surfaceVariantInk : win.m3.primary
                            opacity: app.s.muted ? 0.5 : 1
                            onClicked: streams.setMuted(app.modelData, !app.s.muted)
                            tip: app.s.muted ? qsTr("Unmute") : qsTr("Mute")
                            Accessible.description: app.s.app ?? ""
                        }
                        Slider {
                            id: vol
                            Layout.fillWidth: true
                            from: 0; to: 100; stepSize: 1
                            onMoved: streams.setVolume(app.modelData, value)
                            Accessible.name: qsTr("Volume")
                            Accessible.description: (app.s.app ?? "") + ", " + Math.round(value) + " %"
                            Binding on value { value: app.s.volume ?? 100; when: !vol.pressed; restoreMode: Binding.RestoreNone }
                            FineDrag { control: vol; span: vol.width; onAdjusted: (v) => streams.setVolume(app.modelData, v) }
                        }
                        Label { text: Math.round(vol.value) + " %"; font.pixelSize: win.sp(13); Layout.preferredWidth: win.sp(44); horizontalAlignment: Text.AlignRight }
                    }
                }
            }
        }
    }

    component SettingsPage: Page {
        SectionLabel { iconName: "tune"; text: qsTr("Equalizer") }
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
                        width: win.sp(320)
                        font.pixelSize: win.sp(16)
                        textRole: "label"
                        valueRole: "sink"
                        model: [{label: qsTr("Automatic"), sink: ""}].concat(
                                   eq.devices.map(d => ({label: d.label + " (" + d.kind + ")", sink: d.sink}))
                                   .filter((d, i, all) => all.findIndex(o => o.sink === d.sink) === i))
                        // not indexOfValue(): it knows nothing yet while the page is being built
                        currentIndex: Math.max(0, model.findIndex(d => d.sink === eq.output))
                        onActivated: eq.output = currentValue
                    }
                }
                SettingRow {
                    title: qsTr("Loudness")
                    subtitle: qsTr("Lifts bass and treble as you turn the volume down, the way ears need it.") + (eq.loudness === "off" ? "" : "\n"
                              + (eq.loudnessNow.bass < 0.05 ? qsTr("Volume %1%: no change").arg(eq.loudnessNow.volume)
                                 : qsTr("Volume %1%: bass +%2 dB, treble +%3 dB").arg(eq.loudnessNow.volume)
                                   .arg(eq.loudnessNow.bass.toFixed(1)).arg(eq.loudnessNow.treble.toFixed(1))))
                    Segmented {
                        readonly property var values: ["off", "subtle", "normal", "strong"]
                        options: [qsTr("Off"), qsTr("Subtle"), qsTr("Normal"), qsTr("Strong")]
                        tips: [qsTr("The sound as it is, at any volume"),
                               qsTr("For headphones that already have plenty of bass"),
                               qsTr("Right for most people"),
                               qsTr("For laptop and other small speakers")]
                        current: values.indexOf(eq.loudness)
                        onPicked: (i) => eq.loudness = values[i]
                    }
                }
                SettingRow {
                    title: qsTr("Crossfeed")
                    subtitle: qsTr("For headphones: lets each ear hear a little of the other side, as with speakers. Easier on old stereo recordings. Remembered for each output.")
                    Switch {
                        checked: eq.crossfeed
                        onToggled: eq.crossfeed = checked
                    }
                }
                SettingRow {
                    title: qsTr("Balance")
                    subtitle: eq.balance === 0 ? qsTr("Centred: both sides play equally loud.")
                            : eq.balance < 0 ? qsTr("The right side is %1% quieter.").arg(-eq.balance)
                                             : qsTr("The left side is %1% quieter.").arg(eq.balance)
                    Row {
                        spacing: 4
                        Label { text: qsTr("L", "left"); font.pixelSize: win.sp(14); anchors.verticalCenter: parent.verticalCenter; Accessible.ignored: true }
                        Slider {
                            width: win.sp(200)
                            from: -100; to: 100; stepSize: 1
                            value: eq.balance
                            onMoved: eq.balance = Math.abs(value) < 4 && pressed ? 0 : value // the centre is easy to hit
                            Accessible.name: qsTr("Balance")
                        }
                        Label { text: qsTr("R", "right"); font.pixelSize: win.sp(14); anchors.verticalCenter: parent.verticalCenter; Accessible.ignored: true }
                    }
                }
                SettingRow {
                    title: qsTr("Soft clip")
                    subtitle: qsTr("Rounds off loud peaks instead of letting them crackle, so you can keep the preamp near 0 dB for full loudness. Quiet and normal levels (below -3 dBFS) stay untouched.") + " "
                              + qsTr("Loudness doesn't need it: it keeps its own peaks in check.")
                    Switch {
                        checked: eq.softClip
                        onToggled: eq.softClip = checked
                    }
                }
            }
        }

        // Like EasyEffects' autoload: each output keeps its own preset, switched automatically.
        SectionLabel { iconName: "speaker"; text: qsTr("Preset per output") }
        Card {
            ColumnLayout {
                anchors.fill: parent
                spacing: 16
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: win.m3.surfaceVariantInk
                    font.pixelSize: win.sp(14)
                    text: qsTr("Each output remembers its own preset and tweaks, and Suzune switches to it when that output becomes active (headphones plugged in, Bluetooth connected…). Pick one here to assign it ahead of time.")
                }
                Repeater {
                    model: eq.devicePresets
                    delegate: SettingRow {
                        required property var modelData
                        title: modelData.label
                        subtitle: (modelData.current ? qsTr("In use") : modelData.connected ? qsTr("Connected") : qsTr("Not connected"))
                                  + (modelData.modified ? qsTr(" · %1 with your changes").arg(eq.presetTitle(modelData.preset)) : "")
                        Row {
                            spacing: 4
                            ComboBox {
                                width: win.sp(240)
                                font.pixelSize: win.sp(16)
                                Accessible.name: qsTr("Preset")
                                Accessible.description: modelData.label
                                model: eq.presets
                                currentIndex: eq.presets.indexOf(modelData.preset)
                                displayText: eq.presetTitle(modelData.preset)
                                onActivated: (i) => eq.setDevicePreset(modelData.group, eq.presets[i])
                                popup.width: win.sp(340)
                                // Name plus what a built-in is for, as on the Presets page.
                                delegate: ItemDelegate {
                                    required property string modelData
                                    required property int index
                                    width: ListView.view ? ListView.view.width : win.sp(340)
                                    highlighted: ListView.isCurrentItem
                                    Accessible.name: eq.presetTitle(modelData)
                                    Accessible.description: (eq.presets, eq.presetHint(modelData))
                                    contentItem: ColumnLayout {
                                        spacing: 0
                                        Label { text: eq.presetTitle(modelData); font.pixelSize: win.sp(14); Layout.fillWidth: true; elide: Text.ElideRight }
                                        Label {
                                            text: (eq.presets, eq.presetHint(modelData)) || qsTr("Your preset")
                                            color: win.m3.surfaceVariantInk
                                            font.pixelSize: win.sp(12)
                                            Layout.fillWidth: true
                                            wrapMode: Text.WordWrap
                                            maximumLineCount: 2
                                        }
                                    }
                                }
                            }
                            IconButton { // old outputs only: drop what Suzune remembers about it
                                visible: !modelData.connected
                                anchors.verticalCenter: parent.verticalCenter
                                icon.source: "data/icons/White_Trash.svg"
                                icon.width: win.sp(18); icon.height: win.sp(18)
                                icon.color: win.m3.surfaceVariantInk
                                onClicked: eq.forgetDevice(modelData.group)
                                tip: qsTr("Forget this output")
                            }
                        }
                    }
                }
            }
        }

        SectionLabel { iconName: "palette"; text: qsTr("Appearance") }
        Card {
            ColumnLayout {
                anchors.fill: parent
                spacing: 20
                SettingRow {
                    title: qsTr("Language")
                    subtitle: qsTr("Suzune restarts to change it, so the sound pauses for a moment.")
                    ComboBox {
                        width: win.sp(320)
                        font.pixelSize: win.sp(16)
                        textRole: "label"
                        valueRole: "code"
                        model: [{label: qsTr("Same as the system"), code: "system"}, {label: "English", code: "en"},
                                {label: "Bahasa Indonesia", code: "id"}, {label: "日本語", code: "ja"}, {label: "简体中文", code: "zh_CN"},
                                {label: "繁體中文", code: "zh_HK"}, {label: "繁體中文（台灣）", code: "zh_TW"}]
                        currentIndex: Math.max(0, model.findIndex(l => l.code === shell.language))
                        onActivated: shell.language = currentValue
                    }
                }
                SettingRow {
                    title: qsTr("Font")
                    subtitle: shell.systemFont ? qsTr("Using your system font (%1).").arg(shell.systemFontFamily)
                                               : qsTr("Roboto, the Material default.")
                    Segmented {
                        options: [qsTr("Roboto"), qsTr("System")]
                        tips: [qsTr("The font that comes with Suzune"),
                               qsTr("The font your desktop uses")]
                        current: shell.systemFont ? 1 : 0
                        onPicked: (i) => shell.systemFont = i === 1
                    }
                }
                SettingRow {
                    title: qsTr("Theme")
                    subtitle: win.desktopColors ? qsTr("Uses your desktop's colour scheme: background, text and accent.")
                                                      : look.theme === "system" ? qsTr("Follows your desktop's light or dark setting.")
                                                      : qsTr("Colours are built from the accent below.")
                    Segmented {
                        readonly property var values: ["desktop", "system", "light", "dark"]
                        options: [qsTr("Desktop colours"), qsTr("System"), qsTr("Light"), qsTr("Dark")]
                        tips: [qsTr("Uses your desktop's colour scheme: background, text and accent."),
                               qsTr("Follows your desktop's light or dark setting."),
                               qsTr("Always light"),
                               qsTr("Always dark")]
                        current: values.indexOf(look.theme)
                        onPicked: (i) => look.theme = values[i]
                    }
                }
                ColumnLayout {
                    visible: !win.desktopColors // it has its own
                    Layout.fillWidth: true
                    spacing: 10
                    Label { text: qsTr("Accent colour"); font.pixelSize: win.sp(16) }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: qsTr("The whole palette follows its hue; brightness is tuned for readable contrast.")
                        color: win.m3.surfaceVariantInk
                        font.pixelSize: win.sp(12)
                    }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 10
                        // "system" = the desktop accent; the rest are hues (stored as colours).
                        Repeater {
                            id: swatches
                            model: ["system", 143, 175, 205, 230, 262, 295, 330, 355, 22, 45]
                            readonly property var names: ({143: qsTr("Green"), 175: qsTr("Teal"), 205: qsTr("Light blue"), 230: qsTr("Blue"),
                                262: qsTr("Violet"), 295: qsTr("Purple"), 330: qsTr("Pink"), 355: qsTr("Red"), 22: qsTr("Orange"), 45: qsTr("Yellow")})
                            delegate: AbstractButton {
                                id: sw
                                required property var modelData
                                readonly property bool isSystem: modelData === "system"
                                readonly property color swatch: isSystem ? sysPalette.highlight : Qt.hsla(modelData / 360, 0.5, 0.7, 1)
                                readonly property bool picked: isSystem ? look.accent === "system"
                                    : look.accent !== "system" && Math.abs(Qt.color(look.accent).hslHue * 360 - modelData) < 1
                                // Same 48 px row height as the Material "Custom…" button (36 px + insets),
                                // so the circles and the button share a centre line in the Flow.
                                implicitWidth: win.sp(36); implicitHeight: win.sp(36) + 12
                                topInset: 6; bottomInset: 6
                                onClicked: look.accent = isSystem ? "system" : String(swatch)
                                ToolTip.visible: hovered
                                ToolTip.delay: win.tipDelay
                                ToolTip.text: isSystem ? qsTr("System accent") : swatches.names[modelData]
                                Accessible.role: Accessible.RadioButton
                                Accessible.name: ToolTip.text
                                Accessible.checkable: true
                                Accessible.checked: picked
                                contentItem: Item {}
                                background: Rectangle {
                                    radius: width / 2
                                    color: sw.swatch
                                    border.color: sw.picked ? win.m3.surfaceInk : (sw.isSystem ? win.m3.outline : "transparent")
                                    border.width: sw.picked ? 3 : 1
                                    FocusRing { control: sw; anchors.margins: -4 }
                                    Label { // marks the desktop-accent swatch
                                        anchors.centerIn: parent
                                        visible: sw.isSystem
                                        text: "A"
                                        font.pixelSize: win.sp(14)
                                        font.weight: Font.Bold
                                        color: sw.swatch.hslLightness > 0.6 ? "#000000" : "#FFFFFF"
                                    }
                                }
                            }
                        }
                        ActionButton {
                            kind: "outline"
                            text: qsTr("Custom…")
                            tip: qsTr("Pick any accent colour")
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
                    subtitle: qsTr("How the music is drawn at the top of the window.")
                    ComboBox {
                        width: win.sp(280)
                        font.pixelSize: win.sp(16)
                        textRole: "label"
                        valueRole: "style"
                        model: [{label: qsTr("Bars"), style: "bars"}, {label: qsTr("Bars with peaks"), style: "peaks"},
                                {label: qsTr("Mirror"), style: "mirror"}, {label: qsTr("Dots"), style: "dots"},
                                {label: qsTr("Line"), style: "line"}, {label: qsTr("Wave"), style: "wave"}]
                        currentIndex: Math.max(0, model.findIndex(d => d.style === look.visualizerStyle))
                        onActivated: look.visualizerStyle = currentValue
                        leftPadding: win.sp(20) + 12 // the icon; the text adds its own 16
                        IconImage {
                            x: 16
                            anchors.verticalCenter: parent.verticalCenter
                            source: "data/icons/viz_" + look.visualizerStyle + ".svg"
                            sourceSize: Qt.size(win.sp(20), win.sp(20))
                            color: win.m3.primary
                        }
                        delegate: ItemDelegate {
                            required property var modelData
                            width: ListView.view ? ListView.view.width : win.sp(240)
                            highlighted: ListView.isCurrentItem
                            text: modelData.label
                            font.pixelSize: win.sp(14)
                            icon.source: "data/icons/viz_" + modelData.style + ".svg"
                            icon.width: win.sp(20); icon.height: win.sp(20)
                            icon.color: highlighted ? win.m3.primary : win.m3.surfaceVariantInk
                        }
                    }
                }
            }
        }

        SectionLabel { iconName: "desktop_windows"; text: qsTr("Application") }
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
                SettingRow {
                    title: qsTr("Backup")
                    subtitle: qsTr("All settings and your own presets in one file, to keep safe or take to another computer.")
                    Row {
                        spacing: 8
                        ActionButton {
                            kind: "outline"
                            text: qsTr("Back up…")
                            tip: qsTr("Save your settings and presets to a file")
                            onClicked: backupDialog.open()
                        }
                        ActionButton {
                            kind: "outline"
                            text: qsTr("Restore…")
                            tip: qsTr("Bring back settings and presets from a backup")
                            onClicked: restoreFile.open()
                        }
                    }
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
                    sourceSize: Qt.size(win.sp(96), win.sp(96))
                }
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 6
                    text: "Suzune Simpletune"
                    font.pixelSize: win.sp(28)
                }
                Tagline { // same line as the header, in step with it
                    Layout.alignment: Qt.AlignHCenter
                    font.pixelSize: win.sp(15)
                }
                Rectangle { // version chip
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 6
                    implicitWidth: verLabel.implicitWidth + 24
                    implicitHeight: win.sp(28)
                    radius: height / 2
                    color: win.m3.secondaryContainer
                    Label {
                        id: verLabel
                        anchors.centerIn: parent
                        text: qsTr("Version %1").arg(Qt.application.version)
                        color: win.m3.secondaryContainerInk
                        font.pixelSize: win.sp(13)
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
                    font.pixelSize: win.sp(14)
                }
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 4
                    text: qsTr("Developed by <b>%1</b>").arg("Anifyuli")
                    textFormat: Text.StyledText
                    font.pixelSize: win.sp(14)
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
                    font.pixelSize: win.sp(12)
                }
                RowLayout {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.bottomMargin: 8
                    spacing: 8
                    ActionButton {
                        kind: "outline"
                        text: qsTr("What's new")
                        tip: qsTr("See what changed in each version")
                        icon.source: "data/icons/info.svg"
                        onClicked: changelogDialog.open()
                    }
                    ActionButton {
                        kind: "outline"
                        text: qsTr("Guide")
                        tip: qsTr("Set up your sound in three steps")
                        onClicked: guide.start()
                    }
                    ActionButton {
                        kind: "outline"
                        text: qsTr("GitHub")
                        icon.source: "data/icons/github.svg"
                        onClicked: Qt.openUrlExternally("https://github.com/Anifyuli/suzune")
                        tip: "github.com/Anifyuli/suzune"
                    }
                }
            }
        }

        SectionLabel { iconName: "hard_drive"; text: qsTr("System") }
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
                    ActionButton {
                        kind: "outline"
                        text: qsTr("Copy")
                        tip: qsTr("Copy the versions to the clipboard")
                        onClicked: {
                            shell.copyText(["Suzune Simpletune " + Qt.application.version, "Audio server: " + eq.backend]
                                           .concat(shell.techStack.map(i => i.name + ": " + i.version)).join("\n"))
                            win.toast(qsTr("Technical details copied"))
                        }
                    }
                }
            }
        }

        SectionLabel { iconName: "star"; text: qsTr("Credits") }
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

    ModalDialog {
        id: saveDialog
        title: qsTr("Save preset")
        anchors.centerIn: parent
        standardButtons: Dialog.Save | Dialog.Cancel
        // implicitWidth, not width: the dialog sizes itself from its content's implicit
        // size, so a plain width left the field wider than the dialog around it.
        TextField {
            id: nameField
            implicitWidth: win.sp(320)
            font.pixelSize: win.sp(16)
            placeholderText: qsTr("Preset name")
            Accessible.name: placeholderText
            onAccepted: if (text.trim() !== "") saveDialog.accept()
        }
        onOpened: nameField.forceActiveFocus()
        Component.onCompleted: {
            standardButton(Dialog.Save).enabled = Qt.binding(() => nameField.text.trim() !== "")
            win.setTip(standardButton(Dialog.Save), qsTr("Save the current sound as a new preset"))
            win.setTip(standardButton(Dialog.Cancel), qsTr("Close without changing anything"))
        }
        onAccepted: if (!eq.savePreset(nameField.text)) win.toast(qsTr("Invalid name, or it belongs to a built-in preset"))
    }

    // First start (and About > Guide): output, preset, listen.
    ModalDialog {
        id: guide
        property int step: 0
        readonly property bool speaker: ["Speaker", "Output", "HDMI", "TV"].includes(eq.deviceKind)
        function start() { step = 0; open() }
        function next() {
            if (step === 0 && !eq.enabled) {
                eq.enabled = true
                if (!eq.enabled) { win.toast(qsTr("Could not start the equalizer")); return }
            }
            if (step === 2) close()
            else ++step
        }
        title: [qsTr("Welcome to Suzune"), qsTr("Pick a starting point"), qsTr("Hear the difference")][step]
        anchors.centerIn: parent
        width: Math.min(win.sp(480), win.width - 48)
        closePolicy: Popup.CloseOnEscape
        onClosed: { hints.guideSeen = true; eq.comparing = false }
        component GuideText: Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: win.m3.surfaceVariantInk
            font.pixelSize: win.sp(14)
        }
        StackLayout {
            anchors.left: parent.left
            anchors.right: parent.right
            currentIndex: guide.step
            ColumnLayout {
                spacing: 16
                GuideText { text: qsTr("Three short steps to a better sound. First: where do you listen?") }
                RowLayout {
                    spacing: 12
                    IconImage {
                        source: "data/icons/" + win.kindIcon(eq.deviceKind) + ".svg"
                        sourceSize: Qt.size(win.sp(28), win.sp(28))
                        color: win.m3.primary
                    }
                    Label {
                        Layout.fillWidth: true
                        text: eq.deviceLabel || qsTr("No output found")
                        font.pixelSize: win.sp(16)
                        font.weight: Font.Medium
                        wrapMode: Text.WordWrap
                    }
                }
                GuideText { text: qsTr("Using headphones? Plug them in or connect them now: Suzune notices, and keeps a sound of its own for each output.") }
                Item { Layout.fillHeight: true }
            }
            ColumnLayout {
                spacing: 16
                GuideText {
                    text: guide.speaker ? qsTr("You're listening on speakers: these presets suit them.")
                                        : qsTr("Look your headphones up in AutoEQ for a correction measured on that very model, or start with a preset.")
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 8
                    ActionButton {
                        visible: !guide.speaker
                        text: qsTr("Search AutoEQ")
                        tip: qsTr("Search AutoEQ for your headphones and import their correction")
                        icon.source: "data/icons/headphones.svg"
                        onClicked: autoeqDialog.open()
                    }
                    ActionButton {
                        visible: guide.speaker
                        text: qsTr("Find your laptop")
                        tip: qsTr("Get a preset made for your laptop's speakers")
                        icon.source: "data/icons/laptop.svg"
                        onClicked: laptopDialog.open()
                    }
                    Repeater {
                        model: guide.speaker ? ["Laptop Speakers", "Small Speakers", "Movies", "Flat"] : ["Warm", "Bass Booster", "Vocal Booster", "Flat"]
                        ActionButton {
                            required property string modelData
                            kind: eq.preset === modelData ? "tonal" : "outline"
                            text: eq.presetTitle(modelData)
                            tip: eq.presetHint(modelData)
                            onClicked: eq.loadPreset(modelData)
                        }
                    }
                }
                GuideText { text: qsTr("Now: %1").arg(eq.presetTitle(eq.preset)); color: win.m3.primary }
                Item { Layout.fillHeight: true }
            }
            ColumnLayout {
                spacing: 16
                GuideText { text: qsTr("Play a song you know well, then switch between the two. Both are equally loud, so you hear the sound and not the volume.") }
                Compare { Layout.fillWidth: true }
                GuideText { text: qsTr("Too much or too little? Season it with the bass and treble knobs on the Equalizer page. This comparison stays at the bottom left.") }
                Item { Layout.fillHeight: true }
            }
        }
        footer: DialogButtonBox {
            TextButton {
                text: guide.step === 0 ? qsTr("Skip") : qsTr("Back")
                tip: guide.step === 0 ? qsTr("Close the guide; it stays available on the About page") : qsTr("Previous step")
                DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
                onClicked: guide.step === 0 ? guide.close() : --guide.step
            }
            ActionButton {
                text: guide.step === 0 && !eq.enabled ? qsTr("Turn on and continue") : guide.step === 2 ? qsTr("Done") : qsTr("Continue")
                tip: guide.step === 2 ? qsTr("Close the guide; it stays available on the About page") : qsTr("Next step")
                enabled: guide.step > 0 || eq.deviceLabel !== ""
                DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
                onClicked: guide.next()
            }
        }
    }

    ModalDialog {
        id: renameDialog
        property string target
        readonly property string name: renameField.text.trim()
        readonly property bool taken: name !== target && eq.presets.includes(name)
        readonly property bool usable: name !== "" && !taken && !name.includes("/") && !name.startsWith(".")
        function ask(preset) { target = preset; renameField.text = preset; noteField.text = eq.presetHint(preset); open() }
        title: qsTr("Edit preset")
        anchors.centerIn: parent
        onOpened: { renameField.forceActiveFocus(); renameField.selectAll() }
        onAccepted: if ((name !== target && !eq.renamePreset(target, name)) || !eq.setPresetNote(name, noteField.text))
                        win.toast(qsTr("Could not save the preset"))
        ColumnLayout {
            spacing: 8
            TextField {
                id: renameField
                implicitWidth: win.sp(320)
                font.pixelSize: win.sp(16)
                placeholderText: qsTr("Preset name")
                Accessible.name: placeholderText
                onAccepted: if (renameDialog.usable) renameDialog.accept()
            }
            Label { // always there, so the dialog doesn't jump while typing
                text: renameDialog.taken ? qsTr("Another preset has this name.")
                    : renameDialog.name !== "" && !renameDialog.usable ? qsTr("A name can't contain \"/\" or start with a dot.") : " "
                color: win.m3.error
                font.pixelSize: win.sp(12)
            }
            TextField {
                id: noteField
                implicitWidth: win.sp(320)
                font.pixelSize: win.sp(16)
                maximumLength: 120
                placeholderText: qsTr("Description (optional)")
                Accessible.name: placeholderText
                onAccepted: if (renameDialog.usable) renameDialog.accept()
            }
        }
        footer: DialogButtonBox {
            TextButton {
                text: qsTr("Cancel")
                tip: qsTr("Close without changing anything")
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
            TextButton {
                text: qsTr("Save")
                tip: qsTr("Save the name and description")
                enabled: renameDialog.usable
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
        }
    }

    // Which AutoEQ download Suzune reads: autoeq.app offers a dozen formats and only
    // one of them fits, so say so before the file picker.
    ModalDialog {
        id: importHelp
        title: qsTr("Import from AutoEQ")
        anchors.centerIn: parent
        ColumnLayout {
            spacing: 12
            Label {
                Layout.preferredWidth: win.sp(420)
                wrapMode: Text.WordWrap
                textFormat: Text.StyledText
                text: qsTr("1. Open <b>autoeq.app</b> and pick your headphones.<br>"
                         + "2. Under <i>Select equalizer app</i>, choose <b>EqualizerAPO ParametricEq</b>.<br>"
                         + "3. Download the file, then choose it here.")
            }
            Label {
                Layout.preferredWidth: win.sp(420)
                wrapMode: Text.WordWrap
                color: win.m3.surfaceVariantInk
                font.pixelSize: win.sp(13)
                text: qsTr("The file is named like \"… ParametricEQ.txt\" and has lines such as \"Filter 1: ON PK Fc 105 Hz Gain 5.5 dB Q 0.70\". GraphicEQ files and impulse responses (.irs, .wav) work too: Suzune turns their curve into filters. EasyEffects presets (.json) can't be read.")
            }
            Label {
                Layout.preferredWidth: win.sp(420)
                wrapMode: Text.WordWrap
                textFormat: Text.StyledText
                color: win.m3.surfaceVariantInk
                font.pixelSize: win.sp(13)
                text: qsTr("Other sources in the same format: the parametric EQ export of <b>squig.link</b> graph sites, and the <b>… ParametricEQ.txt</b> files in the AutoEQ repository on GitHub.")
            }
            CheckBox { id: seenBox; text: qsTr("Don't show this again") }
        }
        footer: DialogButtonBox {
            TextButton {
                text: qsTr("Open autoeq.app")
                tip: qsTr("Open autoeq.app in your browser")
                DialogButtonBox.buttonRole: DialogButtonBox.HelpRole
                onClicked: Qt.openUrlExternally("https://autoeq.app")
            }
            TextButton {
                text: qsTr("Cancel")
                tip: qsTr("Close without changing anything")
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
            TextButton {
                text: qsTr("Choose file…")
                tip: qsTr("Pick a file on your computer")
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
        }
        onAccepted: { if (seenBox.checked) hints.importHelpSeen = true; importDialog.open() }
    }

    // Search a preset repository and import from it in one click.
    component SearchDialog: ModalDialog {
        id: search
        required property var repo
        property alias placeholder: searchField.placeholderText
        property string hint
        property string emptyHint // added when nothing is found
        property string sourceText: "%1"
        property var sites: [] // names to switch between, if there's more than one
        property int site: 0
        onRepoChanged: if (opened) repo.search(searchField.text)
        anchors.centerIn: parent
        width: Math.min(win.sp(520), win.width - 48)
        height: Math.min(560, win.height - 48)
        onOpened: { searchField.forceActiveFocus(); searchField.selectAll(); repo.search(searchField.text) }
        Connections {
            target: search.repo
            function onImported(preset, ok) {
                if (!ok) return // the error shows in the dialog
                search.close()
                win.toast(qsTr("Imported as \"%1\"").arg(preset))
            }
        }
        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            Segmented {
                visible: search.sites.length > 1
                Layout.fillWidth: true
                Layout.bottomMargin: 8 // the field's label floats above it
                fill: true
                options: search.sites
                current: search.site
                onPicked: (i) => search.site = i
            }
            TextField {
                id: searchField
                Layout.fillWidth: true
                font.pixelSize: win.sp(16)
                Accessible.name: placeholderText
                onTextChanged: searchDelay.restart()
                Timer { id: searchDelay; interval: 250; onTriggered: search.repo.search(searchField.text) }
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                visible: text !== ""
                color: search.repo.error ? win.m3.error : win.m3.surfaceVariantInk
                font.pixelSize: win.sp(12)
                text: search.repo.error ? search.repo.error
                     : search.repo.busy ? qsTr("Loading…")
                     : searchField.text.trim() === "" ? search.hint
                     : search.repo.results.length === 0 ? qsTr("Nothing found. Try fewer words, or only the model number.") + (search.emptyHint && "\n" + search.emptyHint)
                     : ""
            }
            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: search.repo.results
                ScrollBar.vertical: ThinBar {}
                boundsBehavior: Flickable.StopAtBounds
                delegate: ItemDelegate {
                    required property var modelData
                    width: ListView.view.width
                    enabled: !search.repo.busy
                    focusPolicy: Qt.StrongFocus
                    onClicked: modelData.index < 0 ? searchField.text = modelData.name : search.repo.importEntry(modelData.index)
                    Accessible.name: modelData.name
                    Accessible.description: search.sourceText.arg(modelData.source)
                    contentItem: ColumnLayout {
                        spacing: 0
                        SectionLabel {
                            visible: !!modelData.heading
                            text: modelData.heading === "own" ? qsTr("Your laptop") : qsTr("Other laptops")
                            Layout.bottomMargin: 8
                        }
                        Label { text: modelData.name; font.pixelSize: win.sp(14); Layout.fillWidth: true; elide: Text.ElideRight }
                        Label { visible: modelData.source !== ""; text: search.sourceText.arg(modelData.source); color: win.m3.surfaceVariantInk; font.pixelSize: win.sp(12); Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 2 }
                    }
                }
                BusyIndicator { anchors.centerIn: parent; running: search.repo.busy; visible: running }
            }
        }
    }

    SearchDialog {
        id: autoeqDialog
        sites: ["AutoEQ", "squig.link"]
        repo: site === 1 ? squig : autoeq
        title: qsTr("Find your headphones")
        placeholder: qsTr("Headphone or earphone model, e.g. HD 650")
        hint: site === 1 ? qsTr("Measured by Super* Review on squig.link. Suzune works out the filters itself: in-ears towards the Harman 2019 target, over-ears towards a neutral one.")
                         : qsTr("From the AutoEQ repository on GitHub, with its default target. autoeq.app has more targets: download from there and choose the file instead.")
        emptyHint: qsTr("Using a DAC or dongle? Search for the headphones plugged into it.")
        sourceText: qsTr("by %1")
        footer: DialogButtonBox {
            TextButton {
                text: qsTr("Choose file…")
                tip: qsTr("Pick a file on your computer")
                DialogButtonBox.buttonRole: DialogButtonBox.HelpRole
                onClicked: { autoeqDialog.close(); hints.importHelpSeen ? importDialog.open() : importHelp.open() }
            }
            TextButton {
                text: qsTr("Cancel")
                tip: qsTr("Close without changing anything")
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
        }
    }

    // Speaker presets from github.com/Anifyuli/suzune-presets; opens on this very laptop's.
    SearchDialog {
        id: laptopDialog
        repo: laptops
        title: qsTr("Find your laptop")
        placeholder: qsTr("Laptop model, e.g. ThinkPad T480")
        hint: laptops.results.some(r => r.heading === "own") ? qsTr("These presets are for the built-in speakers, so unplug your headphones first.")
                                         : qsTr("Your laptop wasn't recognized: search for its model. These presets are for the built-in speakers, so unplug your headphones first.")
        footer: DialogButtonBox {
            TextButton {
                text: qsTr("Cancel")
                tip: qsTr("Close without changing anything")
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
        }
    }

    ModalDialog {
        id: changelogDialog
        title: qsTr("What's new")
        anchors.centerIn: parent
        width: Math.min(win.sp(560), win.width - 48)
        height: Math.min(560, win.height - 48)
        standardButtons: Dialog.Close
        Component.onCompleted: win.setTip(standardButton(Dialog.Close), qsTr("Close this window"))
        Flickable {
            anchors.fill: parent
            anchors.rightMargin: -12 // the bar sits in the dialog's own margin
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            contentHeight: notes.implicitHeight
            ScrollBar.vertical: ThinBar {}
            Label {
                id: notes
                width: changelogDialog.availableWidth
                // The first heading repeats the dialog title: drop it.
                text: shell.changelog().replace(/^# .*\n+/, "")
                textFormat: Text.MarkdownText
                wrapMode: Text.WordWrap
                color: win.m3.surfaceInk
                onLinkActivated: (url) => Qt.openUrlExternally(url)
            }
        }
    }

    ModalDialog {
        id: deleteDialog
        property string target
        // Outputs set to this preset in Settings > Preset per output.
        readonly property var outputs: eq.devicePresets.filter(d => d.preset === target).map(d => d.label)
        title: qsTr("Delete this preset?")
        anchors.centerIn: parent
        ColumnLayout {
            spacing: 12
            RowLayout {
                spacing: 12
                IconImage {
                    source: "data/icons/tune.svg"
                    sourceSize: Qt.size(win.sp(22), win.sp(22))
                    color: win.m3.surfaceVariantInk
                }
                Label {
                    Layout.preferredWidth: win.sp(360)
                    text: deleteDialog.target
                    font.pixelSize: win.sp(18)
                    font.weight: Font.Medium
                    wrapMode: Text.WordWrap
                    maximumLineCount: 2
                }
            }
            Label {
                Layout.preferredWidth: win.sp(400)
                wrapMode: Text.WordWrap
                color: win.m3.surfaceVariantInk
                text: qsTr("It's removed from your presets for good. This can't be undone, but you can import or save it again.")
            }
            Label {
                visible: deleteDialog.target === eq.preset
                Layout.preferredWidth: win.sp(400)
                wrapMode: Text.WordWrap
                color: win.m3.surfaceVariantInk
                text: qsTr("It's the preset in use: the sound stays as it is until you pick another one.")
            }
            Label {
                visible: deleteDialog.outputs.length > 0
                Layout.preferredWidth: win.sp(400)
                wrapMode: Text.WordWrap
                color: win.m3.surfaceVariantInk
                text: qsTr("Used by: %1").arg(deleteDialog.outputs.join(", "))
            }
        }
        footer: DialogButtonBox {
            TextButton {
                text: qsTr("Cancel")
                tip: qsTr("Close without changing anything")
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
            ActionButton {
                kind: "danger"
                text: qsTr("Delete")
                tip: qsTr("Delete this preset for good")
                icon.source: "data/icons/White_Trash.svg"
                DialogButtonBox.buttonRole: DialogButtonBox.DestructiveRole
                onClicked: { eq.deletePreset(deleteDialog.target); deleteDialog.close() }
            }
        }
    }

    FileDialog {
        id: importDialog
        title: qsTr("Import an EQ file")
        nameFilters: [qsTr("EQ files (*.txt *.irs *.wav)"), qsTr("All files (*)")]
        onAccepted: win.toast(eq.importFile(selectedFile) ? qsTr("Imported as \"%1\"").arg(eq.preset)
                                                          : qsTr("No EQ curve found in this file. Room and reverb impulse responses can't be turned into an EQ."))
    }

    FileDialog {
        id: exportDialog
        title: qsTr("Export preset")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "txt"
        nameFilters: [qsTr("AutoEQ ParametricEQ (*.txt)")]
        onAccepted: win.toast(eq.exportFile(selectedFile) ? qsTr("Preset exported") : qsTr("Could not write the file"))
    }

    FileDialog {
        id: backupDialog
        title: qsTr("Back up settings and presets")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "json"
        nameFilters: [qsTr("Suzune backup (*.json)")]
        onAccepted: win.toast(eq.backup(selectedFile) ? qsTr("Backup saved") : qsTr("Could not write the file"))
    }

    FileDialog {
        id: restoreFile
        title: qsTr("Choose a backup")
        nameFilters: [qsTr("Suzune backup (*.json)")]
        onAccepted: restoreDialog.open()
    }

    ModalDialog {
        id: restoreDialog
        title: qsTr("Restore this backup?")
        anchors.centerIn: parent
        ColumnLayout {
            Label {
                Layout.preferredWidth: win.sp(400)
                wrapMode: Text.WordWrap
                color: win.m3.surfaceVariantInk
                text: qsTr("It replaces your current settings, and presets with the same name. Your other presets stay. Suzune then restarts, so the sound pauses for a moment.")
            }
        }
        footer: DialogButtonBox {
            TextButton {
                text: qsTr("Cancel")
                tip: qsTr("Close without changing anything")
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
            ActionButton {
                text: qsTr("Restore")
                tip: qsTr("Replace the current settings with the backup")
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
        }
        onAccepted: {
            if (eq.restoreBackup(restoreFile.selectedFile)) shell.restartRequested()
            else win.toast(qsTr("This file isn't a Suzune backup, or it could not be restored"))
        }
    }

    // M3 snackbar.
    Popup {
        id: snack
        parent: Overlay.overlay // the whole window: the content area starts below the header
        x: (win.width - width) / 2
        y: win.height - height - 24
        padding: 16
        background: Rectangle { radius: 4; color: win.m3.inverseSurface }
        Label {
            id: snackLabel
            width: Math.min(implicitWidth, win.width - 80)
            wrapMode: Text.WordWrap
            color: win.m3.inverseSurfaceInk
            font.pixelSize: win.sp(14)
        }
        Timer { id: snackTimer; interval: 3000; onTriggered: snack.close() }
    }
}
