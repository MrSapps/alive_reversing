#pragma once

#include <QUndoCommand>
#include <QCoreApplication>
#include <vector>
#include "SelectionHandle.hpp"

class Selection;

class SetSelectionCommand final : public QUndoCommand
{
    Q_DECLARE_TR_FUNCTIONS(SetSelectionCommand)

public:
    // The command refers to the tab's Selection and nothing else (the tab clears its undo stack
    // before the selection goes). Everything that shows the selection follows it.
    SetSelectionCommand(Selection& selection, std::vector<SelectionHandle> oldSelection, std::vector<SelectionHandle> newSelection);

    void redo() override;

    void undo() override;

private:
    Selection& mSelection;
    std::vector<SelectionHandle> mOldSelection;
    std::vector<SelectionHandle> mNewSelection;
};
