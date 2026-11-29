#pragma once

#include <QString>
#include <QStringList>
#include <QImage>
#include <QByteArray>
#include <optional>
#include <utility>
#include <vector>

// "Play from here": the real engine is started at a camera of the path being edited, with the path as it is in the editor now (saved or not) but WITHOUT writing the user's file.
//
// How: the path json goes into a temporary mod, `<data dir>/relive_data/mods/_editor_play_<n>/levels/<level>/<path>/path.json`, and the engine is run with `-mod=` that and
// `-start=<level>,<path>,<camera>[,x,y]`. The engine looks in the mod first and then in the converted game data (ResourceManager::BuildSearchPaths), so the rest (camera pictures, animations)
// comes from where the path's own directory and the open mod have it: their files are linked into the temporary mod (copied if links cannot be made). The temporary mod is removed when the game
// exits. Nothing of the user's saved files, recovery copies or mods is changed, and no mod is installed.
//
// Qt-light and free of widgets so it can be tested.
class PlayFromHere final
{
public:
    struct Request final
    {
        QString mEngine;      // the engine binary
        QString mDataDir;     // the directory with relive_data in it: the engine's working directory
        bool mIsAo = false;
        QString mLevel;       // the engine's level name (the path's directory under levels/)
        int mPath = 0;
        QString mCamera;      // the camera's name (its number)
        std::optional<std::pair<int, int>> mPosition; // where Abe stands, in path coordinates
        QString mPathDirectory; // where the editor's path.json is: its other files (camera images) are linked in
        QString mModDirectory;  // the open mod's directory (empty if none): its files are linked in
        QString mPathJson;      // the path as the editor has it
        // The camera pictures (and the layers manifests) as the editor has them, by file name in the path's directory: written into the temporary mod where they differ from the file on disk or
        // there is none, so a picture changed or added and not saved is the one the game shows
        std::vector<std::pair<QString, QImage>> mImages;
        std::vector<std::pair<QString, QByteArray>> mTexts;
        // The level's level_info.json as the editor has it, when it has unsaved changes (empty: the file on disk is used): written into the temporary mod beside the path
        QByteArray mLevelInfoJson;
    };

    struct Prepared final
    {
        bool mOk = false;
        QString mError;
        QString mOverlayDirectory; // to remove when the game is done
        QStringList mArguments;
    };

    // Writes the temporary mod and works out the arguments. Does not start anything.
    static Prepared Prepare(const Request& request);

    // Removes a temporary mod (only one made here: by its name)
    static void RemoveOverlay(const QString& overlayDirectory);

    // Temporary mods older than a day (left by an editor that was killed)
    static void RemoveStaleOverlays(const QString& dataDir);

    // The engine binary: the setting if it is a file, else next to the editor (`relive`, `relive.exe`), else the build tree's place for it (`../../relive/relive`). Empty if none.
    static QString FindEngine(const QString& setting, const QString& editorDirectory);

    // The directory with relive_data in it: the setting, else the one the editor was given, else the open mod's (a mod is <data dir>/relive_data/mods/<name>), else the engine's own directory.
    static QString FindDataDir(const QString& setting, const QString& editorGiven, const QString& modDirectory, const QString& engine);

    static bool IsDataDir(const QString& directory);

    // The temporary mods' name prefix
    static QString OverlayPrefix();
};
