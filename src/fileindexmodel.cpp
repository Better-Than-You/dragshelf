#include "fileindexmodel.h"

FileIndexModel::FileIndexModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int FileIndexModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : 0;
}

QVariant FileIndexModel::data(const QModelIndex &index, int role) const
{
    Q_UNUSED(index);
    Q_UNUSED(role);
    return {};
}

QHash<int, QByteArray> FileIndexModel::roleNames() const
{
    return {};
}

void FileIndexModel::start()
{
}
