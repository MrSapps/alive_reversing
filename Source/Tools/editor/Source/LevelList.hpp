#pragma once

#include <QDateTime>
#include <QElapsedTimer>
#include <QString>
#include <QStringList>
#include <memory>
#include <string>
#include <vector>
#include "../../relive_lib/LevelRegistry.hpp"

class FileSystem;

// The levels the editor offers in every level drop-down (a door's next level, a well's destination, a portal's exit, the game node's level cells): the original game's 28, then the levels of the game's
// data and of the open mod, as `LevelRegistry::List` finds them (a mod folder with a level_info.json is a level). The list belongs to the editor (the window), not to the registry of a running game: it
// never calls Scan, Declare or FromName. It is found again when something changes it (a level was added, renamed or deleted, a mod opened) and at most every few seconds otherwise, so a level made
// by hand in the mod's folder shows up too.
class LevelList final
{
public:
    explicit LevelList(std::shared_ptr<FileSystem> fs)
        : mFs(std::move(fs))
    {
    }

    // Where the levels are looked for: the data root of the game (relive_data/<game>) and the open mod's folder (either may be empty)
    void SetRoots(const QString& dataRoot, const QString& modDirectory);
    // The list is read again at the next ask
    void Invalidate()
    {
        mValid = false;
    }

    const std::vector<LevelRegistry::ListedLevel>& Entries();
    QStringList Names();
    bool Contains(const std::string& name);
    // Whether a level is one of the open mod's (a folder of the mod, not one of the originals)
    bool IsModLevel(const std::string& name);

private:
    std::shared_ptr<FileSystem> mFs;
    QString mDataRoot;
    QString mModDirectory;
    std::vector<LevelRegistry::ListedLevel> mEntries;
    bool mValid = false;
    QElapsedTimer mAge;
    QString mModLevelsKey; // when the mod's levels/ folder last changed and how many levels it has: a level made or removed shows up at once
};
