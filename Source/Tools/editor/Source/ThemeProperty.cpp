#include "ThemeProperty.hpp"
#include "PropertyTreeWidget.hpp"
#include <QBrush>
#include <QComboBox>
#include <QHBoxLayout>
#include <QPushButton>
#include <algorithm>

ThemeProperty::ThemeProperty(PropertyTreeWidget* tree, std::string* field, const char* fieldName, ThemedType type)
    : QObject(nullptr), PropertyTreeItemBase(), mTree(tree), mField(field), mFieldName(QString::fromLatin1(fieldName)), mType(type)
{
    setText(0, mFieldName);
    Refresh();
}

ThemeProperty::ThemeProperty(PropertyTreeWidget* tree, std::string* field, const char* fieldName, std::vector<std::string> choices)
    : QObject(nullptr), PropertyTreeItemBase(), mTree(tree), mField(field), mFieldName(QString::fromLatin1(fieldName)), mChoices(std::move(choices)), mFixed(true)
{
    setText(0, mFieldName);
    Refresh();
}

std::vector<std::string> ThemeProperty::Names() const
{
    return mFixed ? mChoices : mTree->ThemeNames(mType);
}

void ThemeProperty::Refresh()
{
    const std::vector<std::string> found = Names();
    bool missing = false;
    Entries(found, *mField, missing);
    setText(1, QString::fromStdString(*mField) + (missing ? tr(" (not found)") : QString()));
    setForeground(1, missing ? QBrush(QColor(220, 60, 60)) : QBrush());
    setToolTip(1, missing ? tr("No theme of this name in the game data or the mod: the object's picture cannot be found. The value is kept; pick one from the list, or add the theme.") : QString());
    if (mCombo)
    {
        FillCombo();
    }
}

void ThemeProperty::FillCombo()
{
    mFilling = true;
    mCombo->clear();
    bool missing = false;
    const std::vector<std::string> entries = Entries(Names(), *mField, missing);
    int current = -1;
    for (std::size_t i = 0; i < entries.size(); i++)
    {
        const bool isMissing = missing && i + 1 == entries.size();
        mCombo->addItem(QString::fromStdString(entries[i]) + (isMissing ? tr(" (not found)") : QString()), QString::fromStdString(entries[i]));
        if (isMissing)
        {
            mCombo->setItemData(static_cast<int>(i), QBrush(QColor(220, 60, 60)), Qt::ForegroundRole);
        }
        if (entries[i] == *mField)
        {
            current = static_cast<int>(i);
        }
    }
    mCombo->setCurrentIndex(current);
    mFilling = false;
}

QWidget* ThemeProperty::GetEditorWidget(PropertyTreeWidget* /*parent*/)
{
    auto* holder = new QWidget(mTree);
    holder->setObjectName(QString("propertyEditorHolder_%1").arg(mFieldName));
    auto* layout = new QHBoxLayout(holder);
    layout->setContentsMargins(0, 0, 0, 0);
    mCombo = new QComboBox(holder);
    mCombo->setObjectName(QString("propertyEditor_%1").arg(mFieldName));
    mRefresh = new QPushButton(tr("Refresh"), holder);
    mRefresh->setVisible(!mFixed);
    mRefresh->setObjectName(QString("propertyEditor_%1_refresh").arg(mFieldName));
    mRefresh->setToolTip(tr("Look for themes again (in the game data and the open mod); the value stays"));
    layout->addWidget(mCombo, 1);
    layout->addWidget(mRefresh);
    FillCombo();

    connect(mCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int index)
    {
        if (mFilling || index < 0)
        {
            return;
        }
        const std::string newValue = mCombo->itemData(index).toString().toStdString();
        if (newValue == *mField)
        {
            return;
        }
        const std::string oldValue = *mField;
        mTree->EditShown(
            [&]()
            {
                *mField = newValue;
            },
            [&]()
            {
                return PropertyTreeWidget::FieldChange{mFieldName, QString::fromStdString(oldValue), QString::fromStdString(newValue)};
            });
        Refresh();
    });
    connect(mRefresh, &QPushButton::clicked, this, [this]()
    {
        // Scans again; the combo keeps the field's value (a vanished one is shown as an error, not dropped)
        Refresh();
    });
    connect(holder, &QWidget::destroyed, this, [this](QObject*)
    {
        mCombo = nullptr;
        mRefresh = nullptr;
    });
    return holder;
}
