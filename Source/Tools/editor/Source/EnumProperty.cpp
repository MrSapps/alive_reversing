#include "../../relive_lib/Types.hpp"
#include "EnumProperty.hpp"
#include "PropertyTreeWidget.hpp"
#include <QComboBox>

EnumPropertyBase::EnumPropertyBase(void* /*pEnumValue*/, const char* fieldName, PropertyTreeWidget* pTree)
    : PropertyTreeItemBase()
    , mFieldName(fieldName)
    , mTree(pTree)
{
    setText(0, mFieldName);
}

QWidget* EnumPropertyBase::GetEditorWidget(PropertyTreeWidget* /*pParent*/)
{
    mCombo = new QComboBox(mTree);
    mCombo->setObjectName(QString("propertyEditor_%1").arg(mFieldName));
    VPopulateEnumCombo(mCombo);
    Refresh();

    connect(mCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int newIndex)
        {
            if (newIndex != -1 && mOldIdx != newIndex)
            {
                const s32 oldIdx = mOldIdx;
                mTree->EditShown(
                    [&]()
                    {
                        VSetEnumFromIdx(newIndex);
                    },
                    [&]()
                    {
                        return PropertyTreeWidget::FieldChange{mFieldName, VGetEnumName(oldIdx), VGetEnumName(newIndex)};
                    });
                Refresh();
            }
        });

    connect(mCombo, &QComboBox::destroyed, this, [this](QObject*)
        {
            this->mCombo = nullptr;
        });
    return mCombo;
}

void EnumPropertyBase::Refresh()
{
    // Take the index from the model: it is what is stored, whoever changed it (an edit, an undo).
    mOldIdx = VReadEnumIdx();

    // Update the text to match the enum value via its index
    setText(1, VGetEnumName(mOldIdx));

    if (mCombo)
    {
        // If the combo is open then set the correct item in the drop down
        mCombo->setCurrentIndex(mOldIdx);
    }
}
