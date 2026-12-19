#ifndef SESSIONDATAMODEL_H
#define SESSIONDATAMODEL_H

#include <QAbstractTableModel>
#include <QStringList>
#include <QPair>

// N rows, 2 columns (label, value). Key-value store.
class SessionDataModel : public QAbstractTableModel
{
    Q_OBJECT
public:
    explicit SessionDataModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

    QString getValue(const QString &label) const;
    QString getValueByIndex(int row) const;
    void setValue(const QString &label, const QString &value);
    void setAllRows(const QList<QPair<QString, QString>> &rows);
    void setDataList(const QList<QPair<QString, QString>> &rows);
    void setTotalDownloadSize(const QString &raw, const QString &human);
    void setRowHidden(int row, bool hidden);
    bool isRowHidden(int row) const;

signals:
    void dataChanged();

private:
    QList<QPair<QString, QString>> m_rows;
    QList<bool> m_rowHidden;
};

#endif // SESSIONDATAMODEL_H