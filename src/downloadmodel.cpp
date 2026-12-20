#include "downloadmodel.h"

#include <QStringList>

QJsonObject DownloadRequest::toJson() const {
    QJsonObject obj;
    obj.insert(QStringLiteral("url"), url);
    obj.insert(QStringLiteral("outputDir"), outputDir);
    obj.insert(QStringLiteral("audioOnly"), audioOnly);
    obj.insert(QStringLiteral("videoQuality"), videoQuality);
    obj.insert(QStringLiteral("videoContainer"), videoContainer);
    obj.insert(QStringLiteral("audioFormat"), audioFormat);
    obj.insert(QStringLiteral("downloadSubtitles"), downloadSubtitles);
    obj.insert(QStringLiteral("autoSubtitles"), autoSubtitles);
    obj.insert(QStringLiteral("subtitleLangs"), subtitleLangs);
    obj.insert(QStringLiteral("embedThumbnail"), embedThumbnail);
    obj.insert(QStringLiteral("embedMetadata"), embedMetadata);
    obj.insert(QStringLiteral("sponsorBlock"), sponsorBlock);
    obj.insert(QStringLiteral("downloadPlaylist"), downloadPlaylist);
    obj.insert(QStringLiteral("playlistItems"), playlistItems);
    obj.insert(QStringLiteral("clipSection"), clipSection);
    obj.insert(QStringLiteral("cookiesBrowser"), cookiesBrowser);
    obj.insert(QStringLiteral("impersonate"), impersonate);
    obj.insert(QStringLiteral("speedLimit"), speedLimit);
    obj.insert(QStringLiteral("filenameTemplate"), filenameTemplate);
    obj.insert(QStringLiteral("extraArgs"), extraArgs);
    return obj;
}

DownloadRequest DownloadRequest::fromJson(const QJsonObject &obj) {
    DownloadRequest req;
    req.url = obj.value(QStringLiteral("url")).toString();
    req.outputDir = obj.value(QStringLiteral("outputDir")).toString();
    req.audioOnly = obj.value(QStringLiteral("audioOnly")).toBool(false);
    req.videoQuality = obj.value(QStringLiteral("videoQuality")).toString(QStringLiteral("best"));
    req.videoContainer = obj.value(QStringLiteral("videoContainer")).toString(QStringLiteral("mp4"));
    req.audioFormat = obj.value(QStringLiteral("audioFormat")).toString(QStringLiteral("mp3"));
    req.downloadSubtitles = obj.value(QStringLiteral("downloadSubtitles")).toBool(false);
    req.autoSubtitles = obj.value(QStringLiteral("autoSubtitles")).toBool(false);
    req.subtitleLangs = obj.value(QStringLiteral("subtitleLangs")).toString(QStringLiteral("en"));
    req.embedThumbnail = obj.value(QStringLiteral("embedThumbnail")).toBool(true);
    req.embedMetadata = obj.value(QStringLiteral("embedMetadata")).toBool(true);
    req.sponsorBlock = obj.value(QStringLiteral("sponsorBlock")).toBool(false);
    req.downloadPlaylist = obj.value(QStringLiteral("downloadPlaylist")).toBool(false);
    req.playlistItems = obj.value(QStringLiteral("playlistItems")).toString();
    req.clipSection = obj.value(QStringLiteral("clipSection")).toString();
    req.cookiesBrowser = obj.value(QStringLiteral("cookiesBrowser")).toString(QStringLiteral("none"));
    req.impersonate = obj.value(QStringLiteral("impersonate")).toBool(true);
    req.speedLimit = obj.value(QStringLiteral("speedLimit")).toString();
    req.filenameTemplate = obj.value(QStringLiteral("filenameTemplate")).toString();
    req.extraArgs = obj.value(QStringLiteral("extraArgs")).toString();
    return req;
}

QString DownloadRequest::badgeSummary() const {
    QStringList parts;
    if (audioOnly) {
        parts << audioFormat.toUpper();
    } else {
        const QString quality = videoQuality == QStringLiteral("best")
            ? QStringLiteral("BEST")
            : videoQuality + QStringLiteral("p");
        parts << (quality + QLatin1Char(' ') + videoContainer.toUpper());
    }
    if (downloadSubtitles)
        parts << QStringLiteral("SUB");
    if (sponsorBlock)
        parts << QStringLiteral("SB");
    if (!clipSection.trimmed().isEmpty())
        parts << QStringLiteral("CLIP");
    if (downloadPlaylist)
        parts << QStringLiteral("LIST");
    return parts.join(QStringLiteral(" · "));
}

