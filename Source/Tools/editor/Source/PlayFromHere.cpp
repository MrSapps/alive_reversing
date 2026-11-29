#include "PlayFromHere.hpp"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QCoreApplication>

QString PlayFromHere::OverlayPrefix()
{
    return QStringLiteral("_editor_play_");
}

bool PlayFromHere::IsDataDir(const QString& directory)
{
    return !directory.isEmpty() && QDir(directory).exists(QStringLiteral("relive_data"));
}

QString PlayFromHere::FindEngine(const QString& setting, const QString& editorDirectory)
{
    if (!setting.isEmpty() && QFileInfo(setting).isFile())
    {
        return setting;
    }
    const QStringList candidates = {
        QStringLiteral("%1/relive").arg(editorDirectory),
        QStringLiteral("%1/relive.exe").arg(editorDirectory),
        QStringLiteral("%1/../../relive/relive").arg(editorDirectory),
        QStringLiteral("%1/../../relive/relive.exe").arg(editorDirectory),
    };
    for (const QString& candidate : candidates)
    {
        if (QFileInfo(candidate).isFile())
        {
            return QDir::cleanPath(candidate);
        }
    }
    return QString();
}

QString PlayFromHere::FindDataDir(const QString& setting, const QString& editorGiven, const QString& modDirectory, const QString& engine)
{
    if (IsDataDir(setting))
    {
        return setting;
    }
    if (IsDataDir(editorGiven))
    {
        return editorGiven;
    }
    if (!modDirectory.isEmpty())
    {
        // <data dir>/relive_data/mods/<name>
        QDir dir(modDirectory);
        if (dir.cdUp() && dir.cdUp() && dir.cdUp() && IsDataDir(dir.absolutePath()))
        {
            return dir.absolutePath();
        }
    }
    if (!engine.isEmpty() && IsDataDir(QFileInfo(engine).absolutePath()))
    {
        return QFileInfo(engine).absolutePath();
    }
    return QString();
}

// Makes dst be src: a link, or a copy where links cannot be made
static bool LinkOrCopy(const QString& src, const QString& dst)
{
    if (QFile::link(src, dst))
    {
        return true;
    }
    if (QFileInfo(src).isDir())
    {
        QDir().mkpath(dst);
        const QDir srcDir(src);
        for (const QFileInfo& entry : srcDir.entryInfoList(QDir::NoDotAndDotDot | QDir::AllEntries))
        {
            if (!LinkOrCopy(entry.absoluteFilePath(), dst + QLatin1Char('/') + entry.fileName()))
            {
                return false;
            }
        }
        return true;
    }
    return QFile::copy(src, dst);
}

// Links the entries of src into dst, except those in `skip` (names), and leaving `keepOpen` (a name: a directory that gets real contents from the caller) to the caller too
static bool LinkEntries(const QString& src, const QString& dst, const QStringList& skip)
{
    QDir().mkpath(dst);
    const QDir srcDir(src);
    for (const QFileInfo& entry : srcDir.entryInfoList(QDir::NoDotAndDotDot | QDir::AllEntries))
    {
        if (skip.contains(entry.fileName()))
        {
            continue;
        }
        if (!LinkOrCopy(entry.absoluteFilePath(), dst + QLatin1Char('/') + entry.fileName()))
        {
            return false;
        }
    }
    return true;
}

