#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "filepicker.h"
#include "theme.h"
#include "translator.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

class FakeFilePicker : public FilePicker {
public:
    explicit FakeFilePicker(const QString &selected = {}, QObject *parent = nullptr)
        : FilePicker(parent), m_selected(selected) {}

    void chooseDirectory(const QString &currentFolder) override {
        lastFolder = currentFolder;
        if (!m_selected.isEmpty())
            emit directorySelected(m_selected);
    }

    QString lastFolder;

private:
    QString m_selected;
};

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

// A deterministic fake yt-dlp script supporting --dump-single-json, progress,
// completion, slow/cancelable jobs, and simulated errors.
QString fakeYtDlp(const QString &directory) {
    const QString command = directory + "/yt-dlp";
    write(command, R"(#!/bin/bash
set -e
for arg in "$@"; do
  if [ "$arg" = "--dump-single-json" ]; then
    echo '{"title":"Omarchy Demo Clip","uploader":"Omacom","duration":185,"thumbnail":"","extractor_key":"Youtube"}'
    exit 0
  fi
done
url="${!#}"
if [[ "$url" == *"fail"* ]]; then
  echo "ERROR: Video unavailable" >&2
  exit 1
fi
if [[ "$url" == *"slow"* ]]; then
  echo "SNAG_TITLE|Slow Stream"
  echo "SNAG_PROG| 12.0%| 1.0MiB/s|00:30| 30.0MiB|NA|NA"
  sleep 10
  exit 0
fi
echo "SNAG_TITLE|Omarchy Demo Clip"
echo "SNAG_THUMB|qrc:/snag.svg"
echo "SNAG_UPLOADER|Omacom"
echo "SNAG_PROG| 45.5%| 12.4MiB/s|00:04| 42.8MiB|NA|NA"
echo "[Merger] Merging formats into mp4"
echo "SNAG_FILE|/tmp/omarchy-demo-clip.mp4"
exit 0
)");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QString fakeFfmpeg(const QString &directory) {
    const QString command = directory + "/ffmpeg";
    write(command, "#!/bin/bash\nexit 0\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text the sources hand to qsTr() or tr(), and whether a call passes it
// a count.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

} // namespace

class SnagTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QQuickStyle::setStyle("Material"); }

    void validatesUrlsAndFormatsHelpers() {
        QVERIFY(Backend::isValidUrl("https://www.youtube.com/watch?v=dQw4w9WgXcQ"));
        QVERIFY(Backend::isValidUrl("http://example.com/video"));
        QVERIFY(!Backend::isValidUrl("ftp://example.com/file"));
        QVERIFY(!Backend::isValidUrl("not a url"));
        QVERIFY(!Backend::isValidUrl(""));

        QCOMPARE(Backend::instantThumbnailForUrl("https://youtu.be/ozfNkwQ5e0s?si=abc"),
                 QString("https://i.ytimg.com/vi/ozfNkwQ5e0s/hqdefault.jpg"));
        QCOMPARE(Backend::instantThumbnailForUrl("https://www.youtube.com/watch?v=dQw4w9WgXcQ&t=12"),
                 QString("https://i.ytimg.com/vi/dQw4w9WgXcQ/hqdefault.jpg"));
        QCOMPARE(Backend::instantThumbnailForUrl("https://www.youtube.com/shorts/ozfNkwQ5e0s"),
                 QString("https://i.ytimg.com/vi/ozfNkwQ5e0s/hqdefault.jpg"));
        QCOMPARE(Backend::instantThumbnailForUrl("https://example.com/video"), QString());

        QCOMPARE(Backend::formatDuration(0), QString());
        QCOMPARE(Backend::formatDuration(65), QString("1:05"));
        QCOMPARE(Backend::formatDuration(3725), QString("1:02:05"));

        QCOMPARE(Backend::splitShellArgs("--proxy \"http://127.0.0.1:8080\" --retries 5"),
                 (QStringList{"--proxy", "http://127.0.0.1:8080", "--retries", "5"}));
    }

    void buildsYtDlpArgsForVideoAudioAndProOptions() {
        DownloadRequest video;
        video.url = "https://youtu.be/abc123";
        video.outputDir = "/tmp/downloads";
        video.audioOnly = false;
        video.videoQuality = "1080";
        video.videoContainer = "mp4";
        video.downloadSubtitles = true;
        video.autoSubtitles = true;
        video.subtitleLangs = "en,ru";
        video.sponsorBlock = true;
        video.downloadPlaylist = true;
        video.playlistItems = "1-3";
        video.clipSection = "00:10-00:45";
        video.cookiesBrowser = "firefox";
        video.speedLimit = "5M";
        video.filenameTemplate = "%(title)s [%(id)s].%(ext)s";
        video.extraArgs = "--retries 3";

        const QStringList args = Backend::buildYtDlpArgs(video, "/usr/bin");
        QVERIFY(args.contains("--merge-output-format"));
        QVERIFY(args.contains("mp4"));
        QVERIFY(args.contains("--write-subs"));
        QVERIFY(args.contains("--write-auto-subs"));
        QVERIFY(args.contains("--embed-subs"));
        QVERIFY(args.contains("en,ru"));
        QVERIFY(args.contains("--sponsorblock-remove"));
        QVERIFY(args.contains("--yes-playlist"));
        QVERIFY(args.contains("--playlist-items"));
        QVERIFY(args.contains("1-3"));
        QVERIFY(args.contains("--download-sections"));
        QVERIFY(args.contains("*00:10-00:45"));
        QVERIFY(args.contains("--force-keyframes-at-cuts"));
        QVERIFY(args.contains("--cookies-from-browser"));
        QVERIFY(args.contains("firefox"));
        QVERIFY(args.contains("--impersonate"));
        QCOMPARE(args.at(args.indexOf("--impersonate") + 1), QString("firefox"));
        QVERIFY(args.contains("--limit-rate"));
        QVERIFY(args.contains("5M"));
        QVERIFY(args.contains("/tmp/downloads/%(title)s [%(id)s].%(ext)s"));
        QVERIFY(args.contains("--retries"));
        QCOMPARE(args.last(), QString("https://youtu.be/abc123"));

        QCOMPARE(Backend::impersonateTargetForBrowser("firefox"), QString("firefox"));
        QCOMPARE(Backend::impersonateTargetForBrowser("brave"), QString("chrome"));
        QCOMPARE(Backend::impersonateTargetForBrowser("edge"), QString("edge"));
        QCOMPARE(Backend::impersonateTargetForBrowser("none"), QString());

        const QStringList noImpArgs = Backend::buildYtDlpArgs(video, "/usr/bin", false);
        QVERIFY(!noImpArgs.contains("--impersonate"));

        DownloadRequest audio;
        audio.url = "https://youtu.be/abc123";
        audio.outputDir = "/tmp/music";
        audio.audioOnly = true;
        audio.audioFormat = "flac";
        audio.downloadPlaylist = false;
        const QStringList audioArgs = Backend::buildYtDlpArgs(audio);
        QVERIFY(audioArgs.contains("-x"));
        QVERIFY(audioArgs.contains("--audio-format"));
        QVERIFY(audioArgs.contains("flac"));
        QVERIFY(audioArgs.contains("--no-playlist"));
    }

    void parsesProgressLines() {
        ProgressUpdate prog;
        QVERIFY(Backend::parseProgressLine(
            "SNAG_PROG| 62.5%| 14.2MiB/s|00:08| 42.8MiB|2|10", &prog));
        QCOMPARE(prog.fraction, 0.625);
        QCOMPARE(prog.speed, QString("14.2MiB/s"));
        QCOMPARE(prog.eta, QString("00:08"));
        QCOMPARE(prog.size, QString("42.8MiB"));
        QCOMPARE(prog.playlistText, QString("2 / 10"));

        QVERIFY(Backend::parseProgressLine("SNAG_PROG| 10.0%|NA|Unknown|NA|NA|NA", &prog));
        QCOMPARE(prog.fraction, 0.1);
        QVERIFY(prog.speed.isEmpty());
        QVERIFY(prog.eta.isEmpty());
        QVERIFY(prog.playlistText.isEmpty());

        QVERIFY(!Backend::parseProgressLine("[download] Destination: foo.mp4", &prog));
    }

    void probesDownloadsAndPersistsState() {
        QTemporaryDir dir;
        const QString stateFile = dir.filePath("state.json");
        const QString outDir = dir.filePath("out");
        QVERIFY(QDir().mkpath(outDir));

        auto *picker = new FakeFilePicker(outDir);
        Backend backend(stateFile, fakeYtDlp(dir.path()), fakeFfmpeg(dir.path()), picker);
        QVERIFY(backend.hasYtDlp());
        QVERIFY(backend.hasFfmpeg());

        backend.chooseOutputDir();
        QCOMPARE(backend.outputDir(), outDir);

        backend.setUrlInput("https://youtu.be/demo123");
        backend.probeUrl();
        QTRY_VERIFY(backend.previewReady());
        QCOMPARE(backend.previewTitle(), QString("Omarchy Demo Clip"));
        QCOMPARE(backend.previewUploader(), QString("Omacom"));
        QCOMPARE(backend.previewDuration(), QString("3:05"));

        backend.setSponsorBlock(true);
        QCOMPARE(backend.activeProCount(), 1);
        QVERIFY(backend.enqueueCurrent());
        QVERIFY(backend.urlInput().isEmpty());
        QCOMPARE(backend.totalCount(), 1);

        QTRY_COMPARE(backend.downloads()->itemAt(0)->status, QString("done"));
        QCOMPARE(backend.downloads()->itemAt(0)->outputPath, QString("/tmp/omarchy-demo-clip.mp4"));
        QCOMPARE(backend.downloads()->itemAt(0)->thumbnailUrl, QString("qrc:/snag.svg"));
        QCOMPARE(backend.downloads()->itemAt(0)->progress, 1.0);
        QCOMPARE(backend.activeCount(), 0);
        QCOMPARE(backend.completedCount(), 1);

        // Reloading from state.json restores both options and history.
        Backend reloaded(stateFile, fakeYtDlp(dir.path()), fakeFfmpeg(dir.path()), new FakeFilePicker());
        QCOMPARE(reloaded.outputDir(), outDir);
        QVERIFY(reloaded.sponsorBlock());
        QCOMPARE(reloaded.totalCount(), 1);
        QCOMPARE(reloaded.downloads()->itemAt(0)->title, QString("Omarchy Demo Clip"));
    }

    void cancelsFailsAndClearsDownloads() {
        QTemporaryDir dir;
        Backend backend(dir.filePath("state.json"), fakeYtDlp(dir.path()), fakeFfmpeg(dir.path()),
                        new FakeFilePicker());
        backend.setOutputDir(dir.path());

        // Simulated failure
        QVERIFY(backend.enqueueUrl("https://youtu.be/fail-test"));
        QTRY_COMPARE(backend.downloads()->itemAt(0)->status, QString("failed"));
        QVERIFY(backend.downloads()->itemAt(0)->error.contains("Video unavailable"));

        // Simulated slow download canceled by user
        QVERIFY(backend.enqueueUrl("https://youtu.be/slow-test"));
        const QString slowId = backend.downloads()->itemAt(0)->id;
        QTRY_COMPARE(backend.downloads()->itemAt(0)->status, QString("downloading"));
        backend.cancelDownload(slowId);
        QTRY_COMPARE(backend.downloads()->itemAt(0)->status, QString("canceled"));

        backend.clearCompleted();
        // Only the failed item remains after clearing done/canceled items.
        QCOMPARE(backend.totalCount(), 1);
        QCOMPARE(backend.downloads()->itemAt(0)->status, QString("failed"));
    }

    void reportsMissingTools() {
        QTemporaryDir dir;
        Backend backend(dir.filePath("state.json"), dir.filePath("no-yt-dlp"),
                        dir.filePath("no-ffmpeg"), new FakeFilePicker());
        QVERIFY(!backend.hasYtDlp());
        QVERIFY(!backend.hasFfmpeg());
        QVERIFY(!backend.enqueueUrl("https://youtu.be/abc"));
        QCOMPARE(backend.bannerError(), QString("missing_ytdlp"));

        // Browser profile detection finds only browsers present under the given home dir.
        QVERIFY(QDir(dir.path()).mkpath(".mozilla/firefox"));
        QVERIFY(QDir(dir.path()).mkpath(".config/BraveSoftware/Brave-Browser"));
        QCOMPARE(Backend::detectInstalledBrowsers(dir.path(), false),
                 (QStringList{"firefox", "brave"}));
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void windowLoadsAndAnswersTheKeyboard() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        Backend backend(dir.filePath("state.json"), fakeYtDlp(dir.path()), fakeFfmpeg(dir.path()),
                        new FakeFilePicker(dir.path()));
        backend.setOutputDir(dir.path());

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        // Empty state is visible before any download is queued.
        auto *emptyState = item(window->contentItem(), "emptyState");
        QVERIFY(emptyState);
        QVERIFY(emptyState->isVisible());

        // Highlighted primary button reads on the accent once enabled.
        backend.setUrlInput("https://example.com/demo123");
        auto *snagButton = item(window->contentItem(), "snagButton");
        QVERIFY(snagButton);
        QCOMPARE(snagButton->property("contentItem").value<QQuickItem *>()->property("color").value<QColor>(),
                 theme.accentForeground());

        // Single-key shortcut 'O' toggles the full options panel.
        auto *optionsPanel = item(window->contentItem(), "optionsPanel");
        QVERIFY(optionsPanel);
        QVERIFY(!optionsPanel->isVisible());
        QTest::keyClick(window, 'o');
        QTRY_VERIFY(optionsPanel->isVisible());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!optionsPanel->isVisible());

        // Single-key shortcuts are disabled while typing inside the URL field.
        auto *urlField = item(window->contentItem(), "urlField");
        QVERIFY(urlField);
        urlField->forceActiveFocus();
        QTest::keyClick(window, 'o');
        QTest::qWait(50);
        QVERIFY(!optionsPanel->isVisible());

        // Submitting via Return enqueues and completes using the fake yt-dlp.
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(backend.totalCount(), 1);
        QTRY_COMPARE(backend.downloads()->itemAt(0)->status, QString("done"));
        QVERIFY(!emptyState->isVisible());

        // Shortcuts overlay opens on F1 and closes on Escape.
        auto *help = window->findChild<QObject *>("help");
        QVERIFY(help);
        QTest::keyClick(window, Qt::Key_F1);
        QTRY_VERIFY(help->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }
};

QTEST_MAIN(SnagTests)
#include "snag_tests.moc"
