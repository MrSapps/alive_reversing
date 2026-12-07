#include "PropertyTreeWidget.hpp"
#include "SwitchIdProperty.hpp"
#include "LevelNameProperty.hpp"
#include "PropertyTreeItemBase.hpp"
#include "EditorTab.hpp"
#include "LevelDocument.hpp"
#include "EditorGraphicsScene.hpp"
#include "PendingEdit.hpp"
#include "CollisionObject.hpp"
#include "Model.hpp"
#include "StringProperty.hpp"
#include "ReadOnlyStringProperty.hpp"
#include "BasicTypeProperty.hpp"
#include "BoolProperty.hpp"
#include "EnumProperty.hpp"
#include "ThemeProperty.hpp"
#include "PathProperties.hpp"
#include "EditorCamera.hpp"
#include "SpriteLoader.hpp"
#include <QHeaderView>
#include <QDebug>
#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"
#include "ColourPickerProperty.hpp"
#include "StringProperty.hpp"

class PropertyCreator final : public IReflector
{
private:
    template<typename EnumType>
    void AddEnumProperty(const char* fieldName, EnumType& field)
    {
        auto property = new EnumProperty<std::remove_reference_t<decltype(field)>>(field, fieldName, mPropertyTree);
        property->Refresh();
        mCreatedProperties.append(property);
    }

    // A level: a drop-down of the game's and the mod's levels (LevelList), not the fixed list of the original 28
    void AddEnumProperty(const char* fieldName, EReliveLevelIds& field)
    {
        mCreatedProperties.append(new LevelNameProperty(mPropertyTree, &field, fieldName));
    }

public:
    explicit PropertyCreator(PropertyTreeWidget* pTree)
     : mPropertyTree(pTree)
    {
    }

#define RELIVE_EDITOR_PROPERTY_ENUM_VISIT(enumName)         \
    void Visit(const char* fieldName, enumName& field) override \
    {                                                       \
        AddEnumProperty(fieldName, field);                  \
    }
    RELIVE_EDITOR_ENUM_FIELD_TYPES(RELIVE_EDITOR_PROPERTY_ENUM_VISIT)
#undef RELIVE_EDITOR_PROPERTY_ENUM_VISIT

    void Visit(const char* fieldName, RGB16& field) override
    {
        mCreatedProperties.append(new ColourPickerProperty(mPropertyTree, field, fieldName));
    }

    void Visit(const char* fieldName, ReliveTypes& field) override
    {
        mCreatedProperties.append(new ReadOnlyStringProperty(nullptr, fieldName, EnumReflector<ReliveTypes>::to_str(EnumReflector<ReliveTypes>::to_index(field))));
    }

    void Visit(const char* fieldName, bool& field) override
    {
        mCreatedProperties.append(new BoolProperty(mPropertyTree, field, fieldName));
    }

    void Visit(const char* fieldName, u16& field) override
    {
        mCreatedProperties.append(new BasicTypeProperty(IntegerType::Int_U16, &field, fieldName, mPropertyTree));
    }

    void Visit(const char* fieldName, s16& field) override
    {
        mCreatedProperties.append(new BasicTypeProperty(IntegerType::Int_S16, &field, fieldName, mPropertyTree));
    }

    void Visit(const char* fieldName, u32& field) override
    {
        mCreatedProperties.append(new BasicTypeProperty(IntegerType::Int_U32, &field, fieldName, mPropertyTree));
    }

    void Visit(const char* fieldName, s32& field) override
    {
        mCreatedProperties.append(new BasicTypeProperty(IntegerType::Int_S32, &field, fieldName, mPropertyTree));
    }

    void Visit(const char* fieldName, SwitchId& field) override
    {
        mCreatedProperties.append(new SwitchIdProperty(mPropertyTree, &field, nullptr, fieldName));
    }

    void Visit(const char* fieldName, std::vector<SwitchId>& field) override
    {
        mCreatedProperties.append(new SwitchIdProperty(mPropertyTree, nullptr, &field, fieldName));
    }

