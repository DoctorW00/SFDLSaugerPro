#include "sessionstatusmodel.h"
#include <QVariant>

static const char *kHeaders[] = {
    "ID", "Download name", "Host", "Port", "User", "Pass",
    "Bytes", "Größe", "Bytes geladen", "Geladen", "Status msg", "Status ID",
    "Time Start", "Time Last", "Speed", "Zeit", "Time Stop", "RESUME", "SFDFullPath"
};

SessionStatusModel::SessionStatusModel(QObject *parent)
    : QAbstractTableModel(parent)
{
    for (int i = 0; i < 19; ++i) m_data[i].clear();
}

int SessionStatusModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : 1;
}

int SessionStatusModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : 19;
}

QVariant SessionStatusModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || role != Qt::DisplayRole) return QVariant();
    if (index.row() != 0) return QVariant();
    return m_data[index.column()];
}

QVariant SessionStatusModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole || orientation != Qt::Horizontal) return QVariant();
    if (section < 0 || section >= 19) return QVariant();
    return QString::fromUtf8(kHeaders[section]);
}

// --- Per-field accessors ---

QString SessionStatusModel::getId() const { return m_data[0]; }
void SessionStatusModel::setId(const QString &v) { m_data[0] = v; emit fieldChanged(0); }

QString SessionStatusModel::getDownloadName() const { return m_data[1]; }
void SessionStatusModel::setDownloadName(const QString &v) { m_data[1] = v; emit fieldChanged(1); }

QString SessionStatusModel::getHost() const { return m_data[2]; }
void SessionStatusModel::setHost(const QString &v) { m_data[2] = v; emit fieldChanged(2); }

QString SessionStatusModel::getPort() const { return m_data[3]; }
void SessionStatusModel::setPort(const QString &v) { m_data[3] = v; emit fieldChanged(3); }

QString SessionStatusModel::getUser() const { return m_data[4]; }
void SessionStatusModel::setUser(const QString &v) { m_data[4] = v; emit fieldChanged(4); }

QString SessionStatusModel::getPass() const { return m_data[5]; }
void SessionStatusModel::setPass(const QString &v) { m_data[5] = v; emit fieldChanged(5); }

QString SessionStatusModel::getTotalBytesRaw() const { return m_data[6]; }
void SessionStatusModel::setTotalBytesRaw(const QString &v) { m_data[6] = v; emit fieldChanged(6); }

QString SessionStatusModel::getTotalBytesHuman() const { return m_data[7]; }
void SessionStatusModel::setTotalBytesHuman(const QString &v) { m_data[7] = v; emit fieldChanged(7); }

QString SessionStatusModel::getLoadedBytesRaw() const { return m_data[8]; }
void SessionStatusModel::setLoadedBytesRaw(const QString &v) { m_data[8] = v; emit fieldChanged(8); }

QString SessionStatusModel::getLoadedBytesHuman() const { return m_data[9]; }
void SessionStatusModel::setLoadedBytesHuman(const QString &v) { m_data[9] = v; emit fieldChanged(9); }

QString SessionStatusModel::getStatusMsg() const { return m_data[10]; }
void SessionStatusModel::setStatusMsg(const QString &v) { m_data[10] = v; emit fieldChanged(10); }

QString SessionStatusModel::getStatusId() const { return m_data[11]; }
void SessionStatusModel::setStatusId(const QString &v) { m_data[11] = v; emit fieldChanged(11); }

QString SessionStatusModel::getTimeStart() const { return m_data[12]; }
void SessionStatusModel::setTimeStart(const QString &v) { m_data[12] = v; emit fieldChanged(12); }

QString SessionStatusModel::getTimeLast() const { return m_data[13]; }
void SessionStatusModel::setTimeLast(const QString &v) { m_data[13] = v; emit fieldChanged(13); }

QString SessionStatusModel::getSpeed() const { return m_data[14]; }
void SessionStatusModel::setSpeed(const QString &v) { m_data[14] = v; emit fieldChanged(14); }

QString SessionStatusModel::getTimeTotal() const { return m_data[15]; }
void SessionStatusModel::setTimeTotal(const QString &v) { m_data[15] = v; emit fieldChanged(15); }

QString SessionStatusModel::getTimeStop() const { return m_data[16]; }
void SessionStatusModel::setTimeStop(const QString &v) { m_data[16] = v; emit fieldChanged(16); }

QString SessionStatusModel::getResume() const { return m_data[17]; }
void SessionStatusModel::setResume(const QString &v) { m_data[17] = v; emit fieldChanged(17); }

QString SessionStatusModel::getSfdlFullPath() const { return m_data[18]; }
void SessionStatusModel::setSfdlFullPath(const QString &v) { m_data[18] = v; emit fieldChanged(18); }

// --- Aliases for differently-named callers ---

void SessionStatusModel::setTotalSizeFields(const QString &raw, const QString &human) {
    m_data[6] = raw; emit fieldChanged(6);
    m_data[7] = human; emit fieldChanged(7);
}
void SessionStatusModel::setTotalSizeFields(const QString &raw) {
    m_data[6] = raw; emit fieldChanged(6);
}
void SessionStatusModel::setTotalSizeRaw(const QString &v) { setTotalBytesRaw(v); }
void SessionStatusModel::setTotalSizeHuman(const QString &v) { setTotalBytesHuman(v); }
void SessionStatusModel::setBytesLoaded(const QString &v) { setLoadedBytesRaw(v); }
void SessionStatusModel::setBytesLoadedText(const QString &v) { setLoadedBytesRaw(v); }
void SessionStatusModel::setBytesLoadedHuman(const QString &v) { setLoadedBytesHuman(v); }
QString SessionStatusModel::getTotalSizeRaw() const { return getTotalBytesRaw(); }
void SessionStatusModel::setTotalTime(const QString &v) { setTimeTotal(v); }
void SessionStatusModel::setStatus(const QString &msg, const QString &id) {
    setStatusMsg(msg); setStatusId(id);
}
QString SessionStatusModel::getBytesLoadedHuman() const { return getLoadedBytesHuman(); }
QString SessionStatusModel::getTotalTime() const { return getTimeTotal(); }