#include "StringProperty.hpp"
#include "ChangeStringPropertyCommand.hpp"
#include <QComboBox>
#include <QLineEdit>

StringProperty::StringProperty(QUndoStack& undoStack, QTreeWidgetItem* pParent, QString propertyName, std::string* pProperty)
    : PropertyTreeItemBase(pParent, QStringList{ propertyName, pProperty->c_str() }), mProperty(pProperty),  mUndoStack(undoStack)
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
                    mUndoStack.push(new ChangeStringPropertyCommand(pParent, mProperty, text(0), mPrevValue, edit->text()));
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
}
