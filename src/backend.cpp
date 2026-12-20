#include "backend.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QUuid>

#include <cmath>

#include "portalfilepicker.h"

namespace {

constexpr int kMaxPersistedItems = 50;

QString cleanField(const QString &raw) {
    const QString trimmed = raw.trimmed();
    if (trimmed.isEmpty() || trimmed == QStringLiteral("NA") || trimmed == QStringLiteral("N/A")
        || trimmed == QStringLiteral("None") || trimmed == QStringLiteral("Unknown")) {
        return {};
    }
    return trimmed;
}

QString fallbackTitleForUrl(const QString &urlText) {
    const QUrl url(urlText);
    if (!url.isValid())
        return urlText;
    const QString host = url.host();
    const QString path = url.path();
    if (host.isEmpty())
        return urlText;
    return path.size() > 1 ? (host + path.left(48)) : host;
}

QString resolveExecutable(const QString &explicitPath, const QString &name) {
    if (!explicitPath.isEmpty()) {
        const QFileInfo info(explicitPath);
        if (info.exists() && info.isExecutable())
            return info.absoluteFilePath();
        return QStandardPaths::findExecutable(explicitPath);
    }
    return QStandardPaths::findExecutable(name);
}

} // namespace

Backend::Backend(const QString &stateFile, const QString &ytDlpBinary,
                 const QString &ffmpegBinary, FilePicker *filePicker, QObject *parent)
    : QObject(parent)
    , m_stateFile(stateFile.isEmpty() ? defaultStatePath() : stateFile)
    , m_ytDlpPath(resolveExecutable(ytDlpBinary, QStringLiteral("yt-dlp")))
    , m_ffmpegPath(resolveExecutable(ffmpegBinary, QStringLiteral("ffmpeg")))
    , m_hasImpersonate(detectImpersonateSupport())
    , m_installedBrowsers(detectInstalledBrowsers())
    , m_filePicker(filePicker ? filePicker : new PortalFilePicker(this))
    , m_outputDir(defaultDownloadsDir()) {
    if (m_filePicker->parent() == nullptr)
        m_filePicker->setParent(this);

    connect(m_filePicker, &FilePicker::directorySelected, this, [this](const QString &path) {
        setOutputDir(path);
    });
    connect(m_filePicker, &FilePicker::failed, this, [this](const QString &message) {
        setBannerError(message);
    });

    loadState();
}

Backend::~Backend() {
    cancelProbe();
    stopAllActive();
}

void Backend::setUrlInput(const QString &url) {
    if (m_urlInput == url)
        return;
    m_urlInput = url;
    emit urlInputChanged();
    if (m_urlInput.trimmed().isEmpty())
        clearPreview();
}

void Backend::setAudioOnly(bool v) {
    if (m_audioOnly == v)
        return;
    m_audioOnly = v;
    emit optionsChanged();
    saveState();
}

void Backend::setVideoQuality(const QString &v) {
    if (m_videoQuality == v || v.isEmpty())
        return;
    m_videoQuality = v;
    emit optionsChanged();
    saveState();
}

void Backend::setVideoContainer(const QString &v) {
    if (m_videoContainer == v || v.isEmpty())
        return;
    m_videoContainer = v;
    emit optionsChanged();
    saveState();
}

void Backend::setAudioFormat(const QString &v) {
    if (m_audioFormat == v || v.isEmpty())
        return;
    m_audioFormat = v;
    emit optionsChanged();
    saveState();
}

void Backend::setOutputDir(const QString &v) {
    const QString cleaned = v.trimmed();
    if (cleaned.isEmpty() || m_outputDir == cleaned)
        return;
    m_outputDir = cleaned;
    emit optionsChanged();
    saveState();
}

QString Backend::shortOutputDir() const {
    const QString home = QDir::homePath();
    if (m_outputDir == home)
        return QStringLiteral("~");
    if (m_outputDir.startsWith(home + QLatin1Char('/')))
        return QStringLiteral("~") + m_outputDir.mid(home.size());
    return m_outputDir;
}

void Backend::setDownloadSubtitles(bool v) {
    if (m_downloadSubtitles == v)
        return;
    m_downloadSubtitles = v;
    emit optionsChanged();
    saveState();
}

void Backend::setAutoSubtitles(bool v) {
    if (m_autoSubtitles == v)
        return;
    m_autoSubtitles = v;
    emit optionsChanged();
    saveState();
}

void Backend::setSubtitleLangs(const QString &v) {
    if (m_subtitleLangs == v)
        return;
    m_subtitleLangs = v;
    emit optionsChanged();
    saveState();
}

void Backend::setEmbedThumbnail(bool v) {
    if (m_embedThumbnail == v)
        return;
    m_embedThumbnail = v;
    emit optionsChanged();
    saveState();
}

void Backend::setEmbedMetadata(bool v) {
    if (m_embedMetadata == v)
        return;
    m_embedMetadata = v;
    emit optionsChanged();
    saveState();
}

void Backend::setSponsorBlock(bool v) {
    if (m_sponsorBlock == v)
        return;
    m_sponsorBlock = v;
    emit optionsChanged();
    saveState();
}

void Backend::setDownloadPlaylist(bool v) {
    if (m_downloadPlaylist == v)
        return;
    m_downloadPlaylist = v;
    emit optionsChanged();
    saveState();
}

void Backend::setPlaylistItems(const QString &v) {
    if (m_playlistItems == v)
        return;
    m_playlistItems = v;
    emit optionsChanged();
    saveState();
}

void Backend::setClipSection(const QString &v) {
    if (m_clipSection == v)
        return;
    m_clipSection = v;
    emit optionsChanged();
    saveState();
}

void Backend::setCookiesBrowser(const QString &v) {
    if (m_cookiesBrowser == v || v.isEmpty())
        return;
    m_cookiesBrowser = v;
    emit optionsChanged();
    saveState();
}

