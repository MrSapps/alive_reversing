#include "ChangeMapSizeDialog.hpp"
#include "ui_ChangeMapSizeDialog.h"
#include "EditorTab.hpp"
#include "EditorGraphicsScene.hpp"
#include "PendingEdit.hpp"
#include "Model.hpp"

ChangeMapSizeDialog::ChangeMapSizeDialog(QWidget *parent, EditorTab* pTab) :
    QDialog(parent, Qt::WindowMaximizeButtonHint | Qt::WindowCloseButtonHint),
    ui(new Ui::ChangeMapSizeDialog),
    mTab(pTab)
{
    ui->setupUi(this);

    ui->spnXSize->setMinimum(1);
    ui->spnYSize->setMinimum(1);

    ui->spnXSize->setValue(mTab->GetModel().XSize());
    ui->spnYSize->setValue(mTab->GetModel().YSize());
}

ChangeMapSizeDialog::~ChangeMapSizeDialog()
{
    delete ui;
}

void ChangeMapSizeDialog::on_buttonBox_accepted()
{
    Model& model = mTab->GetModel();
    if (static_cast<int>(model.XSize()) != ui->spnXSize->value() ||
        static_cast<int>(model.YSize()) != ui->spnYSize->value())
    {
        const QString text = "Change map size from " +
            QString::number(model.XSize()) + "x" + QString::number(model.YSize()) + " to " +
            QString::number(ui->spnXSize->value()) + "x" + QString::number(ui->spnYSize->value());

        // The cameras that go take their objects with them, and whatever is left is clamped into
        // the new bounds: all one step, undone as one.
        PendingEdit pending = mTab->BeginEdit(text.toStdString());
        model.SetMapSize(static_cast<u32>(ui->spnXSize->value()), static_cast<u32>(ui->spnYSize->value()));
        mTab->CommitEdit(pending, mTab->GetScene().SelectedHandles());
    }
}
