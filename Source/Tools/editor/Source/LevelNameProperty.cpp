#include "LevelNameProperty.hpp"
#include "PropertyTreeWidget.hpp"
#include "../../relive_lib/LevelRegistry.hpp"
#include <QBrush>
#include <QComboBox>
#include <QLineEdit>
#include <QRegularExpression>
#include <nlohmann/json.hpp>

LevelNameProperty::LevelNameProperty(PropertyTreeWidget* tree, EReliveLevelIds* field, const char* fieldName)
    : QObject(nullptr), PropertyTreeItemBase(), mTree(tree), mField(field), mFieldName(QString::fromLatin1(fieldName))
{
    setText(0, mFieldName);
    Refresh();
}

QString LevelNameProperty::NameOf(EReliveLevelIds level)
{
    const nlohmann::json j = level;
    return j.is_string() ? QString::fromStdString(j.get<std::string>()) : QString();
}

EReliveLevelIds LevelNameProperty::LevelOf(const QString& name)
{
    // the json reader of a level is its name (a name nobody declared makes a new level: nothing a file says is lost)
    const nlohmann::json j = name.toStdString();
    return j.get<EReliveLevelIds>();
}

void LevelNameProperty::Refresh()
{
    const QString name = NameOf(*mField);
    const bool known = !mTree->HasLevelNames() || name == QLatin1String("none") || mTree->LevelNames().contains(name);
    setText(1, name + (known ? QString() : tr(" (not a level)")));
    setForeground(1, known ? QBrush() : QBrush(QColor(220, 60, 60)));
    setToolTip(1, known ? tr("A level of the game or of the open mod (the file holds its name)")
                        : tr("No level of the game or of the open mod has this name: the engine would make a new level with no files. The value is kept; pick one from the list, or make the level in the mod tree."));
    if (mCombo && !mCombo->hasFocus())
    {
        mFilling = true;
        mCombo->setEditText(name);
        mFilling = false;
    }
}

void LevelNameProperty::Commit(const QString& text)
{
    if (mFilling)
    {
        return;
    }
    static const QRegularExpression valid("^[A-Za-z0-9_]+$");
    const QString name = text.trimmed();
    if (!valid.match(name).hasMatch())
    {
        Refresh(); // not a level name: back to what the field has
        if (mCombo)
        {
            mFilling = true;
            mCombo->setEditText(NameOf(*mField));
            mFilling = false;
        }
        return;
    }
    const EReliveLevelIds level = LevelOf(name);
    if (level == *mField)
    {
        return;
    }
    const QString before = NameOf(*mField);
    mTree->EditShown(
        [&]()
        {
            *mField = level;
        },
        [&]()
        {
            return PropertyTreeWidget::FieldChange{mFieldName, before, NameOf(*mField)};
        });
    Refresh();
}

QWidget* LevelNameProperty::GetEditorWidget(PropertyTreeWidget* /*parent*/)
{
    mCombo = new QComboBox(mTree);
    mCombo->setObjectName(QString("propertyEditor_%1").arg(mFieldName));
    mCombo->setEditable(true);
    mCombo->setInsertPolicy(QComboBox::NoInsert);
    mCombo->addItem(QStringLiteral("none"));
    mCombo->addItems(mTree->LevelNames());
    mCombo->setEditText(NameOf(*mField));
    connect(mCombo, QOverload<int>::of(&QComboBox::activated), this, [this](int index)
        {
            Commit(mCombo->itemText(index));
        });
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
