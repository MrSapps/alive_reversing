#include "EditCommand.hpp"
#include "Model.hpp"
#include <QDateTime>

EditCommand::EditCommand(IEditHost* pHost, std::unique_ptr<ModelEdit> edit, std::vector<SelectionHandle> selectionBefore, std::vector<SelectionHandle> selectionAfter, std::function<qint64()> clock)
    : mHost(pHost)
    , mEdit(std::move(edit))
    , mSelectionBefore(std::move(selectionBefore))
    , mSelectionAfter(std::move(selectionAfter))
    , mClock(std::move(clock))
{
    if (!mClock)
    {
        mClock = []()
        {
            return QDateTime::currentMSecsSinceEpoch();
        };
    }
    mTime = mClock();
    setText(QString::fromStdString(mEdit->Text()));
}

EditCommand::~EditCommand() = default;

void EditCommand::redo()
{
    mHost->EditHostModel().Apply(*mEdit, EditSide::Forward);
    mHost->SetSelectionAfterEdit(mSelectionAfter);
}

void EditCommand::undo()
{
    mHost->EditHostModel().Apply(*mEdit, EditSide::Backward);
    mHost->SetSelectionAfterEdit(mSelectionBefore);
}

void EditCommand::SetPropertyChange(const PropertyChange& change)
{
    mHasPropertyChange = true;
    mPropertyChange = change;
    setText(mPropertyChange.Text());
}

int EditCommand::id() const
{
    // The stack only asks mergeWith() when the ids are equal; which edits really merge is decided
    // there, by the full merge key.
    return mEdit->MergeKey() != 0 ? 1 : -1;
}

bool EditCommand::mergeWith(const QUndoCommand* pOther)
{
    const auto* pLater = dynamic_cast<const EditCommand*>(pOther);
    if (!pLater || mEdit->MergeKey() == 0 || pLater->mEdit->MergeKey() != mEdit->MergeKey())
    {
        return false;
    }
    if (pLater->mTime - mTime > 1000 || !mEdit->CanMergeWith(*pLater->mEdit))
    {
        return false;
    }

    // The other command's edit is moved out of it: QUndoStack drops the command after a merge.
    mEdit->MergeWith(std::move(*const_cast<EditCommand*>(pLater)->mEdit));
    mSelectionAfter = pLater->mSelectionAfter;
    mTime = pLater->mTime;
    if (mHasPropertyChange && pLater->mHasPropertyChange)
    {
        mPropertyChange.mTo = pLater->mPropertyChange.mTo;
        setText(mPropertyChange.Text());
    }
    return true;
}
