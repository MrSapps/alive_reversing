#pragma once

#include <QUndoCommand>
#include <functional>
#include <memory>
#include <vector>
#include "SelectionHandle.hpp"

class EditorTab;
class ModelEdit;

// The undo command for a model edit: redo() and undo() play the edit back with Model::Apply and
// then set the selection the edit leaves behind. It holds no widget, scene item or field pointer,
// only handles, so a view can recreate its items freely. Applying a side that is already current
// does nothing, so there is no "first redo" special case: the edit is made in a transaction first
// and the push's redo() finds the model already there.
class EditCommand final : public QUndoCommand
{
public:
    // The clock is only used to decide whether two edits with the same merge key were made close
    // enough together to merge (a test can drive it); it returns milliseconds.
    EditCommand(EditorTab* pTab, std::unique_ptr<ModelEdit> edit, std::vector<SelectionHandle> selectionBefore, std::vector<SelectionHandle> selectionAfter, std::function<qint64()> clock = std::function<qint64()>());
    ~EditCommand() override;

    void redo() override;
    void undo() override;

    // Edits with a merge key merge with the next one with the same key made within a second. The
    // text of a merged edit stays that of the first one for now: nothing uses a merge key until
    // the property rows are converted (stage 4), which also rebuilds the text from the first
    // "from" to the last "to".
    int id() const override;
    bool mergeWith(const QUndoCommand* pOther) override;

    const ModelEdit& Edit() const
    {
        return *mEdit;
    }

private:
    EditorTab* mTab = nullptr;
    std::unique_ptr<ModelEdit> mEdit;
    std::vector<SelectionHandle> mSelectionBefore;
    std::vector<SelectionHandle> mSelectionAfter;
    std::function<qint64()> mClock;
    qint64 mTime = 0;
};
