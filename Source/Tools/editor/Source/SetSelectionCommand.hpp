#pragma once

#include <QUndoCommand>
#include <QList>
#include <QGraphicsItem>
#include <QCoreApplication>
#include <vector>
#include "SelectionHandle.hpp"

class EditorTab;
class EditorGraphicsScene;

class SetSelectionCommand final : public QUndoCommand
{
    Q_DECLARE_TR_FUNCTIONS(SetSelectionCommand)

public:
    // The items are only used to find out what they stand for: the command keeps handles.
    SetSelectionCommand(EditorTab* pTab, EditorGraphicsScene* pScene, const QList<QGraphicsItem*>& oldSelection, const QList<QGraphicsItem*>& newSelection);

    void redo() override;

    void undo() override;

private:
    EditorTab* mTab = nullptr;
    EditorGraphicsScene* mScene = nullptr;
    std::vector<SelectionHandle> mOldSelection;
    std::vector<SelectionHandle> mNewSelection;
    bool mFirst = false;
};
