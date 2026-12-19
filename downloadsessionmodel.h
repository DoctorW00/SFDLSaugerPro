#ifndef DOWNLOADSESSIONMODEL_H
#define DOWNLOADSESSIONMODEL_H

#include <QAbstractTableModel>
#include <QStringList>
#include <QMap>
#include <QTimer>
#include <QSet>

// Column indices for the download session model
enum DownloadColumn {
    Col_Checkbox = 0,
    Col_FtpPath = 1,
    Col_FileName = 2,
    Col_SizeBytes = 3,
    Col_SizeHuman = 4,
    Col_ProgressBar = 5,   // Not stored in model - widget set via view
    Col_StatusMsg = 6,
    Col_StatusId = 7,
    Col_TimeStart = 8,
    Col_TimeLast = 9,
    Col_Speed = 10,
    Col_TotalTime = 11,
    Col_BytesRead = 12,
    Col_Crc32 = 13,
    Col_Sfv = 14,
    Col_Resume = 15,
    ColumnCount = 16
};

// Session-level data stored separately from file rows
struct DownloadSessionInfo {
    int sessionId;
    QString downloadName;
    QString host;
    QString port;
    QString user;
    QString pass;
    qint64 totalSizeBytes;
    qint64 bytesLoaded;
    QString statusMsg;
    int statusId;
    qint64 timeStartMs;
    qint64 timeLastMs;
    qint64 timeStopMs;
    qint64 resumeOffset;
    QString sfdlFullPath;

    DownloadSessionInfo() : sessionId(0), totalSizeBytes(0), bytesLoaded(0),
                           statusId(0), timeStartMs(0), timeLastMs(0),
                           timeStopMs(0), resumeOffset(0) {}
};

class DownloadSessionModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    explicit DownloadSessionModel(QObject *parent = nullptr);

    enum ItemRoles {
        FileNameRole = Qt::UserRole + 1,
        SizeBytesRole,
        ProgressRole,
        StatusMsgRole,
        StatusIdRole,
        TimeStartRole,
        TimeLastRole,
        BytesReadRole,
        CheckedRole
    };
    QHash<int, QByteArray> roleNames() const override;

    // Basic model interface
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

    // Session info accessors
    DownloadSessionInfo sessionInfo() const { return m_sessionInfo; }
    void setSessionInfo(const DownloadSessionInfo &info);

    // File row management
    void addFileRow(const QString &ftpPath, const QString &fileName, qint64 sizeBytes, bool checked = true);
    void clearFiles();

    // Per-row update methods (called from signal handlers)
    void setRowProgress(int row, qint64 bytesRead, qint64 totalSize, int progressPercent);
    void setRowStatus(int row, const QString &statusMsg, int statusId);
    void setRowSpeed(int row, const QString &speedText);
    void setRowTimeStart(int row, qint64 timeMs);
    void setRowTimeLast(int row, qint64 timeMs);
    void setRowTotalTime(int row, const QString &timeText);
    void setRowCrc32(int row, const QString &crc32);
    void setRowSfv(int row, const QString &sfvResult);
    void setRowResume(int row, qint64 offset);
    void setRowChecked(int row, bool checked);
    void setRowSizeHuman(int row, const QString &sizeText);

    // Checkbox lock state for download running
    void setCheckboxesLocked(bool locked);
    bool areCheckboxesLocked() const { return m_checkboxesLocked; }

    // Query methods (replace table item iteration)
    qint64 getTotalDownloadedBytes() const;
    bool allFilesComplete() const;
    int getRowCount() const { return rowCount(); }
    QString getFileFtpPath(int row) const;
    QString getFileDisplayName(int row) const;
    qint64 getFileSize(int row) const;
    qint64 getFileBytesRead(int row) const;
    bool isFileChecked(int row) const;
    int getFileStatusId(int row) const;
    QString getFileCrc32(int row) const;
    QString getFileSfv(int row) const;

    // Chunk tracking state (transient download state)
    void setRowChunkInfo(int row, int remainingChunks, int totalChunks);
    int getRowRemainingChunks(int row) const;
    int getRowTotalChunks(int row) const;
    void setRowChunkProgressList(int row, const QVariantList &list);
    QVariantList getRowChunkProgressList(int row) const;

private slots:
    void flushDirtyRows();

signals:
    void sessionInfoChanged();
    void totalDownloadedChanged(qint64 bytes);

private:
    struct FileRow {
        QString ftpPath;
        QString fileName;
        qint64 sizeBytes;
        bool checked;
        int progressPercent;
        QString statusMsg;
        int statusId;
        qint64 timeStartMs;
        qint64 timeLastMs;
        QString speedText;
        QString totalTimeText;
        qint64 bytesRead;
        QString crc32;
        QString sfvResult;
        qint64 resumeOffset;
        QString sizeHuman;

        // Chunk tracking state (transient)
        int remainingChunks;
        int totalChunks;
        QVariantList chunkProgressList;

        FileRow() : sizeBytes(0), checked(true), progressPercent(0), statusId(0),
                   timeStartMs(0), timeLastMs(0), bytesRead(0), resumeOffset(0),
                   remainingChunks(0), totalChunks(0) {}
    };

    QList<FileRow> m_files;
    DownloadSessionInfo m_sessionInfo;
    bool m_checkboxesLocked;
    QTimer *m_updateTimer;
    QSet<int> m_dirtyRows;
    bool m_totalDirty = false;
};

#endif // DOWNLOADSESSIONMODEL_H
