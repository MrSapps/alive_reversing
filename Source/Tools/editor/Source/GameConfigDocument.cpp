#include "GameConfigDocument.hpp"
#include "../../relive_lib/GameConfigMerge.hpp"
#include "RecoveryStore.hpp"
#include "ModLevels.hpp"
#include "../../relive_lib/MapWrapper.hpp"
#include "../../relive_lib/data_conversion/EnumSerialization.hpp"
#include <QDateTime>
#include <QDebug>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QUndoCommand>
#include <algorithm>

class GameEditCommand final : public QUndoCommand
{
public:
    GameEditCommand(GameConfigDocument& doc, GameConfigDocument::State before, GameConfigDocument::State after, const QString& text, int id)
        : mDoc(doc), mBefore(std::move(before)), mAfter(std::move(after)), mId(id)
    {
        setText(text);
        mClock.start();
    }
    void redo() override
    {
        mDoc.SetState(mAfter);
    }
    void undo() override
    {
        mDoc.SetState(mBefore);
    }
    int id() const override
    {
        return mId;
    }
    bool mergeWith(const QUndoCommand* pOther) override
    {
        const auto* other = static_cast<const GameEditCommand*>(pOther);
        if (mId < 0 || other->mId != mId || mClock.elapsed() > 1000)
        {
            return false;
        }
        mAfter = other->mAfter;
        mClock.restart();
        return true;
    }

private:
    GameConfigDocument& mDoc;
    GameConfigDocument::State mBefore;
    GameConfigDocument::State mAfter;
    int mId;
    QElapsedTimer mClock;
};

nlohmann::json GameConfigDocument::Parse(const std::string& text)
{
    nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object())
    {
        return nlohmann::json();
    }
    return j;
}

GameConfigDocument::GameConfigDocument(QString fileName, const std::string& baseText, std::string readOnlyReason, std::shared_ptr<RecoveryManager> recovery, const QString& recoveryId)
    : mFileName(std::move(fileName)), mReadOnlyReason(std::move(readOnlyReason)), mRecovery(std::move(recovery)), mRecoveryId(recoveryId.isEmpty() ? RecoveryStore::NewDocumentId() : recoveryId)
{
    std::string text;
    QFile f(mFileName);
    if (f.open(QIODevice::ReadOnly))
    {
        text = f.readAll().toStdString();
    }
    else
    {
        // no file of its own yet: the mod's own file starts with nothing in it (the game's sections are inherited), the first save writes it
        mInherited = true;
    }
    mState.mJson = Parse(text);
    if (mState.mJson.is_null())
    {
        mState.mJson = {{"version", 5}, {"global_switches", nlohmann::json::array()}};
    }
    mBaseText = baseText;
    mBase = baseText.empty() ? nlohmann::json() : Parse(baseText);
    for (const std::string& name : SwitchNames())
    {
        mState.mIds.push_back(mNextId++);
    }
    mSavedNames = CurrentNames();
    mAutosaveTimer.setSingleShot(true);
    connect(&mAutosaveTimer, &QTimer::timeout, this, &GameConfigDocument::WriteRecoveryCopy);
    connect(&mUndo, &QUndoStack::cleanChanged, this, [this]()
        {
            emit Changed();
        });
}

void GameConfigDocument::SetBase(const std::string& baseText)
{
    mBaseText = baseText;
    mBase = baseText.empty() ? nlohmann::json() : Parse(baseText);
    emit Changed();
}

nlohmann::json GameConfigDocument::EffectiveJson() const
{
    if (mBaseText.empty())
    {
        return mState.mJson;
    }
    const GameConfigMerge::Result r = GameConfigMerge::Merge(mBaseText, mState.mJson.dump());
    const nlohmann::json j = Parse(r.mText);
    return j.is_null() ? mState.mJson : j;
}

std::vector<std::string> GameConfigDocument::EffectiveSwitchNames() const
{
    std::vector<std::string> names;
    const nlohmann::json j = EffectiveJson();
    if (j.is_object() && j.contains("global_switches") && j["global_switches"].is_array())
    {
        for (const auto& n : j["global_switches"])
        {
            if (n.is_string())
            {
                names.push_back(n.get<std::string>());
            }
        }
    }
    return names;
}

