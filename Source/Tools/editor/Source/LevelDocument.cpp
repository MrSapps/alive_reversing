#include "LevelDocument.hpp"
#include "RecoveryStore.hpp"
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QDebug>
#include <QUndoCommand>
#include <QElapsedTimer>

class LevelEditCommand final : public QUndoCommand
{
public:
    LevelEditCommand(LevelDocument& doc, const LevelProperties& before, const LevelProperties& after, const PropertyChange& change, int id)
        : mDoc(doc), mBefore(before), mAfter(after), mChange(change), mId(id)
    {
        setText(change.Text());
        mClock.start();
    }

    void redo() override
    {
        mDoc.SetValues(mAfter);
    }
    void undo() override
    {
        mDoc.SetValues(mBefore);
    }
    int id() const override
    {
        return mId;
    }
    bool mergeWith(const QUndoCommand* pOther) override
    {
        const auto* other = static_cast<const LevelEditCommand*>(pOther);
        if (mId < 0 || other->mId != mId || mClock.elapsed() > 1000)
        {
            return false;
        }
        mAfter = other->mAfter;
        mChange.mTo = other->mChange.mTo;
        mClock.restart();
        setText(mChange.Text());
        return true;
    }

private:
    LevelDocument& mDoc;
    LevelProperties mBefore;
    LevelProperties mAfter;
    PropertyChange mChange;
    int mId;
    QElapsedTimer mClock;
};

LevelDocument::LevelDocument(QString fileName, QString levelName, std::string readOnlyReason, std::shared_ptr<RecoveryManager> recovery, const QString& recoveryId)
    : mFileName(std::move(fileName)), mLevelName(std::move(levelName)), mReadOnlyReason(std::move(readOnlyReason)), mRecovery(std::move(recovery)), mRecoveryId(recoveryId.isEmpty() ? RecoveryStore::NewDocumentId() : recoveryId)
{
    mProperties = LevelProperties::FromFile(mFileName.toStdString());
    mAutosaveTimer.setSingleShot(true);
    connect(&mAutosaveTimer, &QTimer::timeout, this, &LevelDocument::WriteRecoveryCopy);
    connect(&mUndo, &QUndoStack::cleanChanged, this, [this]()
        {
            emit Changed();
        });
}

LevelDocument::~LevelDocument()
{
    mAutosaveTimer.stop();
    mUndo.clear();
    // A document closed cleanly (or that is not modified) leaves no copy; one that is modified and is destroyed means the editor is quitting after the user chose to discard
    if (mRecovery)
    {
        mRecovery->mStore.RemoveDocument(mRecoveryId);
    }
}

void LevelDocument::SetValues(const LevelProperties& values)
{
    mProperties = values;
    emit Changed();
    ScheduleAutosave();
}

std::string LevelDocument::ReadOnlyReason() const
{
    if (!mReadOnlyReason.empty())
    {
        return mReadOnlyReason;
    }
    if (QFileInfo::exists(mFileName) && !QFileInfo(mFileName).isWritable())
    {
        return "level_info.json cannot be written (it is read only)";
    }
    return std::string();
}

bool LevelDocument::Edit(const std::function<void()>& write, const std::function<PropertyChange()>& describe, std::uintptr_t mergeKey)
{
    if (!ReadOnlyReason().empty())
    {
        return false;
    }
    const LevelProperties before = mProperties;
    write();
    const PropertyChange change = describe();
    if (mProperties == before)
    {
        return true;
    }
    mUndo.push(new LevelEditCommand(*this, before, mProperties, change, mergeKey ? static_cast<int>(mergeKey & 0x7fffffff) : -1));
    return true;
}

std::string LevelDocument::TextToSave() const
{
    std::string existing;
    QFile f(mFileName);
    if (f.open(QIODevice::ReadOnly))
    {
        existing = f.readAll().toStdString();
    }
    return mProperties.ToJsonText(existing);
}

bool LevelDocument::Save()
{
    if (!ReadOnlyReason().empty())
    {
        return false;
    }
    if (!RecoveryStore::WriteFileAtomically(mFileName, TextToSave()))
    {
        return false;
    }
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

void LevelDocument::ReloadIfClean()
{
    if (!IsClean())
    {
        return;
    }
    const LevelProperties fromFile = LevelProperties::FromFile(mFileName.toStdString());
    if (fromFile != mProperties)
    {
        mProperties = fromFile;
        emit Changed();
    }
}

void LevelDocument::ApplyRecovered(const std::string& jsonText)
{
    const LevelProperties recovered = LevelProperties::FromJsonText(jsonText);
    if (recovered.mKnown)
    {
        mProperties = recovered;
    }
    mStartsModified = true;
    emit Changed();
}

void LevelDocument::ScheduleAutosave()
{
    if (mRecovery && mRecovery->mEnabled)
    {
        mAutosaveTimer.start(mRecovery->mDelayMs);
    }
}

void LevelDocument::WriteRecoveryCopy()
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
    info.mKind = QStringLiteral("level");
    info.mOriginalPath = mFileName;
    info.mName = mLevelName;
    info.mTimeMs = QDateTime::currentMSecsSinceEpoch();
    info.mPid = RecoveryStore::OwnPid();
    info.mStartToken = RecoveryStore::StartTokenOf(info.mPid);
    if (!mRecovery->mStore.WriteDocument(info, TextToSave()))
    {
        qWarning() << "Could not write the recovery copy to" << mRecovery->mStore.DocumentDirectory(mRecoveryId);
    }
}
