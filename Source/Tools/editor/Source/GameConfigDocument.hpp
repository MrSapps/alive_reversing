#pragma once

#include <QObject>
#include <QString>
#include <QTimer>
#include <QUndoStack>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "RecoveryManager.hpp"
#include "nlohmann/json.hpp"

// The story of a mod's game as a document of its own (its game_config.json, DATA_DRIVEN.md section 13): the global switch names, the story rules, where the game starts, which levels are its menu and
// credits, the menus' lists. Like a level's document it has its own undo stack, dirty state, save and recovery copy; it is not part of any path tab. The file is kept as JSON (what the engine reads, every
// key the editor has no table for kept as it is), and every edit is one undo step that swaps the whole text: the file is small.
//
// A mod with no game_config.json gets the game's (the base data's file, else an empty one) as the starting point; the first save writes the mod's own file, which then REPLACES the game's lists in the
// engine (a mod's own game_config.json is the first search path that has one).
class GameConfigDocument final : public QObject
{
    Q_OBJECT
public:
    // `fileName`: the mod's game_config.json (may not exist yet). `baseText`: what a mod without one starts from (empty: a config with nothing in it).
    GameConfigDocument(QString fileName, const std::string& baseText, std::string readOnlyReason, std::shared_ptr<RecoveryManager> recovery, const QString& recoveryId = QString());
    ~GameConfigDocument() override;

    const QString& FileName() const
    {
        return mFileName;
    }
    const nlohmann::json& Json() const
    {
        return mState.mJson;
    }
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
    // True when the mod has no game_config.json of its own yet (the values are the game's: a save creates the mod's)
    bool IsInherited() const
    {
        return mInherited;
    }

    // The game's own game_config.json (the base data's). The game runs with the mod's file laid over it section by section (GameConfigMerge, DATA_DRIVEN.md section 16): a section the mod's file has (even
    // an empty one: "none") is the mod's, a section it does not have is the game's, the global switch names are both. Json() is the mod's own file (what a save writes); the effective file is what the game uses.
    void SetBase(const std::string& baseText);
    nlohmann::json EffectiveJson() const;
    std::vector<std::string> EffectiveSwitchNames() const;
    // Whether the mod's own file has the section (else the page shows the game's, inherited)
    bool SectionIsOwn(const std::string& key) const
    {
        return mState.mJson.is_object() && mState.mJson.contains(key);
    }
    // Whether the game has the section at all
    bool GameHasSection(const std::string& key) const
    {
        return mBase.is_object() && mBase.contains(key);
    }
    // Override: the game's section is copied into the mod's file (one undo step). Remove override: the key is dropped, so the game's section is inherited again (one undo step). An EMPTY section is
    // not the same as an absent one: [] means none, and is what the editor writes when the last row of an overridden section is deleted.
    bool OverrideSections(const std::vector<std::string>& keys);
    bool RemoveOverride(const std::vector<std::string>& keys);

    // One undo step: `mutate` changes a copy of the JSON; nothing is recorded if it ends up as it was. Edits with the same non-zero mergeKey within a second merge. False if read only.
    bool Edit(const QString& text, const std::function<void(nlohmann::json&)>& mutate, std::uintptr_t mergeKey = 0);

    // The names of the global switches, in slot order
    std::vector<std::string> SwitchNames() const;
    // Every place of this document that names the global switch (rules and endings), as text for a list
    std::vector<QString> UsagesIn(const std::string& name) const;

    // The switch edits: each one an undo step. Rename updates every usage in the document, and records the rename so that paths of the mod that name it are changed when this is saved (closed paths are
    // rewritten then; open tabs are changed by the window as one undo step in each).
    bool AddSwitch(const std::string& name, std::string* error = nullptr);
    bool RenameSwitch(const std::string& from, const std::string& to, std::string* error = nullptr);
    // `usedElsewhere`: it is named by a path of the mod (the caller scanned): refused
    bool DeleteSwitch(const std::string& name, bool usedElsewhere, std::string* error = nullptr);

