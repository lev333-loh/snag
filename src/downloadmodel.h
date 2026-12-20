#pragma once

#include <QAbstractListModel>
#include <QJsonObject>
#include <QString>
#include <QVector>

// Snapshot of all options used to start or retry a download job.
struct DownloadRequest {
    QString url;
    QString outputDir;
    bool audioOnly = false;
    QString videoQuality = QStringLiteral("best");
    QString videoContainer = QStringLiteral("mp4");
    QString audioFormat = QStringLiteral("mp3");
    bool downloadSubtitles = false;
    bool autoSubtitles = false;
    QString subtitleLangs = QStringLiteral("en");
    bool embedThumbnail = true;
    bool embedMetadata = true;
    bool sponsorBlock = false;
    bool downloadPlaylist = false;
    QString playlistItems;
    QString clipSection;
    QString cookiesBrowser = QStringLiteral("none");
    bool impersonate = true;
    QString speedLimit;
    QString filenameTemplate;
    QString extraArgs;

    QJsonObject toJson() const;
    static DownloadRequest fromJson(const QJsonObject &obj);
    QString badgeSummary() const;
};

struct DownloadItem {
    QString id;
    DownloadRequest request;
    QString title;
    QString uploader;
    QString thumbnailUrl;
    QString durationText;
    QString status = QStringLiteral("queued"); // queued | downloading | processing | done | failed | canceled
    double progress = 0.0;
    QString speedText;
    QString etaText;
    QString sizeText;
    QString playlistText;
    QString outputPath;
    QString error;

    QJsonObject toJson() const;
    static DownloadItem fromJson(const QJsonObject &obj);
};

class DownloadModel : public QAbstractListModel {
    Q_OBJECT

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        UrlRole,
        TitleRole,
        UploaderRole,
        ThumbnailUrlRole,
        DurationTextRole,
        SummaryRole,
        StatusRole,
        ProgressRole,
        SpeedTextRole,
        EtaTextRole,
        SizeTextRole,
        PlaylistTextRole,
        OutputPathRole,
        OutputDirRole,
        ErrorRole,
    };

    explicit DownloadModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void prependItem(const DownloadItem &item);
    void setItems(const QVector<DownloadItem> &items);
    int indexOfId(const QString &id) const;
    DownloadItem *itemAt(int row);
    const DownloadItem *itemAt(int row) const;
    const QVector<DownloadItem> &items() const { return m_items; }
    void notifyRowChanged(int row, const QList<int> &roles = {});
    bool removeById(const QString &id);
    int removeCompleted();

private:
    QVector<DownloadItem> m_items;
};
