#pragma once

#include <QHash>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>

#include "downloadmodel.h"

class FilePicker;

struct ProgressUpdate {
    double fraction = 0.0;
    QString speed;
    QString eta;
    QString size;
    QString playlistText;
};

class Backend : public QObject {
    Q_OBJECT

    Q_PROPERTY(DownloadModel *downloads READ downloads CONSTANT)

    Q_PROPERTY(QString urlInput READ urlInput WRITE setUrlInput NOTIFY urlInputChanged)
    Q_PROPERTY(bool hasYtDlp READ hasYtDlp NOTIFY toolsChanged)
    Q_PROPERTY(bool hasFfmpeg READ hasFfmpeg NOTIFY toolsChanged)
    Q_PROPERTY(bool hasImpersonate READ hasImpersonate NOTIFY toolsChanged)
    Q_PROPERTY(QStringList installedBrowsers READ installedBrowsers NOTIFY toolsChanged)
    Q_PROPERTY(QString bannerError READ bannerError NOTIFY bannerErrorChanged)

    // Live URL probe / preview
    Q_PROPERTY(bool probing READ probing NOTIFY previewChanged)
    Q_PROPERTY(bool previewReady READ previewReady NOTIFY previewChanged)
    Q_PROPERTY(QString previewTitle READ previewTitle NOTIFY previewChanged)
    Q_PROPERTY(QString previewUploader READ previewUploader NOTIFY previewChanged)
    Q_PROPERTY(QString previewDuration READ previewDuration NOTIFY previewChanged)
    Q_PROPERTY(QString previewThumbnail READ previewThumbnail NOTIFY previewChanged)
    Q_PROPERTY(QString previewSite READ previewSite NOTIFY previewChanged)
    Q_PROPERTY(bool previewIsPlaylist READ previewIsPlaylist NOTIFY previewChanged)
    Q_PROPERTY(int previewPlaylistCount READ previewPlaylistCount NOTIFY previewChanged)
    Q_PROPERTY(QString previewError READ previewError NOTIFY previewChanged)

    // Quick minimalist controls
    Q_PROPERTY(bool audioOnly READ audioOnly WRITE setAudioOnly NOTIFY optionsChanged)
    Q_PROPERTY(QString videoQuality READ videoQuality WRITE setVideoQuality NOTIFY optionsChanged)
    Q_PROPERTY(QString videoContainer READ videoContainer WRITE setVideoContainer NOTIFY optionsChanged)
    Q_PROPERTY(QString audioFormat READ audioFormat WRITE setAudioFormat NOTIFY optionsChanged)
    Q_PROPERTY(QString outputDir READ outputDir WRITE setOutputDir NOTIFY optionsChanged)
    Q_PROPERTY(QString shortOutputDir READ shortOutputDir NOTIFY optionsChanged)

    // Full downloader / Pro options
    Q_PROPERTY(bool downloadSubtitles READ downloadSubtitles WRITE setDownloadSubtitles NOTIFY optionsChanged)
    Q_PROPERTY(bool autoSubtitles READ autoSubtitles WRITE setAutoSubtitles NOTIFY optionsChanged)
    Q_PROPERTY(QString subtitleLangs READ subtitleLangs WRITE setSubtitleLangs NOTIFY optionsChanged)
    Q_PROPERTY(bool embedThumbnail READ embedThumbnail WRITE setEmbedThumbnail NOTIFY optionsChanged)
    Q_PROPERTY(bool embedMetadata READ embedMetadata WRITE setEmbedMetadata NOTIFY optionsChanged)
    Q_PROPERTY(bool sponsorBlock READ sponsorBlock WRITE setSponsorBlock NOTIFY optionsChanged)
    Q_PROPERTY(bool downloadPlaylist READ downloadPlaylist WRITE setDownloadPlaylist NOTIFY optionsChanged)
    Q_PROPERTY(QString playlistItems READ playlistItems WRITE setPlaylistItems NOTIFY optionsChanged)
    Q_PROPERTY(QString clipSection READ clipSection WRITE setClipSection NOTIFY optionsChanged)
    Q_PROPERTY(QString cookiesBrowser READ cookiesBrowser WRITE setCookiesBrowser NOTIFY optionsChanged)
    Q_PROPERTY(bool impersonateBrowser READ impersonateBrowser WRITE setImpersonateBrowser NOTIFY optionsChanged)
    Q_PROPERTY(QString speedLimit READ speedLimit WRITE setSpeedLimit NOTIFY optionsChanged)
    Q_PROPERTY(QString filenameTemplate READ filenameTemplate WRITE setFilenameTemplate NOTIFY optionsChanged)
    Q_PROPERTY(QString extraArgs READ extraArgs WRITE setExtraArgs NOTIFY optionsChanged)
    Q_PROPERTY(int maxConcurrent READ maxConcurrent WRITE setMaxConcurrent NOTIFY optionsChanged)
    Q_PROPERTY(int activeProCount READ activeProCount NOTIFY optionsChanged)

