#include "SpriteLoader.hpp"
#include <algorithm>
#include "../../relive_lib/data_conversion/file_system.hpp"
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

SpriteLoader::SpriteLoader(QStringList roots)
    : mRoots(std::move(roots))
{
}

const SpriteFrame& SpriteLoader::Get(const QString& group, const QString& animName, int frameIndex)
{
    const QString key = group + QLatin1Char('/') + animName + (frameIndex > 0 ? QStringLiteral("#%1").arg(frameIndex) : QString());
    auto it = mCache.find(key);
    if (it == mCache.end())
    {
        ++mLoadAttempts;
        SpriteFrame frame = Load(group, animName, frameIndex);
        if (!frame.mOk)
        {
            // Once per animation: the cache keeps the failure, so this is the only place it is logged.
            qWarning().noquote() << "editor sprites:" << frame.mError;
        }
        it = mCache.emplace(key, std::move(frame)).first;
    }
    return it->second;
}

const QImage& SpriteLoader::Sheet(const QString& name)
{
    auto it = mSheets.find(name);
    if (it == mSheets.end())
    {
        QImage image;
        for (const QString& root : mRoots)
        {
            const QString file = root + QLatin1Char('/') + name + QStringLiteral(".png");
            if (QFileInfo::exists(file))
            {
                image = QImage(file).convertToFormat(QImage::Format_ARGB32_Premultiplied);
                break;
            }
        }
        if (image.isNull())
        {
            qWarning().noquote() << "editor sprites: cannot find" << name + QStringLiteral(".png") << "in" << mRoots;
        }
        it = mSheets.emplace(name, std::move(image)).first;
    }
    return it->second;
}

bool SpriteLoader::ColourEffect(const QString& file, float (&matrix)[3][4])
{
    auto it = mEffects.find(file);
    if (it == mEffects.end())
    {
        std::vector<float> values;
        for (const QString& root : mRoots)
        {
            QFile f(root + QLatin1Char('/') + file);
            if (f.exists() && f.open(QIODevice::ReadOnly))
            {
                const QByteArray bytes = f.readAll();
                if (static_cast<size_t>(bytes.size()) == sizeof(matrix))
                {
                    values.resize(12);
                    memcpy(values.data(), bytes.constData(), sizeof(matrix));
                }
                break;
            }
        }
        it = mEffects.emplace(file, std::move(values)).first;
    }
    if (it->second.empty())
    {
        return false;
    }
    memcpy(matrix, it->second.data(), sizeof(matrix));
    return true;
}

QStringList SpriteLoader::ColourEffectFiles() const
{
    QStringList out;
    for (const QString& root : mRoots)
    {
        for (const QString& name : QDir(root).entryList({QStringLiteral("*.pal")}, QDir::Files, QDir::Name))
        {
            if (!out.contains(name))
            {
                out << name;
            }
        }
    }
    return out;
}