bool GameConfigDocument::OverrideSections(const std::vector<std::string>& keys)
{
    if (keys.empty() || mBase.is_null())
    {
        return false;
    }
    return Edit(QObject::tr("Override %1 in this mod").arg(QString::fromStdString(keys.front() + (keys.size() > 1 ? " and more" : ""))), [&](nlohmann::json& j)
        {
            for (const std::string& key : keys)
            {
                if (mBase.contains(key) && !j.contains(key))
                {
                    j[key] = mBase[key];
                }
            }
        });
}

bool GameConfigDocument::RemoveOverride(const std::vector<std::string>& keys)
{
    if (keys.empty())
    {
        return false;
    }
    return Edit(QObject::tr("Remove the override of %1 (inherit from the game)").arg(QString::fromStdString(keys.front() + (keys.size() > 1 ? " and more" : ""))), [&](nlohmann::json& j)
        {
            for (const std::string& key : keys)
            {
                j.erase(key);
            }
        });
}

GameConfigDocument::~GameConfigDocument()
{
    mAutosaveTimer.stop();
    mUndo.clear();
    if (mRecovery)
    {
        mRecovery->mStore.RemoveDocument(mRecoveryId);
    }
}

void GameConfigDocument::SetState(const State& state)
{
    mState = state;
    emit Changed();
    ScheduleAutosave();
}

std::string GameConfigDocument::ReadOnlyReason() const
{
    if (!mReadOnlyReason.empty())
    {
        return mReadOnlyReason;
    }
    if (QFileInfo::exists(mFileName) && !QFileInfo(mFileName).isWritable())
    {
        return "game_config.json cannot be written (it is read only)";
    }
    return std::string();
}

bool GameConfigDocument::Edit(const QString& text, const std::function<void(nlohmann::json&)>& mutate, std::uintptr_t mergeKey)
{
    if (!ReadOnlyReason().empty())
    {
        return false;
    }
    State before = mState;
    State after = mState;
    mutate(after.mJson);
    if (after == before)
    {
        return true;
    }
    AssignIds(before, after);
    mUndo.push(new GameEditCommand(*this, std::move(before), std::move(after), text, mergeKey ? static_cast<int>(mergeKey & 0x7fffffff) : -1));
    return true;
}

GameConfigDocument::IdNames GameConfigDocument::CurrentNames() const
{
    IdNames out;
    const auto names = SwitchNames();
    for (std::size_t i = 0; i < names.size() && i < mState.mIds.size(); ++i)
    {
        out.push_back({mState.mIds[i], names[i]});
    }
    return out;
}

std::string GameConfigDocument::SavedNameOf(const std::string& currentName) const
{
    for (const auto& [id, name] : CurrentNames())
    {
        if (name == currentName)
        {
            for (const auto& [savedId, savedName] : mSavedNames)
            {
                if (savedId == id)
                {
                    return savedName;
                }
            }
        }
    }
    return std::string();
}

GameConfigDocument::Renames GameConfigDocument::Difference(const IdNames& from, const IdNames& to)
{
    Renames out;
    for (const auto& [id, was] : from)
    {
        for (const auto& [id2, now] : to)
        {
            if (id == id2 && was != now)
            {
                out.push_back({was, now});
            }
        }
    }
    return out;
}

void GameConfigDocument::AssignIds(const State& before, State& after)
{
    std::vector<std::string> oldNames;
    const auto it = before.mJson.find("global_switches");
    if (it != before.mJson.end() && it->is_array())
    {
        for (const auto& n : *it)
        {
            oldNames.push_back(n.is_string() ? n.get<std::string>() : std::string());
        }
    }
    std::vector<int> ids;
    const auto itNew = after.mJson.find("global_switches");
    if (itNew != after.mJson.end() && itNew->is_array())
    {
        for (const auto& n : *itNew)
        {
            const std::string name = n.is_string() ? n.get<std::string>() : std::string();
            const auto at = std::find(oldNames.begin(), oldNames.end(), name);
            ids.push_back(at != oldNames.end() && static_cast<std::size_t>(at - oldNames.begin()) < before.mIds.size() ? before.mIds[static_cast<std::size_t>(at - oldNames.begin())] : mNextId++);
        }
    }
    after.mIds = std::move(ids);
}

