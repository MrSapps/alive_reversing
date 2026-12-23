#pragma once

#include "PropertyTreeItemBase.hpp"
#include "../../relive_lib/SwitchId.hpp"
#include <QObject>
#include <string>
#include <vector>

class QComboBox;

// A switch field: a level switch number, or the name of one of the game's global switches (the game node's list). One drop-down you can type into: the global names are its entries, a number is typed.
// A list of them (a bird portal's movie switches) is the same editor with the entries separated by commas. A name the game does not declare stays as it is, shown in red: the engine reads it as no
// switch. Written so that every TLV field that becomes a SwitchId shows up with it: the reflector chooses this for any SwitchId.
class SwitchIdProperty final : public QObject, public PropertyTreeItemBase
{
    Q_OBJECT

public:
    // `field` or `list` (one of them)
    SwitchIdProperty(PropertyTreeWidget* tree, SwitchId* field, std::vector<SwitchId>* list, const char* fieldName);

    QWidget* GetEditorWidget(PropertyTreeWidget* parent) override;
    void Refresh() override;

    // "12" or "paramonia_done" (an empty or 0 number is "0"); a list as "12, beat_a"
    static QString TextOf(const SwitchId& id);
    static QString TextOf(const std::vector<SwitchId>& ids);
    // false if the text is not a switch: a number outside 0 to 255, or a name with other characters than letters, digits and _
    static bool Parse(const QString& text, SwitchId& out);
    static bool Parse(const QString& text, std::vector<SwitchId>& out);

private:
    QString CurrentText() const;
    // The names of the list that the game does not declare (when the game node knows its list)
    QStringList Undeclared() const;
    void Commit(const QString& text);

    PropertyTreeWidget* mTree = nullptr;
    SwitchId* mField = nullptr;
    std::vector<SwitchId>* mList = nullptr;
    QString mFieldName;
    QComboBox* mCombo = nullptr;
    bool mFilling = false;
};
