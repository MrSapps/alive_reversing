#pragma once

#include <vector>
#include "EditorGraphicsScene.hpp"
#include "EditorTab.hpp"
#include "SelectionHandle.hpp"

// Remembers what was selected when it was made and selects it again on undo. Holds handles, not
// items, and skips the ones that no longer exist.
class SelectionSaver final
{
public:
    explicit SelectionSaver(EditorTab* pTab)
        : mTab(pTab)
    {
        mOldSelection = mTab->GetScene().SelectedHandles();
    }

    void undo()
    {
        // Select whatever was selected previously
        mTab->GetScene().AddToSelection(mOldSelection);

        // Redraw
        mTab->GetScene().update();

        // Ensure the property editor is displaying the correct item
        mTab->SyncPropertyEditor();
    }

    void redo()
    {
        mTab->GetScene().update();
        mTab->SyncPropertyEditor();
    }

private:
    EditorTab* mTab = nullptr;
    std::vector<SelectionHandle> mOldSelection;
};
