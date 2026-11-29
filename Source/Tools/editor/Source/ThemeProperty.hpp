#pragma once

#include "PropertyTreeItemBase.hpp"
#include "../../relive_lib/Themes.hpp"
#include <QObject>
#include <algorithm>
#include <functional>
#include <string>
#include <vector>

class QComboBox;
class QPushButton;

// A string field chosen from a list that is found on disk (the themes of a door, a lift ...): a drop-down, not free text, with a button that scans the data again and keeps the value the field
// has. A value that is not in the list any more (a theme of a mod that was removed, or one typed into the json) stays shown, marked as an error, and is not dropped. The change goes through the
// model like any property (one undo step, "Change property Theme from X to Y"; not merged with the next, like the enums), and the object's sprite follows it.
class ThemeProperty final : public QObject, public PropertyTreeItemBase
{
    Q_OBJECT

public:
    ThemeProperty(PropertyTreeWidget* tree, std::string* field, const char* fieldName, ThemedType type);
    // A fixed list (no Refresh button: nothing on disk to look for)
    ThemeProperty(PropertyTreeWidget* tree, std::string* field, const char* fieldName, std::vector<std::string> choices);

    QWidget* GetEditorWidget(PropertyTreeWidget* parent) override;
    void Refresh() override;

    // The names the drop-down offers for what is on disk now and the value the field has (shown last, as missing, when the disk has no such theme)
    static std::vector<std::string> Entries(const std::vector<std::string>& found, const std::string& current, bool& currentMissing)
    {
        std::vector<std::string> entries = found;
        currentMissing = !current.empty() && std::find(found.begin(), found.end(), current) == found.end();
        if (currentMissing)
        {
            entries.push_back(current);
        }
        return entries;
    }

private:
    void FillCombo();

    PropertyTreeWidget* mTree = nullptr;
    std::string* mField = nullptr;
    QString mFieldName;
    ThemedType mType = ThemedType::eDoor;
    // Set for a fixed list
    std::vector<std::string> mChoices;
    bool mFixed = false;
    std::vector<std::string> Names() const;
    QComboBox* mCombo = nullptr;
    QPushButton* mRefresh = nullptr;
    bool mFilling = false;
};
