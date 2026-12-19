#include "sessiondatamodel.h"
#include <QVariant>

SessionDataModel::SessionDataModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int SessionDataModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

int SessionDataModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : 2;
}

QVariant SessionDataModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || role != Qt::DisplayRole) return QVariant();
    if (index.row() < 0 || index.row() >= m_rows.size()) return QVariant();
    const auto &pair = m_rows.at(index.row());
    return index.column() == 0 ? pair.first : pair.second;
}

QVariant SessionDataModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole) return QVariant();
    if (orientation == Qt::Horizontal) return section == 0 ? "Key" : "Value";
    return section;
}

QString SessionDataModel::getValue(const QString &label) const
{
    for (const auto &pair : m_rows) {
        if (pair.first == label) return pair.second;
    }
    return QString();
}

QString SessionDataModel::getValueByIndex(int row) const
{
    if (row < 0 || row >= m_rows.size()) return QString();
    return m_rows.at(row).second;
}

void SessionDataModel::setValue(const QString &label, const QString &value)
{
    for (auto &pair : m_rows) {
        if (pair.first == label) { pair.second = value; emit dataChanged(); return; }
    }
    m_rows.append(qMakePair(label, value));
    emit dataChanged();
}

void SessionDataModel::setAllRows(const QList<QPair<QString, QString>> &rows)
{
    beginResetModel();
    m_rows = rows;
    m_rowHidden.resize(rows.size());
    endResetModel();
    emit dataChanged();
}

void SessionDataModel::setTotalDownloadSize(const QString &raw, const QString &human)
{
    setValue("TotalDownloadSize", raw);
    setValue("TotalDownloadSizeHuman", human);
}

void SessionDataModel::setDataList(const QList<QPair<QString, QString>> &rows)
{
    beginResetModel();
    m_rows = rows;
    m_rowHidden.resize(rows.size());
    endResetModel();
    emit dataChanged();
}

void SessionDataModel::setRowHidden(int row, bool hidden)
{
    if (row < 0 || row >= m_rows.size()) return;
    if (hidden != m_rowHidden.at(row)) {
        m_rowHidden[row] = hidden;
        emit dataChanged();
    }
}

bool SessionDataModel::isRowHidden(int row) const
{
    if (row < 0 || row >= m_rowHidden.size()) return false;
    return m_rowHidden.at(row);
}