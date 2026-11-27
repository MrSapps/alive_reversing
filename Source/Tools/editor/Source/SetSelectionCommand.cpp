#include "SetSelectionCommand.hpp"
#include "EditorTab.hpp"
#include "EditorGraphicsScene.hpp"

SetSelectionCommand::SetSelectionCommand(EditorTab* pTab, EditorGraphicsScene* pScene, const QList<QGraphicsItem*>& oldSelection, const QList<QGraphicsItem*>& newSelection)
    : mTab(pTab),
    mScene(pScene),
    mOldSelection(pScene->HandlesOf(oldSelection)),
    mNewSelection(pScene->HandlesOf(newSelection))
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
    mScene->SetSelection(mNewSelection);
    mScene->update();
}

void SetSelectionCommand::undo()
{
    mScene->SetSelection(mOldSelection);
    mScene->update();
}