PlayFromHere::Prepared PlayFromHere::Prepare(const Request& request)
{
    Prepared out;
    if (request.mEngine.isEmpty() || !QFileInfo(request.mEngine).isFile())
    {
        out.mError = QObject::tr("The game (relive) was not found. Set its location in Options > Play from here settings.");
        return out;
    }
    if (!IsDataDir(request.mDataDir))
    {
        out.mError = QObject::tr("The game data directory was not found (the directory that has relive_data in it). Set it in Options > Play from here settings.");
        return out;
    }
    if (request.mLevel.isEmpty())
    {
        out.mError = QObject::tr("The level of this path is not known: it is read from the path's place, .../levels/<level>/<number>/path.json. Save the path there first.");
        return out;
    }
    if (request.mCamera.isEmpty())
    {
        out.mError = QObject::tr("This camera has no picture, so the game cannot start there.");
        return out;
    }

    const QString modsDir = request.mDataDir + QStringLiteral("/relive_data/mods");
    QDir().mkpath(modsDir);
    RemoveStaleOverlays(request.mDataDir);
    const QString name = OverlayPrefix() + QString::number(QCoreApplication::applicationPid()) + QLatin1Char('_') + QString::number(QDateTime::currentMSecsSinceEpoch());
    const QString overlay = modsDir + QLatin1Char('/') + name;
    if (!QDir().mkpath(overlay))
    {
        out.mError = QObject::tr("Could not create %1").arg(overlay);
        return out;
    }
    out.mOverlayDirectory = overlay;

    const QString pathRel = QStringLiteral("levels/%1/%2").arg(request.mLevel).arg(request.mPath);
    bool ok = true;
    // The open mod's files (its modinfo says which game it is for; ours is made below if there is no mod)
    if (!request.mModDirectory.isEmpty() && QFileInfo(request.mModDirectory).isDir())
    {
        ok = ok && LinkEntries(request.mModDirectory, overlay, {QStringLiteral("levels"), QStringLiteral("modinfo.json")});
        const QString modLevels = request.mModDirectory + QStringLiteral("/levels");
        if (QFileInfo(modLevels).isDir())
        {
            ok = ok && LinkEntries(modLevels, overlay + QStringLiteral("/levels"), {request.mLevel});
            const QString modLevel = modLevels + QLatin1Char('/') + request.mLevel;
            if (QFileInfo(modLevel).isDir())
            {
                ok = ok && LinkEntries(modLevel, overlay + QStringLiteral("/levels/") + request.mLevel, {QString::number(request.mPath)});
            }
        }
    }
    // The path's own directory: its camera pictures and the rest, but not the path file (the editor's version is written below)
    if (!request.mPathDirectory.isEmpty() && QFileInfo(request.mPathDirectory).isDir())
    {
        ok = ok && LinkEntries(request.mPathDirectory, overlay + QLatin1Char('/') + pathRel, {QStringLiteral("path.json")});
    }
    QDir().mkpath(overlay + QLatin1Char('/') + pathRel);
    for (const auto& [fileName, image] : request.mImages)
    {
        const QString onDisk = request.mPathDirectory + QLatin1Char('/') + fileName;
        if (!image.isNull() && !(QFileInfo(onDisk).isFile() && QImage(onDisk).convertToFormat(QImage::Format_ARGB32) == image.convertToFormat(QImage::Format_ARGB32)))
        {
            const QString target = overlay + QLatin1Char('/') + pathRel + QLatin1Char('/') + fileName;
            QFile::remove(target); // a link to the file the user has, not to be written through
            ok = ok && image.save(target, "PNG");
        }
    }
    for (const auto& [fileName, text] : request.mTexts)
    {
        const QString target = overlay + QLatin1Char('/') + pathRel + QLatin1Char('/') + fileName;
        QFile::remove(target);
        QSaveFile file(target);
        ok = ok && file.open(QIODevice::WriteOnly) && file.write(text) >= 0 && file.commit();
    }
    if (!request.mLevelInfoJson.isEmpty())
    {
        const QString target = overlay + QStringLiteral("/levels/") + request.mLevel + QStringLiteral("/level_info.json");
        QFile::remove(target); // a link to the user's file, not to be written through
        QSaveFile levelFile(target);
        ok = ok && levelFile.open(QIODevice::WriteOnly) && levelFile.write(request.mLevelInfoJson) >= 0 && levelFile.commit();
    }
    {
        QSaveFile pathFile(overlay + QLatin1Char('/') + pathRel + QStringLiteral("/path.json"));
        ok = ok && pathFile.open(QIODevice::WriteOnly) && pathFile.write(request.mPathJson.toUtf8()) >= 0 && pathFile.commit();
    }
    {
        QSaveFile info(overlay + QStringLiteral("/modinfo.json"));
        const QString json = QStringLiteral("{\"author\":\"editor\",\"name\":\"%1\",\"target_game\":\"%2\"}").arg(name, request.mIsAo ? QStringLiteral("AO") : QStringLiteral("AE"));
        ok = ok && info.open(QIODevice::WriteOnly) && info.write(json.toUtf8()) >= 0 && info.commit();
    }
    if (!ok)
    {
        RemoveOverlay(overlay);
        out.mOverlayDirectory.clear();
        out.mError = QObject::tr("Could not set up the temporary mod in %1").arg(overlay);
        return out;
    }

    QString start = QStringLiteral("-start=%1,%2,%3").arg(request.mLevel).arg(request.mPath).arg(request.mCamera);
    if (request.mPosition)
    {
        start += QStringLiteral(",%1,%2").arg(request.mPosition->first).arg(request.mPosition->second);
    }
    out.mArguments = QStringList() << (request.mIsAo ? QStringLiteral("-AO") : QStringLiteral("-AE")) << (QStringLiteral("-mod=") + name) << start;
    out.mOk = true;
    return out;
}

// Removes a directory without ever following a link out of it (what the user's files are linked in as)
static void RemoveTree(const QString& directory)
{
    const QDir dir(directory);
    for (const QFileInfo& entry : dir.entryInfoList(QDir::NoDotAndDotDot | QDir::AllEntries | QDir::Hidden | QDir::System))
    {
        if (entry.isSymLink() || !entry.isDir())
        {
            QFile::remove(entry.absoluteFilePath());
        }
        else
        {
            RemoveTree(entry.absoluteFilePath());
        }
    }
    QDir().rmdir(directory);
}

void PlayFromHere::RemoveOverlay(const QString& overlayDirectory)
{
    // Only what this made: a directory under mods/ with the prefix (links are removed, not followed)
    const QFileInfo info(overlayDirectory);
    if (info.fileName().startsWith(OverlayPrefix()) && info.dir().dirName() == QLatin1String("mods"))
    {
        RemoveTree(overlayDirectory);
    }
}

void PlayFromHere::RemoveStaleOverlays(const QString& dataDir)
{
    const QDir mods(dataDir + QStringLiteral("/relive_data/mods"));
    const QDateTime limit = QDateTime::currentDateTime().addDays(-1);
    for (const QFileInfo& entry : mods.entryInfoList({OverlayPrefix() + QLatin1Char('*')}, QDir::Dirs | QDir::NoDotAndDotDot))
    {
        if (entry.lastModified() < limit)
        {
            RemoveOverlay(entry.absoluteFilePath());
        }
    }
}