    // The global switches have identities: a switch keeps its id when it is renamed, whatever the undo history does. What the paths' files have is the names the switches had at the last save
    // (`SavedNames`); the names now are `CurrentNames`. The change the files need is the rename of every switch that is in both and has another name now (`Difference`), applied all at once (a swap
    // is possible). A switch added or deleted since the save is not a change of the files (a path naming a switch that was not saved yet is not tied to it).
    using IdNames = std::vector<std::pair<int, std::string>>;
    using Renames = std::vector<std::pair<std::string, std::string>>;
    IdNames CurrentNames() const;
    const IdNames& SavedNames() const
    {
        return mSavedNames;
    }
    static Renames Difference(const IdNames& from, const IdNames& to);
    // The name the paths' files have for the switch that has this name now (the same name unless it was renamed since the save; empty for a switch added since)
    std::string SavedNameOf(const std::string& currentName) const;
    // The change the files need now (saved to current), applied to the paths' files at a save by the callback
    Renames PendingPathRenames() const
    {
        return Difference(mSavedNames, CurrentNames());
    }
    // The files of the closed paths that the renames change, as (file, new text): the callback only says what to write, the document writes them all together with its own file
    using PathWrite = std::pair<QString, std::string>;
    using PathRenamer = std::function<bool(const Renames&, std::vector<PathWrite>& writes)>;
    void SetPathRenamer(PathRenamer renamer)
    {
        mPathRenamer = std::move(renamer);
    }

    static bool IsValidSwitchName(const std::string& name);
    // The level names the config may use ("mines", "feeco_depot", ...), in the game's order
    static std::vector<std::string> LevelNames();

    // Writes the file (by a temporary file and a rename); applies the recorded renames to the paths; the recovery copy goes. False if it could not.
    bool Save();
    // A save in two steps, so that it can be done together with another file: Prepare writes every file as a temporary one next to it (the game config and the paths the renames change) and changes
    // nothing else; Commit puts them in place (renames each over its file) and marks the document saved; Cancel removes the temporary files. A failure to write one of them removes the others: nothing changed.
    class Prepared final
    {
    public:
        ~Prepared();
        bool Commit();
        void Cancel();

    private:
        friend class GameConfigDocument;
        GameConfigDocument* mDoc = nullptr;
        std::vector<PathWrite> mFiles;
        IdNames mNames;
        bool mDone = false;
    };
    // `extra`: files that are written and put in place together with the game config (a rename of a level changes the paths that name it)
    std::unique_ptr<Prepared> PrepareSave(const std::vector<PathWrite>& extra = {});

    // The levels the config names (a string under a key with "level" in it, or "from": rules, endings, start, menu, credits, the lists), and the rename of one: an undo step
    int CountLevel(const std::string& level) const;
    bool RenameLevel(const std::string& from, const std::string& to, std::string* error = nullptr);
    std::string TextToSave() const;
    // What the autosave keeps: the config plus what a recovery needs to know about the renames (the identity of each switch, and the names the files have)
    std::string RecoveryText() const;
    void ReloadIfClean();
    void ApplyRecovered(const std::string& jsonText);

    void ScheduleAutosave();
    void WriteRecoveryCopy();

signals:
    void Changed();

private:
    friend class GameEditCommand;
    struct State final
    {
        nlohmann::json mJson;
        std::vector<int> mIds; // the identity of each global switch, in the order of the list
        bool operator==(const State& rhs) const
        {
            return mJson == rhs.mJson;
        }
    };
    void SetState(const State& state);
    static nlohmann::json Parse(const std::string& text);

    QString mFileName;
    nlohmann::json mBase;
    std::string mBaseText;
    std::string mReadOnlyReason;
    State mState;
    bool mInherited = false;
    IdNames mSavedNames;
    int mNextId = 1;
    // Gives every switch of `after` its identity: a name that `before` had keeps its id, any other gets a new one
    void AssignIds(const State& before, State& after);
    QUndoStack mUndo;
    bool mStartsModified = false;
    std::shared_ptr<RecoveryManager> mRecovery;
    QString mRecoveryId;
    QTimer mAutosaveTimer;
    PathRenamer mPathRenamer;
    void MarkSaved(const IdNames& namesNow);
};
