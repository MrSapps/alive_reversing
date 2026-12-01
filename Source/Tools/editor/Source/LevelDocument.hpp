#pragma once

#include <QObject>
#include <QString>
#include <QTimer>
#include <QUndoStack>
#include <functional>
#include <memory>
#include "LevelProperties.hpp"
#include "PropertyChange.hpp"
#include "RecoveryManager.hpp"

// A level's own values (its level_info.json) as a document of their own, separate from every path tab: its own values, its own undo stack (the Undo and Redo of the window act on it while the
// level is what is selected), its own dirty state, its own save and recovery copy. The editor makes one for each level of the open mod that is selected in the mod tree or has a path open; paths of
// the level show its values (Model::SetLevelFacts) and follow it as it changes.
class LevelDocument final : public QObject
{
    Q_OBJECT
public:
    // `fileName`: the level_info.json. `readOnlyReason`: empty if the values may be edited, else why not (shown as the tooltip of the rows).
    LevelDocument(QString fileName, QString levelName, std::string readOnlyReason, std::shared_ptr<RecoveryManager> recovery, const QString& recoveryId = QString());
    ~LevelDocument() override;

    // The game's own level_info.json of the level (empty: the game has no such level). A mod's level_info.json REPLACES the game's whole (the engine does not merge the two), so while the mod has no file
    // of its own the document shows the game's values and the first save writes the mod's own FULL copy of the game's file with the edit in it: nothing the game's file has (music, sound, the other tints,
    // the recolours) is lost. Set before anything is read; the constructor argument is the mod's file.
    void SetGameFile(const QString& gameFile);
    const QString& GameFile() const
    {
        return mGameFile;
    }
    // The mod has a level_info.json of its own (else the values are the game's)
    bool FileIsOwn() const;
    // The one lookup of where a level's values are read from: the mod's own file if it has one, else the game's (empty if neither exists). The Level tab and the path tabs both use it.
    static QString EffectiveFile(const QString& modFile, const QString& gameFile);
    // Back to the game's file: the mod's own file is deleted (the document must be saved first: nothing is lost that is not in the file). False if there is no game file or the file could not be removed.
    bool RemoveOverride();

    const QString& FileName() const
    {
        return mFileName;
    }
    const QString& LevelName() const
    {
        return mLevelName;
    }
    const LevelProperties& Properties() const
    {
        return mProperties;
    }
    LevelProperties& MutableProperties()
    {
        return mProperties;
    }
    // Empty if the values may be edited: else why not (the reason it was made with, or the file cannot be written)
    std::string ReadOnlyReason() const;
    QUndoStack& Undo()
    {
        return mUndo;
    }
    bool IsClean() const
    {
        return mUndo.isClean() && !mStartsModified;
    }
    const QString& RecoveryDocumentId() const
    {
        return mRecoveryId;
    }

    // One undo step that changes the values. `write` changes them (through a pointer into MutableProperties()), `describe` says what changed for the history text. Nothing is recorded if they
    // end up as they were. Edits with the same non-zero mergeKey made within a second merge. False if the level is read only.
    bool Edit(const std::function<void()>& write, const std::function<PropertyChange()>& describe, std::uintptr_t mergeKey = 0);

    // Writes the values into the level_info.json (every other key of it kept, as it is now on disk), by a temporary file and a rename; the recovery copy goes. False if it could not.
    bool Save();
    // The file's text with the values as they are now (what Save writes; also what Play from here puts in its temporary mod)
    std::string TextToSave() const;

    // The values of a recovery copy replace the document's: it starts out modified
    // Reads the file again if the document has no unsaved changes (the file may have been changed by a new path being recorded in it, or by hand)
    void ReloadIfClean();

    void ApplyRecovered(const std::string& jsonText);

    void ScheduleAutosave();
    void WriteRecoveryCopy();

signals:
    // The values changed (an edit, an undo, a redo, a recovery) or the document was saved
    void Changed();

private:
    friend class LevelEditCommand;
    void SetValues(const LevelProperties& values);

    QString mFileName;
    QString mGameFile;
    QString mLevelName;
    std::string mReadOnlyReason;
    LevelProperties mProperties;
    QUndoStack mUndo;
    bool mStartsModified = false;
    std::shared_ptr<RecoveryManager> mRecovery;
    QString mRecoveryId;
    QTimer mAutosaveTimer;
};
