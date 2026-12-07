#include "RecoveryStore.hpp"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QUuid>
#include <algorithm>
#include <cerrno>
#include <filesystem>
#include <nlohmann/json.hpp>

#ifdef _WIN32
#include <windows.h>
#else
#include <csignal>
#include <unistd.h>
#endif

QString RecoveryStore::DefaultRoot()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/recovery";
}

QString RecoveryStore::NewDocumentId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QString RecoveryStore::DocumentDirectory(const QString& documentId) const
{
    return mRoot + "/" + documentId;
}

QString RecoveryStore::ImagesDirectory(const QString& documentId) const
{
    return DocumentDirectory(documentId) + "/images";
}

bool RecoveryStore::WriteTemporary(const QString& path, const std::string& data)
{
    QFile file(path + ".tmp");
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
    {
        return false;
    }
    if (file.write(data.data(), static_cast<qint64>(data.size())) != static_cast<qint64>(data.size()))
    {
        return false;
    }
    // Out of the process's buffers and into the file before it is renamed over a good copy.
    file.flush();
    file.close();
    return true;
}

bool RecoveryStore::CommitTemporary(const QString& path)
{
    // rename() replaces the target in one step (POSIX rename, MoveFileEx on Windows).
    std::error_code ec;
    std::filesystem::rename(std::filesystem::path((path + ".tmp").toStdU16String()), std::filesystem::path(path.toStdU16String()), ec);
    return !ec;
}

bool RecoveryStore::WriteFileAtomically(const QString& path, const std::string& data)
{
    return WriteTemporary(path, data) && CommitTemporary(path);
}

bool RecoveryStore::WriteDocument(const RecoveryInfo& info, const std::string& modelJson) const
{
    const QString dir = DocumentDirectory(info.mDocumentId);
    if (!QDir().mkpath(dir))
    {
        return false;
    }

    // The model first: an info file whose model is not there is never written.
    if (!WriteFileAtomically(dir + "/model.json", modelJson))
    {
        return false;
    }

    nlohmann::json layers = nlohmann::json::array();
    for (const auto& [x, y] : info.mLayerCells)
    {
        layers.push_back({x, y});
    }
    nlohmann::json j = {
        {"original_path", info.mOriginalPath.toStdString()},
        {"never_saved", info.mNeverSaved},
        {"name", info.mName.toStdString()},
        {"game", info.mGame.toStdString()},
        {"kind", info.mKind.toStdString()},
        {"time_ms", info.mTimeMs},
        {"pid", info.mPid},
        {"start_token", info.mStartToken.toStdString()},
        {"layer_cells", layers},
    };
    return WriteFileAtomically(dir + "/info.json", j.dump(4));
}

bool RecoveryStore::ReadModelJson(const QString& documentId, std::string& out) const
{
    QFile file(DocumentDirectory(documentId) + "/model.json");
    if (!file.open(QIODevice::ReadOnly))
    {
        return false;
    }
    const QByteArray bytes = file.readAll();
    out.assign(bytes.constData(), static_cast<size_t>(bytes.size()));
    return true;
}

void RecoveryStore::RemoveDocument(const QString& documentId) const
{
    if (!documentId.isEmpty())
    {
        QDir(DocumentDirectory(documentId)).removeRecursively();
    }
}

