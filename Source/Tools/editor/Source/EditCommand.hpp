#pragma once

#include <QUndoCommand>
#include <functional>
#include <memory>
#include <vector>
#include "SelectionHandle.hpp"
#include "PropertyChange.hpp"

class Model;
class ModelEdit;

// What an EditCommand needs from the editor it works in: the model, and a way to make the selection
// what the edit leaves behind. EditorTab is the host; a test can use a fake one.
class IEditHost
{
public:
    virtual ~IEditHost() = default;
    virtual Model& EditHostModel() = 0;
    // Called after the edit was applied. Selects what is wanted (skipping what no longer exists)
    // and brings the property editor up to date if that changed anything.
    virtual void SetSelectionAfterEdit(const std::vector<SelectionHandle>& wanted) = 0;
};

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
    EditCommand(IEditHost* pHost, std::unique_ptr<ModelEdit> edit, std::vector<SelectionHandle> selectionBefore, std::vector<SelectionHandle> selectionAfter, std::function<qint64()> clock = std::function<qint64()>());
    ~EditCommand() override;

    void redo() override;
    void undo() override;

    // Says this edit is a property change: its text is "Change property <name> from <from> to
    // <to>", and when it merges with a later change of the same property the text is made again
    // from the first "from" and the last "to".
    void SetPropertyChange(const PropertyChange& change);

    // Edits with the same non-zero merge key merge with the next one made within a second.
    int id() const override;
    bool mergeWith(const QUndoCommand* pOther) override;

    const ModelEdit& Edit() const
    {
        return *mEdit;
    }

private:
    IEditHost* mHost = nullptr;
    std::unique_ptr<ModelEdit> mEdit;
    std::vector<SelectionHandle> mSelectionBefore;
    std::vector<SelectionHandle> mSelectionAfter;
    std::function<qint64()> mClock;
    qint64 mTime = 0;
    bool mHasPropertyChange = false;
    PropertyChange mPropertyChange;
};
