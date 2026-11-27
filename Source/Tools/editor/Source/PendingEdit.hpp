#pragma once

#include <vector>
#include "Model.hpp"
#include "SelectionHandle.hpp"

// An edit in progress, from EditorTab::BeginEdit(): the model transaction plus what was selected
// when it began, so that undoing it can select that again. Finished with EditorTab::CommitEdit().
struct PendingEdit final
{
    ModelTransaction mTx;
    std::vector<SelectionHandle> mSelectionBefore;
};
