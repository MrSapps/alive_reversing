#include "LevelList.hpp"
#include "../../relive_lib/data_conversion/file_system.hpp"
#include <QDir>
#include <QFileInfo>
#include <algorithm>

void LevelList::SetRoots(const QString& dataRoot, const QString& modDirectory)
{
    if (mDataRoot != dataRoot || mModDirectory != modDirectory)
    {
        mDataRoot = dataRoot;
        mModDirectory = modDirectory;
        mValid = false;
    }
}

const std::vector<LevelRegistry::ListedLevel>& LevelList::Entries()
{
    // (read again when it is old: a level made by hand in the mod's folder)
    // (the folder's time and how many levels it has: a level made or removed shows up at once, even within the file system's time resolution)
    const QString modKey = mModDirectory.isEmpty() ? QString() : QFileInfo(mModDirectory + "/levels").lastModified().toString(Qt::ISODateWithMs) + QString::number(QDir(mModDirectory + "/levels").count());
    if (!mValid || !mAge.isValid() || mAge.elapsed() > 3000 || modKey != mModLevelsKey)
    {
        mModLevelsKey = modKey;
        std::vector<std::string> bases;
        if (!mDataRoot.isEmpty())
        {
            bases.push_back(mDataRoot.toStdString());
        }
        if (!mModDirectory.isEmpty())
        {
            bases.push_back(mModDirectory.toStdString());
        }
        mEntries = LevelRegistry::List(*mFs, bases);
        mValid = true;
        mAge.start();
    }
    return mEntries;
}

QStringList LevelList::Names()
{
    QStringList out;
    for (const auto& e : Entries())
    {
        out << QString::fromStdString(e.mName);
    }
    return out;
}

bool LevelList::Contains(const std::string& name)
{
    const auto& entries = Entries();
    return std::any_of(entries.begin(), entries.end(), [&](const LevelRegistry::ListedLevel& e) { return e.mName == name; });
}

bool LevelList::IsModLevel(const std::string& name)
{
    if (mModDirectory.isEmpty())
    {
        return false;
    }
    return QFileInfo::exists(mModDirectory + "/levels/" + QString::fromStdString(name) + "/level_info.json");
}
