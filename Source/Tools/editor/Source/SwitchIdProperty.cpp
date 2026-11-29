#include "SwitchIdProperty.hpp"
#include "PropertyTreeWidget.hpp"
#include <QBrush>
#include <QComboBox>
#include <QLineEdit>
#include <QRegularExpression>
#include <algorithm>

SwitchIdProperty::SwitchIdProperty(PropertyTreeWidget* tree, SwitchId* field, std::vector<SwitchId>* list, const char* fieldName)
    : QObject(nullptr), PropertyTreeItemBase(), mTree(tree), mField(field), mList(list), mFieldName(QString::fromLatin1(fieldName))
{
    setText(0, mFieldName);
    Refresh();
}

QString SwitchIdProperty::TextOf(const SwitchId& id)
{
    return id.mName.empty() ? QString::number(id.mId) : QString::fromStdString(id.mName);
}

QString SwitchIdProperty::TextOf(const std::vector<SwitchId>& ids)
{
    QStringList parts;
    for (const SwitchId& id : ids)
    {
        parts << TextOf(id);
    }
    return parts.join(", ");
}

bool SwitchIdProperty::Parse(const QString& text, SwitchId& out)
{
    const QString t = text.trimmed();
    SwitchId id;
    bool isNumber = false;
    const int number = t.toInt(&isNumber);
    if (t.isEmpty())
    {
        out = SwitchId();
        return true;
    }
    if (isNumber)
    {
        if (number < 0 || number > 255)
        {
            return false;
        }
        id.mId = static_cast<u16>(number);
    }
    else
    {
        static const QRegularExpression valid("^[A-Za-z_][A-Za-z0-9_]*$");
        if (!valid.match(t).hasMatch())
        {
            return false;
        }
        id.mName = t.toStdString();
    }
    out = id;
    return true;
}

bool SwitchIdProperty::Parse(const QString& text, std::vector<SwitchId>& out)
{
    std::vector<SwitchId> ids;
    for (const QString& part : text.split(QRegularExpression("[,;\\s]+"), Qt::SkipEmptyParts))
    {
        SwitchId id;
        if (!Parse(part, id))
        {
            return false;
        }
        ids.push_back(id);
    }
    out = std::move(ids);
    return true;
}

QString SwitchIdProperty::CurrentText() const
{
    return mField ? TextOf(*mField) : TextOf(*mList);
}

QStringList SwitchIdProperty::Undeclared() const
{
    QStringList out;
    const std::vector<std::string> declared = mTree->GlobalSwitchNames();
    const auto check = [&](const SwitchId& id)
    {
        if (!id.mName.empty() && std::find(declared.begin(), declared.end(), id.mName) == declared.end())
        {
            out << QString::fromStdString(id.mName);
        }
    };
    if (mField)
    {
        check(*mField);
    }
    else
    {
        for (const SwitchId& id : *mList)
        {
            check(id);
        }
    }
    return out;
}

void SwitchIdProperty::Refresh()
{
    const QStringList bad = mTree->HasGlobalSwitchNames() ? Undeclared() : QStringList();
    setText(1, CurrentText() + (bad.isEmpty() ? QString() : tr(" (not declared)")));
    setForeground(1, bad.isEmpty() ? QBrush() : QBrush(QColor(220, 60, 60)));
    setToolTip(1, bad.isEmpty() ? tr("A level switch number (2 to 255), or the name of a global switch of the game node. 0 and 1 are no switch.")
                                : tr("The game does not declare %1: the engine reads it as no switch. Add it to the game node's switches, or pick one from the list.").arg(bad.join(", ")));
    if (mCombo && !mCombo->hasFocus())
    {
        mFilling = true;
        mCombo->setEditText(CurrentText());
        mFilling = false;
    }
}

void SwitchIdProperty::Commit(const QString& text)
{
    if (mFilling)
    {
        return;
    }
    SwitchId parsed;
    std::vector<SwitchId> parsedList;
    const bool ok = mField ? Parse(text, parsed) : Parse(text, parsedList);
    if (!ok)
    {
        Refresh(); // not a switch: back to what the field has
        if (mCombo)
        {
            mFilling = true;
            mCombo->setEditText(CurrentText());
            mFilling = false;
        }
        return;
    }
    const QString before = CurrentText();
    mTree->EditShown(
        [&]()
        {
            if (mField)
            {
                *mField = parsed;
            }
            else
            {
                *mList = parsedList;
            }
        },
        [&]()
        {
            return PropertyTreeWidget::FieldChange{mFieldName, before, CurrentText()};
        });
    Refresh();
}

QWidget* SwitchIdProperty::GetEditorWidget(PropertyTreeWidget* /*parent*/)
{
    mCombo = new QComboBox(mTree);
    mCombo->setObjectName(QString("propertyEditor_%1").arg(mFieldName));
    mCombo->setEditable(true);
    mCombo->setInsertPolicy(QComboBox::NoInsert);
    for (const std::string& name : mTree->GlobalSwitchNames())
    {
        mCombo->addItem(QString::fromStdString(name));
    }
    mCombo->setEditText(CurrentText());
    mCombo->setToolTip(tr("A level switch number, or the name of a global switch"));
    if (mList)
    {
        // a list: picking a name adds it to the entries instead of replacing them
        connect(mCombo, QOverload<int>::of(&QComboBox::activated), this, [this](int index)
            {
                QString text = CurrentText();
                text += (text.isEmpty() ? QString() : QString(", ")) + mCombo->itemText(index);
                Commit(text);
            });
    }
    else
    {
        connect(mCombo, QOverload<int>::of(&QComboBox::activated), this, [this](int index)
            {
                Commit(mCombo->itemText(index));
            });
    }
    connect(mCombo->lineEdit(), &QLineEdit::editingFinished, this, [this]()
        {
            Commit(mCombo->currentText());
        });
    connect(mCombo, &QWidget::destroyed, this, [this](QObject*)
        {
            mCombo = nullptr;
        });
    return mCombo;
}
