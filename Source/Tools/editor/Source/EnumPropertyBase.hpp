#pragma once

#include "PropertyTreeItemBase.hpp"
#include "../../relive_lib/Types.hpp"
#include <QComboBox>


class EnumPropertyBase : public QObject, public PropertyTreeItemBase
{
    Q_OBJECT
public:
    EnumPropertyBase(void* pEnumValue, const char* fieldName, PropertyTreeWidget* pTree);

    QWidget* GetEditorWidget(PropertyTreeWidget* pParent) override;

    void Refresh() override;

    virtual QString VGetEnumName(s32 idx) const = 0;
    virtual void VPopulateEnumCombo(QComboBox* pCombo) = 0;
    virtual void VSetEnumFromIdx(s32 idx) = 0;
    // The index of the value the model holds now.
    virtual s32 VReadEnumIdx() const = 0;
protected:
    s32 mOldIdx = 0;
private:
    const char* mFieldName;
    PropertyTreeWidget* mTree = nullptr;
    QComboBox* mCombo = nullptr;
};
