#pragma once

// Thin async client for the printer's CGI API (see docs/http_api.md).

#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QUrlQuery>

class QNetworkReply;

class ApiClient : public QObject
{
    Q_OBJECT

public:
    struct FileEntry
    {
        QString name;
        qint64 size = 0;
        QDateTime mtime;
    };

    explicit ApiClient(QObject *parent = nullptr);

    // Accepts "host", "host:port" or "http://host[:port]".
    void setHost(const QString &host);
    QString host() const { return m_host; }

    // Queues a request for the current print status of the host. 
    // Responses are returned to the caller via `statusReceived` or `statusFailed` signals.
    void fetchStatus();

    // Queues a request for the current files on the device.
    // param: refresh - If set to true, the fetch will lock the onboard storage and read the files
    // from disk. False reads from the print server's cache which could be out of date if files are
    // manually deleted from the device ui.
    // Responses are returned to the caller via `filesReceived` or `filesFailed` signals.
    void fetchFiles(bool refresh = false); 
    
    // Queues a file for upload to the print server. 
    // Responses are returned to the caller via `uploadProgress`, `uploadFinished`, `uploadConflict`, and `uploadFailed` signals.
    void upload(const QString &localPath, const QString &remoteName, bool overwrite);

    // Cancels in flight uploads.
    // emits `uploadFailed(..., "cancelled")` on ack. 
    void cancelUpload();

    // Queues a request to delete files from the device. Locks the onboard storage like a refresh.
    // Responses are returned to the caller via `deleteFinished` or `deleteFailed` signals.
    void deleteFiles(const QStringList &names);

    // True while the matching request is still waiting on the print server.
    bool statusInFlight() const { return !m_statusReply.isNull(); }
    bool uploadInProgress() const { return !m_uploadReply.isNull(); }
    bool refreshInProgress() const { return !m_filesReply.isNull() && m_filesRefreshing; }

signals:
    void statusReceived(const QJsonObject &status);
    void statusFailed(const QString &error);

    // freeBytes/totalBytes are -1 if unknown. `updated` is when the cache was last read from disk
    // (invalid if never). `refreshed` is true if this response came from a refresh.
    void filesReceived(const QList<ApiClient::FileEntry> &files, qint64 freeBytes, qint64 totalBytes,
                       const QDateTime &updated, bool refreshed);
    void filesFailed(const QString &error);

    void uploadProgress(qint64 sent, qint64 total);
    void uploadFinished(const QString &remoteName, qint64 bytes);
    // The file already exists on the device. Call `upload` again with overwrite=true to replace it.
    void uploadConflict(const QString &localPath, const QString &remoteName);
    // error is "cancelled" after `cancelUpload`, "timed out" if the upload stalls.
    void uploadFailed(const QString &remoteName, const QString &error);

    // notDeleted covers files that were missing or failed to delete.
    // Emitted even if nothing was deleted, `deleteFailed` is only for request errors.
    void deleteFinished(const QStringList &deleted, const QStringList &notDeleted);
    void deleteFailed(const QString &error);

private:
    QUrl endpoint(const QString &name, const QUrlQuery &query = {}) const;
    static bool parseReply(QNetworkReply *reply, QJsonObject &obj, QString &error);

    QNetworkAccessManager m_nam;
    QString m_host;
    QPointer<QNetworkReply> m_statusReply;
    QPointer<QNetworkReply> m_filesReply;
    QPointer<QNetworkReply> m_uploadReply;
    bool m_uploadCancelled = false;
    bool m_filesRefreshing = false;
};
