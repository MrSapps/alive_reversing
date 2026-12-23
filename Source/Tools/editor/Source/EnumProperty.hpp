#pragma once

#include "EnumPropertyBase.hpp"
#include "ReflectedEnumProperties.hpp"

template<typename EnumType>
class EnumProperty final : public EnumPropertyBase
{
public:
    EnumProperty(EnumType& enumValue, const char* fieldName, PropertyTreeWidget* pTree)
     : EnumPropertyBase(&enumValue, fieldName, pTree)
     , mEnumValue(enumValue)
    {

    }

    QString VGetEnumName(s32 idx) const override
    {
        return EnumReflector<EnumType>::to_str(idx);
    }

    void VPopulateEnumCombo(QComboBox* pCombo) override
    {
        for (auto& item : EnumReflector<EnumType>::mArray)
        {
            pCombo->addItem(item.mName);
        }
    }

    void VSetEnumFromIdx(s32 idx) override
    {
        mOldIdx = idx;
        mEnumValue = EnumReflector<EnumType>::to_value(idx);
    }

    s32 VReadEnumIdx() const override
    {
        return EnumReflector<EnumType>::to_index(mEnumValue);
    }
private:
    EnumType& mEnumValue;
};