void Backend::setImpersonateBrowser(bool v) {
    if (m_impersonateBrowser == v)
        return;
    m_impersonateBrowser = v;
    emit optionsChanged();
    saveState();
}

void Backend::setSpeedLimit(const QString &v) {
    if (m_speedLimit == v)
        return;
    m_speedLimit = v;
    emit optionsChanged();
    saveState();
}

void Backend::setFilenameTemplate(const QString &v) {
    if (m_filenameTemplate == v)
        return;
    m_filenameTemplate = v;
    emit optionsChanged();
    saveState();
}

void Backend::setExtraArgs(const QString &v) {
    if (m_extraArgs == v)
        return;
    m_extraArgs = v;
    emit optionsChanged();
    saveState();
}

void Backend::setMaxConcurrent(int v) {
    const int clamped = qBound(1, v, 4);
    if (m_maxConcurrent == clamped)
        return;
    m_maxConcurrent = clamped;
    emit optionsChanged();
    saveState();
    startNextQueued();
}

int Backend::activeProCount() const {
    int count = 0;
    if (m_downloadSubtitles)
        ++count;
    if (m_sponsorBlock)
        ++count;
    if (m_downloadPlaylist)
        ++count;
    if (!m_clipSection.trimmed().isEmpty())
        ++count;
    if (m_cookiesBrowser != QStringLiteral("none"))
        ++count;
    if (!m_speedLimit.trimmed().isEmpty())
        ++count;
    if (!m_filenameTemplate.trimmed().isEmpty())
        ++count;
    if (!m_extraArgs.trimmed().isEmpty())
        ++count;
    return count;
}

int Backend::activeCount() const {
    int count = 0;
    for (const DownloadItem &item : m_model.items()) {
        if (item.status == QStringLiteral("queued")
            || item.status == QStringLiteral("downloading")
            || item.status == QStringLiteral("processing")) {
            ++count;
        }
    }
    return count;
}

int Backend::completedCount() const {
    int count = 0;
    for (const DownloadItem &item : m_model.items()) {
        if (item.status == QStringLiteral("done") || item.status == QStringLiteral("canceled"))
            ++count;
    }
    return count;
}

void Backend::pasteFromClipboard() {
    const QClipboard *clipboard = QGuiApplication::clipboard();
    if (!clipboard)
        return;
    const QString text = clipboard->text().trimmed();
    if (text.isEmpty())
        return;
    setUrlInput(text);
    if (isValidUrl(text))
        probeUrl();
}

void Backend::probeUrl() {
    const QString url = m_urlInput.trimmed();
    if (!isValidUrl(url))
        return;
    if (m_ytDlpPath.isEmpty()) {
        setBannerError(QStringLiteral("missing_ytdlp"));
        return;
    }

    cancelProbe();
    m_probeUrl = url;
    m_probeStdout.clear();
    m_probeStderr.clear();
    m_probing = true;
    m_previewReady = false;
    m_previewThumbnail = instantThumbnailForUrl(url);
    m_previewError.clear();
    emit previewChanged();

    m_probeProcess = new QProcess(this);
    connect(m_probeProcess, &QProcess::readyReadStandardOutput, this, [this] {
        if (m_probeProcess)
            m_probeStdout += m_probeProcess->readAllStandardOutput();
    });
    connect(m_probeProcess, &QProcess::readyReadStandardError, this, [this] {
        if (m_probeProcess)
            m_probeStderr += m_probeProcess->readAllStandardError();
    });
    connect(m_probeProcess, &QProcess::finished, this, &Backend::handleProbeFinished);
    connect(m_probeProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart || !m_probeProcess)
            return;
        m_probing = false;
        m_previewReady = false;
        m_previewError = m_probeProcess->errorString();
        m_probeProcess->deleteLater();
        m_probeProcess = nullptr;
        emit previewChanged();
    });

    QStringList args = {
        QStringLiteral("--dump-single-json"),
        QStringLiteral("--no-warnings"),
        QStringLiteral("--flat-playlist"),
        QStringLiteral("--no-download"),
        QStringLiteral("--socket-timeout"),
        QStringLiteral("15"),
    };
    if (m_cookiesBrowser != QStringLiteral("none")) {
        args << QStringLiteral("--cookies-from-browser") << m_cookiesBrowser;
        if (m_impersonateBrowser && m_hasImpersonate) {
            const QString target = impersonateTargetForBrowser(m_cookiesBrowser);
            if (!target.isEmpty())
                args << QStringLiteral("--impersonate") << target;
        }
    }
    args << QStringLiteral("--") << url;

    m_probeProcess->start(m_ytDlpPath, args);
}

void Backend::clearPreview() {
    cancelProbe();
    if (!m_probing && !m_previewReady && m_previewError.isEmpty() && m_previewTitle.isEmpty())
        return;
    m_probing = false;
    m_previewReady = false;
    m_previewTitle.clear();
    m_previewUploader.clear();
    m_previewDuration.clear();
    m_previewThumbnail.clear();
    m_previewSite.clear();
    m_previewIsPlaylist = false;
    m_previewPlaylistCount = 0;
    m_previewError.clear();
    emit previewChanged();
}

bool Backend::enqueueCurrent() {
    const QString url = m_urlInput.trimmed();
    if (!enqueueUrl(url))
        return false;
    setUrlInput({});
    return true;
}

