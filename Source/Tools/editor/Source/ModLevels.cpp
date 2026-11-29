#include "ModLevels.hpp"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <nlohmann/json.hpp>

bool ModLevels::IsValidName(const QString& name)
{
    static const QRegularExpression valid("^[A-Za-z0-9_]+$");
    return valid.match(name).hasMatch() && name != QLatin1String("none");
}

bool ModLevels::Create(const QString& modDirectory, const QString& name, const QString& copyInfoFile, QString* error)
{
    const auto fail = [&](const QString& why)
    {
        if (error)
        {
            *error = why;
        }
        return false;
    };
    if (!IsValidName(name))
    {
        return fail(QStringLiteral("A level name is letters, digits and _"));
    }
    const QString folder = modDirectory + "/levels/" + name;
    if (QDir(folder).exists())
    {
        return fail(QStringLiteral("The mod has a level of that name"));
    }
    nlohmann::json info = nlohmann::json::object();
    if (!copyInfoFile.isEmpty())
    {
        QFile f(copyInfoFile);
        info = nlohmann::json();
        if (f.open(QIODevice::ReadOnly))
        {
            info = nlohmann::json::parse(f.readAll().toStdString(), nullptr, false);
        }
        if (!info.is_object())
        {
            return fail(QStringLiteral("The level to copy has no readable level_info.json"));
        }
        // a copy of its values: the new level has no paths yet, and its files are its own
        info["paths"] = nlohmann::json::array();
        info.erase("files_in");
    }
    else
    {
        info = {{"paths", nlohmann::json::array()}, {"reverb", 0}, {"background_music", -1}, {"mudokons", {{"total", 0}, {"good_ending", 0}, {"bad_ending", 0}, {"in_level", 0}}}};
    }
    // Made beside it and renamed into place: a failure leaves nothing behind
    const QString temp = modDirectory + "/levels/." + name + ".new";
    QDir(temp).removeRecursively();
    if (!QDir().mkpath(temp))
    {
        return fail(QStringLiteral("The folder could not be made"));
    }
    QFile out(temp + "/level_info.json");
    const std::string text = info.dump(4);
    if (!out.open(QIODevice::WriteOnly) || out.write(text.data(), static_cast<qint64>(text.size())) != static_cast<qint64>(text.size()))
    {
        QDir(temp).removeRecursively();
        return fail(QStringLiteral("level_info.json could not be written"));
    }
    out.close();
    if (!QDir().rename(temp, folder))
    {
        QDir(temp).removeRecursively();
        return fail(QStringLiteral("The folder could not be put in place"));
    }
    return true;
}

static bool IsLevelKey(const std::string& key)
{
    std::string lower = key;
    for (char& c : lower)
    {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return lower.find("level") != std::string::npos || lower == "from";
}

template <typename Fn>
static void ForEachLevelString(nlohmann::json& j, bool underLevelKey, Fn&& fn)
{
    if (j.is_object())
    {
        for (auto it = j.begin(); it != j.end(); ++it)
        {
            ForEachLevelString(it.value(), IsLevelKey(it.key()), fn);
        }
    }
    else if (j.is_array())
    {
        for (auto& v : j)
        {
            ForEachLevelString(v, underLevelKey, fn);
        }
    }
    else if (j.is_string() && underLevelKey)
    {
        fn(j);
    }
}

int ModLevels::CountLevel(const nlohmann::json& json, const std::string& level)
{
    int n = 0;
    nlohmann::json copy = json;
    ForEachLevelString(copy, false, [&](nlohmann::json& s)
        {
            n += s.get<std::string>() == level ? 1 : 0;
        });
    return n;
}

int ModLevels::RewriteLevel(nlohmann::json& json, const std::string& from, const std::string& to)
{
    int n = 0;
    ForEachLevelString(json, false, [&](nlohmann::json& s)
        {
            if (s.get<std::string>() == from)
            {
                s = to;
                ++n;
            }
        });
    return n;
}

QStringList ModLevels::PathFiles(const QString& modDirectory)
{
    QStringList files;
    const QDir levels(modDirectory + "/levels");
    for (const QString& level : levels.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name))
    {
        if (level.startsWith('.') || !QFileInfo::exists(levels.filePath(level) + "/level_info.json"))
        {
            continue;
        }
        const QDir levelDir(levels.filePath(level));
        for (const QString& path : levelDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name))
        {
            const QString file = levelDir.filePath(path) + "/path.json";
            if (QFileInfo::exists(file))
            {
                files << file;
            }
        }
    }
    return files;
}

std::vector<ModLevels::FileUse> ModLevels::UsesOnDisk(const QString& modDirectory, const std::string& level)
{
    std::vector<FileUse> out;
    QStringList files = PathFiles(modDirectory);
    files << modDirectory + "/game_config.json";
    const QByteArray needle = "\"" + QByteArray::fromStdString(level) + "\"";
    for (const QString& file : files)
    {
        QFile f(file);
        if (!f.open(QIODevice::ReadOnly))
        {
            continue;
        }
        const QByteArray data = f.readAll();
        if (!data.contains(needle))
        {
            continue; // (the cheap test first: most files never mention it)
        }
        const nlohmann::json j = nlohmann::json::parse(data.toStdString(), nullptr, false);
        const int n = j.is_discarded() ? 0 : CountLevel(j, level);
        if (n > 0)
        {
            out.push_back({file, n});
        }
    }
    return out;
}

bool ModLevels::MoveToDeleted(const QString& modDirectory, const QString& name, QString* movedTo, QString* error)
{
    const auto fail = [&](const QString& why)
    {
        if (error)
        {
            *error = why;
        }
        return false;
    };
    if (!IsValidName(name) || !QDir(modDirectory + "/levels/" + name).exists())
    {
        return fail(QStringLiteral("The mod has no such level"));
    }
    QDir().mkpath(modDirectory + "/deleted_levels");
    QString target = modDirectory + "/deleted_levels/" + name;
    for (int n = 2; QDir(target).exists(); ++n)
    {
        target = modDirectory + "/deleted_levels/" + name + "_" + QString::number(n);
    }
    if (!QDir().rename(modDirectory + "/levels/" + name, target))
    {
        return fail(QStringLiteral("The folder could not be moved"));
    }
    if (movedTo)
    {
        *movedTo = target;
    }
    return true;
}
