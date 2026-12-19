#include "downloadsessionmodel.h"
#include "appconfig.h"
#include <QDateTime>
#include <QColor>

QHash<int, QByteArray> DownloadSessionModel::roleNames() const
{
    QHash<int, QByteArray> roles = QAbstractTableModel::roleNames();
    roles[FileNameRole]  = "fileName";
    roles[SizeBytesRole] = "sizeBytes";
    roles[ProgressRole]  = "progress";
    roles[StatusMsgRole] = "statusMsg";
    roles[StatusIdRole]  = "statusId";
    roles[TimeStartRole] = "timeStart";
    roles[TimeLastRole]  = "timeLast";
    roles[BytesReadRole] = "bytesRead";
    roles[CheckedRole]   = "isChecked";
    return roles;
}

DownloadSessionModel::DownloadSessionModel(QObject *parent)
    : QAbstractTableModel(parent), m_checkboxesLocked(false)
{
    m_updateTimer = new QTimer(this);
    m_updateTimer->setInterval(300);
    connect(m_updateTimer, &QTimer::timeout, this, &DownloadSessionModel::flushDirtyRows);
    m_updateTimer->start();
}

void DownloadSessionModel::flushDirtyRows()
{
    if (!m_dirtyRows.isEmpty()) {
        int minRow = *std::min_element(m_dirtyRows.begin(), m_dirtyRows.end());
        int maxRow = *std::max_element(m_dirtyRows.begin(), m_dirtyRows.end());

        if (minRow < m_files.size()) {
            maxRow = qMin(maxRow, m_files.size() - 1);
            static const QList<int> updatedRoles = {
                Qt::DisplayRole,
                ProgressRole,
                BytesReadRole,
                StatusMsgRole,
                StatusIdRole,
                TimeStartRole,
                TimeLastRole
            };
            emit dataChanged(index(minRow, 0), index(maxRow, ColumnCount - 1), updatedRoles);
        }
        m_dirtyRows.clear();
    }

    if (m_totalDirty) {
        m_totalDirty = false;
        emit totalDownloadedChanged(getTotalDownloadedBytes());
    }
}

int DownloadSessionModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) return 0;
    return m_files.size();
}

int DownloadSessionModel::columnCount(const QModelIndex &parent) const
{
    if (parent.isValid()) return 0;
    return ColumnCount;
}

QVariant DownloadSessionModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_files.size()) return QVariant();

    const FileRow &row = m_files[index.row()];

    if (role == FileNameRole)  return row.fileName;
    if (role == SizeBytesRole) return row.sizeBytes;
    if (role == ProgressRole)  return row.progressPercent;
    if (role == StatusMsgRole) return row.statusMsg;
    if (role == StatusIdRole)  return row.statusId;
    if (role == TimeStartRole) return row.timeStartMs;
    if (role == TimeLastRole)  return row.timeLastMs;
    if (role == BytesReadRole) return row.bytesRead;
    if (role == CheckedRole)   return row.checked;

    switch (role) {
        case Qt::DisplayRole:
            switch (index.column()) {
                case Col_FtpPath: return row.ftpPath;
                case Col_FileName: return row.fileName;
                case Col_SizeBytes: return QString::number(row.sizeBytes);
                case Col_SizeHuman: return row.sizeHuman;
                case Col_ProgressBar: return row.progressPercent;
                case Col_StatusMsg: return row.statusMsg;
                case Col_StatusId: return QString::number(row.statusId);
                case Col_TimeStart: return QString::number(row.timeStartMs);
                case Col_TimeLast: return QString::number(row.timeLastMs);
                case Col_Speed: return row.speedText;
                case Col_TotalTime: return row.totalTimeText;
                case Col_BytesRead: return QString::number(row.bytesRead);
                case Col_Crc32: return row.crc32;
                case Col_Sfv: return row.sfvResult;
                case Col_Resume: return QString::number(row.resumeOffset);
                default: return QVariant();
            }
        case Qt::CheckStateRole:
            if (index.column() == Col_Checkbox) {
                return row.checked ? Qt::Checked : Qt::Unchecked;
            }
            break;
        case Qt::BackgroundRole:
            // Green background for CRC32 column when SFV check passed
            if (index.column() == Col_Crc32 && !row.sfvResult.isEmpty()) {
                if (row.sfvResult == "OK") {
                    return QColor(76, 175, 80); // darker green for readability
                } else if (row.sfvResult == "FAIL") {
                    return QColor(229, 57, 53); // darker red for readability
                }
            }
            break;
    }

    return QVariant();
}

bool DownloadSessionModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!index.isValid() || index.row() >= m_files.size()) return false;

    FileRow &row = m_files[index.row()];

    switch (role) {
        case Qt::CheckStateRole:
            if (index.column() == Col_Checkbox) {
                row.checked = value.toInt() == Qt::Checked;
                emit dataChanged(index, index);
                return true;
            }
            break;
    }

    return false;
}