bool Backend::enqueueUrl(const QString &rawUrl) {
    const QString url = rawUrl.trimmed();
    if (!isValidUrl(url)) {
        setBannerError(QStringLiteral("invalid_url"));
        return false;
    }
    if (m_ytDlpPath.isEmpty()) {
        setBannerError(QStringLiteral("missing_ytdlp"));
        return false;
    }

    dismissBanner();

    DownloadItem item;
    item.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    item.request = currentRequest(url);
    item.status = QStringLiteral("queued");

    // Reuse already-fetched preview metadata when it belongs to this URL.
    if (m_previewReady && m_probeUrl == url) {
        item.title = m_previewTitle.isEmpty() ? fallbackTitleForUrl(url) : m_previewTitle;
        item.uploader = m_previewUploader;
        item.thumbnailUrl = m_previewThumbnail.isEmpty() ? instantThumbnailForUrl(url) : m_previewThumbnail;
        item.durationText = m_previewDuration;
    } else {
        item.title = fallbackTitleForUrl(url);
        item.thumbnailUrl = instantThumbnailForUrl(url);
    }

    m_model.prependItem(item);
    emit queueStatsChanged();
    saveState();
    startNextQueued();
    return true;
}

void Backend::cancelDownload(const QString &id) {
    const int row = m_model.indexOfId(id);
    if (row < 0)
        return;

    if (m_running.contains(id)) {
        RunningJob &job = m_running[id];
        job.canceledByUser = true;
        if (job.process && job.process->state() != QProcess::NotRunning) {
            QProcess *proc = job.process;
            proc->terminate();
            QTimer::singleShot(400, proc, [proc] {
                if (proc->state() != QProcess::NotRunning)
                    proc->kill();
            });
        }
        return;
    }

    DownloadItem *item = m_model.itemAt(row);
    if (item && item->status == QStringLiteral("queued")) {
        item->status = QStringLiteral("canceled");
        item->speedText.clear();
        item->etaText.clear();
        m_model.notifyRowChanged(row);
        emit queueStatsChanged();
        saveState();
    }
}

void Backend::retryDownload(const QString &id) {
    if (m_ytDlpPath.isEmpty()) {
        setBannerError(QStringLiteral("missing_ytdlp"));
        return;
    }
    const int row = m_model.indexOfId(id);
    if (row < 0 || m_running.contains(id))
        return;

    DownloadItem *item = m_model.itemAt(row);
    if (!item)
        return;

    // Pick up updated browser cookies/impersonation and output folder on retry
    // so switching browser after a 403 immediately applies to the retried item.
    item->request.cookiesBrowser = m_cookiesBrowser;
    item->request.impersonate = m_impersonateBrowser;
    item->request.outputDir = m_outputDir;

    item->status = QStringLiteral("queued");
    item->progress = 0.0;
    item->speedText.clear();
    item->etaText.clear();
    item->playlistText.clear();
    item->error.clear();
    m_model.notifyRowChanged(row);
    emit queueStatsChanged();
    saveState();
    startNextQueued();
}

void Backend::removeDownload(const QString &id) {
    if (m_running.contains(id)) {
        RunningJob job = m_running.take(id);
        job.canceledByUser = true;
        if (job.process) {
            job.process->disconnect(this);
            if (job.process->state() != QProcess::NotRunning) {
                job.process->kill();
                job.process->waitForFinished(500);
            }
            job.process->deleteLater();
        }
    }
    if (m_model.removeById(id)) {
        emit queueStatsChanged();
        saveState();
        startNextQueued();
    }
}

void Backend::clearCompleted() {
    if (m_model.removeCompleted() > 0) {
        emit queueStatsChanged();
        saveState();
    }
}

void Backend::openFile(const QString &id) {
    const int row = m_model.indexOfId(id);
    const DownloadItem *item = m_model.itemAt(row);
    if (!item)
        return;
    const QString target = !item->outputPath.isEmpty() && QFileInfo::exists(item->outputPath)
        ? item->outputPath
        : item->request.outputDir;
    if (!target.isEmpty())
        QDesktopServices::openUrl(QUrl::fromLocalFile(target));
}

void Backend::openFolder(const QString &id) {
    const int row = m_model.indexOfId(id);
    const DownloadItem *item = m_model.itemAt(row);
    if (!item)
        return;
    QString folder = item->request.outputDir;
    if (!item->outputPath.isEmpty()) {
        const QFileInfo info(item->outputPath);
        if (info.dir().exists())
            folder = info.absolutePath();
    }
    if (!folder.isEmpty())
        QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
}

void Backend::chooseOutputDir() {
    m_filePicker->chooseDirectory(m_outputDir);
}

void Backend::resetProOptions() {
    m_downloadSubtitles = false;
    m_autoSubtitles = false;
    m_subtitleLangs = QStringLiteral("en");
    m_embedThumbnail = true;
    m_embedMetadata = true;
    m_sponsorBlock = false;
    m_downloadPlaylist = false;
    m_playlistItems.clear();
    m_clipSection.clear();
    m_cookiesBrowser = QStringLiteral("none");
    m_impersonateBrowser = true;
    m_speedLimit.clear();
    m_filenameTemplate.clear();
    m_extraArgs.clear();
    m_maxConcurrent = 2;
    emit optionsChanged();
    saveState();
}

void Backend::dismissBanner() {
    setBannerError({});
}

void Backend::stopAllActive() {
    const QStringList ids = m_running.keys();
    for (const QString &id : ids) {
        RunningJob job = m_running.take(id);
        if (job.process) {
            job.process->disconnect(this);
            if (job.process->state() != QProcess::NotRunning) {
                job.process->terminate();
                if (!job.process->waitForFinished(300)) {
                    job.process->kill();
                    job.process->waitForFinished(300);
                }
            }
            job.process->deleteLater();
        }
    }
}

bool Backend::isValidUrl(const QString &text) {
    const QUrl url(text.trimmed());
    if (!url.isValid() || url.host().isEmpty())
        return false;
    return url.scheme() == QStringLiteral("http") || url.scheme() == QStringLiteral("https");
}

