#include "LevelList.hpp"
#include "../../relive_lib/data_conversion/file_system.hpp"
#include <QDir>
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
    if (!mValid || !mAge.isValid() || mAge.elapsed() > 3000)
    {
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
