#pragma once

#include <QUndoCommand>
#include <functional>
#include <memory>
#include <vector>
#include "SelectionHandle.hpp"
#include "PropertyChange.hpp"

class Model;
class ModelEdit;
class Selection;

// The undo command for a model edit: redo() and undo() play the edit back with Model::Apply and
// then set the selection the edit leaves behind. It refers to the model and the tab's selection and
// to nothing else: no tab, scene, widget, scene item or field pointer, only handles. The views
// (scene, property editor, mod tree) follow the model and the selection through their
// notifications. The tab must clear its undo stack before its model and selection are destroyed. Applying a side that is already current
// does nothing, so there is no "first redo" special case: the edit is made in a transaction first
// and the push's redo() finds the model already there.
class EditCommand final : public QUndoCommand
{
public:
    // The clock is only used to decide whether two edits with the same merge key were made close
    // enough together to merge (a test can drive it); it returns milliseconds.
    EditCommand(Model& model, Selection& selection, std::unique_ptr<ModelEdit> edit, std::vector<SelectionHandle> selectionBefore, std::vector<SelectionHandle> selectionAfter, std::function<qint64()> clock = std::function<qint64()>());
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
    void SelectAfterApply(const std::vector<SelectionHandle>& wanted);

    Model& mModel;
    Selection& mSelection;
    std::unique_ptr<ModelEdit> mEdit;
    std::vector<SelectionHandle> mSelectionBefore;
    std::vector<SelectionHandle> mSelectionAfter;
    std::function<qint64()> mClock;
    qint64 mTime = 0;
    bool mHasPropertyChange = false;
    PropertyChange mPropertyChange;
};