Qt::ItemFlags DownloadSessionModel::flags(const QModelIndex &index) const
{
    if (!index.isValid()) return Qt::NoItemFlags;

    Qt::ItemFlags flags = QAbstractTableModel::flags(index);

    if (index.column() == Col_Checkbox) {
        // Always show checkbox, but disable interaction when locked
        flags |= Qt::ItemIsUserCheckable;
        if(!m_checkboxesLocked) {
            flags |= Qt::ItemIsEnabled;
        }
        // When locked: ItemIsUserCheckable present (shows checkbox),
        // but no ItemIsEnabled -> grayed out & non-interactive
    } else {
        flags |= Qt::ItemIsEnabled;
    }

    return flags;
}

QVariant DownloadSessionModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole) return QVariant();
    if (orientation == Qt::Horizontal) {
        switch(section) {
            case Col_Checkbox: return "";
            case Col_FtpPath: return "FTP Pfad";
            case Col_FileName: return "Dateiname";
            case Col_SizeBytes: return "Größe";
            case Col_SizeHuman: return "Größe";
            case Col_ProgressBar: return "";
            case Col_StatusMsg: return "Status";
            case Col_StatusId: return "";
            case Col_TimeStart: return "Zeit Start";
            case Col_TimeLast: return "Zeit Last";
            case Col_Speed: return "Geschwindigkeit";
            case Col_TotalTime: return "Zeit";
            case Col_BytesRead: return "";
            case Col_Crc32: return "CRC32";
            case Col_Sfv: return "SFV";
            case Col_Resume: return "RESUME";
        }
    }
    return QVariant();
}

void DownloadSessionModel::setCheckboxesLocked(bool locked)
{
    if(m_checkboxesLocked == locked) return;
    m_checkboxesLocked = locked;
    emit layoutChanged(); // Refresh all item flags
}

void DownloadSessionModel::setSessionInfo(const DownloadSessionInfo &info)
{
    m_sessionInfo = info;
    emit sessionInfoChanged();
}

void DownloadSessionModel::addFileRow(const QString &ftpPath, const QString &fileName, qint64 sizeBytes, bool checked)
{
    beginInsertRows(QModelIndex(), m_files.size(), m_files.size());
    FileRow row;
    row.ftpPath = ftpPath;
    row.fileName = fileName;
    row.sizeBytes = sizeBytes;
    row.sizeHuman = AppConfig::formatBytes(static_cast<double>(sizeBytes));
    row.checked = checked;
    row.statusMsg = "Ready!";
    row.speedText = "0 B/s";
    row.totalTimeText = "0:00:00";
    m_files.append(row);
    endInsertRows();
}

void DownloadSessionModel::clearFiles()
{
    m_dirtyRows.clear();
    m_totalDirty = false;
    if (m_files.isEmpty()) return;
    beginResetModel();
    m_files.clear();
    endResetModel();
}

void DownloadSessionModel::setRowProgress(int row, qint64 bytesRead, qint64 totalSize, int progressPercent)
{
    Q_UNUSED(totalSize)
    if (row < 0 || row >= m_files.size()) return;

    FileRow &file = m_files[row];
    file.bytesRead = bytesRead;
    file.progressPercent = progressPercent;

    m_dirtyRows.insert(row);
    m_totalDirty = true;
}

void DownloadSessionModel::setRowStatus(int row, const QString &statusMsg, int statusId)
{
    if (row < 0 || row >= m_files.size()) return;

    FileRow &file = m_files[row];
    file.statusMsg = statusMsg;
    file.statusId = statusId;

    QModelIndex idx1 = index(row, Col_StatusMsg);
    QModelIndex idx2 = index(row, Col_StatusId);
    emit dataChanged(idx1, idx2);
}

void DownloadSessionModel::setRowSpeed(int row, const QString &speedText)
{
    if (row < 0 || row >= m_files.size()) return;
    m_files[row].speedText = speedText;
    m_dirtyRows.insert(row);
}

void DownloadSessionModel::setRowTimeStart(int row, qint64 timeMs)
{
    if (row < 0 || row >= m_files.size()) return;

    FileRow &file = m_files[row];
    file.timeStartMs = timeMs;

    QModelIndex idx = index(row, Col_TimeStart);
    emit dataChanged(idx, idx);
}

void DownloadSessionModel::setRowTimeLast(int row, qint64 timeMs)
{
    if (row < 0 || row >= m_files.size()) return;
    m_files[row].timeLastMs = timeMs;
    m_dirtyRows.insert(row);
}

