#include "AddObjectDialog.hpp"
#include "ui_AddObjectDialog.h"
#include "EditorTab.hpp"
#include "EditorGraphicsScene.hpp"
#include <QGraphicsItem>
#include "ResizeableRectItem.hpp"
#include "PendingEdit.hpp"
#include "Model.hpp"
#include "EditorTab.hpp"
#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"
#include "ReflectedEnumProperties.hpp"
#include "GridPlacement.hpp"

class ObjectListItem final : public QListWidgetItem
{
public:
    ObjectListItem(QString objName, MapObjectBase::TEditorNewFunc objFunc)
        : QListWidgetItem(objName), mNewFunc(objFunc)
    {

    }

    const MapObjectBase::TEditorNewFunc NewFunc() const
    {
        return mNewFunc;
    }

private:
    MapObjectBase::TEditorNewFunc mNewFunc = nullptr;
};

// Adds a new object of the type at the middle of the view, as one undo step. The model puts it in
// the camera that holds it and clamps it into the map.
static void AddNewObject(EditorTab* pTab, const QString& objectName, const MapObjectBase::TEditorNewFunc& newFunc)
{
    QGraphicsView* pView = pTab->GetScene().views().at(0);
    const QPoint viewPos = pView->mapToScene(pView->rect().center()).toPoint();

    auto pNewMapObj = newFunc();
    pNewMapObj->SetXPos(viewPos.x());
    pNewMapObj->SetYPos(viewPos.y());
    pNewMapObj->SetWidth(24);
    pNewMapObj->SetHeight(24);

    PendingEdit pending = pTab->BeginEdit((QString("Add new object ") + objectName).toStdString());
    SelectionHandle added;
    added.mObject = pTab->GetModel().AddObject(std::move(pNewMapObj));
    pTab->CommitEdit(pending, {added});
}

AddObjectDialog::AddObjectDialog(QWidget *parent, EditorTab* pTab) :
    QDialog(parent, Qt::WindowMaximizeButtonHint | Qt::WindowCloseButtonHint),
    ui(new Ui::AddObjectDialog),
    mTab(pTab)
{
    ui->setupUi(this);
    ui->txtSearch->setFocus();
    PopulateListFiltered("");
}

AddObjectDialog::~AddObjectDialog()
{
    delete ui;
}

void AddObjectDialog::on_txtSearch_textChanged(const QString &arg1)
{
    PopulateListFiltered(arg1);
}

void AddObjectDialog::PopulateListFiltered(QString filter)
{
    ui->lstObjects->clear();

    const auto& factoryEntries = MapObjectBase::GetEditorFactoryRegistry();
    const auto& tlvEnumValues = EnumReflector<ReliveTypes>::mArray;
    const u32 tlvEnumValuesLen = EnumReflector<ReliveTypes>::mArraySize;
    for (u32 i=0; i < tlvEnumValuesLen; i++)
    {
        auto factoryEntry = factoryEntries.find(tlvEnumValues[i].mValue);
        if (factoryEntry == std::end(factoryEntries))
        {
            continue;
        }

        QString name = tlvEnumValues[i].mName;
        if (filter.isEmpty() || name.toLower().contains(filter.toLower()))
        {
            ui->lstObjects->addItem(new ObjectListItem(name, factoryEntry->second.mNewFunc));
        }
    }
}

void AddObjectDialog::on_buttonBox_accepted()
{
    if (!ui->lstObjects->selectedItems().isEmpty())
    {
        auto pItem = static_cast<ObjectListItem*>(ui->lstObjects->selectedItems().at(0));
        AddNewObject(mTab, pItem->text(), pItem->NewFunc());
    }
}