std::vector<std::string> GameConfigDocument::SwitchNames() const
{
    std::vector<std::string> names;
    const auto it = mState.mJson.find("global_switches");
    if (it != mState.mJson.end() && it->is_array())
    {
        for (const auto& n : *it)
        {
            if (n.is_string())
            {
                names.push_back(n.get<std::string>());
            }
        }
    }
    return names;
}

// The switch lists of a rule or an ending that hold names
static const char* const kSwitchListKeys[] = {"when", "unless", "sets", "clears"};

// Calls fn(listJson, where) for every list of the document that holds switch names
template <typename Fn>
static void ForEachSwitchList(const nlohmann::json& root, Fn fn)
{
    for (const char* arrayKey : {"rules", "endings"})
    {
        const auto it = root.find(arrayKey);
        if (it == root.end() || !it->is_array())
        {
            continue;
        }
        int index = 0;
        for (const auto& item : *it)
        {
            ++index;
            if (!item.is_object())
            {
                continue;
            }
            for (const char* key : kSwitchListKeys)
            {
                const auto list = item.find(key);
                if (list != item.end() && list->is_array())
                {
                    fn(*list, QString::fromLatin1(arrayKey) + " #" + QString::number(index) + " " + key, *list);
                }
            }
        }
    }
}

std::vector<QString> GameConfigDocument::UsagesIn(const std::string& name) const
{
    std::vector<QString> out;
    const nlohmann::json effective = EffectiveJson(); // (the game's rules use switches too)
    ForEachSwitchList(effective, [&](const nlohmann::json& list, const QString& where, const nlohmann::json&)
        {
            for (const auto& v : list)
            {
                if (v.is_string() && v.get<std::string>() == name)
                {
                    out.push_back(where);
                    break;
                }
            }
        });
    return out;
}

bool GameConfigDocument::IsValidSwitchName(const std::string& name)
{
    if (name.empty() || name.size() > 64)
    {
        return false;
    }
    return std::all_of(name.begin(), name.end(), [](unsigned char c)
        {
            return std::isalnum(c) || c == '_';
        }) && !std::isdigit(static_cast<unsigned char>(name[0]));
}

std::vector<std::string> GameConfigDocument::LevelNames()
{
    std::vector<std::string> names;
    for (int v = static_cast<int>(EReliveLevelIds::eMenu); v <= static_cast<int>(EReliveLevelIds::eDesertEscape); ++v)
    {
        const nlohmann::json j = static_cast<EReliveLevelIds>(v);
        if (j.is_string() && j.get<std::string>() != "none")
        {
            names.push_back(j.get<std::string>());
        }
    }
    return names;
}

static void Fail(std::string* error, const std::string& text)
{
    if (error)
    {
        *error = text;
    }
}

bool GameConfigDocument::AddSwitch(const std::string& name, std::string* error)
{
    if (!IsValidSwitchName(name))
    {
        Fail(error, "A switch name is letters, digits and _ and does not start with a digit");
        return false;
    }
    const auto names = EffectiveSwitchNames(); // (the game's names count: a mod cannot reuse one)
    if (std::find(names.begin(), names.end(), name) != names.end())
    {
        Fail(error, "There is a switch of that name already");
        return false;
    }
    return Edit(tr("Add global switch %1").arg(QString::fromStdString(name)), [&](nlohmann::json& j)
        {
            if (!j.contains("global_switches") || !j["global_switches"].is_array())
            {
                j["global_switches"] = nlohmann::json::array();
            }
            j["global_switches"].push_back(name);
        });
}

