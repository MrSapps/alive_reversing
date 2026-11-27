#include "EditCommand.hpp"
#include "EditorTab.hpp"
#include "EditorGraphicsScene.hpp"
#include "Model.hpp"
#include <QDateTime>
#include <algorithm>
#include <utility>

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

// Makes the selection what the edit leaves behind. When it already is (a move or resize does not
// change it) the property editor is left alone: it follows the edit itself, row by row, from the
// model's notifications.
static void SelectAfterEdit(EditorTab* pTab, const std::vector<SelectionHandle>& wanted)
{
    EditorGraphicsScene& scene = pTab->GetScene();
    std::vector<SelectionHandle> now = scene.SelectedHandles();
    std::vector<SelectionHandle> want;
    for (const SelectionHandle& handle : wanted)
    {
        if (scene.ItemOf(handle))
        {
            want.push_back(handle);
        }
    }
    const auto less = [](const SelectionHandle& a, const SelectionHandle& b)
    {
        return std::make_pair(a.mObject, a.mLine) < std::make_pair(b.mObject, b.mLine);
    };
    std::sort(now.begin(), now.end(), less);
    std::sort(want.begin(), want.end(), less);

    scene.update();
    if (now != want)
    {
        scene.SetSelection(wanted);
        pTab->SyncPropertyEditor();
    }
}

void EditCommand::redo()
{
    mTab->GetModel().Apply(*mEdit, EditSide::Forward);
    SelectAfterEdit(mTab, mSelectionAfter);
}

void EditCommand::undo()
{
    mTab->GetModel().Apply(*mEdit, EditSide::Backward);
    SelectAfterEdit(mTab, mSelectionBefore);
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