SpriteFrame SpriteLoader::Load(const QString& group, const QString& animName, int frameIndex) const
{
    SpriteFrame frame;
    const QString relative = QStringLiteral("animations/") + group + QLatin1Char('/') + animName;

    // The first root with the animation's json wins, and its png is read from the same root.
    QString base;
    for (const QString& root : mRoots)
    {
        if (QFileInfo::exists(root + QLatin1Char('/') + relative + QStringLiteral(".json")))
        {
            base = root + QLatin1Char('/') + relative;
            break;
        }
    }
    if (base.isEmpty())
    {
        frame.mError = mRoots.isEmpty() ? QObject::tr("Cannot show animation \"%1\": no converted game data was found (start the editor with --game-data-dir=<folder that has relive_data in it>).").arg(relative)
                                        : QObject::tr("Cannot show animation \"%1\": not found under %2.").arg(relative, mRoots.join(QStringLiteral(", ")));
        return frame;
    }

    QFile jsonFile(base + QStringLiteral(".json"));
    if (!jsonFile.open(QIODevice::ReadOnly))
    {
        frame.mError = QObject::tr("Cannot show animation \"%1\": cannot read %2.").arg(relative, jsonFile.fileName());
        return frame;
    }
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonFile.readAll(), &parseError);
    const QJsonArray frames = doc.object().value(QStringLiteral("frames")).toArray();
    if (doc.isNull() || frames.isEmpty() || !frames.at(0).isObject())
    {
        frame.mError = QObject::tr("Cannot show animation \"%1\": %2 has no frames.").arg(relative, jsonFile.fileName());
        return frame;
    }

    const QJsonObject first = frames.at(std::min(std::max(frameIndex, 0), static_cast<int>(frames.size()) - 1)).toObject();
    const int sheetX = first.value(QStringLiteral("sprite_sheet_x")).toInt();
    const int sheetY = first.value(QStringLiteral("sprite_sheet_y")).toInt();
    const int spriteW = first.value(QStringLiteral("sprite_width")).toInt();
    const int spriteH = first.value(QStringLiteral("sprite_height")).toInt();

    QImage sheet(base + QStringLiteral(".png"));
    if (sheet.isNull())
    {
        frame.mError = QObject::tr("Cannot show animation \"%1\": cannot read %2.").arg(relative, base + QStringLiteral(".png"));
        return frame;
    }
    if (spriteW <= 0 || spriteH <= 0 || sheetX < 0 || sheetY < 0 || sheetX + spriteW > sheet.width() || sheetY + spriteH > sheet.height())
    {
        frame.mError = QObject::tr("Cannot show animation \"%1\": its first frame is outside its picture.").arg(relative);
        return frame;
    }

    frame.mImage = sheet.copy(sheetX, sheetY, spriteW, spriteH).convertToFormat(QImage::Format_ARGB32_Premultiplied);
    {
        const QImage mask(base + QStringLiteral("_mask.png"));
        if (!mask.isNull() && mask.size() == sheet.size())
        {
            frame.mMask = mask.copy(sheetX, sheetY, spriteW, spriteH).convertToFormat(QImage::Format_RGBA8888);
        }
    }
    frame.mBoundMinX = first.value(QStringLiteral("bound_min")).toObject().value(QStringLiteral("x")).toInt();
    frame.mBoundMinY = first.value(QStringLiteral("bound_min")).toObject().value(QStringLiteral("y")).toInt();
    frame.mBoundMaxX = first.value(QStringLiteral("bound_max")).toObject().value(QStringLiteral("x")).toInt();
    frame.mBoundMaxY = first.value(QStringLiteral("bound_max")).toObject().value(QStringLiteral("y")).toInt();
    frame.mXOffset = first.value(QStringLiteral("x_offset")).toInt();
    frame.mYOffset = first.value(QStringLiteral("y_offset")).toInt();
    frame.mWidth = first.value(QStringLiteral("width")).toInt(spriteW);
    frame.mHeight = first.value(QStringLiteral("height")).toInt(spriteH);
    frame.mOk = true;
    return frame;
}

QStringList SpriteDataLocator::FindRoots(bool isAe, const QString& modDir, const QString& dataDir)
{
    QStringList roots;
    if (!modDir.isEmpty() && QDir(modDir).exists())
    {
        roots << QDir(modDir).absolutePath();
    }

    QString reliveData;
    auto tryDir = [&](const QString& dir)
    {
        if (reliveData.isEmpty() && !dir.isEmpty() && QDir(dir + QStringLiteral("/relive_data")).exists())
        {
            reliveData = QDir(dir + QStringLiteral("/relive_data")).absolutePath();
        }
    };
    tryDir(dataDir);
    if (!modDir.isEmpty())
    {
        // <dir>/relive_data/mods/<name>
        QDir up(modDir);
        if (up.cdUp() && up.dirName() == QStringLiteral("mods") && up.cdUp() && up.dirName() == QStringLiteral("relive_data") && up.cdUp())
        {
            tryDir(up.absolutePath());
        }
    }
    tryDir(QDir::currentPath());

    if (!reliveData.isEmpty())
    {
        for (const char* game : {isAe ? "ae" : "ao", isAe ? "ao" : "ae"})
        {
            const QString dir = reliveData + QLatin1Char('/') + QLatin1String(game);
            if (QDir(dir).exists())
            {
                roots << dir;
            }
        }
    }
    return roots;
}

static std::vector<std::string> RootPaths(SpriteLoader& loader)
{
    std::vector<std::string> paths;
    for (const QString& root : loader.Roots())
    {
        paths.push_back(root.toStdString());
    }
    return paths;
}

ThemeFacts SpriteContext::ThemeFactsFor(GameType game, ThemedType type, const std::string& theme)
{
    return Themes::ReadFacts(*mFs, RootPaths(LoaderFor(game)), type, theme);
}

std::vector<std::string> SpriteContext::ThemeNames(GameType game, ThemedType type)
{
    return Themes::List(*mFs, RootPaths(LoaderFor(game)), type);
}

qint64 SpriteLoader::MemoryBytes() const
{
    qint64 bytes = 0;
    for (const auto& [key, frame] : mCache)
    {
        bytes += frame.mImage.sizeInBytes();
    }
    for (const auto& [key, image] : mSheets)
    {
        bytes += image.sizeInBytes();
    }
    return bytes;
}