QJsonObject DownloadItem::toJson() const {
    QJsonObject obj;
    obj.insert(QStringLiteral("id"), id);
    obj.insert(QStringLiteral("request"), request.toJson());
    obj.insert(QStringLiteral("title"), title);
    obj.insert(QStringLiteral("uploader"), uploader);
    obj.insert(QStringLiteral("thumbnailUrl"), thumbnailUrl);
    obj.insert(QStringLiteral("durationText"), durationText);
    // An interrupted download from a previous run should not claim to still be running.
    const QString persistedStatus =
        (status == QStringLiteral("downloading") || status == QStringLiteral("processing")
         || status == QStringLiteral("queued"))
        ? QStringLiteral("canceled")
        : status;
    obj.insert(QStringLiteral("status"), persistedStatus);
    obj.insert(QStringLiteral("progress"), persistedStatus == QStringLiteral("done") ? 1.0 : progress);
    obj.insert(QStringLiteral("sizeText"), sizeText);
    obj.insert(QStringLiteral("outputPath"), outputPath);
    obj.insert(QStringLiteral("error"), error);
    return obj;
}

DownloadItem DownloadItem::fromJson(const QJsonObject &obj) {
    DownloadItem item;
    item.id = obj.value(QStringLiteral("id")).toString();
    item.request = DownloadRequest::fromJson(obj.value(QStringLiteral("request")).toObject());
    item.title = obj.value(QStringLiteral("title")).toString();
    item.uploader = obj.value(QStringLiteral("uploader")).toString();
    item.thumbnailUrl = obj.value(QStringLiteral("thumbnailUrl")).toString();
    item.durationText = obj.value(QStringLiteral("durationText")).toString();
    item.status = obj.value(QStringLiteral("status")).toString(QStringLiteral("done"));
    item.progress = obj.value(QStringLiteral("progress")).toDouble(0.0);
    item.sizeText = obj.value(QStringLiteral("sizeText")).toString();
    item.outputPath = obj.value(QStringLiteral("outputPath")).toString();
    item.error = obj.value(QStringLiteral("error")).toString();
    return item;
}

DownloadModel::DownloadModel(QObject *parent) : QAbstractListModel(parent) {}

int DownloadModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : m_items.size();
}

QVariant DownloadModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size())
        return {};
    const DownloadItem &item = m_items.at(index.row());
    switch (role) {
    case IdRole: return item.id;
    case UrlRole: return item.request.url;
    case TitleRole: return item.title;
    case UploaderRole: return item.uploader;
    case ThumbnailUrlRole: return item.thumbnailUrl;
    case DurationTextRole: return item.durationText;
    case SummaryRole: return item.request.badgeSummary();
    case StatusRole: return item.status;
    case ProgressRole: return item.progress;
    case SpeedTextRole: return item.speedText;
    case EtaTextRole: return item.etaText;
    case SizeTextRole: return item.sizeText;
    case PlaylistTextRole: return item.playlistText;
    case OutputPathRole: return item.outputPath;
    case OutputDirRole: return item.request.outputDir;
    case ErrorRole: return item.error;
    }
    return {};
}

QHash<int, QByteArray> DownloadModel::roleNames() const {
    return {
        {IdRole, "itemId"},
        {UrlRole, "url"},
        {TitleRole, "title"},
        {UploaderRole, "uploader"},
        {ThumbnailUrlRole, "thumbnailUrl"},
        {DurationTextRole, "durationText"},
        {SummaryRole, "summary"},
        {StatusRole, "status"},
        {ProgressRole, "progress"},
        {SpeedTextRole, "speedText"},
        {EtaTextRole, "etaText"},
        {SizeTextRole, "sizeText"},
        {PlaylistTextRole, "playlistText"},
        {OutputPathRole, "outputPath"},
        {OutputDirRole, "outputDir"},
        {ErrorRole, "errorText"},
    };
}

void DownloadModel::prependItem(const DownloadItem &item) {
    beginInsertRows(QModelIndex(), 0, 0);
    m_items.prepend(item);
    endInsertRows();
}

void DownloadModel::setItems(const QVector<DownloadItem> &items) {
    beginResetModel();
    m_items = items;
    endResetModel();
}

int DownloadModel::indexOfId(const QString &id) const {
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).id == id)
            return i;
    }
    return -1;
}

DownloadItem *DownloadModel::itemAt(int row) {
    return (row >= 0 && row < m_items.size()) ? &m_items[row] : nullptr;
}

const DownloadItem *DownloadModel::itemAt(int row) const {
    return (row >= 0 && row < m_items.size()) ? &m_items.at(row) : nullptr;
}

void DownloadModel::notifyRowChanged(int row, const QList<int> &roles) {
    if (row < 0 || row >= m_items.size())
        return;
    const QModelIndex idx = index(row, 0);
    emit dataChanged(idx, idx, roles);
}

bool DownloadModel::removeById(const QString &id) {
    const int row = indexOfId(id);
    if (row < 0)
        return false;
    beginRemoveRows(QModelIndex(), row, row);
    m_items.removeAt(row);
    endRemoveRows();
    return true;
}

int DownloadModel::removeCompleted() {
    int removed = 0;
    for (int i = m_items.size() - 1; i >= 0; --i) {
        const QString &st = m_items.at(i).status;
        if (st == QStringLiteral("done") || st == QStringLiteral("canceled")) {
            beginRemoveRows(QModelIndex(), i, i);
            m_items.removeAt(i);
            endRemoveRows();
            ++removed;
        }
    }
    return removed;
}
