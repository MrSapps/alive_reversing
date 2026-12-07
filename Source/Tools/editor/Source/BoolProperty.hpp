#pragma once

#include "PropertyTreeItemBase.hpp"
#include <QCheckBox>

class BoolProperty final : public QObject, public PropertyTreeItemBase
{
    Q_OBJECT
public:

    BoolProperty(PropertyTreeWidget* pParent, bool& boolProperty, const char* pPropertyName);

    QWidget* GetEditorWidget(PropertyTreeWidget* pParent) override;
    QWidget* GetPersistentEditorWidget(PropertyTreeWidget* pParent) override;


    void Refresh() override;

private:
    bool mOldValue = false;
    bool& mBoolValue;
    const char* mPropertyName = nullptr;
    PropertyTreeWidget* mTree = nullptr;
    QCheckBox* mCheckBox = nullptr;
};