    // Queue counts
    Q_PROPERTY(int activeCount READ activeCount NOTIFY queueStatsChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY queueStatsChanged)
    Q_PROPERTY(int completedCount READ completedCount NOTIFY queueStatsChanged)

public:
    // Tests inject a temp state file, fake yt-dlp/ffmpeg paths, and a fake FilePicker.
    explicit Backend(const QString &stateFile = {}, const QString &ytDlpBinary = {},
                     const QString &ffmpegBinary = {}, FilePicker *filePicker = nullptr,
                     QObject *parent = nullptr);
    ~Backend() override;

    DownloadModel *downloads() { return &m_model; }

    QString urlInput() const { return m_urlInput; }
    void setUrlInput(const QString &url);

    bool hasYtDlp() const { return !m_ytDlpPath.isEmpty(); }
    bool hasFfmpeg() const { return !m_ffmpegPath.isEmpty(); }
    bool hasImpersonate() const { return m_hasImpersonate; }
    QStringList installedBrowsers() const { return m_installedBrowsers; }
    QString bannerError() const { return m_bannerError; }

    bool probing() const { return m_probing; }
    bool previewReady() const { return m_previewReady; }
    QString previewTitle() const { return m_previewTitle; }
    QString previewUploader() const { return m_previewUploader; }
    QString previewDuration() const { return m_previewDuration; }
    QString previewThumbnail() const { return m_previewThumbnail; }
    QString previewSite() const { return m_previewSite; }
    bool previewIsPlaylist() const { return m_previewIsPlaylist; }
    int previewPlaylistCount() const { return m_previewPlaylistCount; }
    QString previewError() const { return m_previewError; }

    bool audioOnly() const { return m_audioOnly; }
    void setAudioOnly(bool v);
    QString videoQuality() const { return m_videoQuality; }
    void setVideoQuality(const QString &v);
    QString videoContainer() const { return m_videoContainer; }
    void setVideoContainer(const QString &v);
    QString audioFormat() const { return m_audioFormat; }
    void setAudioFormat(const QString &v);
    QString outputDir() const { return m_outputDir; }
    void setOutputDir(const QString &v);
    QString shortOutputDir() const;

    bool downloadSubtitles() const { return m_downloadSubtitles; }
    void setDownloadSubtitles(bool v);
    bool autoSubtitles() const { return m_autoSubtitles; }
    void setAutoSubtitles(bool v);
    QString subtitleLangs() const { return m_subtitleLangs; }
    void setSubtitleLangs(const QString &v);
    bool embedThumbnail() const { return m_embedThumbnail; }
    void setEmbedThumbnail(bool v);
    bool embedMetadata() const { return m_embedMetadata; }
    void setEmbedMetadata(bool v);
    bool sponsorBlock() const { return m_sponsorBlock; }
    void setSponsorBlock(bool v);
    bool downloadPlaylist() const { return m_downloadPlaylist; }
    void setDownloadPlaylist(bool v);
    QString playlistItems() const { return m_playlistItems; }
    void setPlaylistItems(const QString &v);
    QString clipSection() const { return m_clipSection; }
    void setClipSection(const QString &v);
    QString cookiesBrowser() const { return m_cookiesBrowser; }
    void setCookiesBrowser(const QString &v);
    bool impersonateBrowser() const { return m_impersonateBrowser; }
    void setImpersonateBrowser(bool v);
    QString speedLimit() const { return m_speedLimit; }
    void setSpeedLimit(const QString &v);
    QString filenameTemplate() const { return m_filenameTemplate; }
    void setFilenameTemplate(const QString &v);
    QString extraArgs() const { return m_extraArgs; }
    void setExtraArgs(const QString &v);
    int maxConcurrent() const { return m_maxConcurrent; }
    void setMaxConcurrent(int v);
    int activeProCount() const;