    void Role(const char* fieldName, SwitchRole role, const char* source, const char* note) override
    {
        // The row's tooltip says what the game does with the switch
        static const char* names[] = {"The game reads this switch", "The game sets this switch", "The game reads and sets this switch", "Not a switch id", "The game does not use this field"};
        for (QTreeWidgetItem* item : mCreatedProperties)
        {
            if (item->text(0) == QString::fromLatin1(fieldName))
            {
                const QString text = QString("%1 (%2). %3").arg(QString::fromLatin1(names[static_cast<int>(role)]), QString::fromLatin1(source), QString::fromUtf8(note));
                item->setToolTip(0, item->toolTip(0).isEmpty() ? text : item->toolTip(0) + "\n\n" + text);
                item->setToolTip(1, item->toolTip(1).isEmpty() ? text : item->toolTip(1) + "\n\n" + text);
            }
        }
    }

    void NotUsed(const char* fieldName, const char* reason) override
    {
        for (QTreeWidgetItem* item : mCreatedProperties)
        {
            if (item->text(0) == QString::fromLatin1(fieldName))
            {
                item->setForeground(0, QBrush(Qt::gray));
                item->setForeground(1, QBrush(Qt::gray));
                item->setToolTip(0, QString::fromUtf8(reason));
                item->setToolTip(1, QString::fromUtf8(reason));
            }
        }
    }

    void Describe(const char* fieldName, const char* text) override
    {
        for (QTreeWidgetItem* item : mCreatedProperties)
        {
            if (item->text(0) == QString::fromLatin1(fieldName))
            {
                // what the field is, then (if a role was given first) what the game does with the switch
                const QString old = item->toolTip(0);
                const QString full = old.isEmpty() ? QString::fromUtf8(text) : QString::fromUtf8(text) + "\n\n" + old;
                item->setToolTip(0, full);
                item->setToolTip(1, full);
            }
        }
    }

    void VisitReadOnly(const char* fieldName, const std::string& text) override
    {
        mCreatedProperties.append(new ReadOnlyStringProperty(nullptr, fieldName, QString::fromStdString(text)));
    }

    void Visit(const char* fieldName, std::string& field) override
    {
        mCreatedProperties.append(new StringProperty(mPropertyTree, nullptr, fieldName, &field));
    }

    void VisitChoice(const char* fieldName, std::string& field, const std::vector<std::string>& choices) override
    {
        mCreatedProperties.append(new ThemeProperty(mPropertyTree, &field, fieldName, choices));
    }

    void VisitTheme(const char* fieldName, std::string& field, ThemedType type) override
    {
        mCreatedProperties.append(new ThemeProperty(mPropertyTree, &field, fieldName, type));
    }

    QList<PropertyTreeItemBase*>& CreatedProperties()
    {
        return mCreatedProperties;
    }
private:
    PropertyTreeWidget* mPropertyTree = nullptr;
    QList<PropertyTreeItemBase*> mCreatedProperties;
};


// The fields of a collision line, as the property panel shows them.
static void VisitCollision(CollisionObject& line, IReflector& f)
{
    f.Visit("Id", line.mId);
    f.Visit("x1", line.mLine.mRect.x);
    f.Visit("y1", line.mLine.mRect.y);
    f.Visit("x2", line.mLine.mRect.w);
    f.Visit("y2", line.mLine.mRect.h);

    f.Visit("Type", line.mLine.mLineType);
    f.Visit("Next", line.mLine.mNext);
    f.Visit("Previous", line.mLine.mPrevious);
    f.Visit("Length", line.mLine.mLineLength);
}

// Tells the tree when the model changes the entity it shows.
class PropertyTreeObserver final : public IModelObserver
{
public:
    explicit PropertyTreeObserver(PropertyTreeWidget& tree)
        : mTree(tree)
    {
    }

    void OnObjectChanged(MapObjectBase* pObject) override
    {
        if (mTree.mShown.mObject == pObject)
        {
            mTree.RefreshRows();
        }
    }
    void OnObjectRemoved(MapObjectBase* pObject) override
    {
        if (mTree.mShown.mObject == pObject)
        {
            mTree.DePopulate();
        }
    }
    void OnObjectDestroyed(MapObjectBase* pObject) override
    {
        OnObjectRemoved(pObject);
    }
    void OnPathPropertiesChanged() override
    {
        mTree.mTab->RefreshColours();
        if (mTree.mShowingPath)
        {
            mTree.RefreshRows();
        }
    }
    void OnLevelFactsChanged() override
    {
        mTree.mTab->RefreshColours();
        // The level's values are rows of the path's own panel (facts): made again, which is safe here as no editor of this panel is mid-edit when a level document changes
        if (mTree.mShowingPath)
        {
            mTree.clear();
            mTree.Populate(SelectionHandle());
        }
    }
    void OnCameraChanged(int, int) override
    {
        if (mTree.mShown.mCamera)
        {
            mTree.RefreshRows();
        }
    }
    void OnCollisionChanged(CollisionObject* pLine) override
    {
        if (mTree.mShown.mLine == pLine)
        {
            mTree.RefreshRows();
        }
    }
    void OnCollisionRemoved(CollisionObject* pLine) override
    {
        if (mTree.mShown.mLine == pLine)
        {
            mTree.DePopulate();
        }
    }
    void OnCollisionDestroyed(CollisionObject* pLine) override
    {
        OnCollisionRemoved(pLine);
    }

private:
    PropertyTreeWidget& mTree;
};

