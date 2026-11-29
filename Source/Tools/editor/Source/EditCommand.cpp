#include "EditCommand.hpp"
#include "Model.hpp"
#include "Selection.hpp"
#include <QDateTime>

EditCommand::EditCommand(Model& model, Selection& selection, std::unique_ptr<ModelEdit> edit, std::vector<SelectionHandle> selectionBefore, std::vector<SelectionHandle> selectionAfter, std::function<qint64()> clock)
    : mModel(model)
    , mSelection(selection)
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

// Makes the selection what the edit leaves behind, minus whatever is not in the model (an item that
// was removed). A selection that already is that changes nothing and tells nobody.
void EditCommand::SelectAfterApply(const std::vector<SelectionHandle>& wanted)
{
    std::vector<SelectionHandle> existing;
    for (const SelectionHandle& handle : wanted)
    {
        if ((handle.mObject && mModel.HasObject(handle.mObject)) || (handle.mLine && mModel.HasCollision(handle.mLine)) || (handle.mCamera && mModel.HasCamera(handle.mCamera)))
        {
            existing.push_back(handle);
        }
    }
    mSelection.Set(existing);
}

void EditCommand::redo()
{
    mModel.Apply(*mEdit, EditSide::Forward);
    SelectAfterApply(mSelectionAfter);
}

void EditCommand::undo()
{
    mModel.Apply(*mEdit, EditSide::Backward);
    SelectAfterApply(mSelectionBefore);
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
