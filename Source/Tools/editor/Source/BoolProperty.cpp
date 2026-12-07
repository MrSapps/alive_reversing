#include "BoolProperty.hpp"

BoolProperty::BoolProperty(PropertyTreeWidget* pParent, bool& boolProperty, const char* pPropertyName)
    : PropertyTreeItemBase()
    , mBoolValue(boolProperty)
    , mPropertyName(pPropertyName)
    , mTree(pParent)
{
    // Save the value before the user changes it
    mOldValue = mBoolValue;

    mCheckBox = new QCheckBox(pParent);
    mCheckBox->setObjectName(QString("propertyEditor_%1").arg(mPropertyName));
    setText(0, mPropertyName);

    // Sync checkbox to correct state
    Refresh();

    connect(mCheckBox, &QCheckBox::toggled, this, [this](bool checked)
        {
            if (mOldValue != checked)
            {
                const auto text = [](bool value)
                {
                    return value ? QString("true") : QString("false");
                };
                const bool oldValue = mBoolValue;
                mTree->EditShown(
                    [&]()
                    {
                        mBoolValue = checked;
                    },
                    [&]()
                    {
                        return PropertyTreeWidget::FieldChange{mPropertyName, text(oldValue), text(mBoolValue)};
                    });
            }

            Refresh();
        });
}

QWidget* BoolProperty::GetEditorWidget(PropertyTreeWidget* /*pParent*/)
{
    return nullptr;
}

QWidget* BoolProperty::GetPersistentEditorWidget(PropertyTreeWidget* /*pParent*/)
{
    return mCheckBox;
}

void BoolProperty::Refresh()
{
    // Don't fire a signal when we set the value else it will trigger another undo action
    // which will call Refresh which will trigger another undo action which... you get the point.
    const QSignalBlocker blocker(mCheckBox);
    mCheckBox->setChecked(mBoolValue);
    mOldValue = mBoolValue;
}