PropertyTreeWidget::PropertyTreeWidget(QWidget* pParent)
    : QTreeWidget(pParent)
{
}

PropertyTreeWidget::~PropertyTreeWidget()
{
    StopFollowingModel();
}

void PropertyTreeWidget::StopFollowingModel()
{
    QObject::disconnect(mLevelConnection);
    mLevel = nullptr;
    if (mObserver && mTab)
    {
        mTab->GetModel().RemoveObserver(mObserver.get());
    }
    mObserver.reset();
    mShown = SelectionHandle();
}

void PropertyTreeWidget::RefreshRows()
{
    for (int i = 0; i < topLevelItemCount(); i++)
    {
        static_cast<PropertyTreeItemBase*>(topLevelItem(i))->Refresh();
    }
}

void PropertyTreeWidget::Populate(const SelectionHandle& handle)
{
    QList<PropertyTreeItemBase*> createdProperties;

    mShown = SelectionHandle();
    mShowingPath = false;
    if (handle.mObject && mTab->GetModel().HasObject(handle.mObject))
    {
        mShown = handle;
        PropertyCreator pc(this);
        handle.mObject->Visit(pc);
        createdProperties = pc.CreatedProperties();
    }
    else if (handle.mLine && mTab->GetModel().HasCollision(handle.mLine))
    {
        mShown = handle;
        PropertyCreator pc(this);
        VisitCollision(*handle.mLine, pc);
        createdProperties = pc.CreatedProperties();
    }
    else if (handle.mCamera && mTab->GetModel().HasCamera(handle.mCamera))
    {
        mShown = handle;
        PropertyCreator pc(this);
        VisitCameraProperties(*handle.mCamera, pc);
        createdProperties = pc.CreatedProperties();
    }
    else
    {
        // Nothing (or something that is gone) is shown: the path's own properties
        mShowingPath = true;
        PropertyCreator pc(this);
        VisitPathProperties(mTab->GetModel(), mTab->GetModel().MutableProperties(), pc);
        createdProperties = pc.CreatedProperties();
    }

    for (s32 i=0; i < createdProperties.count(); i++)
    {
        auto item = createdProperties[i];
        insertTopLevelItem(i, item);
        QWidget* pPersistentWidget = item->GetPersistentEditorWidget(this);
        if (pPersistentWidget)
        {
            setItemWidget(item, 1, pPersistentWidget);
        }
    }
}

void PropertyTreeWidget::DePopulate()
{
    mShown = SelectionHandle();
    mShowingPath = false;
    clear();
}

bool PropertyTreeWidget::EditShown(const std::function<void()>& write, const std::function<FieldChange()>& describe, std::uintptr_t mergeKey)
{
    if (mLevel)
    {
        // A level's values: its own document and undo stack
        return mLevel->Edit(write, describe, mergeKey);
    }
    Model& model = mTab->GetModel();
    const bool isObject = mShown.mObject && model.HasObject(mShown.mObject);
    const bool isLine = mShown.mLine && model.HasCollision(mShown.mLine);
    const bool isCamera = mShown.mCamera && model.HasCamera(mShown.mCamera);
    if (!isObject && !isLine && !isCamera && !mShowingPath)
    {
        return false;
    }

    PendingEdit pending = mTab->BeginEdit("Change property");
    if (isObject)
    {
        model.EditObject(mShown.mObject, [&](MapObjectBase&)
            {
                write();
            });
    }
    else if (isLine)
    {
        model.EditCollision(mShown.mLine, [&](CollisionObject&)
            {
                write();
            });
    }
    else if (isCamera)
    {
        model.EditCamera(mShown.mCamera, [&](EditorCamera&)
            {
                write();
            });
    }
    else
    {
        model.EditProperties([&](PathProperties&)
            {
                write();
            });
    }
    pending.mTx.SetMergeKey(mergeKey);

    // After the model has had its say.
    const FieldChange change = describe();
    // A camera stays selected through its edits (it is not a scene item); the path's properties show when nothing is
    const std::vector<SelectionHandle> after = isCamera ? std::vector<SelectionHandle>{mShown} : mTab->GetScene().SelectedHandles();
    mTab->CommitEdit(pending, after, change.Text().toStdString(), &change);
    return true;
}