    int activeCount() const;
    int totalCount() const { return m_model.rowCount(); }
    int completedCount() const;

    Q_INVOKABLE void pasteFromClipboard();
    Q_INVOKABLE void probeUrl();
    Q_INVOKABLE void clearPreview();
    Q_INVOKABLE bool enqueueCurrent();
    Q_INVOKABLE bool enqueueUrl(const QString &url);
    Q_INVOKABLE void cancelDownload(const QString &id);
    Q_INVOKABLE void retryDownload(const QString &id);
    Q_INVOKABLE void removeDownload(const QString &id);
    Q_INVOKABLE void clearCompleted();
    Q_INVOKABLE void openFile(const QString &id);
    Q_INVOKABLE void openFolder(const QString &id);
    Q_INVOKABLE void chooseOutputDir();
    Q_INVOKABLE void resetProOptions();
    Q_INVOKABLE void dismissBanner();
    Q_INVOKABLE void stopAllActive();

    // Pure helpers exposed for deterministic unit testing.
    static bool isValidUrl(const QString &text);
    static QString instantThumbnailForUrl(const QString &text);
    static QString formatDuration(double seconds);
    static QStringList splitShellArgs(const QString &raw);
    static QString impersonateTargetForBrowser(const QString &browser);
    static bool detectImpersonateSupport();
    static QStringList detectInstalledBrowsers(const QString &homeDir = {}, bool checkPath = true);
    static QStringList buildYtDlpArgs(const DownloadRequest &req, const QString &ffmpegDir = {},
                                      bool allowImpersonate = true);
    static bool parseProgressLine(const QString &line, ProgressUpdate *out);

signals:
    void urlInputChanged();
    void toolsChanged();
    void bannerErrorChanged();
    void previewChanged();
    void optionsChanged();
    void queueStatsChanged();

private:
    struct RunningJob {
        QProcess *process = nullptr;
        QByteArray stdoutBuffer;
        QByteArray stderrBuffer;
        QString lastErrorLine;
        bool canceledByUser = false;
    };

    DownloadRequest currentRequest(const QString &url) const;
    void startNextQueued();
    void startJob(const QString &id);
    void handleJobStdout(const QString &id);
    void handleJobStderr(const QString &id);
    void handleJobFinished(const QString &id, int exitCode, QProcess::ExitStatus exitStatus);
    void handleProbeFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void cancelProbe();
    void setBannerError(const QString &msg);
    void loadState();
    void saveState() const;
    QString defaultDownloadsDir() const;
    QString defaultStatePath() const;

    DownloadModel m_model;
    QString m_stateFile;
    QString m_ytDlpPath;
    QString m_ffmpegPath;
    bool m_hasImpersonate = false;
    QStringList m_installedBrowsers;
    FilePicker *m_filePicker = nullptr;

    QString m_urlInput;
    QString m_bannerError;

    // Preview state
    QProcess *m_probeProcess = nullptr;
    QString m_probeUrl;
    QByteArray m_probeStdout;
    QByteArray m_probeStderr;
    bool m_probing = false;
    bool m_previewReady = false;
    QString m_previewTitle;
    QString m_previewUploader;
    QString m_previewDuration;
    QString m_previewThumbnail;
    QString m_previewSite;
    bool m_previewIsPlaylist = false;
    int m_previewPlaylistCount = 0;
    QString m_previewError;

    // Settings
    bool m_audioOnly = false;
    QString m_videoQuality = QStringLiteral("best");
    QString m_videoContainer = QStringLiteral("mp4");
    QString m_audioFormat = QStringLiteral("mp3");
    QString m_outputDir;

    bool m_downloadSubtitles = false;
    bool m_autoSubtitles = false;
    QString m_subtitleLangs = QStringLiteral("en");
    bool m_embedThumbnail = true;
    bool m_embedMetadata = true;
    bool m_sponsorBlock = false;
    bool m_downloadPlaylist = false;
    QString m_playlistItems;
    QString m_clipSection;
    QString m_cookiesBrowser = QStringLiteral("none");
    bool m_impersonateBrowser = true;
    QString m_speedLimit;
    QString m_filenameTemplate;
    QString m_extraArgs;
    int m_maxConcurrent = 2;

    QHash<QString, RunningJob> m_running;
    bool m_loadingState = false;
};
