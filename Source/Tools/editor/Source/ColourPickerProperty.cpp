#include "ColourPickerProperty.hpp"
#include "PropertyTreeWidget.hpp"
#include <QColorDialog>

static void UpdateLabelColour(QLabel* l, const RGB16& rgb)
{
    l->setStyleSheet("QLabel { background-color : rgba("+ QString("%1,%2,%3,255").arg(rgb.r).arg(rgb.g).arg(rgb.b) +"); }");
}

static QLabel* MakeLabel(QWidget* pParent, const RGB16& rgb)
{
    QLabel* l = new QLabel(pParent);
    l->setAutoFillBackground(true);
    UpdateLabelColour(l, rgb);
    return l;
}

static QString RGB16ToString(const RGB16& rgb)
{
    return QString("%1,%2,%3").arg(rgb.r).arg(rgb.g).arg(rgb.b);
}

static RGB16 QColorToRGB16(const QColor& qcolor)
{
    RGB16 rgb;
    rgb.r = qcolor.red();
    rgb.g = qcolor.green();
    rgb.b = qcolor.blue();

    return rgb;
}

ColourPickerProperty::ColourPickerProperty(PropertyTreeWidget* pParent, RGB16& pProperty, const char* pPropertyName)
    : PropertyTreeItemBase(pParent)
    , mProperty(pProperty)
    , mPropertyName(pPropertyName)
    , mTree(pParent)
{
    setText(0, mPropertyName);
    mLabel = MakeLabel(pParent, mProperty);
}

QWidget* ColourPickerProperty::GetEditorWidget(PropertyTreeWidget* pParent)
{
    auto colorDialog = new QColorDialog(pParent);
    colorDialog->setObjectName(QString("propertyEditor_%1").arg(mPropertyName));
    connect(colorDialog, &QColorDialog::colorSelected, this, [this](const QColor& color)
    {
        const RGB16 oldValue = mProperty;
        const RGB16 newValue = QColorToRGB16(color);
        mTree->EditShown(
            [&]()
            {
                mProperty = newValue;
            },
            [&]()
            {
                return PropertyTreeWidget::FieldChange{text(0), RGB16ToString(oldValue), RGB16ToString(mProperty)};
            });
        Refresh();
    });
    colorDialog->open(); // This opens a blocking dialog that is auto deleted when the user closes it

    // Although we just created a blocking dialog we don't want to set it as the tree widget
    return nullptr;
}

QWidget* ColourPickerProperty::GetPersistentEditorWidget(PropertyTreeWidget* /*pParent*/)
{
    // The persistent widget that shows the active colour
    return mLabel;
}

void ColourPickerProperty::Refresh()
{
    UpdateLabelColour(mLabel, mProperty);
}
