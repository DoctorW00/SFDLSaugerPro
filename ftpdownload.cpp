#include "ftpdownload.h"
#include <QTimer>
#include <QFile>
#include <QTextStream>
#include <QDateTime>

FTPDownload::FTPDownload(QStringList data) : data(data)
{
    mutex.lock();
    _working = true;
    _abort = false;

    downloadFinished = false;

    id = this->data.at(0);
    host = this->data.at(1);
    port = this->data.at(2);
    user = this->data.at(3);
    pass = this->data.at(4);

    if(user.isEmpty())
    {
        user = "anonymous";
    }

    if(pass.isEmpty())
    {
        pass = "sfdl@sauger.pro";
    }

    dir = this->data.at(5);
    dlpath = this->data.at(6);
    dlfile = this->data.at(7);
    tableRow = this->data.at(8).toInt();

    _tableRow = this->data.at(8).toInt();
    _id = this->data.at(0);

    ftpTimeout = this->data.at(13).toInt() * 1000;
    ftpDebug = QVariant(this->data.at(14)).toBool();
    ftpTimeoutTransfer = this->data.at(15).toInt() * 1000;

    QString proxyHost = this->data.at(9);
    QString proxyPort = this->data.at(10);
    QString proxyUser = this->data.at(11);
    QString proxyPass = this->data.at(12);

    // set proxy
    if(!proxyHost.isEmpty() && !proxyPort.isEmpty())
    {
        proxy.setType(QNetworkProxy::Socks5Proxy);

        proxy.setHostName(proxyHost);
        proxy.setPort(proxyPort.toInt());

        if(!proxyUser.isEmpty() && !proxyPass.isEmpty())
        {
            proxy.setUser(proxyUser);
            proxy.setPassword(proxyPass);
        }
    }
    mutex.unlock();
}

FTPDownload::~FTPDownload()
{
    if(file)
    {
        if(file->isOpen())
        {
            file->close();
        }
        delete file;
    }
}

void FTPDownload::abort()
{
    mutex.lock();
    if(_abort)
    {
        mutex.unlock();
        return;
    }

    _abort = true;
    _working = false;
    mutex.unlock();

    if(ftp)
    {
        ftp->blockSignals(true);
        ftp->clearPendingCommands();
        ftp->abort();
    }

    if(ftpLoop && ftpLoop->isRunning())
    {
        ftpLoop->quit();
    }
}

void FTPDownload::finishedDownload()
{
    mutex.lock();
    _working = false;
    mutex.unlock();
}

void FTPDownload::process()
{
    if(!m_isChunked || m_isMasterChunk)
    {
        emit statusUpdateFile(id, _tableRow, tr("Wird geladen ..."), 1);
    }

    mutex.lock();
    _working = true;
    mutex.unlock();

    ftpLoop = new QEventLoop();
    ftp = new QFtp();

    connect(ftp, &QFtp::ftpResponse, this, [this](int code, const QString &text) {
        if(ftpDebug)
        {
            emit sendLogText(tr("[%1] Server-Antwort %2: %3").arg(dlfile).arg(code).arg(text.trimmed()));
        }
    });

    connect(ftp, SIGNAL(done(bool)), this, SLOT(isDone(bool)));
    connect(ftp, SIGNAL(dataTransferProgress(qint64,qint64)), this, SLOT(updateProgress(qint64, qint64)));
    connect(ftp, &QFtp::done, ftpLoop, &QEventLoop::quit);

    ftp->setConnectTimeout(ftpTimeout);
    ftp->setTransferTimeout(ftpTimeoutTransfer);

    QString fullLocalPath = QDir::toNativeSeparators(QDir::cleanPath(dlpath + "/" + dlfile));
    QDir().mkpath(QFileInfo(fullLocalPath).absolutePath());

    file = new ThrottledFile();
    file->setFileName(QDir::toNativeSeparators(QDir::cleanPath(dlpath + "/" + dlfile)));

    bool openSuccess = false;
    qint64 restartOffset = 0;   // REST offset for ftp->get()

    if(m_isChunked)
    {
        if(file->open(QIODevice::ReadWrite))
        {
            emit sendLogText(tr("[%1] Lade Chunk %2 bis %3").arg(QFileInfo(*file).fileName(), QString::number(m_chunkStart), QString::number(m_chunkEnd)));

            openSuccess = true;
            restartOffset = m_chunkStart;
            if(!file->seek(m_chunkStart))
            {
                emit statusUpdateFile(id, _tableRow, tr("Fehler: Seek fehlgeschlagen"), 3);
                emit finished();

                file->close();
                ftp->deleteLater();
                file->deleteLater();
                ftpLoop->deleteLater();
                ftp = nullptr;
                file = nullptr;
                ftpLoop = nullptr;

                mutex.lock();
                _working = false;
                mutex.unlock();
                return;
            }
        }
    }
    else
    {
        if(file->size() > 0)
        {
            if(file->open(QIODevice::Append) && file->isWritable())
            {
                openSuccess = true;
                m_startOffset = file->size();
                restartOffset = m_startOffset;
            }
        }
        else
        {
            if(file->open(QIODevice::WriteOnly) && file->isWritable())
            {
                openSuccess = true;
                m_startOffset = 0;
                restartOffset = 0;
            }
        }
    }

    if(openSuccess)
    {
        ftp->connectToHost(host, port.toInt());
        ftp->login(user, pass);
        ftp->rawCommand(QStringLiteral("OPTS UTF8 ON"));
        ftp->cd(dir);
        ftp->setTransferMode(QFtp::Passive);
        ftp->get(dlfile, file, QFtp::Binary, restartOffset);

        ftpLoop->exec();
    }

    if(!openSuccess)
    {
        emit statusUpdateFile(id, _tableRow, tr("Fehler: Datei kann nicht geöffnet werden"), 3);
        downloadFinished = true;
    }

    if(ftp)
    {
        ftp->blockSignals(true);
    }

    mutex.lock();
    bool userAborted = _abort;
    mutex.unlock();

    if(!downloadFinished)
    {
        if(userAborted)
        {
            emit statusUpdateFile(id, _tableRow, tr("User Abbruch!"), 9);
            downloadFinished = true;
        }
        else
        {
            isDone(true);
        }
    }

    if(ftp)
    {
        ftp->blockSignals(true);
        ftp->clearPendingCommands();
        ftp->abort();
        ftp->close();
        ftp->deleteLater();
        ftp = nullptr;
    }

    if(file)
    {
        if(file->isOpen())
        {
            file->flush();
            file->close();
        }
        delete file;
        file = nullptr;
    }

    if(ftpLoop)
    {
        ftpLoop->deleteLater();
        ftpLoop = nullptr;
    }

    mutex.lock();
    _working = false;
    mutex.unlock();

    emit finished();
}