bool GameConfigDocument::RenameSwitch(const std::string& from, const std::string& to, std::string* error)
{
    if (!IsValidSwitchName(to))
    {
        Fail(error, "A switch name is letters, digits and _ and does not start with a digit");
        return false;
    }
    const auto names = SwitchNames();
    if (std::find(names.begin(), names.end(), from) == names.end())
    {
        Fail(error, "No such switch");
        return false;
    }
    if (from != to && std::find(names.begin(), names.end(), to) != names.end())
    {
        Fail(error, "There is a switch of that name already");
        return false;
    }
    if (from == to)
    {
        return true;
    }
    State before = mState;
    State after = mState;
    for (auto& n : after.mJson["global_switches"])
    {
        if (n.is_string() && n.get<std::string>() == from)
        {
            n = to;
        }
    }
    for (const char* arrayKey : {"rules", "endings"})
    {
        if (!after.mJson.contains(arrayKey) || !after.mJson[arrayKey].is_array())
        {
            continue;
        }
        for (auto& item : after.mJson[arrayKey])
        {
            for (const char* key : kSwitchListKeys)
            {
                if (item.is_object() && item.contains(key) && item[key].is_array())
                {
                    for (auto& v : item[key])
                    {
                        if (v.is_string() && v.get<std::string>() == from)
                        {
                            v = to;
                        }
                    }
                }
            }
        }
    }
    if (!ReadOnlyReason().empty())
    {
        Fail(error, ReadOnlyReason());
        return false;
    }
    mUndo.push(new GameEditCommand(*this, std::move(before), std::move(after), tr("Rename global switch %1 to %2").arg(QString::fromStdString(from), QString::fromStdString(to)), -1));
    return true;
}

bool GameConfigDocument::DeleteSwitch(const std::string& name, bool usedElsewhere, std::string* error)
{
    const auto names = SwitchNames();
    if (std::find(names.begin(), names.end(), name) == names.end())
    {
        Fail(error, "No such switch");
        return false;
    }
    if (usedElsewhere || !UsagesIn(name).empty())
    {
        Fail(error, "The switch is used: remove its usages first");
        return false;
    }
    return Edit(tr("Delete global switch %1").arg(QString::fromStdString(name)), [&](nlohmann::json& j)
        {
            auto& list = j["global_switches"];
            for (auto it = list.begin(); it != list.end(); ++it)
            {
                if (it->is_string() && it->get<std::string>() == name)
                {
                    list.erase(it);
                    break;
                }
            }
        });
}

int GameConfigDocument::CountLevel(const std::string& level) const
{
    return ModLevels::CountLevel(mState.mJson, level);
}

bool GameConfigDocument::RenameLevel(const std::string& from, const std::string& to, std::string* error)
{
    if (!ModLevels::IsValidName(QString::fromStdString(to)))
    {
        Fail(error, "A level name is letters, digits and _");
        return false;
    }
    return Edit(tr("Rename level %1 to %2").arg(QString::fromStdString(from), QString::fromStdString(to)), [&](nlohmann::json& j)
        {
            ModLevels::RewriteLevel(j, from, to);
        });
}

std::string GameConfigDocument::TextToSave() const
{
    return mState.mJson.dump(2) + "\n";
}

bool GameConfigDocument::Save()
{
    std::unique_ptr<Prepared> prepared = PrepareSave();
    return prepared && prepared->Commit();
}

std::unique_ptr<GameConfigDocument::Prepared> GameConfigDocument::PrepareSave(const std::vector<PathWrite>& extra)
{
    if (!ReadOnlyReason().empty())
    {
        return nullptr;
    }
    auto prepared = std::make_unique<Prepared>();
    prepared->mDoc = this;
    prepared->mNames = CurrentNames();
    const Renames pending = PendingPathRenames();
    if (!pending.empty() && mPathRenamer && !mPathRenamer(pending, prepared->mFiles))
    {
        return nullptr;
    }
    prepared->mFiles.insert(prepared->mFiles.end(), extra.begin(), extra.end());
    prepared->mFiles.push_back({mFileName, TextToSave()});
    std::size_t written = 0;
    for (; written < prepared->mFiles.size(); ++written)
    {
        if (!RecoveryStore::WriteTemporary(prepared->mFiles[written].first, prepared->mFiles[written].second))
        {
            break;
        }
    }
    if (written < prepared->mFiles.size())
    {
        // one could not be written: the temporary files of the others go, nothing has changed
        for (std::size_t i = 0; i <= written && i < prepared->mFiles.size(); ++i)
        {
            QFile::remove(prepared->mFiles[i].first + ".tmp");
        }
        prepared->mDone = true;
        return nullptr;
    }
    return prepared;
}

GameConfigDocument::Prepared::~Prepared()
{
    Cancel();
}

void GameConfigDocument::Prepared::Cancel()
{
    if (mDone)
    {
        return;
    }
    mDone = true;
    for (const PathWrite& f : mFiles)
    {
        QFile::remove(f.first + ".tmp");
    }
}

