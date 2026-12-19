#ifndef SESSIONSTATUSMODEL_H
#define SESSIONSTATUSMODEL_H

#include <QAbstractTableModel>
#include <QString>

// 1 row, 19 columns. Mirrors the old status-table layout.
// Column order (0-indexed):
//  0: ID (sessionId)
//  1: Download name
//  2: Host
//  3: Port
//  4: User
//  5: Pass
//  6: Bytes (total, raw)
//  7: Größe (total, human)
//  8: Bytes geladen (raw)
//  9: Geladen (human)
// 10: Status msg
// 11: Status ID
// 12: Time Start (ms)
// 13: Time Last (ms)
// 14: Speed (human)
// 15: Zeit (total time, DHMS)
// 16: Time Stop (elapsed ms)
// 17: RESUME
// 18: SFDFullPath

class SessionStatusModel : public QAbstractTableModel
{
    Q_OBJECT
public:
    explicit SessionStatusModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

    // Per-field accessors (all QString, matching old item()->text()/setText())
    QString getId() const;
    void setId(const QString &v);
    QString getDownloadName() const;
    void setDownloadName(const QString &v);
    QString getHost() const;
    void setHost(const QString &v);
    QString getPort() const;
    void setPort(const QString &v);
    QString getUser() const;
    void setUser(const QString &v);
    QString getPass() const;
    void setPass(const QString &v);
    QString getTotalBytesRaw() const;
    void setTotalBytesRaw(const QString &v);
    QString getTotalBytesHuman() const;
    void setTotalBytesHuman(const QString &v);
    QString getLoadedBytesRaw() const;
    void setLoadedBytesRaw(const QString &v);
    QString getLoadedBytesHuman() const;
    void setLoadedBytesHuman(const QString &v);
    QString getStatusMsg() const;
    void setStatusMsg(const QString &v);
    QString getStatusId() const;
    void setStatusId(const QString &v);
    QString getTimeStart() const;
    void setTimeStart(const QString &v);
    QString getTimeLast() const;
    void setTimeLast(const QString &v);
    QString getSpeed() const;
    void setSpeed(const QString &v);
    QString getTimeTotal() const;
    void setTimeTotal(const QString &v);
    QString getTimeStop() const;
    void setTimeStop(const QString &v);
    QString getResume() const;
    void setResume(const QString &v);
    QString getSfdlFullPath() const;
    void setSfdlFullPath(const QString &v);

    // Aliases for differently-named callers in sfdlsauger.cpp
    void setTotalSizeFields(const QString &raw, const QString &human);
    void setTotalSizeFields(const QString &raw);
    void setTotalSizeRaw(const QString &v);
    void setTotalSizeHuman(const QString &v);
    void setBytesLoadedText(const QString &v);
    void setBytesLoaded(const QString &v);
    void setBytesLoadedHuman(const QString &v);
    QString getTotalSizeRaw() const;
    void setTotalTime(const QString &v);
    void setStatus(const QString &msg, const QString &id);
    QString getBytesLoadedHuman() const;
    QString getTotalTime() const;

    enum Column { Col_Id = 0, Col_DownloadName = 1, Col_Host = 2, Col_Port = 3, Col_User = 4, Col_Pass = 5,
                  Col_TotalBytesRaw = 6, Col_TotalBytesHuman = 7, Col_LoadedBytesRaw = 8, Col_LoadedBytesHuman = 9,
                  Col_StatusMsg = 10, Col_StatusId = 11, Col_TimeStart = 12, Col_TimeLast = 13,
                  Col_Speed = 14, Col_TimeTotal = 15, Col_TimeStop = 16, Col_Resume = 17, Col_SfdlFullPath = 18 };

signals:
    void fieldChanged(int column);

private:
    static const int ColCount = 19;
    QString m_data[19];
};

#endif // SESSIONSTATUSMODEL_H