QString Backend::instantThumbnailForUrl(const QString &text) {
    const QUrl url(text.trimmed());
    if (!url.isValid())
        return {};
    const QString host = url.host().toLower();
    static const QRegularExpression ytIdRe(QStringLiteral("^[A-Za-z0-9_-]{11}$"));
    QString videoId;

    if (host == QStringLiteral("youtu.be") || host == QStringLiteral("www.youtu.be")) {
        const QStringList segs = url.path().split(QLatin1Char('/'), Qt::SkipEmptyParts);
        if (!segs.isEmpty())
            videoId = segs.first();
    } else if (host == QStringLiteral("youtube.com") || host.endsWith(QStringLiteral(".youtube.com"))) {
        const QString path = url.path();
        if (path == QStringLiteral("/watch")) {
            videoId = QUrlQuery(url).queryItemValue(QStringLiteral("v"));
        } else {
            const QStringList segs = path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
            if (segs.size() >= 2
                && (segs.first() == QStringLiteral("shorts")
                    || segs.first() == QStringLiteral("live")
                    || segs.first() == QStringLiteral("embed"))) {
                videoId = segs.at(1);
            }
        }
    }

    if (!videoId.isEmpty() && ytIdRe.match(videoId).hasMatch())
        return QStringLiteral("https://i.ytimg.com/vi/%1/hqdefault.jpg").arg(videoId);
    return {};
}

