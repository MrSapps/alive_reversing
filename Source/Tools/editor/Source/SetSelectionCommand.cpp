#include "SetSelectionCommand.hpp"
#include "EditorTab.hpp"
#include "EditorGraphicsScene.hpp"

SetSelectionCommand::SetSelectionCommand(EditorTab* pTab, EditorGraphicsScene* pScene, const QList<QGraphicsItem*>& oldSelection, const QList<QGraphicsItem*>& newSelection)
    : mTab(pTab),
    mScene(pScene),
    mOldSelection(pScene->HandlesOf(oldSelection)),
    mNewSelection(pScene->HandlesOf(newSelection))
{
    mFirst = true;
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
    if (!mFirst)
    {
        mScene->SetSelection(mNewSelection);
        mScene->update();
    }
    mFirst = false;
    mTab->SyncPropertyEditor();
}

void SetSelectionCommand::undo()
{
    mScene->SetSelection(mOldSelection);
    mScene->update();
    mTab->SyncPropertyEditor();
}
