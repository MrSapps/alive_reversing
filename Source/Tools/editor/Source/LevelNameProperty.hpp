#pragma once

#include "PropertyTreeItemBase.hpp"
#include "../../relive_lib/MapWrapper.hpp"
#include <QObject>

class QComboBox;

// A field that holds a level (a door's next level, a well's destination level, a bird portal's exit level, a hand stone's levels): a drop-down you can type into, listing the original game's levels and the
// levels of the open mod (LevelList). The file holds the level's NAME. A name nobody has declared stays as typed and is shown in red ("not a level of the game or the mod": the engine would make it a new
// level with no files), exactly as an undeclared global switch is.
class LevelNameProperty final : public QObject, public PropertyTreeItemBase
{
    Q_OBJECT

public:
    LevelNameProperty(PropertyTreeWidget* tree, EReliveLevelIds* field, const char* fieldName);

    QWidget* GetEditorWidget(PropertyTreeWidget* parent) override;
    void Refresh() override;

    static QString NameOf(EReliveLevelIds level);
    static EReliveLevelIds LevelOf(const QString& name);

private:
    void Commit(const QString& text);

    PropertyTreeWidget* mTree = nullptr;
    EReliveLevelIds* mField = nullptr;
    QString mFieldName;
    QComboBox* mCombo = nullptr;
    bool mFilling = false;
};