QString Backend::formatDuration(double seconds) {
    if (!std::isfinite(seconds) || seconds <= 0.0)
        return {};
    const qint64 total = static_cast<qint64>(std::llround(seconds));
    const qint64 h = total / 3600;
    const qint64 m = (total % 3600) / 60;
    const qint64 s = total % 60;
    if (h > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(h)
            .arg(m, 2, 10, QLatin1Char('0'))
            .arg(s, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2").arg(m).arg(s, 2, 10, QLatin1Char('0'));
}

QStringList Backend::splitShellArgs(const QString &raw) {
    QStringList result;
    QString current;
    QChar quote;
    bool escaping = false;

    for (const QChar c : raw) {
        if (escaping) {
            current += c;
            escaping = false;
            continue;
        }
        if (c == QLatin1Char('\\') && quote != QLatin1Char('\'')) {
            escaping = true;
            continue;
        }
        if (!quote.isNull()) {
            if (c == quote)
                quote = QChar();
            else
                current += c;
            continue;
        }
        if (c == QLatin1Char('"') || c == QLatin1Char('\'')) {
            quote = c;
            continue;
        }
        if (c.isSpace()) {
            if (!current.isEmpty()) {
                result << current;
                current.clear();
            }
            continue;
        }
        current += c;
    }
    if (!current.isEmpty())
        result << current;
    return result;
}

QString Backend::impersonateTargetForBrowser(const QString &browser) {
    const QString b = browser.trimmed().toLower();
    if (b == QStringLiteral("firefox"))
        return QStringLiteral("firefox");
    if (b == QStringLiteral("edge"))
        return QStringLiteral("edge");
    if (b == QStringLiteral("chrome") || b == QStringLiteral("chromium") || b == QStringLiteral("brave"))
        return QStringLiteral("chrome");
    return {};
}

bool Backend::detectImpersonateSupport() {
    const QStringList roots = {
        QStringLiteral("/usr/lib"),
        QDir::homePath() + QStringLiteral("/.local/lib"),
    };
    for (const QString &root : roots) {
        const QDir dir(root);
        const QStringList pyDirs = dir.entryList({QStringLiteral("python3*")}, QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QString &py : pyDirs) {
            if (QFileInfo::exists(dir.filePath(py + QStringLiteral("/site-packages/curl_cffi"))))
                return true;
        }
    }
    return false;
}

QStringList Backend::detectInstalledBrowsers(const QString &homeDir, bool checkPath) {
    const QString home = homeDir.isEmpty() ? QDir::homePath() : homeDir;
    struct Candidate {
        const char *id;
        QStringList profileDirs;
        QStringList binaries;
    };
    const QList<Candidate> candidates = {
        {"firefox",
         {home + QStringLiteral("/.mozilla/firefox"),
          home + QStringLiteral("/.config/mozilla/firefox"),
          home + QStringLiteral("/.var/app/org.mozilla.firefox/.mozilla/firefox")},
         {QStringLiteral("firefox")}},
        {"chrome",
         {home + QStringLiteral("/.config/google-chrome"),
          home + QStringLiteral("/.var/app/com.google.Chrome/config/google-chrome")},
         {QStringLiteral("google-chrome-stable"), QStringLiteral("google-chrome")}},
        {"chromium",
         {home + QStringLiteral("/.config/chromium"),
          home + QStringLiteral("/.var/app/org.chromium.Chromium/config/chromium")},
         {QStringLiteral("chromium")}},
        {"brave",
         {home + QStringLiteral("/.config/BraveSoftware/Brave-Browser"),
          home + QStringLiteral("/.var/app/com.brave.Browser/config/BraveSoftware/Brave-Browser")},
         {QStringLiteral("brave"), QStringLiteral("brave-browser")}},
        {"edge",
         {home + QStringLiteral("/.config/microsoft-edge"),
          home + QStringLiteral("/.var/app/com.microsoft.Edge/config/microsoft-edge")},
         {QStringLiteral("microsoft-edge-stable"), QStringLiteral("microsoft-edge")}},
    };

    QStringList found;
    for (const Candidate &c : candidates) {
        bool present = false;
        for (const QString &dirPath : c.profileDirs) {
            if (QDir(dirPath).exists()) {
                present = true;
                break;
            }
        }
        if (!present && checkPath) {
            for (const QString &bin : c.binaries) {
                if (!QStandardPaths::findExecutable(bin).isEmpty()) {
                    present = true;
                    break;
                }
            }
        }
        if (present)
            found << QString::fromLatin1(c.id);
    }
    return found;
}

QStringList Backend::buildYtDlpArgs(const DownloadRequest &req, const QString &ffmpegDir,
                                    bool allowImpersonate) {
    QStringList args;
    args << QStringLiteral("--newline")
         << QStringLiteral("--progress")
         << QStringLiteral("--no-colors")
         << QStringLiteral("--progress-template")
         << QStringLiteral("download:SNAG_PROG|%(progress._percent_str)s|%(progress._speed_str)s|"
                           "%(progress._eta_str)s|%(progress._total_bytes_estimate_str)s|"
                           "%(info.playlist_index)s|%(info.n_entries)s")
         << QStringLiteral("--print") << QStringLiteral("before_dl:SNAG_TITLE|%(title)s")
         << QStringLiteral("--print") << QStringLiteral("before_dl:SNAG_THUMB|%(thumbnail)s")
         << QStringLiteral("--print") << QStringLiteral("before_dl:SNAG_UPLOADER|%(uploader)s")
         << QStringLiteral("--print") << QStringLiteral("after_move:SNAG_FILE|%(filepath)s");

    if (!ffmpegDir.isEmpty())
        args << QStringLiteral("--ffmpeg-location") << ffmpegDir;

    if (req.audioOnly) {
        args << QStringLiteral("-x")
             << QStringLiteral("--audio-format") << req.audioFormat
             << QStringLiteral("--audio-quality") << QStringLiteral("0");
    } else {
        if (req.videoQuality == QStringLiteral("best")) {
            if (req.videoContainer == QStringLiteral("mp4")) {
                args << QStringLiteral("-f")
                     << QStringLiteral("bv*[ext=mp4]+ba[ext=m4a]/bv*+ba/b[ext=mp4]/b");
            } else {
                args << QStringLiteral("-f") << QStringLiteral("bv*+ba/b");
            }
        } else {
            const QString h = req.videoQuality;
            if (req.videoContainer == QStringLiteral("mp4")) {
                args << QStringLiteral("-f")
                     << QStringLiteral("bv*[height<=%1][ext=mp4]+ba[ext=m4a]/"
                                       "bv*[height<=%1]+ba/b[height<=%1]/bv*+ba/b")
                            .arg(h);
            } else {
                args << QStringLiteral("-f")
                     << QStringLiteral("bv*[height<=%1]+ba/b[height<=%1]/bv*+ba/b").arg(h);
            }
        }
        args << QStringLiteral("--merge-output-format") << req.videoContainer;
    }

    if (req.downloadSubtitles) {
        args << QStringLiteral("--write-subs");
        if (req.autoSubtitles)
            args << QStringLiteral("--write-auto-subs");
        const QString langs = req.subtitleLangs.trimmed().isEmpty()
            ? QStringLiteral("en")
            : req.subtitleLangs.trimmed();
        args << QStringLiteral("--sub-langs") << langs;
        if (!req.audioOnly)
            args << QStringLiteral("--embed-subs");
    }

    if (req.embedThumbnail && (!req.audioOnly || req.audioFormat != QStringLiteral("wav")))
        args << QStringLiteral("--embed-thumbnail");

    if (req.embedMetadata)
        args << QStringLiteral("--embed-metadata") << QStringLiteral("--embed-chapters");

    if (req.sponsorBlock)
        args << QStringLiteral("--sponsorblock-remove") << QStringLiteral("sponsor,selfpromo,interaction");

    if (req.downloadPlaylist) {
        args << QStringLiteral("--yes-playlist");
        if (!req.playlistItems.trimmed().isEmpty())
            args << QStringLiteral("--playlist-items") << req.playlistItems.trimmed();
    } else {
        args << QStringLiteral("--no-playlist");
    }

    if (!req.clipSection.trimmed().isEmpty()) {
        QString section = req.clipSection.trimmed();
        if (!section.startsWith(QLatin1Char('*')))
            section.prepend(QLatin1Char('*'));
        args << QStringLiteral("--download-sections") << section
             << QStringLiteral("--force-keyframes-at-cuts");
    }

    if (!req.cookiesBrowser.isEmpty() && req.cookiesBrowser != QStringLiteral("none")) {
        args << QStringLiteral("--cookies-from-browser") << req.cookiesBrowser;
        if (req.impersonate && allowImpersonate) {
            const QString target = impersonateTargetForBrowser(req.cookiesBrowser);
            if (!target.isEmpty())
                args << QStringLiteral("--impersonate") << target;
        }
    }

    if (!req.speedLimit.trimmed().isEmpty())
        args << QStringLiteral("--limit-rate") << req.speedLimit.trimmed();

    const QString tmpl = req.filenameTemplate.trimmed().isEmpty()
        ? QStringLiteral("%(title)s.%(ext)s")
        : req.filenameTemplate.trimmed();
    const QString outPath = req.outputDir.isEmpty() ? tmpl : QDir(req.outputDir).filePath(tmpl);
    args << QStringLiteral("-o") << outPath;

    if (!req.extraArgs.trimmed().isEmpty())
        args.append(splitShellArgs(req.extraArgs));

    args << QStringLiteral("--") << req.url;
    return args;
}

bool Backend::parseProgressLine(const QString &line, ProgressUpdate *out) {
    if (!line.startsWith(QStringLiteral("SNAG_PROG|")) || !out)
        return false;
    const QStringList parts = line.split(QLatin1Char('|'));
    if (parts.size() < 7)
        return false;

    QString pct = parts.at(1).trimmed();
    pct.remove(QLatin1Char('%'));
    bool ok = false;
    const double value = pct.toDouble(&ok);
    out->fraction = ok ? qBound(0.0, value / 100.0, 1.0) : 0.0;
    out->speed = cleanField(parts.at(2));
    out->eta = cleanField(parts.at(3));
    out->size = cleanField(parts.at(4));
    const QString idx = cleanField(parts.at(5));
    const QString total = cleanField(parts.at(6));
    if (!idx.isEmpty() && !total.isEmpty() && total != QStringLiteral("1"))
        out->playlistText = QStringLiteral("%1 / %2").arg(idx, total);
    else
        out->playlistText.clear();
    return true;
}

DownloadRequest Backend::currentRequest(const QString &url) const {
    DownloadRequest req;
    req.url = url;
    req.outputDir = m_outputDir;
    req.audioOnly = m_audioOnly;
    req.videoQuality = m_videoQuality;
    req.videoContainer = m_videoContainer;
    req.audioFormat = m_audioFormat;
    req.downloadSubtitles = m_downloadSubtitles;
    req.autoSubtitles = m_autoSubtitles;
    req.subtitleLangs = m_subtitleLangs;
    req.embedThumbnail = m_embedThumbnail;
    req.embedMetadata = m_embedMetadata;
    req.sponsorBlock = m_sponsorBlock;
    req.downloadPlaylist = m_downloadPlaylist;
    req.playlistItems = m_playlistItems;
    req.clipSection = m_clipSection;
    req.cookiesBrowser = m_cookiesBrowser;
    req.impersonate = m_impersonateBrowser;
    req.speedLimit = m_speedLimit;
    req.filenameTemplate = m_filenameTemplate;
    req.extraArgs = m_extraArgs;
    return req;
}

void Backend::startNextQueued() {
    if (m_ytDlpPath.isEmpty())
        return;
    // Pick oldest queued item first (items are prepended, so scan from the end).
    while (m_running.size() < m_maxConcurrent) {
        QString nextId;
        for (int i = m_model.rowCount() - 1; i >= 0; --i) {
            const DownloadItem *item = m_model.itemAt(i);
            if (item && item->status == QStringLiteral("queued") && !m_running.contains(item->id)) {
                nextId = item->id;
                break;
            }
        }
        if (nextId.isEmpty())
            break;
        startJob(nextId);
    }
}

void Backend::startJob(const QString &id) {
    const int row = m_model.indexOfId(id);
    DownloadItem *item = m_model.itemAt(row);
    if (!item)
        return;

    QDir().mkpath(item->request.outputDir);

    auto *process = new QProcess(this);
    RunningJob job;
    job.process = process;
    m_running.insert(id, job);

    item->status = QStringLiteral("downloading");
    item->progress = 0.0;
    item->error.clear();
    m_model.notifyRowChanged(row);
    emit queueStatsChanged();

    connect(process, &QProcess::readyReadStandardOutput, this, [this, id] { handleJobStdout(id); });
    connect(process, &QProcess::readyReadStandardError, this, [this, id] { handleJobStderr(id); });
    connect(process, &QProcess::finished, this,
            [this, id](int code, QProcess::ExitStatus status) { handleJobFinished(id, code, status); });
    connect(process, &QProcess::errorOccurred, this, [this, id](QProcess::ProcessError error) {
        // Crashed/ReadError/WriteError also emit finished(), where canceledByUser is checked.
        if (error != QProcess::FailedToStart || !m_running.contains(id))
            return;
        RunningJob job = m_running.take(id);
        const QString errText = job.process ? job.process->errorString() : QStringLiteral("Failed to launch yt-dlp");
        if (job.process)
            job.process->deleteLater();
        const int r = m_model.indexOfId(id);
        if (auto *it = m_model.itemAt(r)) {
            it->status = QStringLiteral("failed");
            it->error = errText;
            m_model.notifyRowChanged(r);
        }
        emit queueStatsChanged();
        saveState();
        startNextQueued();
    });

    const QString ffmpegDir = m_ffmpegPath.isEmpty() ? QString() : QFileInfo(m_ffmpegPath).absolutePath();
    process->start(m_ytDlpPath, buildYtDlpArgs(item->request, ffmpegDir, m_hasImpersonate));
}

void Backend::handleJobStdout(const QString &id) {
    if (!m_running.contains(id))
        return;
    RunningJob &job = m_running[id];
    if (!job.process)
        return;

    job.stdoutBuffer += job.process->readAllStandardOutput();
    int newline = -1;
    while ((newline = job.stdoutBuffer.indexOf('\n')) >= 0) {
        const QString line = QString::fromUtf8(job.stdoutBuffer.left(newline)).trimmed();
        job.stdoutBuffer.remove(0, newline + 1);
        if (line.isEmpty())
            continue;

        const int row = m_model.indexOfId(id);
        DownloadItem *item = m_model.itemAt(row);
        if (!item)
            continue;

        ProgressUpdate prog;
        if (parseProgressLine(line, &prog)) {
            item->status = QStringLiteral("downloading");
            item->progress = prog.fraction;
            item->speedText = prog.speed;
            item->etaText = prog.eta;
            if (!prog.size.isEmpty())
                item->sizeText = prog.size;
            if (!prog.playlistText.isEmpty())
                item->playlistText = prog.playlistText;
            m_model.notifyRowChanged(row);
        } else if (line.startsWith(QStringLiteral("SNAG_TITLE|"))) {
            const QString title = cleanField(line.mid(11));
            if (!title.isEmpty()) {
                item->title = title;
                m_model.notifyRowChanged(row, {DownloadModel::TitleRole});
            }
        } else if (line.startsWith(QStringLiteral("SNAG_THUMB|"))) {
            const QString thumb = cleanField(line.mid(11));
            if (!thumb.isEmpty()) {
                item->thumbnailUrl = thumb;
                m_model.notifyRowChanged(row, {DownloadModel::ThumbnailUrlRole});
            }
        } else if (line.startsWith(QStringLiteral("SNAG_UPLOADER|"))) {
            const QString uploader = cleanField(line.mid(14));
            if (!uploader.isEmpty()) {
                item->uploader = uploader;
                m_model.notifyRowChanged(row, {DownloadModel::UploaderRole});
            }
        } else if (line.startsWith(QStringLiteral("SNAG_FILE|"))) {
            const QString filePath = cleanField(line.mid(10));
            if (!filePath.isEmpty()) {
                item->outputPath = filePath;
                m_model.notifyRowChanged(row, {DownloadModel::OutputPathRole});
            }
        } else if (line.startsWith(QStringLiteral("[Merger]"))
                   || line.startsWith(QStringLiteral("[ExtractAudio]"))
                   || line.startsWith(QStringLiteral("[EmbedSubtitle]"))
                   || line.startsWith(QStringLiteral("[EmbedThumbnail]"))
                   || line.startsWith(QStringLiteral("[SponsorBlock]"))) {
            item->status = QStringLiteral("processing");
            item->speedText.clear();
            item->etaText.clear();
            m_model.notifyRowChanged(row);
        }
    }
}

void Backend::handleJobStderr(const QString &id) {
    if (!m_running.contains(id))
        return;
    RunningJob &job = m_running[id];
    if (!job.process)
        return;

    job.stderrBuffer += job.process->readAllStandardError();
    int newline = -1;
    while ((newline = job.stderrBuffer.indexOf('\n')) >= 0) {
        const QString line = QString::fromUtf8(job.stderrBuffer.left(newline)).trimmed();
        job.stderrBuffer.remove(0, newline + 1);
        if (line.startsWith(QStringLiteral("ERROR:")))
            job.lastErrorLine = line.mid(6).trimmed();
        else if (!line.isEmpty() && job.lastErrorLine.isEmpty())
            job.lastErrorLine = line;
    }
}

void Backend::handleJobFinished(const QString &id, int exitCode, QProcess::ExitStatus exitStatus) {
    if (!m_running.contains(id))
        return;

    // Drain any trailing lines that arrived without a final newline.
    handleJobStdout(id);
    handleJobStderr(id);

    RunningJob job = m_running.take(id);
    if (job.process)
        job.process->deleteLater();

    const int row = m_model.indexOfId(id);
    if (DownloadItem *item = m_model.itemAt(row)) {
        item->speedText.clear();
        item->etaText.clear();
        if (job.canceledByUser) {
            item->status = QStringLiteral("canceled");
            item->error.clear();
        } else if (exitStatus == QProcess::NormalExit && exitCode == 0) {
            item->status = QStringLiteral("done");
            item->progress = 1.0;
            item->error.clear();
        } else {
            item->status = QStringLiteral("failed");
            item->error = job.lastErrorLine.isEmpty()
                ? QStringLiteral("yt-dlp exited with code %1").arg(exitCode)
                : job.lastErrorLine;
        }
        m_model.notifyRowChanged(row);
    }

    emit queueStatsChanged();
    saveState();
    startNextQueued();
}

void Backend::handleProbeFinished(int exitCode, QProcess::ExitStatus exitStatus) {
    if (!m_probeProcess)
        return;
    m_probeStdout += m_probeProcess->readAllStandardOutput();
    m_probeStderr += m_probeProcess->readAllStandardError();
    m_probeProcess->deleteLater();
    m_probeProcess = nullptr;
    m_probing = false;

    if (exitStatus != QProcess::NormalExit || exitCode != 0) {
        QString errLine;
        const QStringList lines = QString::fromUtf8(m_probeStderr).split('\n', Qt::SkipEmptyParts);
        for (const QString &line : lines) {
            if (line.trimmed().startsWith(QStringLiteral("ERROR:"))) {
                errLine = line.trimmed().mid(6).trimmed();
                break;
            }
        }
        if (errLine.isEmpty() && !lines.isEmpty())
            errLine = lines.last().trimmed();
        m_previewReady = false;
        m_previewError = errLine;
        emit previewChanged();
        return;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(m_probeStdout);
    if (!doc.isObject()) {
        m_previewReady = false;
        emit previewChanged();
        return;
    }

    const QJsonObject obj = doc.object();
    m_previewTitle = obj.value(QStringLiteral("title")).toString().trimmed();
    m_previewUploader = obj.value(QStringLiteral("uploader")).toString().trimmed();
    if (m_previewUploader.isEmpty())
        m_previewUploader = obj.value(QStringLiteral("channel")).toString().trimmed();
    m_previewDuration = formatDuration(obj.value(QStringLiteral("duration")).toDouble(0.0));
    QString thumb = obj.value(QStringLiteral("thumbnail")).toString().trimmed();
    if (thumb.isEmpty()) {
        const QJsonArray thumbs = obj.value(QStringLiteral("thumbnails")).toArray();
        if (!thumbs.isEmpty())
            thumb = thumbs.last().toObject().value(QStringLiteral("url")).toString().trimmed();
    }
    if (thumb.isEmpty()) {
        const QJsonArray entries = obj.value(QStringLiteral("entries")).toArray();
        if (!entries.isEmpty()) {
            const QJsonObject first = entries.first().toObject();
            thumb = first.value(QStringLiteral("thumbnail")).toString().trimmed();
            if (thumb.isEmpty()) {
                const QJsonArray ethumbs = first.value(QStringLiteral("thumbnails")).toArray();
                if (!ethumbs.isEmpty())
                    thumb = ethumbs.last().toObject().value(QStringLiteral("url")).toString().trimmed();
            }
        }
    }
    m_previewThumbnail = thumb.isEmpty() ? instantThumbnailForUrl(m_probeUrl) : thumb;
    m_previewSite = obj.value(QStringLiteral("extractor_key")).toString().trimmed();
    m_previewIsPlaylist = obj.value(QStringLiteral("_type")).toString() == QStringLiteral("playlist");
    m_previewPlaylistCount = obj.value(QStringLiteral("entries")).toArray().size();
    if (m_previewIsPlaylist && m_previewPlaylistCount == 0)
        m_previewPlaylistCount = obj.value(QStringLiteral("playlist_count")).toInt(0);
    m_previewReady = !m_previewTitle.isEmpty();
    m_previewError.clear();
    emit previewChanged();
}

void Backend::cancelProbe() {
    if (!m_probeProcess)
        return;
    m_probeProcess->disconnect(this);
    if (m_probeProcess->state() != QProcess::NotRunning) {
        m_probeProcess->kill();
        m_probeProcess->waitForFinished(200);
    }
    m_probeProcess->deleteLater();
    m_probeProcess = nullptr;
}

void Backend::setBannerError(const QString &msg) {
    if (m_bannerError == msg)
        return;
    m_bannerError = msg;
    emit bannerErrorChanged();
}

void Backend::loadState() {
    QFile file(m_stateFile);
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject())
        return;

    m_loadingState = true;
    const QJsonObject root = doc.object();
    const QJsonObject opts = root.value(QStringLiteral("options")).toObject();
    if (!opts.isEmpty()) {
        m_audioOnly = opts.value(QStringLiteral("audioOnly")).toBool(m_audioOnly);
        m_videoQuality = opts.value(QStringLiteral("videoQuality")).toString(m_videoQuality);
        m_videoContainer = opts.value(QStringLiteral("videoContainer")).toString(m_videoContainer);
        m_audioFormat = opts.value(QStringLiteral("audioFormat")).toString(m_audioFormat);
        const QString savedDir = opts.value(QStringLiteral("outputDir")).toString();
        if (!savedDir.isEmpty())
            m_outputDir = savedDir;
        m_downloadSubtitles = opts.value(QStringLiteral("downloadSubtitles")).toBool(m_downloadSubtitles);
        m_autoSubtitles = opts.value(QStringLiteral("autoSubtitles")).toBool(m_autoSubtitles);
        m_subtitleLangs = opts.value(QStringLiteral("subtitleLangs")).toString(m_subtitleLangs);
        m_embedThumbnail = opts.value(QStringLiteral("embedThumbnail")).toBool(m_embedThumbnail);
        m_embedMetadata = opts.value(QStringLiteral("embedMetadata")).toBool(m_embedMetadata);
        m_sponsorBlock = opts.value(QStringLiteral("sponsorBlock")).toBool(m_sponsorBlock);
        m_downloadPlaylist = opts.value(QStringLiteral("downloadPlaylist")).toBool(m_downloadPlaylist);
        m_playlistItems = opts.value(QStringLiteral("playlistItems")).toString(m_playlistItems);
        m_clipSection = opts.value(QStringLiteral("clipSection")).toString(m_clipSection);
        m_cookiesBrowser = opts.value(QStringLiteral("cookiesBrowser")).toString(m_cookiesBrowser);
        m_impersonateBrowser = opts.value(QStringLiteral("impersonateBrowser")).toBool(m_impersonateBrowser);
        m_speedLimit = opts.value(QStringLiteral("speedLimit")).toString(m_speedLimit);
        m_filenameTemplate = opts.value(QStringLiteral("filenameTemplate")).toString(m_filenameTemplate);
        m_extraArgs = opts.value(QStringLiteral("extraArgs")).toString(m_extraArgs);
        m_maxConcurrent = qBound(1, opts.value(QStringLiteral("maxConcurrent")).toInt(m_maxConcurrent), 4);
    }

    QVector<DownloadItem> loaded;
    const QJsonArray arr = root.value(QStringLiteral("history")).toArray();
    for (const QJsonValue &val : arr) {
        if (val.isObject()) {
            DownloadItem item = DownloadItem::fromJson(val.toObject());
            if (item.thumbnailUrl.isEmpty())
                item.thumbnailUrl = instantThumbnailForUrl(item.request.url);
            loaded.append(item);
        }
    }
    m_model.setItems(loaded);
    m_loadingState = false;
}

void Backend::saveState() const {
    if (m_loadingState || m_stateFile.isEmpty())
        return;

    QDir().mkpath(QFileInfo(m_stateFile).absolutePath());

    QJsonObject opts;
    opts.insert(QStringLiteral("audioOnly"), m_audioOnly);
    opts.insert(QStringLiteral("videoQuality"), m_videoQuality);
    opts.insert(QStringLiteral("videoContainer"), m_videoContainer);
    opts.insert(QStringLiteral("audioFormat"), m_audioFormat);
    opts.insert(QStringLiteral("outputDir"), m_outputDir);
    opts.insert(QStringLiteral("downloadSubtitles"), m_downloadSubtitles);
    opts.insert(QStringLiteral("autoSubtitles"), m_autoSubtitles);
    opts.insert(QStringLiteral("subtitleLangs"), m_subtitleLangs);
    opts.insert(QStringLiteral("embedThumbnail"), m_embedThumbnail);
    opts.insert(QStringLiteral("embedMetadata"), m_embedMetadata);
    opts.insert(QStringLiteral("sponsorBlock"), m_sponsorBlock);
    opts.insert(QStringLiteral("downloadPlaylist"), m_downloadPlaylist);
    opts.insert(QStringLiteral("playlistItems"), m_playlistItems);
    opts.insert(QStringLiteral("clipSection"), m_clipSection);
    opts.insert(QStringLiteral("cookiesBrowser"), m_cookiesBrowser);
    opts.insert(QStringLiteral("impersonateBrowser"), m_impersonateBrowser);
    opts.insert(QStringLiteral("speedLimit"), m_speedLimit);
    opts.insert(QStringLiteral("filenameTemplate"), m_filenameTemplate);
    opts.insert(QStringLiteral("extraArgs"), m_extraArgs);
    opts.insert(QStringLiteral("maxConcurrent"), m_maxConcurrent);

    QJsonArray history;
    const auto &items = m_model.items();
    const int limit = qMin<int>(items.size(), kMaxPersistedItems);
    for (int i = 0; i < limit; ++i)
        history.append(items.at(i).toJson());

    QJsonObject root;
    root.insert(QStringLiteral("options"), opts);
    root.insert(QStringLiteral("history"), history);

    // Save atomically without falling back to truncating the existing file in place.
    QSaveFile file(m_stateFile);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly))
        return;
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    file.commit();
}

QString Backend::defaultDownloadsDir() const {
    const QString downloads = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    return downloads.isEmpty() ? QDir::homePath() : downloads;
}

QString Backend::defaultStatePath() const {
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return QDir(dir).filePath(QStringLiteral("state.json"));
}