void FTPDownload::isDone(bool)
{
    if(downloadFinished) return;
    downloadFinished = true;

    mutex.lock();
    bool userAborted = _abort;
    mutex.unlock();

    if(file && file->isOpen())
    {
        file->flush();
        file->close();
    }

    const QString fileNameForLog = file ? QFileInfo(*file).fileName() : dlfile;
    const bool chunkOk = m_isChunked && (m_chunkReachedEnd || !(ftp && ftp->error()));

    if(userAborted)
    {
        emit statusUpdateFile(id, _tableRow, tr("User Abbruch!"), 9);
    }
    else if(chunkOk)
    {
        emit sendLogText(tr("[%1] Chunk %2 bis %3 fertig geladen!").arg(fileNameForLog, QString::number(m_chunkStart), QString::number(m_chunkEnd)));
        emit chunkFinished(id, _tableRow, m_chunkIndex);
    }
    else if(ftp && ftp->error())
    {
        if(ftp->error() == QFtp::Timeout)
        {
            emit statusUpdateFile(id, _tableRow, tr("FTP Timeout!"), 2);

            if(!m_isChunked)
            {
                emit sendLogText(tr("[%1] FTP timeout!").arg(fileNameForLog));
            }
            else
            {
                emit sendLogText(tr("[%1] %2 bis %3 FTP timeout!").arg(fileNameForLog, QString::number(m_chunkStart), QString::number(m_chunkEnd)));
            }
        }
        else if(ftp->error() == QFtp::UnknownError)
        {
            emit statusUpdateFile(id, _tableRow, tr("Unbekannter Fehler: ") + ftp->errorString(), 3);
        }
        else if(ftp->error() == QFtp::HostNotFound)
        {
            emit statusUpdateFile(id, _tableRow, tr("Host nicht gefunden: ") + ftp->errorString(), 2);
        }
        else if(ftp->error() == QFtp::ConnectionRefused)
        {
            emit statusUpdateFile(id, _tableRow, tr("Verbindung verweigert: ") + ftp->errorString(), 2);
        }
        else if(ftp->error() == QFtp::NotConnected)
        {
            emit statusUpdateFile(id, _tableRow, tr("Nicht verbunden: ") + ftp->errorString(), 2);
        }
        else
        {
            emit statusUpdateFile(id, _tableRow, tr("FTP Fehler!"), 2);
        }
    }
    else if (!m_isChunked && m_totalSize > 0 && file && file->size() < m_totalSize)
    {
        emit sendLogText(tr("[%1] Download unvollständig (%2 / %3 Bytes)!")
                         .arg(fileNameForLog)
                         .arg(file->size())
                         .arg(m_totalSize));
        emit statusUpdateFile(id, _tableRow, tr("Unvollständig!"), 2);
    }
    else
    {
        emit statusUpdateFile(id, _tableRow, tr("Fertig!"), 10);
    }

    mutex.lock();
    _working = false;
    mutex.unlock();
}


void FTPDownload::updateProgress(qint64 read, qint64 total)
{
    mutex.lock();
    bool aborted = _abort;
    bool working = _working;
    mutex.unlock();

    if(!working || aborted || read <= 0) return;

    if(m_isChunked)
    {
        const qint64 chunkLen = (m_chunkEnd > m_chunkStart) ? (m_chunkEnd - m_chunkStart) : read;
        emit doChunkProgress(id, _tableRow, m_chunkIndex, qMin(read, chunkLen), m_totalSize);

        qint64 currentAbsPos = m_chunkStart + read;
        if(m_chunkEnd > 0 && currentAbsPos >= m_chunkEnd)
        {
            m_chunkReachedEnd = true;

            mutex.lock();
            _working = false;
            mutex.unlock();

            if(ftp)
            {
                ftp->clearPendingCommands();
                ftp->abort();
            }

            if(ftpLoop && ftpLoop->isRunning())
            {
                ftpLoop->quit();
            }
        }
    }
    else
    {
        const qint64 absRead = m_startOffset + read;
        const bool complete = (total > 0 && absRead >= total) || (m_totalSize > 0 && absRead >= m_totalSize);

        if(complete && !downloadFinished)
        {
            mutex.lock();
            bool finalAbortCheck = _abort;
            mutex.unlock();

            if(!finalAbortCheck)
            {
                emit doProgress(id, _tableRow, qMin(absRead, m_totalSize > 0 ? m_totalSize : absRead), m_totalSize > 0 ? m_totalSize : total, false, false);
                isDone(true);
                return;
            }
        }

        emit doProgress(id, _tableRow, absRead, m_totalSize > 0 ? m_totalSize : total, false, false);
    }

}





