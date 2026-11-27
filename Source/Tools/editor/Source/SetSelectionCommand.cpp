#include "SetSelectionCommand.hpp"
#include "Selection.hpp"

SetSelectionCommand::SetSelectionCommand(Selection& selection, std::vector<SelectionHandle> oldSelection, std::vector<SelectionHandle> newSelection)
    : mSelection(selection),
    mOldSelection(std::move(oldSelection)),
    mNewSelection(std::move(newSelection))
{
    if (mNewSelection.size() > 0)
    {
        setText(tr("Select %1 item(s)").arg(mNewSelection.size()));
    }
    else
    {
        setText(tr("Clear selection"));
    }
}

void SetSelectionCommand::redo()
{
    // The selection is made by whoever selected (a click, the tree) before this is pushed, so the
    // push's own redo finds it already is the new one and changes nothing; later redos make it so.
    mSelection.Set(mNewSelection);
}

void SetSelectionCommand::undo()
{
    mSelection.Set(mOldSelection);
}