bool GameConfigDocument::Prepared::Commit()
{
    if (mDone)
    {
        return false;
    }
    mDone = true;
    bool ok = true;
    for (const PathWrite& f : mFiles)
    {
        ok = RecoveryStore::CommitTemporary(f.first) && ok;
    }
    if (!ok)
    {
        return false;
    }
    mDoc->MarkSaved(mNames);
    return true;
}

void GameConfigDocument::MarkSaved(const IdNames& namesNow)
{
    // The files have the names of this state now; an undo after the save is a difference to it, and the next save puts the files back
    mSavedNames = namesNow;
    mInherited = false;
    mStartsModified = false;
    mUndo.setClean();
    mAutosaveTimer.stop();
    if (mRecovery)
    {
        mRecovery->mStore.RemoveDocument(mRecoveryId);
    }
    emit Changed();
}

void GameConfigDocument::ReloadIfClean()
{
    if (!IsClean())
    {
        return;
    }
    QFile f(mFileName);
    if (!f.open(QIODevice::ReadOnly))
    {
        return;
    }
    const nlohmann::json fromFile = Parse(f.readAll().toStdString());
    if (!fromFile.is_null() && (fromFile != mState.mJson || mInherited))
    {
        // (a file the mod got since: by hand, or from a copy of another mod)
        const State before = mState;
        mState.mJson = fromFile;
        AssignIds(before, mState);
        mSavedNames = CurrentNames();
        mInherited = false;
        emit Changed();
    }
}

std::string GameConfigDocument::RecoveryText() const
{
    nlohmann::json j = {{"game_config", mState.mJson}, {"next_id", mNextId}};
    j["ids"] = mState.mIds;
    j["saved_names"] = nlohmann::json::array();
    for (const auto& [id, name] : mSavedNames)
    {
        j["saved_names"].push_back({id, name});
    }
    return j.dump(2);
}

void GameConfigDocument::ApplyRecovered(const std::string& jsonText)
{
    nlohmann::json recovered = Parse(jsonText);
    if (!recovered.is_null() && recovered.contains("game_config") && recovered["game_config"].is_object() && recovered.contains("saved_names"))
    {
        // a copy with its rename baseline: the identities and the names the files had
        mState.mJson = recovered["game_config"];
        mState.mIds = recovered.value("ids", std::vector<int>());
        const std::size_t count = SwitchNames().size();
        while (mState.mIds.size() < count)
        {
            mState.mIds.push_back(mNextId++);
        }
        mState.mIds.resize(count);
        mSavedNames.clear();
        for (const auto& n : recovered["saved_names"])
        {
            mSavedNames.push_back({n[0].get<int>(), n[1].get<std::string>()});
            mNextId = std::max(mNextId, n[0].get<int>() + 1);
        }
        for (int id : mState.mIds)
        {
            mNextId = std::max(mNextId, id + 1);
        }
        mNextId = std::max(mNextId, recovered.value("next_id", 1));
    }
    else if (!recovered.is_null())
    {
        // (a copy from before: only the config)
        const State before = mState;
        mState.mJson = recovered;
        AssignIds(before, mState);
    }
    mStartsModified = true;
    emit Changed();
}

void GameConfigDocument::ScheduleAutosave()
{
    if (mRecovery && mRecovery->mEnabled)
    {
        mAutosaveTimer.start(mRecovery->mDelayMs);
    }
}

void GameConfigDocument::WriteRecoveryCopy()
{
    mAutosaveTimer.stop();
    if (!mRecovery || !mRecovery->mEnabled)
    {
        return;
    }
    if (IsClean())
    {
        mRecovery->mStore.RemoveDocument(mRecoveryId);
        return;
    }
    RecoveryInfo info;
    info.mDocumentId = mRecoveryId;
    info.mKind = QStringLiteral("game");
    info.mOriginalPath = mFileName;
    info.mName = QStringLiteral("game_config.json");
    info.mTimeMs = QDateTime::currentMSecsSinceEpoch();
    info.mPid = RecoveryStore::OwnPid();
    info.mStartToken = RecoveryStore::StartTokenOf(info.mPid);
    if (!mRecovery->mStore.WriteDocument(info, RecoveryText()))
    {
        qWarning() << "Could not write the recovery copy to" << mRecovery->mStore.DocumentDirectory(mRecoveryId);
    }
}
