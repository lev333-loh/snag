import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 920
    height: 680
    minimumWidth: 680
    minimumHeight: 500
    visible: true
    title: "Snag"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property color surfaceColor: Qt.alpha(theme.foreground, theme.light ? 0.045 : 0.055)
    readonly property color surfaceStrong: Qt.alpha(theme.foreground, theme.light ? 0.08 : 0.095)
    readonly property color borderColor: Qt.alpha(theme.foreground, theme.light ? 0.12 : 0.14)
    readonly property color mutedColor: Qt.alpha(theme.foreground, 0.62)
    readonly property color subtleColor: Qt.alpha(theme.foreground, 0.42)
    readonly property color successColor: theme.colors.green || "#4CAF50"
    readonly property color errorColor: theme.colors.red || "#F44336"
    readonly property color warningColor: theme.colors.yellow || theme.accent
    readonly property int smallRadius: Math.min(4, theme.radius)

    property bool optionsOpen: false

    // Single-key shortcuts are disabled while any text field has focus so typing
    // into URL or option fields never triggers window shortcuts.
    readonly property bool typing: activeFocusItem instanceof TextInput
        || activeFocusItem instanceof TextEdit
        || quitDialog.opened

    readonly property var videoQualities: [
        { id: "best", label: qsTr("Best") },
        { id: "2160", label: "4K · 2160p" },
        { id: "1440", label: "1440p" },
        { id: "1080", label: "1080p" },
        { id: "720", label: "720p" },
        { id: "480", label: "480p" }
    ]
    readonly property var videoContainers: ["mp4", "mkv", "webm"]
    readonly property var audioFormats: ["mp3", "m4a", "opus", "flac", "wav"]
    readonly property var cookieBrowsers: {
        // Touch translator.language so labels re-translate on live language switches.
        void translator.language
        const defs = [
            { id: "firefox", name: "Firefox" },
            { id: "chrome", name: "Chrome" },
            { id: "chromium", name: "Chromium" },
            { id: "brave", name: "Brave" },
            { id: "edge", name: "Edge" }
        ]
        const installed = backend.installedBrowsers
        let list = [{ id: "none", label: qsTr("No browser") }]
        let missing = []
        for (let i = 0; i < defs.length; ++i) {
            const d = defs[i]
            if (installed.indexOf(d.id) >= 0)
                list.push({ id: d.id, label: d.name })
            else
                missing.push({ id: d.id, label: qsTr("%1 (not found)").arg(d.name) })
        }
        return list.concat(missing)
    }

    function indexForId(list, target) {
        for (let i = 0; i < list.length; ++i) {
            if (list[i].id === target)
                return i
        }
        return 0
    }

    function requestQuit() {
        if (backend.activeCount > 0)
            quitDialog.open()
        else
            Qt.quit()
    }

    function localizedBanner(code) {
        if (code === "invalid_url")
            return qsTr("Enter a valid http or https URL.")
        if (code === "missing_ytdlp")
            return qsTr("yt-dlp was not found in PATH. Install yt-dlp to download media.")
        if (code === "portal_unavailable")
            return qsTr("The desktop folder picker portal is not available.")
        if (code === "portal_subscribe_failed")
            return qsTr("Could not listen for the folder picker response.")
        return code
    }

    function localizedStatus(status) {
        if (status === "queued")
            return qsTr("Queued")
        if (status === "downloading")
            return qsTr("Downloading")
        if (status === "processing")
            return qsTr("Processing")
        if (status === "done")
            return qsTr("Done")
        if (status === "failed")
            return qsTr("Failed")
        if (status === "canceled")
            return qsTr("Canceled")
        return status
    }

    function formatPercent(progress) {
        // Touch translator.language so percentages re-render on live language switch.
        void translator.language
        return Math.round(progress * 100).toLocaleString(Qt.locale(), "f", 0) + "%"
    }

    onClosing: function(close) {
        if (backend.activeCount > 0 && !quitDialog.confirmedQuit) {
            close.accepted = false
            quitDialog.open()
        }
    }

    // Keyboard shortcuts
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "?"; enabled: !win.typing; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.requestQuit() }
    Shortcut { sequence: "Q"; enabled: !win.typing; onActivated: win.requestQuit() }
    Shortcut { sequence: "Ctrl+L"; onActivated: { urlField.forceActiveFocus(); urlField.selectAll() } }
    Shortcut { sequence: "Ctrl+Shift+V"; onActivated: backend.pasteFromClipboard() }
    Shortcut { sequence: "Ctrl+Return"; onActivated: backend.enqueueCurrent() }
    Shortcut { sequence: "Ctrl+O"; onActivated: win.optionsOpen = !win.optionsOpen }
    Shortcut { sequence: "O"; enabled: !win.typing; onActivated: win.optionsOpen = !win.optionsOpen }
    Shortcut { sequence: "Ctrl+D"; onActivated: backend.chooseOutputDir() }
    Shortcut { sequence: "Ctrl+K"; enabled: backend.completedCount > 0; onActivated: backend.clearCompleted() }
    Shortcut {
        sequence: "Escape"
        enabled: !help.opened && !quitDialog.opened
        onActivated: {
            if (win.optionsOpen)
                win.optionsOpen = false
            else if (urlField.activeFocus)
                rootItem.forceActiveFocus()
        }
    }

    // Debounce live metadata probing when the user types or pastes a URL.
    Timer {
        id: probeTimer
        interval: 250
        repeat: false
        onTriggered: backend.probeUrl()
    }

    Item {
        id: rootItem
        anchors.fill: parent
        focus: true
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 24
            spacing: 14

            // Top bar: minimal wordmark, active count, options drawer toggle, shortcuts.
            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                Label {
                    text: "Snag"
                    font.pixelSize: 22
                    font.bold: true
                    color: theme.foreground
                }

                Rectangle {
                    visible: backend.activeCount > 0
                    radius: win.smallRadius
                    color: Qt.alpha(theme.accent, 0.16)
                    border.color: Qt.alpha(theme.accent, 0.35)
                    implicitWidth: activeLabel.implicitWidth + 16
                    implicitHeight: 24

                    Label {
                        id: activeLabel
                        anchors.centerIn: parent
                        text: qsTr("%Ln active", "", backend.activeCount)
                        font.pixelSize: 12
                        font.bold: true
                        color: theme.accent
                    }
                }

                Item { Layout.fillWidth: true }

                Button {
                    id: clearButton
                    objectName: "clearButton"
                    visible: backend.completedCount > 0
                    flat: true
                    text: qsTr("Clear done")
                    Material.roundedScale: theme.radius
                    focusPolicy: Qt.NoFocus
                    onClicked: backend.clearCompleted()
                }

                Button {
                    id: optionsToggle
                    objectName: "optionsToggle"
                    flat: !win.optionsOpen
                    highlighted: win.optionsOpen
                    text: backend.activeProCount > 0
                        ? qsTr("Options (%1)").arg(backend.activeProCount)
                        : qsTr("Options")
                    Material.roundedScale: theme.radius
                    focusPolicy: Qt.NoFocus
                    onClicked: win.optionsOpen = !win.optionsOpen
                    contentItem: Label {
                        text: optionsToggle.text
                        font: optionsToggle.font
                        color: win.optionsOpen
                            ? theme.accentForeground
                            : (backend.activeProCount > 0 ? theme.accent : theme.foreground)
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Button {
                    id: helpButton
                    objectName: "helpButton"
                    flat: true
                    text: "?"
                    implicitWidth: 36
                    Material.roundedScale: theme.radius
                    focusPolicy: Qt.NoFocus
                    onClicked: help.opened ? help.close() : help.open()
                }
            }

            // Missing tool or runtime error banner.
            Rectangle {
                id: errorBanner
                objectName: "errorBanner"
                visible: !backend.hasYtDlp || !backend.hasFfmpeg || backend.bannerError !== ""
                Layout.fillWidth: true
                radius: theme.radius
                color: Qt.alpha(!backend.hasYtDlp || backend.bannerError !== "" ? win.errorColor : win.warningColor, 0.13)
                border.color: Qt.alpha(!backend.hasYtDlp || backend.bannerError !== "" ? win.errorColor : win.warningColor, 0.4)
                implicitHeight: bannerRow.implicitHeight + 16

                RowLayout {
                    id: bannerRow
                    anchors.fill: parent
                    anchors.leftMargin: 14
                    anchors.rightMargin: 10
                    spacing: 10

                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        font.pixelSize: 13
                        text: !backend.hasYtDlp
                            ? qsTr("yt-dlp was not found in PATH. Install yt-dlp to download media.")
                            : (backend.bannerError !== ""
                                ? win.localizedBanner(backend.bannerError)
                                : qsTr("ffmpeg was not found in PATH. Audio conversion and format merging require ffmpeg."))
                    }

                    Button {
                        visible: backend.bannerError !== ""
                        flat: true
                        text: qsTr("Dismiss")
                        Material.roundedScale: theme.radius
                        focusPolicy: Qt.NoFocus
                        onClicked: backend.dismissBanner()
                    }
                }
            }

            // Hero URL input bar.
            Rectangle {
                Layout.fillWidth: true
                radius: theme.radius
                color: win.surfaceColor
                border.width: urlField.activeFocus ? 2 : 1
                border.color: urlField.activeFocus ? theme.accent : win.borderColor
                implicitHeight: 54

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 14
                    anchors.rightMargin: 8
                    spacing: 8

                    TextInput {
                        id: urlField
                        objectName: "urlField"
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignVCenter
                        color: theme.foreground
                        selectionColor: theme.colors.selection || theme.accent
                        selectedTextColor: theme.foreground
                        font.pixelSize: 15
                        clip: true
                        text: backend.urlInput
                        onTextEdited: {
                            backend.urlInput = text
                            if (text.trim().startsWith("http://") || text.trim().startsWith("https://"))
                                probeTimer.restart()
                            else
                                probeTimer.stop()
                        }
                        onAccepted: backend.enqueueCurrent()

                        Label {
                            anchors.fill: parent
                            verticalAlignment: Text.AlignVCenter
                            visible: urlField.text.length === 0
                            text: qsTr("Paste a video, audio, or playlist URL...")
                            color: win.subtleColor
                            font.pixelSize: 15
                            elide: Text.ElideRight
                        }
                    }

                    Button {
                        id: pasteButton
                        objectName: "pasteButton"
                        flat: true
                        text: qsTr("Paste")
                        Material.roundedScale: theme.radius
                        focusPolicy: Qt.NoFocus
                        onClicked: backend.pasteFromClipboard()
                    }

                    Button {
                        id: snagButton
                        objectName: "snagButton"
                        highlighted: true
                        text: qsTr("Snag")
                        Material.roundedScale: theme.radius
                        focusPolicy: Qt.NoFocus
                        enabled: backend.urlInput.trim().length > 0 && backend.hasYtDlp
                        onClicked: backend.enqueueCurrent()
                        contentItem: Label {
                            text: snagButton.text
                            font.pixelSize: 14
                            font.bold: true
                            color: snagButton.enabled ? theme.accentForeground : win.mutedColor
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }
            }

            // Minimalist quick preset strip: Video/Audio toggle, quality/format, folder picker.
            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                // Segmented Video / Audio switch.
                Rectangle {
                    radius: theme.radius
                    color: win.surfaceColor
                    border.color: win.borderColor
                    implicitWidth: modeRow.implicitWidth + 6
                    implicitHeight: 38

                    RowLayout {
                        id: modeRow
                        anchors.centerIn: parent
                        spacing: 2

                        Rectangle {
                            id: videoModePill
                            objectName: "videoModeButton"
                            radius: Math.max(0, theme.radius - 2)
                            color: !backend.audioOnly ? theme.accent : "transparent"
                            implicitWidth: videoModeLabel.implicitWidth + 22
                            implicitHeight: 30

                            Label {
                                id: videoModeLabel
                                anchors.centerIn: parent
                                text: qsTr("Video")
                                font.pixelSize: 13
                                font.bold: !backend.audioOnly
                                color: !backend.audioOnly ? theme.accentForeground : theme.foreground
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: backend.audioOnly = false
                            }
                        }

                        Rectangle {
                            id: audioModePill
                            objectName: "audioModeButton"
                            radius: Math.max(0, theme.radius - 2)
                            color: backend.audioOnly ? theme.accent : "transparent"
                            implicitWidth: audioModeLabel.implicitWidth + 22
                            implicitHeight: 30

                            Label {
                                id: audioModeLabel
                                anchors.centerIn: parent
                                text: qsTr("Audio")
                                font.pixelSize: 13
                                font.bold: backend.audioOnly
                                color: backend.audioOnly ? theme.accentForeground : theme.foreground
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: backend.audioOnly = true
                            }
                        }
                    }
                }

                ComboBox {
                    id: qualityBox
                    objectName: "qualityBox"
                    visible: !backend.audioOnly
                    implicitWidth: 132
                    implicitHeight: 38
                    model: win.videoQualities
                    textRole: "label"
                    currentIndex: win.indexForId(win.videoQualities, backend.videoQuality)
                    Material.roundedScale: theme.radius
                    focusPolicy: Qt.NoFocus
                    onActivated: function(idx) {
                        backend.videoQuality = win.videoQualities[idx].id
                    }
                }

                ComboBox {
                    id: containerBox
                    objectName: "containerBox"
                    visible: !backend.audioOnly
                    implicitWidth: 94
                    implicitHeight: 38
                    model: ["MP4", "MKV", "WebM"]
                    currentIndex: Math.max(0, win.videoContainers.indexOf(backend.videoContainer))
                    Material.roundedScale: theme.radius
                    focusPolicy: Qt.NoFocus
                    onActivated: function(idx) {
                        backend.videoContainer = win.videoContainers[idx]
                    }
                }

                ComboBox {
                    id: audioFormatBox
                    objectName: "audioFormatBox"
                    visible: backend.audioOnly
                    implicitWidth: 112
                    implicitHeight: 38
                    model: ["MP3", "M4A", "Opus", "FLAC", "WAV"]
                    currentIndex: Math.max(0, win.audioFormats.indexOf(backend.audioFormat))
                    Material.roundedScale: theme.radius
                    focusPolicy: Qt.NoFocus
                    onActivated: function(idx) {
                        backend.audioFormat = win.audioFormats[idx]
                    }
                }

                ComboBox {
                    id: browserBox
                    objectName: "browserBox"
                    implicitWidth: 136
                    implicitHeight: 38
                    model: win.cookieBrowsers
                    textRole: "label"
                    currentIndex: win.indexForId(win.cookieBrowsers, backend.cookiesBrowser)
                    Material.roundedScale: theme.radius
                    focusPolicy: Qt.NoFocus
                    onActivated: function(idx) {
                        backend.cookiesBrowser = win.cookieBrowsers[idx].id
                        if (backend.urlInput.trim().length > 0)
                            backend.probeUrl()
                    }
                }

                Item { Layout.fillWidth: true }

                Button {
                    id: folderButton
                    objectName: "folderButton"
                    flat: true
                    implicitHeight: 38
                    Layout.maximumWidth: 260
                    Material.roundedScale: theme.radius
                    focusPolicy: Qt.NoFocus
                    onClicked: backend.chooseOutputDir()
                    background: Rectangle {
                        radius: theme.radius
                        color: folderButton.hovered ? win.surfaceStrong : win.surfaceColor
                        border.color: win.borderColor
                    }
                    contentItem: RowLayout {
                        spacing: 6
                        Label {
                            text: qsTr("Save to:")
                            font.pixelSize: 12
                            color: win.mutedColor
                        }
                        Label {
                            Layout.fillWidth: true
                            text: backend.shortOutputDir
                            font.pixelSize: 13
                            color: theme.foreground
                            elide: Text.ElideMiddle
                        }
                    }
                }
            }

            // Live preview card when inspecting a pasted URL.
            Rectangle {
                id: previewCard
                objectName: "previewCard"
                visible: backend.probing || backend.previewReady || backend.previewError !== ""
                Layout.fillWidth: true
                radius: theme.radius
                color: win.surfaceColor
                border.color: backend.previewError !== "" ? Qt.alpha(win.errorColor, 0.45) : win.borderColor
                implicitHeight: previewRow.implicitHeight + 20

                RowLayout {
                    id: previewRow
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 12

                    Rectangle {
                        visible: backend.previewThumbnail !== ""
                        Layout.preferredWidth: 112
                        Layout.preferredHeight: 63
                        radius: win.smallRadius
                        color: win.surfaceStrong
                        clip: true

                        Image {
                            anchors.fill: parent
                            source: backend.previewThumbnail
                            sourceSize.width: 224
                            sourceSize.height: 126
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                        }
                    }

                    BusyIndicator {
                        visible: backend.probing
                        running: backend.probing
                        Layout.preferredWidth: 28
                        Layout.preferredHeight: 28
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 3

                        Label {
                            Layout.fillWidth: true
                            font.pixelSize: 14
                            font.bold: true
                            elide: Text.ElideRight
                            text: backend.probing
                                ? qsTr("Fetching media info...")
                                : (backend.previewError !== ""
                                    ? qsTr("Could not inspect link")
                                    : backend.previewTitle)
                        }

                        Label {
                            Layout.fillWidth: true
                            font.pixelSize: 12
                            color: backend.previewError !== "" ? win.errorColor : win.mutedColor
                            elide: Text.ElideRight
                            text: {
                                if (backend.probing)
                                    return backend.urlInput.trim()
                                if (backend.previewError !== "")
                                    return backend.previewError
                                let parts = []
                                if (backend.previewUploader !== "")
                                    parts.push(backend.previewUploader)
                                if (backend.previewSite !== "")
                                    parts.push(backend.previewSite)
                                if (backend.previewIsPlaylist)
                                    parts.push(qsTr("%Ln items", "", backend.previewPlaylistCount))
                                else if (backend.previewDuration !== "")
                                    parts.push(backend.previewDuration)
                                return parts.join(" · ")
                            }
                        }
                    }

                    Button {
                        flat: true
                        text: "×"
                        implicitWidth: 32
                        Material.roundedScale: theme.radius
                        focusPolicy: Qt.NoFocus
                        onClicked: backend.clearPreview()
                    }
                }
            }

            // Collapsible full-downloader Pro Options panel.
            Rectangle {
                id: optionsPanel
                objectName: "optionsPanel"
                visible: win.optionsOpen
                Layout.fillWidth: true
                radius: theme.radius
                color: win.surfaceColor
                border.color: win.borderColor
                implicitHeight: optionsCol.implicitHeight + 24

                ColumnLayout {
                    id: optionsCol
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 10

                    // Row 1: Toggles
                    GridLayout {
                        Layout.fillWidth: true
                        columns: 3
                        columnSpacing: 16
                        rowSpacing: 4

                        CheckBox {
                            objectName: "subtitlesCheck"
                            text: qsTr("Subtitles")
                            checked: backend.downloadSubtitles
                            topPadding: 2
                            bottomPadding: 2
                            focusPolicy: Qt.NoFocus
                            onToggled: backend.downloadSubtitles = checked
                        }

                        CheckBox {
                            objectName: "autoSubsCheck"
                            text: qsTr("Auto-generated subs")
                            enabled: backend.downloadSubtitles
                            checked: backend.autoSubtitles
                            topPadding: 2
                            bottomPadding: 2
                            focusPolicy: Qt.NoFocus
                            onToggled: backend.autoSubtitles = checked
                        }

                        CheckBox {
                            objectName: "sponsorBlockCheck"
                            text: qsTr("SponsorBlock")
                            checked: backend.sponsorBlock
                            topPadding: 2
                            bottomPadding: 2
                            focusPolicy: Qt.NoFocus
                            onToggled: backend.sponsorBlock = checked
                        }

                        CheckBox {
                            text: qsTr("Embed thumbnail")
                            checked: backend.embedThumbnail
                            topPadding: 2
                            bottomPadding: 2
                            focusPolicy: Qt.NoFocus
                            onToggled: backend.embedThumbnail = checked
                        }

                        CheckBox {
                            text: qsTr("Metadata & chapters")
                            checked: backend.embedMetadata
                            topPadding: 2
                            bottomPadding: 2
                            focusPolicy: Qt.NoFocus
                            onToggled: backend.embedMetadata = checked
                        }

                        CheckBox {
                            objectName: "playlistCheck"
                            text: qsTr("Download playlist")
                            checked: backend.downloadPlaylist
                            topPadding: 2
                            bottomPadding: 2
                            focusPolicy: Qt.NoFocus
                            onToggled: backend.downloadPlaylist = checked
                        }
                    }

                    // Row 2: Structured fields
                    GridLayout {
                        Layout.fillWidth: true
                        columns: 3
                        columnSpacing: 12
                        rowSpacing: 8

                        TextField {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            enabled: backend.downloadSubtitles
                            placeholderText: qsTr("Sub langs (en,ru,da)")
                            text: backend.subtitleLangs
                            onTextEdited: backend.subtitleLangs = text
                        }

                        TextField {
                            objectName: "clipField"
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            placeholderText: qsTr("Clip (00:10-01:25)")
                            text: backend.clipSection
                            onTextEdited: backend.clipSection = text
                        }

                        TextField {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            enabled: backend.downloadPlaylist
                            placeholderText: qsTr("Playlist items (1-5,8)")
                            text: backend.playlistItems
                            onTextEdited: backend.playlistItems = text
                        }

                        CheckBox {
                            objectName: "impersonateCheck"
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            enabled: backend.hasImpersonate && backend.cookiesBrowser !== "none"
                            text: backend.hasImpersonate
                                ? qsTr("Browser TLS impersonation")
                                : qsTr("Browser TLS impersonation (needs python-curl_cffi)")
                            checked: backend.impersonateBrowser && backend.hasImpersonate
                            topPadding: 2
                            bottomPadding: 2
                            focusPolicy: Qt.NoFocus
                            onToggled: backend.impersonateBrowser = checked
                        }

                        TextField {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            placeholderText: qsTr("Speed limit (5M)")
                            text: backend.speedLimit
                            onTextEdited: backend.speedLimit = text
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            spacing: 8

                            Label {
                                text: qsTr("Parallel")
                                font.pixelSize: 13
                                color: win.mutedColor
                            }

                            SpinBox {
                                from: 1
                                to: 4
                                value: backend.maxConcurrent
                                focusPolicy: Qt.NoFocus
                                onValueModified: backend.maxConcurrent = value
                            }
                        }
                    }

                    // Row 3: Power-user template + extra flags + reset
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12

                        TextField {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            placeholderText: qsTr("Filename template")
                            text: backend.filenameTemplate
                            onTextEdited: backend.filenameTemplate = text
                        }

                        TextField {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            placeholderText: qsTr("Extra yt-dlp flags")
                            text: backend.extraArgs
                            onTextEdited: backend.extraArgs = text
                        }

                        Button {
                            flat: true
                            text: qsTr("Reset")
                            Material.roundedScale: theme.radius
                            focusPolicy: Qt.NoFocus
                            onClicked: backend.resetProOptions()
                        }
                    }
                }
            }

            // Main area: Download queue or clean minimalist empty state.
            Item {
                id: queueArea
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true

                ListView {
                    id: queueList
                    objectName: "queueList"
                    anchors.fill: parent
                    clip: true
                    spacing: 10
                    model: backend.downloads
                    visible: count > 0

                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    delegate: Rectangle {
                        required property int index
                        required property string itemId
                        required property string url
                        required property string title
                        required property string uploader
                        required property string thumbnailUrl
                        required property string durationText
                        required property string summary
                        required property string status
                        required property real progress
                        required property string speedText
                        required property string etaText
                        required property string sizeText
                        required property string playlistText
                        required property string outputPath
                        required property string outputDir
                        required property string errorText

                        readonly property bool isActive: status === "queued"
                            || status === "downloading"
                            || status === "processing"

                        width: ListView.view.width
                        implicitHeight: cardCol.implicitHeight + 24
                        radius: theme.radius
                        color: win.surfaceColor
                        border.color: status === "failed"
                            ? Qt.alpha(win.errorColor, 0.45)
                            : (status === "downloading" ? Qt.alpha(theme.accent, 0.4) : win.borderColor)

                        ColumnLayout {
                            id: cardCol
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 8

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 12

                                // Thumbnail or clean accent tile
                                Rectangle {
                                    Layout.preferredWidth: 80
                                    Layout.preferredHeight: 45
                                    radius: win.smallRadius
                                    color: win.surfaceStrong
                                    clip: true

                                    Label {
                                        anchors.centerIn: parent
                                        visible: thumbImg.status !== Image.Ready
                                        text: summary.indexOf("MP3") === 0 || summary.indexOf("M4A") === 0
                                            || summary.indexOf("OPUS") === 0 || summary.indexOf("FLAC") === 0
                                            || summary.indexOf("WAV") === 0 ? "♪" : "▶"
                                        font.pixelSize: 18
                                        color: theme.accent
                                    }

                                    Image {
                                        id: thumbImg
                                        anchors.fill: parent
                                        source: thumbnailUrl
                                        sourceSize.width: 160
                                        sourceSize.height: 90
                                        fillMode: Image.PreserveAspectCrop
                                        asynchronous: true
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 4

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 8

                                        Label {
                                            Layout.fillWidth: true
                                            text: title
                                            font.pixelSize: 14
                                            font.bold: true
                                            elide: Text.ElideRight
                                        }

                                        Rectangle {
                                            radius: win.smallRadius
                                            color: Qt.alpha(theme.accent, 0.14)
                                            implicitWidth: summaryLabel.implicitWidth + 12
                                            implicitHeight: 20

                                            Label {
                                                id: summaryLabel
                                                anchors.centerIn: parent
                                                text: summary
                                                font.pixelSize: 11
                                                font.bold: true
                                                color: theme.accent
                                            }
                                        }
                                    }

                                    Label {
                                        Layout.fillWidth: true
                                        font.pixelSize: 12
                                        elide: Text.ElideRight
                                        color: status === "failed"
                                            ? win.errorColor
                                            : (status === "done" ? win.successColor : win.mutedColor)
                                        text: {
                                            let parts = [win.localizedStatus(status)]
                                            if (playlistText !== "")
                                                parts.push(playlistText)
                                            if (status === "downloading") {
                                                parts.push(win.formatPercent(progress))
                                                if (speedText !== "")
                                                    parts.push(speedText)
                                                if (etaText !== "")
                                                    parts.push(qsTr("ETA %1").arg(etaText))
                                            }
                                            if (sizeText !== "")
                                                parts.push(sizeText)
                                            if (status === "failed" && errorText !== "")
                                                parts.push(errorText)
                                            return parts.join(" · ")
                                        }
                                    }
                                }

                                // Inline row actions
                                RowLayout {
                                    spacing: 4

                                    Button {
                                        visible: isActive
                                        flat: true
                                        text: qsTr("Cancel")
                                        Material.roundedScale: theme.radius
                                        focusPolicy: Qt.NoFocus
                                        onClicked: backend.cancelDownload(itemId)
                                    }

                                    Button {
                                        visible: status === "failed" || status === "canceled"
                                        flat: true
                                        text: qsTr("Retry")
                                        Material.roundedScale: theme.radius
                                        focusPolicy: Qt.NoFocus
                                        onClicked: backend.retryDownload(itemId)
                                    }

                                    Button {
                                        visible: status === "done"
                                        flat: true
                                        text: qsTr("Open")
                                        Material.roundedScale: theme.radius
                                        focusPolicy: Qt.NoFocus
                                        onClicked: backend.openFile(itemId)
                                    }

                                    Button {
                                        visible: status === "done"
                                        flat: true
                                        text: qsTr("Folder")
                                        Material.roundedScale: theme.radius
                                        focusPolicy: Qt.NoFocus
                                        onClicked: backend.openFolder(itemId)
                                    }

                                    Button {
                                        flat: true
                                        text: "×"
                                        implicitWidth: 32
                                        Material.roundedScale: theme.radius
                                        focusPolicy: Qt.NoFocus
                                        onClicked: backend.removeDownload(itemId)
                                    }
                                }
                            }

                            // Slim live progress track
                            Rectangle {
                                visible: isActive || status === "done" || status === "failed"
                                Layout.fillWidth: true
                                Layout.preferredHeight: 4
                                radius: Math.min(2, theme.radius)
                                color: win.surfaceStrong
                                clip: true

                                Rectangle {
                                    height: parent.height
                                    radius: parent.radius
                                    width: status === "processing"
                                        ? parent.width
                                        : Math.round(parent.width * Math.max(0, Math.min(1, progress)))
                                    color: status === "done"
                                        ? win.successColor
                                        : (status === "failed" ? win.errorColor : theme.accent)
                                    opacity: status === "processing" ? 0.65 : 1.0
                                }
                            }
                        }
                    }
                }

                // Minimalist empty state
                ColumnLayout {
                    objectName: "emptyState"
                    anchors.centerIn: parent
                    width: Math.min(parent.width - 48, 460)
                    visible: queueList.count === 0
                    spacing: queueArea.height < 185 ? 6 : 12

                    Rectangle {
                        visible: queueArea.height >= 185
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: 56
                        Layout.preferredHeight: 56
                        radius: theme.radius > 0 ? Math.min(theme.radius * 2, 16) : 0
                        color: Qt.alpha(theme.accent, 0.14)
                        border.color: Qt.alpha(theme.accent, 0.32)

                        Label {
                            anchors.centerIn: parent
                            text: "↓"
                            font.pixelSize: 28
                            font.bold: true
                            color: theme.accent
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        text: qsTr("Paste any link to snag video or audio")
                        font.pixelSize: 18
                        font.bold: true
                    }

                    Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        text: qsTr("Supports YouTube, TikTok, X, Twitch, SoundCloud, and 1,000+ sites via yt-dlp.")
                        font.pixelSize: 13
                        color: win.mutedColor
                    }

                    Label {
                        Layout.fillWidth: true
                        Layout.topMargin: 4
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        text: qsTr("Ctrl+Shift+V paste · O options · ? shortcuts")
                        font.pixelSize: 12
                        color: win.subtleColor
                    }
                }
            }
        }
    }

    // Shortcuts overlay
    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        Overlay.modal: Rectangle {
            color: Qt.rgba(0, 0, 0, theme.light ? 0.35 : 0.65)
        }
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection || win.borderColor
            radius: theme.radius
        }

        ColumnLayout {
            spacing: 10
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                text: qsTr("Keyboard shortcuts")
                font.pixelSize: 16
                font.bold: true
                Layout.bottomMargin: 4
            }

            Repeater {
                model: [
                    { keys: "Ctrl+Shift+V", action: qsTr("Paste URL and inspect") },
                    { keys: "Ctrl+L", action: qsTr("Focus URL bar") },
                    { keys: "Ctrl+Return", action: qsTr("Start download") },
                    { keys: "O / Ctrl+O", action: qsTr("Toggle full options") },
                    { keys: "Ctrl+D", action: qsTr("Choose download folder") },
                    { keys: "Ctrl+K", action: qsTr("Clear completed items") },
                    { keys: "? / F1", action: qsTr("Show or hide the shortcuts") },
                    { keys: "Q / Ctrl+Q", action: qsTr("Quit") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24

                    Label {
                        Layout.preferredWidth: 112
                        text: modelData.keys
                        color: theme.accent
                        font.bold: true
                    }
                    Label {
                        text: modelData.action
                    }
                }
            }
        }
    }

    // Confirm quit while downloads are active
    Dialog {
        id: quitDialog
        objectName: "quitDialog"
        property bool confirmedQuit: false
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        title: qsTr("Downloads in progress")
        Material.roundedScale: theme.radius
        Overlay.modal: Rectangle {
            color: Qt.rgba(0, 0, 0, theme.light ? 0.35 : 0.65)
        }
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection || win.borderColor
            radius: theme.radius
        }
        standardButtons: Dialog.Cancel | Dialog.Yes
        onAccepted: {
            confirmedQuit = true
            backend.stopAllActive()
            Qt.quit()
        }

        ColumnLayout {
            implicitWidth: 360
            spacing: 8
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: qsTr("Active downloads will be canceled if you quit now. Quit anyway?")
            }
        }
    }
}
