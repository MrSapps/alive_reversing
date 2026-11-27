#pragma once

#include "PropertyTreeItemBase.hpp"
#include "IntegerType.hpp"

class BigSpinBox;

class BasicTypeProperty final : public QObject, public PropertyTreeItemBase
{
    Q_OBJECT
public:
    BasicTypeProperty(IntegerType intType, void* pInteger, const char* pPropertyName, PropertyTreeWidget* pTree);

    QWidget* GetEditorWidget(PropertyTreeWidget* pParent) override;

    void Refresh() override;

private:
    IntegerType mIntType = IntegerType::Int_S16;
    void* mIntegerPtr = nullptr;
    const char* mPropertyName = nullptr;
    PropertyTreeWidget* mTree = nullptr;
    BigSpinBox* mSpinBox = nullptr;
    qint64 mOldValue = 0;
};
