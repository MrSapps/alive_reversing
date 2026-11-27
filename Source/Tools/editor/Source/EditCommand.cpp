#include "EditCommand.hpp"
#include "EditorTab.hpp"
#include "EditorGraphicsScene.hpp"
#include "Model.hpp"
#include <QDateTime>

EditCommand::EditCommand(EditorTab* pTab, std::unique_ptr<ModelEdit> edit, std::vector<SelectionHandle> selectionBefore, std::vector<SelectionHandle> selectionAfter, std::function<qint64()> clock)
    : mTab(pTab)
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
    mTab->GetModel().Apply(*mEdit, EditSide::Forward);
    mTab->GetScene().SetSelection(mSelectionAfter);
    mTab->GetScene().update();
    mTab->SyncPropertyEditor();
}

void EditCommand::undo()
{
    mTab->GetModel().Apply(*mEdit, EditSide::Backward);
    mTab->GetScene().SetSelection(mSelectionBefore);
    mTab->GetScene().update();
    mTab->SyncPropertyEditor();
}

int EditCommand::id() const
{
    return mEdit->MergeKey() != 0 ? mEdit->MergeKey() : -1;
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
    return true;
}
