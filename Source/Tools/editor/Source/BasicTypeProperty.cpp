#include "BasicTypeProperty.hpp"
#include "BigSpinBox.hpp"
#include "../../relive_lib/Types.hpp"

static qint64 ReadInt(IntegerType intType, void* intPtr)
{
    switch (intType)
    {
        case IntegerType::Int_S16:
        return *reinterpret_cast<s16*>(intPtr);

        case IntegerType::Int_U16:
        return *reinterpret_cast<u16*>(intPtr);

        case IntegerType::Int_S32:
        return *reinterpret_cast<s32*>(intPtr);

        case IntegerType::Int_U32:
        return *reinterpret_cast<u32*>(intPtr);
    }

    return 0; // rip
}

static void WriteInt(IntegerType intType, void* intPtr, qint64 value)
{
    switch (intType)
    {
        case IntegerType::Int_S16:
        *reinterpret_cast<s16*>(intPtr) = static_cast<s16>(value);
        break;

        case IntegerType::Int_U16:
        *reinterpret_cast<u16*>(intPtr) = static_cast<u16>(value);
        break;

        case IntegerType::Int_S32:
        *reinterpret_cast<s32*>(intPtr) = static_cast<s32>(value);
        break;

        case IntegerType::Int_U32:
        *reinterpret_cast<u32*>(intPtr) = static_cast<u32>(value);
        break;
    }
}

BasicTypeProperty::BasicTypeProperty(IntegerType intType, void* pInteger, const char* pPropertyName, PropertyTreeWidget* pTree)
    : PropertyTreeItemBase()
    , mIntType(intType)
    , mIntegerPtr(pInteger)
    , mPropertyName(pPropertyName)
    , mTree(pTree)
{
    setText(0, mPropertyName); // TODO: Add text indent
    this->Refresh();
}

QWidget* BasicTypeProperty::GetEditorWidget(PropertyTreeWidget* pParent)
{
    mSpinBox = new BigSpinBox(pParent);
    // Named so automation can reach it (see the "click_tree_item"/"set_value" automation
    // commands) - this widget only exists transiently once the user clicks into this property's
    // row, so it has no fixed identity otherwise.
    mSpinBox->setObjectName(QString("propertyEditor_%1").arg(mPropertyName));


    switch(mIntType)
    {
        case IntegerType::Int_S16:
            mSpinBox->setMax(std::numeric_limits<s16>::max());
            mSpinBox->setMin(std::numeric_limits<s16>::min());
            break;

        case IntegerType::Int_U16:
            mSpinBox->setMax(std::numeric_limits<u16>::max());
            mSpinBox->setMin(std::numeric_limits<u16>::min());
            break;

        case IntegerType::Int_S32:
            mSpinBox->setMax(std::numeric_limits<s32>::max());
            mSpinBox->setMin(std::numeric_limits<s32>::min());
            break;

        case IntegerType::Int_U32:
            mSpinBox->setMax(std::numeric_limits<u32>::max());
            mSpinBox->setMin(std::numeric_limits<u32>::min());
            break;
    }
    mSpinBox->setValue(ReadInt(mIntType, mIntegerPtr));

    mOldValue = ReadInt(mIntType, mIntegerPtr);

    connect(mSpinBox, &BigSpinBox::valueChanged, this, [pParent, this](qint64 newValue, bool closeEditor)
        {
            if (mOldValue != newValue)
            {
                // One undo step that writes the value through the model, which keeps it inside the
                // map and so can change it: the text says what ended up stored. Steps of the same
                // field made within a second merge (the key is the field). A change the model
                // takes back completely records nothing.
                const qint64 oldValue = ReadInt(mIntType, mIntegerPtr);
                mTree->EditShown(
                    [&]()
                    {
                        WriteInt(mIntType, mIntegerPtr, newValue);
                    },
                    [&]()
                    {
                        return PropertyTreeWidget::FieldChange{mPropertyName, QString::number(oldValue), QString::number(ReadInt(mIntType, mIntegerPtr))};
                    },
                    reinterpret_cast<std::uintptr_t>(mIntegerPtr));

                // Whatever the model did to the value, the row and the open spin box show what is
                // stored (a notification only comes when something changed).
                Refresh();
            }

            if (closeEditor)
            {
                pParent->setItemWidget(this, 1, nullptr);
            }
        });

    connect(mSpinBox, &BigSpinBox::destroyed, this, [this](QObject*)
        {
            this->mSpinBox = nullptr;
        });

    return mSpinBox;
}

void BasicTypeProperty::Refresh()
{
    // Also resync mOldValue - not just the displayed text/spin box - to whatever the model
    // actually holds now: it is what the next edit is compared against to decide whether anything
    // changed.
    const qint64 currentValue = ReadInt(mIntType, mIntegerPtr);
    setText(1, QString::number(currentValue));

    if (mSpinBox)
    {
        mSpinBox->setValue(currentValue, false);
    }

    mOldValue = currentValue;
}
