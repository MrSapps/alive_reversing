#include "GameConfigDocument.hpp"
#include "RecoveryStore.hpp"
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
        mInherited = true;
        text = baseText;
    }
    mState.mJson = Parse(text);
    if (mState.mJson.is_null())
    {
        mState.mJson = {{"version", 5}, {"global_switches", nlohmann::json::array()}, {"rules", nlohmann::json::array()}};
    }
    mAutosaveTimer.setSingleShot(true);
    connect(&mAutosaveTimer, &QTimer::timeout, this, &GameConfigDocument::WriteRecoveryCopy);
    connect(&mUndo, &QUndoStack::cleanChanged, this, [this]()
        {
            emit Changed();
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
    mUndo.push(new GameEditCommand(*this, std::move(before), std::move(after), text, mergeKey ? static_cast<int>(mergeKey & 0x7fffffff) : -1));
    return true;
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
    ForEachSwitchList(mState.mJson, [&](const nlohmann::json& list, const QString& where, const nlohmann::json&)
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
    const auto names = SwitchNames();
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
    // A chain of renames (a to b, then b to c) is one (a to c) for the paths
    bool merged = false;
    for (auto& r : after.mRenames)
    {
        if (r.second == from)
        {
            r.second = to;
            merged = true;
        }
    }
    if (!merged)
    {
        after.mRenames.push_back({from, to});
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

std::string GameConfigDocument::TextToSave() const
{
    return mState.mJson.dump(2) + "\n";
}

bool GameConfigDocument::Save()
{
    if (!ReadOnlyReason().empty())
    {
        return false;
    }
    if (!mState.mRenames.empty() && mPathRenamer && !mPathRenamer(mState.mRenames))
    {
        return false;
    }
    if (!RecoveryStore::WriteFileAtomically(mFileName, TextToSave()))
    {
        return false;
    }
    // The renames were applied to the paths: the history before them cannot undo the files, so the steps keep their text but the pending list is empty from here on
    mState.mRenames.clear();
    mInherited = false;
    mStartsModified = false;
    mUndo.setClean();
    mAutosaveTimer.stop();
    if (mRecovery)
    {
        mRecovery->mStore.RemoveDocument(mRecoveryId);
    }
    emit Changed();
    return true;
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
    if (!fromFile.is_null() && fromFile != mState.mJson)
    {
        mState.mJson = fromFile;
        emit Changed();
    }
}

void GameConfigDocument::ApplyRecovered(const std::string& jsonText)
{
    const nlohmann::json recovered = Parse(jsonText);
    if (!recovered.is_null())
    {
        mState.mJson = recovered;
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
    if (!mRecovery->mStore.WriteDocument(info, TextToSave()))
    {
        qWarning() << "Could not write the recovery copy to" << mRecovery->mStore.DocumentDirectory(mRecoveryId);
    }
}