bool RecoveryStore::ReadInfo(const QString& documentId, RecoveryInfo& out) const
{
    QFile file(DocumentDirectory(documentId) + "/info.json");
    if (!file.open(QIODevice::ReadOnly))
    {
        return false;
    }
    const QByteArray bytes = file.readAll();
    const nlohmann::json j = nlohmann::json::parse(bytes.constData(), bytes.constData() + bytes.size(), nullptr, false);
    if (j.is_discarded() || !j.is_object())
    {
        return false;
    }

    out = RecoveryInfo();
    out.mDocumentId = documentId;
    out.mOriginalPath = QString::fromStdString(j.value("original_path", std::string()));
    out.mNeverSaved = j.value("never_saved", false);
    out.mName = QString::fromStdString(j.value("name", std::string()));
    out.mGame = QString::fromStdString(j.value("game", std::string()));
    out.mKind = QString::fromStdString(j.value("kind", std::string("path")));
    out.mTimeMs = j.value("time_ms", static_cast<qint64>(0));
    out.mPid = j.value("pid", static_cast<qint64>(0));
    out.mStartToken = QString::fromStdString(j.value("start_token", std::string()));
    if (j.contains("layer_cells") && j.at("layer_cells").is_array())
    {
        for (const auto& cell : j.at("layer_cells"))
        {
            if (cell.is_array() && cell.size() == 2)
            {
                out.mLayerCells.emplace_back(cell.at(0).get<int>(), cell.at(1).get<int>());
            }
        }
    }
    return true;
}

std::vector<RecoveryInfo> RecoveryStore::FindAll() const
{
    std::vector<RecoveryInfo> all;
    const QDir root(mRoot);
    for (const QString& name : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
    {
        RecoveryInfo info;
        // A copy needs both files; a directory without them (a crash before the first write) is not one.
        if (ReadInfo(name, info) && QFile::exists(DocumentDirectory(name) + "/model.json"))
        {
            all.push_back(info);
        }
    }
    return all;
}

std::vector<RecoveryInfo> RecoveryStore::FindStale() const
{
    std::vector<RecoveryInfo> stale;
    for (const RecoveryInfo& info : FindAll())
    {
        if (!IsLive(info.mPid, info.mStartToken))
        {
            stale.push_back(info);
        }
    }
    std::sort(stale.begin(), stale.end(), [](const RecoveryInfo& a, const RecoveryInfo& b)
        {
            return a.mTimeMs < b.mTimeMs;
        });
    return stale;
}

qint64 RecoveryStore::OwnPid()
{
    return QCoreApplication::applicationPid();
}

QString RecoveryStore::StartTokenOf(qint64 pid)
{
#ifdef _WIN32
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(pid));
    if (!process)
    {
        return QString();
    }
    FILETIME creation, exitTime, kernel, user;
    QString token;
    if (GetProcessTimes(process, &creation, &exitTime, &kernel, &user))
    {
        token = QString::number((static_cast<quint64>(creation.dwHighDateTime) << 32) | creation.dwLowDateTime);
    }
    CloseHandle(process);
    return token;
#else
    // The start time of the process, in clock ticks since boot: field 22 of /proc/<pid>/stat, which
    // is the 20th after the ")" that ends the command name (that can contain spaces and brackets).
    QFile file(QString("/proc/%1/stat").arg(pid));
    if (!file.open(QIODevice::ReadOnly))
    {
        return QString();
    }
    const QString line = QString::fromLatin1(file.readAll());
    const int end = line.lastIndexOf(')');
    if (end < 0)
    {
        return QString();
    }
    const QStringList fields = line.mid(end + 2).split(' ');
    return fields.size() > 19 ? fields.at(19) : QString();
#endif
}

bool RecoveryStore::IsLive(qint64 pid, const QString& startToken)
{
    if (pid <= 0)
    {
        return false;
    }
#ifdef _WIN32
    const QString current = StartTokenOf(pid);
    return !current.isEmpty() && (startToken.isEmpty() || current == startToken);
#else
    // No such process (or one we cannot even look at, which on Linux means it is gone).
    if (kill(static_cast<pid_t>(pid), 0) != 0 && errno != EPERM)
    {
        return false;
    }
    const QString current = StartTokenOf(pid);
    if (current.isEmpty())
    {
        // Cannot tell (no /proc): the process exists, so treat it as live.
        return true;
    }
    // Same id but another start time: the id was reused by an unrelated process.
    return startToken.isEmpty() || current == startToken;
#endif
}