void DownloadSessionModel::setRowTotalTime(int row, const QString &timeText)
{
    if (row < 0 || row >= m_files.size()) return;
    m_files[row].totalTimeText = timeText;
    m_dirtyRows.insert(row);
}

void DownloadSessionModel::setRowCrc32(int row, const QString &crc32)
{
    if (row < 0 || row >= m_files.size()) return;

    FileRow &file = m_files[row];
    file.crc32 = crc32;

    QModelIndex idx = index(row, Col_Crc32);
    emit dataChanged(idx, idx);
}

void DownloadSessionModel::setRowSfv(int row, const QString &sfvResult)
{
    if (row < 0 || row >= m_files.size()) return;

    FileRow &file = m_files[row];
    file.sfvResult = sfvResult;

    // Update both SFV column and CRC32 column (for background color change)
    QModelIndex idxSfv = index(row, Col_Sfv);
    QModelIndex idxCrc = index(row, Col_Crc32);
    emit dataChanged(idxCrc, idxSfv);
}

void DownloadSessionModel::setRowResume(int row, qint64 offset)
{
    if (row < 0 || row >= m_files.size()) return;

    FileRow &file = m_files[row];
    file.resumeOffset = offset;

    QModelIndex idx = index(row, Col_Resume);
    emit dataChanged(idx, idx);
}

void DownloadSessionModel::setRowSizeHuman(int row, const QString &sizeText)
{
    if (row < 0 || row >= m_files.size()) return;

    FileRow &file = m_files[row];
    file.sizeHuman = sizeText;

    QModelIndex idx = index(row, Col_SizeHuman);
    emit dataChanged(idx, idx);
}

void DownloadSessionModel::setRowChecked(int row, bool checked)
{
    if (row < 0 || row >= m_files.size()) return;

    FileRow &file = m_files[row];
    file.checked = checked;

    QModelIndex idx = index(row, Col_Checkbox);
    emit dataChanged(idx, idx);
}

qint64 DownloadSessionModel::getTotalDownloadedBytes() const
{
    qint64 total = 0;
    for (const FileRow &file : m_files) {
        if (file.checked) {
            total += file.bytesRead;
        }
    }
    return total;
}

bool DownloadSessionModel::allFilesComplete() const
{
    for (const FileRow &file : m_files) {
        if (!file.checked) continue;
        if (file.statusId != 10 && file.statusId != 9) {
            return false;
        }
    }
    return true;
}

QString DownloadSessionModel::getFileFtpPath(int row) const
{
    if (row < 0 || row >= m_files.size()) return QString();
    return m_files[row].ftpPath;
}

QString DownloadSessionModel::getFileDisplayName(int row) const
{
    if (row < 0 || row >= m_files.size()) return QString();
    return m_files[row].fileName;
}

qint64 DownloadSessionModel::getFileSize(int row) const
{
    if (row < 0 || row >= m_files.size()) return 0;
    return m_files[row].sizeBytes;
}

qint64 DownloadSessionModel::getFileBytesRead(int row) const
{
    if (row < 0 || row >= m_files.size()) return 0;
    return m_files[row].bytesRead;
}

bool DownloadSessionModel::isFileChecked(int row) const
{
    if (row < 0 || row >= m_files.size()) return false;
    return m_files[row].checked;
}

int DownloadSessionModel::getFileStatusId(int row) const
{
    if (row < 0 || row >= m_files.size()) return 0;
    return m_files[row].statusId;
}

QString DownloadSessionModel::getFileCrc32(int row) const
{
    if (row < 0 || row >= m_files.size()) return QString();
    return m_files[row].crc32;
}

QString DownloadSessionModel::getFileSfv(int row) const
{
    if (row < 0 || row >= m_files.size()) return QString();
    return m_files[row].sfvResult;
}

void DownloadSessionModel::setRowChunkInfo(int row, int remainingChunks, int totalChunks)
{
    if (row < 0 || row >= m_files.size()) return;
    m_files[row].remainingChunks = remainingChunks;
    m_files[row].totalChunks = totalChunks;
}

int DownloadSessionModel::getRowRemainingChunks(int row) const
{
    if (row < 0 || row >= m_files.size()) return 0;
    return m_files[row].remainingChunks;
}

int DownloadSessionModel::getRowTotalChunks(int row) const
{
    if (row < 0 || row >= m_files.size()) return 0;
    return m_files[row].totalChunks;
}

void DownloadSessionModel::setRowChunkProgressList(int row, const QVariantList &list)
{
    if (row < 0 || row >= m_files.size()) return;
    m_files[row].chunkProgressList = list;
}

QVariantList DownloadSessionModel::getRowChunkProgressList(int row) const
{
    if (row < 0 || row >= m_files.size()) return QVariantList();
    return m_files[row].chunkProgressList;
}
