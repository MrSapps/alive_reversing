#include "ColourPickerProperty.hpp"
#include "PropertyTreeWidget.hpp"
#include <QSignalBlocker>

#include "../../../relive_lib/ShadowZoneColour.hpp"
#include <QHBoxLayout>
#include <QSpinBox>

// The three numbers of a shadow zone's colour are signed amounts added to the object's colour (see ShadowZoneColour), not a colour of their own: the swatch shows what a white sprite in the middle of the
// zone is drawn with, and the numbers (-255 to 255) are what is edited
static void UpdateLabelColour(QLabel* l, const RGB16& rgb)
{
    l->setStyleSheet("QLabel { background-color : rgba(" + QString("%1,%2,%3,255").arg(ShadowZoneColour::LitWhite(rgb.r)).arg(ShadowZoneColour::LitWhite(rgb.g)).arg(ShadowZoneColour::LitWhite(rgb.b)) + "); }");
    l->setToolTip(QObject::tr("The colour a white sprite in the middle of the zone is drawn with. The numbers are added to the sprite's own colour (127 on each channel is no change), so they can be negative: darker."));
}

static QString RGB16ToString(const RGB16& rgb)
{
    return QString("%1,%2,%3").arg(rgb.r).arg(rgb.g).arg(rgb.b);
}

ColourPickerProperty::ColourPickerProperty(PropertyTreeWidget* pParent, RGB16& pProperty, const char* pPropertyName)
    : PropertyTreeItemBase(pParent)
    , mProperty(pProperty)
    , mPropertyName(pPropertyName)
    , mTree(pParent)
{
    setText(0, mPropertyName);
    mContainer = new QWidget(pParent);
    auto* layout = new QHBoxLayout(mContainer);
    layout->setContentsMargins(0, 0, 0, 0);
    mLabel = new QLabel(mContainer);
    mLabel->setAutoFillBackground(true);
    mLabel->setMinimumWidth(40);
    layout->addWidget(mLabel);
    const char* names[3] = {"r", "g", "b"};
    s16* values[3] = {&mProperty.r, &mProperty.g, &mProperty.b};
    for (int i = 0; i < 3; ++i)
    {
        auto* spin = new QSpinBox(mContainer);
        spin->setRange(-255, 255);
        spin->setValue(*values[i]);
        spin->setObjectName(QString("propertyEditor_%1_%2").arg(mPropertyName, names[i]));
        spin->setPrefix(QString("%1 ").arg(names[i]));
        mSpins[i] = spin;
        layout->addWidget(spin);
        connect(spin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, i, values](int value)
        {
            if (*values[i] == value)
            {
                return;
            }
            const RGB16 oldValue = mProperty;
            mTree->EditShown(
                [&]()
                {
                    *values[i] = static_cast<s16>(value);
                },
                [&]()
                {
                    return PropertyTreeWidget::FieldChange{text(0), RGB16ToString(oldValue), RGB16ToString(mProperty)};
                });
            Refresh();
        });
    }
    UpdateLabelColour(mLabel, mProperty);
}

QWidget* ColourPickerProperty::GetEditorWidget(PropertyTreeWidget* /*pParent*/)
{
    return nullptr; // (the numbers beside the swatch are edited in place)
}

QWidget* ColourPickerProperty::GetPersistentEditorWidget(PropertyTreeWidget* /*pParent*/)
{
    // The persistent widget that shows the active colour
    return mContainer;
}

void ColourPickerProperty::Refresh()
{
    UpdateLabelColour(mLabel, mProperty);
    const s16 values[3] = {mProperty.r, mProperty.g, mProperty.b};
    for (int i = 0; i < 3; ++i)
    {
        QSignalBlocker block(mSpins[i]);
        mSpins[i]->setValue(values[i]);
    }
}
