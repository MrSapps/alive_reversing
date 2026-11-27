#include "PathDataEditorDialog.hpp"
#include "ui_PathDataEditorDialog.h"
#include "EditorTab.hpp"

PathDataEditorDialog::PathDataEditorDialog(QWidget *parent, EditorTab* pTab) :
    QDialog(parent, Qt::WindowMaximizeButtonHint | Qt::WindowCloseButtonHint),
    ui(new Ui::PathDataEditorDialog),
    mTab(pTab)
{
    ui->setupUi(this);

    /*
    ui->spnNumMudsInLvl->setValue(mTab->GetModel().GetMapInfo().mNumMudsInPath);
    ui->spnAbeStartXPos->setValue(mTab->GetModel().GetMapInfo().mAbeStartXPos);
    ui->spnAbeStartYPos->setValue(mTab->GetModel().GetMapInfo().mAbeStartYPos);

    ui->spnBadEndingMuds->setValue(mTab->GetModel().GetMapInfo().mBadEndingMuds);
    ui->spnGoodEndingMuds->setValue(mTab->GetModel().GetMapInfo().mGoodEndingMuds);
    ui->spnTotalMudsInGame->setValue(mTab->GetModel().GetMapInfo().mTotalMuds);
    */
}

PathDataEditorDialog::~PathDataEditorDialog()
{
    delete ui;
}


void PathDataEditorDialog::on_buttonBox_accepted()
{
    // The path data is not stored in the model yet, so there is nothing to change and no undo step
    // to record (the old command here had empty undo/redo bodies, and still marked the path modified).
}


void PathDataEditorDialog::on_buttonBox_rejected()
{
    // Do nothing
}