void PropertyTreeWidget::Init(EditorTab* pTab)
{
    mTab = pTab;
    mObserver = std::make_unique<PropertyTreeObserver>(*this);
    mTab->GetModel().AddObserver(mObserver.get());
    SetUp();
}

void PropertyTreeWidget::InitForLevel()
{
    SetUp();
    header()->resizeSection(0, 170);
}

void PropertyTreeWidget::ShowLevel(LevelDocument* pLevel)
{
    mLevelConnection = QMetaObject::Connection();
    clear();
    mShown = SelectionHandle();
    mShowingPath = false;
    mLevel = pLevel;
    if (!mLevel)
    {
        return;
    }
    mLevelConnection = connect(mLevel, &LevelDocument::Changed, this, [this]()
        {
            RefreshRows();
        });
    PropertyCreator pc(this);
    VisitLevelProperties(mLevel->LevelName().toStdString(), mLevel->MutableProperties(), mLevel->ReadOnlyReason(), pc);
    const QList<PropertyTreeItemBase*> created = pc.CreatedProperties();
    for (s32 i = 0; i < created.count(); i++)
    {
        insertTopLevelItem(i, created[i]);
        if (QWidget* pPersistentWidget = created[i]->GetPersistentEditorWidget(this))
        {
            setItemWidget(created[i], 1, pPersistentWidget);
        }
    }
}

void PropertyTreeWidget::SetUp()
{
    // Two columns, property and value
    setColumnCount(2);

    // Set the header text
    QStringList headerStrings;
    headerStrings.append(tr("Property"));
    headerStrings.append(tr("Value"));
    setHeaderLabels(headerStrings);

    setAlternatingRowColors(true);
    setStyleSheet("QTreeView::item { height:23px; font:6px; padding:0px; margin:0px; }");

    header()->resizeSection(0, 240);
    header()->setStretchLastSection(true);

    setUniformRowHeights(true);

    setRootIsDecorated(false);

    connect(this, &QTreeWidget::itemPressed, this, [&](QTreeWidgetItem* current, int col)
    {
        if (current && col == 1)
        {
            auto pDerived = static_cast<PropertyTreeItemBase*>(current);
                if (!itemWidget(current, 1))
            {
                auto pEditorWidget = pDerived->GetEditorWidget(this);
                        if (pEditorWidget)
                {
                    setItemWidget(current, 1, pEditorWidget);
                }
            }
            else
            {
                if (pDerived->HasBothWidgets())
                {
                    pDerived->GetEditorWidget(this);
                }
            }
        }
    });

    connect(this, &QTreeWidget::currentItemChanged, this, [&](QTreeWidgetItem* /*current*/, QTreeWidgetItem* prev)
        {
            if (prev)
            {
                auto pDerived = static_cast<PropertyTreeItemBase*>(prev);
                setItemWidget(prev, 1, pDerived->GetPersistentEditorWidget(this));
            }
        });
}

QStringList PropertyTreeWidget::LevelNames() const
{
    return mTab ? mTab->LevelNames() : QStringList();
}

bool PropertyTreeWidget::HasLevelNames() const
{
    return mTab && mTab->HasLevelNames();
}

std::vector<std::string> PropertyTreeWidget::GlobalSwitchNames() const
{
    return mTab ? mTab->GlobalSwitchNames() : std::vector<std::string>();
}

bool PropertyTreeWidget::HasGlobalSwitchNames() const
{
    return mTab && mTab->HasGlobalSwitchNames();
}

std::vector<std::string> PropertyTreeWidget::ThemeNames(ThemedType type) const
{
    if (!mTab)
    {
        return {};
    }
    return mTab->GetSpriteContext()->ThemeNames(mTab->GetModel().Game(), type);
}
