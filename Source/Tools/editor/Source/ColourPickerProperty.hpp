#pragma once

#include <QLabel>
#include "PropertyTreeItemBase.hpp"
#include "../../../relive_lib/RGB16.hpp"

class ColourPickerProperty final : public QObject, public PropertyTreeItemBase
{
    Q_OBJECT
public:
    ColourPickerProperty(PropertyTreeWidget* pParent, RGB16& pProperty, const char* pPropertyName);

    QWidget* GetEditorWidget(PropertyTreeWidget* pParent) override;
    QWidget* GetPersistentEditorWidget(PropertyTreeWidget* pParent) override;
    bool HasBothWidgets() const override { return true; }

    void Refresh() override;


private:
    RGB16& mProperty;
    const char* mPropertyName = nullptr;
    PropertyTreeWidget* mTree = nullptr;
    QLabel* mLabel = nullptr;
    QWidget* mContainer = nullptr;
    class QSpinBox* mSpins[3] = {nullptr, nullptr, nullptr};
};
