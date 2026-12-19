#ifndef UTILS_H
#define UTILS_H

#include <QString>
#include <QRegularExpression>

// Convert seconds to human-readable duration string (DD:HH:MM:SS format)
inline QString seconds_to_DHMS(int duration)
{
    int seconds = duration % 60;
    duration /= 60;
    int minutes = duration % 60;
    duration /= 60;
    int hours = duration % 24;
    int days = duration / 24;

    if (days == 0 && hours == 0 && minutes == 0)
    {
        return QString("%1s").arg(seconds, 2, 10, QChar('0'));
    }
    else if (days == 0 && hours == 0)
    {
        return QString("%1m %2s").arg(minutes, 2, 10, QChar('0')).arg(seconds, 2, 10, QChar('0'));
    }
    else if (days == 0)
    {
        return QString("%1h %2m %3s").arg(hours, 2, 10, QChar('0'))
            .arg(minutes, 2, 10, QChar('0'))
            .arg(seconds, 2, 10, QChar('0'));
    }
    else
    {
        return QString("%1d %2h %3m %4s").arg(days)
            .arg(hours, 2, 10, QChar('0'))
            .arg(minutes, 2, 10, QChar('0'))
            .arg(seconds, 2, 10, QChar('0'));
    }
}

// Extract subpath from full path starting at the splitter component
inline QString returnSubPath(QString fullPath, QString splitter)
{
    QString cleanSplitter = splitter;
    cleanSplitter.remove(QRegularExpression("\\([0-9]+\\)$"));
    cleanSplitter = cleanSplitter.normalized(QString::NormalizationForm_C);

    QString normalizedPath = fullPath.normalized(QString::NormalizationForm_C);
    normalizedPath.replace('\\', '/');

    QStringList parts = normalizedPath.split('/', Qt::SkipEmptyParts);

    int index = -1;
    for(int i = 0; i < parts.size(); ++i)
    {
        if(parts.at(i) == cleanSplitter)
        {
            index = i;
            break;
        }
    }

    if(index >= 0 && index < parts.size() - 1)
    {
        return parts.mid(index + 1).join("/");
    }

    return "";
}

#endif // UTILS_H
