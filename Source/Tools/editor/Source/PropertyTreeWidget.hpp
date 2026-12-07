#pragma once

#include <QTreeWidget>
#include <QCoreApplication>
#include <cstdint>
#include <functional>
#include <memory>
#include "PropertyChange.hpp"
#include "SelectionHandle.hpp"

class PropertyTreeItemBase;
class EditorTab;
class PropertyTreeObserver;
class LevelDocument;
enum class ThemedType;

inline const QString kIndent("    ");

// Shows the properties of one model entity (a map object or a collision line, held as a handle)
// and writes edits back through the model. It follows the model: its rows refresh when the model
// says the shown entity changed (an edit, an undo, a drag) and it empties when the entity is
// removed. It holds no item and no command holds it.
class PropertyTreeWidget : public QTreeWidget
{
    Q_DECLARE_TR_FUNCTIONS(PropertyTreeWidget)

public:
    explicit PropertyTreeWidget(QWidget* pParent = nullptr);
    ~PropertyTreeWidget();

    using FieldChange = PropertyChange;

    void Init(EditorTab* pTab);
    // A panel with no tab behind it: it shows a level's values (ShowLevel)
    void InitForLevel();
    // Shows the values of a level (nullptr: nothing); edits go to that document, with its own undo stack
    void ShowLevel(LevelDocument* pLevel);
    // Stops listening to the model. The tab calls it while the model is still there: the widget is
    // destroyed after the tab's own members, the model among them.
    void StopFollowingModel();

    void Populate(const SelectionHandle& handle);
    void DePopulate();

    // The themes the data has for a type (the game's and the open mod's, scanned on each call: Refresh looks again)
    std::vector<std::string> ThemeNames(ThemedType type) const;
    // The game node's global switch names (what a switch field's drop-down offers); HasGlobalSwitchNames: the game node's list is known (a mod is open)
    // The levels a level field offers (the game's and the open mod's); HasLevelNames: they are known (a mod is open or the data is found)
    QStringList LevelNames() const;
    bool HasLevelNames() const;
    std::vector<std::string> GlobalSwitchNames() const;
    bool HasGlobalSwitchNames() const;

    // One undo step that changes the shown entity. `write` writes the field (through a pointer into
    // the entity, which stays valid for as long as the entity lives); the model keeps the result
    // inside its rules. `describe` is called afterwards and says what changed, for the history
    // text, so it can show the value as clamped. Nothing is recorded if the entity ends up as it
    // was. Edits with the same non-zero mergeKey made within a second merge into one entry.
    // Returns false if nothing is shown.
    bool EditShown(const std::function<void()>& write, const std::function<FieldChange()>& describe, std::uintptr_t mergeKey = 0);

private:
    friend class PropertyTreeObserver;
    void RefreshRows();
    void SetUp();

    EditorTab* mTab = nullptr;
    SelectionHandle mShown;
    // Nothing is selected: the rows are the path's own properties
    bool mShowingPath = false;
    LevelDocument* mLevel = nullptr;
    QMetaObject::Connection mLevelConnection;
    std::unique_ptr<PropertyTreeObserver> mObserver;
};
