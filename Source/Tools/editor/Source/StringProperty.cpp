#include "StringProperty.hpp"
#include "PropertyTreeWidget.hpp"
#include <QComboBox>
#include <QLineEdit>

StringProperty::StringProperty(PropertyTreeWidget* pTree, QTreeWidgetItem* pParent, QString propertyName, std::string* pProperty)
    : PropertyTreeItemBase(pParent, QStringList{ propertyName, pProperty->c_str() }), mProperty(pProperty),  mTree(pTree)
{
    mPrevValue = mProperty->c_str();
}

QWidget* StringProperty::GetEditorWidget(PropertyTreeWidget* pParent)
{
    auto edit = new QLineEdit(pParent);
    edit->setObjectName(QString("propertyEditor_%1").arg(text(0)));
    edit->setText(mProperty->c_str());
    edit->setMaxLength(20);

    connect(edit, &QLineEdit::editingFinished, this, [this, edit, pParent]() 
        {
            if (mPrevValue != edit->text())
            {
                if (!edit->text().isEmpty())
                {
                    const QString oldValue = mPrevValue;
                    const QString newValue = edit->text();
                    mTree->EditShown(
                        [&]()
                        {
                            *mProperty = newValue.toStdString();
                        },
                        [&]()
                        {
                            return PropertyTreeWidget::FieldChange{text(0).trimmed(), oldValue, newValue};
                        });
                    mPrevValue = mProperty->c_str();
                    pParent->setItemWidget(this, 1, nullptr);
                }
            }
        });

    return edit;
}

void StringProperty::Refresh()
{
    setText(1, mProperty->c_str());
    mPrevValue = mProperty->c_str();
}
