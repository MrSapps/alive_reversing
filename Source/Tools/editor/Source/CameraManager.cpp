#include "CameraManager.hpp"
#include "ui_CameraManager.h"
#include "EditorTab.hpp"
#include "EditorGraphicsScene.hpp"
#include "PendingEdit.hpp"
#include <QDebug>
#include <QFileDialog>
#include <QMessageBox>
#include <QFile>
#include <QFileInfo>
#include <QPoint>

static std::string CameraNameFromId(int camId)
{
    std::string strCamId = std::to_string(camId);
    return strCamId;
}

static int CamIdFromCamName(const std::string camName)
{
    if (camName.empty())
    {
        return -1;
    }

    return QString(camName.c_str()).toInt();
}

static ImageRef& LayerOf(EditorCamera::CameraImageAndLayers& layers, TabImageIdx index)
{
    switch (index)
    {
        case TabImageIdx::Foreground:
            return layers.mForegroundLayer;
        case TabImageIdx::Background:
            return layers.mBackgroundLayer;
        case TabImageIdx::ForegroundWell:
            return layers.mForegroundWellLayer;
        case TabImageIdx::BackgroundWell:
            return layers.mBackgroundWellLayer;
        case TabImageIdx::Main:
        default:
            return layers.mCameraImage;
    }
}

static QString CameraLabel(const EditorCamera& camera)
{
    QString camPos = QString::number(camera.mX) + "," + QString::number(camera.mY);

    if (!camera.mName.empty())
    {
        return QString(camera.mName.c_str()) + " @ " + camPos;
    }
    return camPos + QString(" @ empty");
}

// A row of the camera list: the camera in that cell of the grid. It holds the cell, not the camera
// itself, so it never points at a camera the model has replaced or removed.
class CameraListItem final : public QListWidgetItem
{
public:
    CameraListItem(QListWidget* pParent, const EditorCamera& camera)
        : QListWidgetItem(pParent), mX(camera.mX), mY(camera.mY)
    {
        SetLabel(camera);
    }

    int X() const
    {
        return mX;
    }

    int Y() const
    {
        return mY;
    }

    void SetLabel(const EditorCamera& camera)
    {
        setText(CameraLabel(camera));
    }

private:
    int mX = 0;
    int mY = 0;
};

CameraManager::CameraManager(QWidget *parent, EditorTab* pParentTab, const QPoint* openedPos) :
    QDialog(parent, Qt::WindowMaximizeButtonHint | Qt::WindowCloseButtonHint),
    ui(new Ui::CameraManager),
    mTab(pParentTab),
    mModel(&pParentTab->GetModel())
{
    ui->setupUi(this);

    const Model& model = *mModel;

    const auto& cameras = model.GetCameras();
    for (const auto& cam : cameras)
    {
        ui->lstCameras->addItem(new CameraListItem(ui->lstCameras, *cam));
    }

    if (openedPos)
    {
        // work out which camera x,y was clicked on
        const int camX = openedPos->x() / model.CameraGridWidth();
        const int camY = openedPos->y() / model.CameraGridHeight();
        qDebug() << "Looking for a camera at " << camX << " , " << camY;

        const auto pCamera = model.CameraAt(camX, camY);
        if (pCamera)
        {
            qDebug() << "Got a camera at " << camX << " , " << camY << " " << pCamera->mName.c_str();
            for (int i = 0; i < ui->lstCameras->count(); i++)
            {
                auto pItem = static_cast<CameraListItem*>(ui->lstCameras->item(i));
                if (pItem->X() == pCamera->mX && pItem->Y() == pCamera->mY)
                {
                    ui->lstCameras->clearSelection();
                    pItem->setSelected(true);
                    ui->lstCameras->scrollToItem(pItem);
                    break;
                }
            }
        }
    }

    mModel->AddObserver(this);
}

CameraManager::~CameraManager()
{
    if (mModel)
    {
        mModel->RemoveObserver(this);
    }
    delete ui;
}

void CameraManager::OnModelDestroyed()
{
    // The tab this was opened for is going: nothing to edit any more.
    mModel = nullptr;
    mTab = nullptr;
    reject();
}

void CameraManager::OnCameraChanged(int x, int y)
{
    CameraListItem* pRow = nullptr;
    int rowIndex = -1;
    for (int i = 0; i < ui->lstCameras->count(); i++)
    {
        auto pItem = static_cast<CameraListItem*>(ui->lstCameras->item(i));
        if (pItem->X() == x && pItem->Y() == y)
        {
            pRow = pItem;
            rowIndex = i;
            break;
        }
    }

    const EditorCamera* pCamera = mModel->CameraAt(x, y);
    if (!pCamera)
    {
        // The map got smaller: the cell is gone.
        if (pRow)
        {
            delete ui->lstCameras->takeItem(rowIndex);
        }
        return;
    }

    if (!pRow)
    {
        // The map got bigger.
        ui->lstCameras->addItem(new CameraListItem(ui->lstCameras, *pCamera));
        return;
    }

    pRow->SetLabel(*pCamera);
    if (pRow->isSelected())
    {
        UpdateTabImages(*pCamera);
    }
}

EditorCamera* CameraManager::SelectedCamera() const
{
    if (!mModel || ui->lstCameras->selectedItems().isEmpty())
    {
        return nullptr;
    }
    auto pItem = static_cast<CameraListItem*>(ui->lstCameras->selectedItems()[0]);
    return mModel->CameraAt(pItem->X(), pItem->Y());
}

// Sets the image of one layer of the camera, as one undo step, with the text the change always had.
void CameraManager::ChangeImage(EditorCamera& camera, TabImageIdx index, const QPixmap& img)
{
    const QString posStr = QString::number(camera.mX) + "," + QString::number(camera.mY);
    QString text;
    switch (index)
    {
        case Main:
            text = "Change camera image at " + posStr;
            break;
        case Foreground:
            text = "Change camera foreground image at " + posStr;
            break;
        case Background:
            text = "Change camera background image at " + posStr;
            break;
        case ForegroundWell:
            text = "Change camera foreground well image at " + posStr;
            break;
        case BackgroundWell:
            text = "Change camera background well image at " + posStr;
            break;
    }

    CameraState state = CameraState::From(camera);
    LayerOf(state.mImages, index) = mTab->CreateImage(img);

    PendingEdit pending = mTab->BeginEdit(text.toStdString());
    mModel->SetCamera(camera.mX, camera.mY, state);
    if (index != Main)
    {
        // The layers file of this camera is written when the path is saved.
        mTab->MarkLayersFileDirty(camera.mX, camera.mY);
    }
    mTab->CommitEdit(pending, mTab->GetScene().SelectedHandles());
}

static ImageRef CameraLayerImage(EditorCamera* pCamera, TabImageIdx index);

void CameraManager::CreateCamera(bool dropEvent, QPixmap img)
{
    EditorCamera* pCamera = SelectedCamera();
    if (!pCamera)
    {
        return;
    }

    if (img.isNull())
    {
        QMessageBox::critical(this, "Error", tr("Failed to load image"));
        return;
    }

    if (img.width() != 640 || img.height() != 240)
    {
        img = img.scaled(640, 240);
        if (img.isNull())
        {
            QMessageBox::critical(this, "Error", tr("Failed to resize image"));
            return;
        }
    }

    if (!pCamera->mName.empty())
    {
        auto index = dropEvent ? TabImageIdx::Main : static_cast<TabImageIdx>(ui->tabWidget->currentIndex());
        // The file that the old picture was loaded from is about to be overwritten: keep the old picture for undo
        CameraLayerImage(pCamera, index).BackUp();
        if (!SaveCameraImage(img, mTab->GetPathDirectory(), pCamera->mName, index))
        {
            return;
        }

        // Update image of existing camera
        ChangeImage(*pCamera, index, img);
    }
    else
    {
        // Create new camera
        const int camId = NextFreeCamId();
        if (camId == -1)
        {
            QMessageBox::critical(this, "Error", tr("No more free camera Ids (only 0-99 is valid)"));
            return;
        }

        const TabImageIdx index = static_cast<TabImageIdx>(ui->tabWidget->currentIndex());
        if (index != TabImageIdx::Main)
        {
            QMessageBox::critical(this, "Error", tr("You need to set the main image first when creating a new camera"));
            return;
        }

        const std::string newCamName = CameraNameFromId(camId);

        // Must save under the new camera's name, not the camera's current one - that's still
        // empty at this point, so saving against it wrote the image to "<dir>/.png" instead of
        // "<dir>/<newCamName>.png", silently orphaning it from the camera that's about to be
        // created.
        if (!SaveCameraImage(img, mTab->GetPathDirectory(), newCamName, index))
        {
            return;
        }

        CameraState state = CameraState::From(*pCamera);
        state.mId = camId + mModel->GetPathId() * 100;
        state.mName = newCamName;
        state.mImages.mCameraImage = mTab->CreateImage(img);

        const QString posStr = QString::number(pCamera->mX) + "," + QString::number(pCamera->mY);
        PendingEdit pending = mTab->BeginEdit(("Create new camera at " + posStr).toStdString());
        mModel->SetCamera(pCamera->mX, pCamera->mY, state);
        mTab->CommitEdit(pending, mTab->GetScene().SelectedHandles());
    }
}

void CameraManager::on_btnSelectImage_clicked()
{
    if (!ui->lstCameras->selectedItems().empty())
    {
        QString fileName = QFileDialog::getOpenFileName(this, tr("Open level"), "", tr("PNG image files (*.png);;"));
        if (!fileName.isEmpty())
        {
            CreateCamera(false, QPixmap(fileName));
        }
    }
}

void CameraManager::on_btnDeleteImage_clicked()
{
    EditorCamera* pCamera = SelectedCamera();
    if (pCamera && !pCamera->mName.empty())
    {
        // Don't allow removing of the main camera image, because that makes no sense
        if (ui->tabWidget->currentIndex() != 0)
        {
            ChangeImage(*pCamera, static_cast<TabImageIdx>(ui->tabWidget->currentIndex()), QPixmap());
        }
        else
        {
            on_btnDeleteCamera_clicked();
        }
    }
}

int CameraManager::NextFreeCamId()
{
    for (int i = 0; i < 99; i++)
    {
        bool used = false;
        for (const auto& camera : mModel->GetCameras())
        {
            if (CamIdFromCamName(camera->mName) == i)
            {
                used = true;
                break;
            }
        }
        if (!used)
        {
            return i;
        }
    }
    return -1;
}

void CameraManager::on_btnSetCameraId_clicked()
{
    EditorCamera* pCamera = SelectedCamera();
    if (pCamera && !pCamera->mName.empty())
    {
        const int newCamId = ui->spnCameraId->value();
        const int oldCamId = CamIdFromCamName(pCamera->mName);
        if (oldCamId != newCamId)
        {
            for (const auto& camera : mModel->GetCameras())
            {
                if (CamIdFromCamName(camera->mName) == newCamId)
                {
                    QMessageBox::warning(this, "Error", tr("Camera Id already in use"));
                    return;
                }
            }

            CameraState state = CameraState::From(*pCamera);
            state.mId = newCamId + mModel->GetPathId() * 100;
            state.mName = CameraNameFromId(newCamId);

            // The text keeps the translation context the old command had.
            const QString text = QCoreApplication::translate("ChangeCameraIdCommand", "Change camera id from %1 to %2").arg(oldCamId).arg(newCamId);
            PendingEdit pending = mTab->BeginEdit(text.toStdString());
            mModel->SetCamera(pCamera->mX, pCamera->mY, state);
            mTab->CommitEdit(pending, mTab->GetScene().SelectedHandles());
        }
    }
}

void CameraManager::SetTabImage(int idx, QPixmap img)
{
    QWidget* pWidget = ui->tabWidget->widget(idx);
    QList<QLabel*> allTextEdits = pWidget->findChildren<QLabel*>();
    if (!allTextEdits.isEmpty())
    {
     
        allTextEdits.at(0)->setPixmap(img);
    }
}

void CameraManager::UpdateTabImages(const EditorCamera& camera)
{
    SetTabImage(TabImageIdx::Main, camera.mCameraImageandLayers.mCameraImage.Pixmap());
    SetTabImage(TabImageIdx::Foreground, camera.mCameraImageandLayers.mForegroundLayer.Pixmap());
    SetTabImage(TabImageIdx::Background, camera.mCameraImageandLayers.mBackgroundLayer.Pixmap());
    SetTabImage(TabImageIdx::ForegroundWell, camera.mCameraImageandLayers.mForegroundWellLayer.Pixmap());
    SetTabImage(TabImageIdx::BackgroundWell, camera.mCameraImageandLayers.mBackgroundWellLayer.Pixmap());
}

void CameraManager::on_btnDeleteCamera_clicked()
{
    EditorCamera* pCamera = SelectedCamera();
    if (pCamera && !pCamera->mName.empty())
    {
        // The camera goes back to an empty cell and takes its map objects with it, in one step.
        // The text keeps the translation context the old command had.
        const QString text = QCoreApplication::translate("DeleteCameraCommand", "Delete camera at %1,%2").arg(pCamera->mX).arg(pCamera->mY);
        PendingEdit pending = mTab->BeginEdit(text.toStdString());

        std::vector<MapObjectBase*> objects;
        for (const auto& object : pCamera->mMapObjects)
        {
            objects.push_back(object.get());
        }
        for (MapObjectBase* pObject : objects)
        {
            mModel->RemoveObject(pObject);
        }
        mModel->SetCamera(pCamera->mX, pCamera->mY, CameraState());

        mTab->CommitEdit(pending, mTab->GetScene().SelectedHandles());
    }
}

void CameraManager::on_lstCameras_itemSelectionChanged()
{
    if (EditorCamera* pCamera = SelectedCamera())
    {
        ui->stackedWidget->setCurrentIndex(1);
        UpdateTabImages(*pCamera);
    }
}

bool CameraManager::SaveCameraImage(const QPixmap& camImage, const QString& pathDirectory, const std::string& camName, TabImageIdx imgIdx)
{
    QString savePath = pathDirectory + QString("/%1").arg(QString::fromStdString(camName));
    switch (imgIdx)
    {
        case TabImageIdx::Main:
            break;

        case TabImageIdx::Foreground:
            savePath += "fg";
            break;

        case TabImageIdx::ForegroundWell:
            savePath += "fg_well";
            break;

        case TabImageIdx::Background:
            savePath += "bg";
            break;

        case TabImageIdx::BackgroundWell:
            savePath += "bg_well";
            break;
    }

    savePath += ".png";

    const bool fileExists = QFileInfo(savePath).exists();

    if (!fileExists)
    {
        return camImage.save(savePath);
    }

    QString message = tr("There is an existing camera image at:\n%1 \n\nDo you want to overwrite it?");
    message = message.arg(savePath);

    auto answer = QMessageBox::warning(nullptr, "Warning", message, QMessageBox::Yes | QMessageBox::No);
    if (answer == QMessageBox::Yes)
    {
        return camImage.save(savePath);
    }
    return false;
}

static ImageRef CameraLayerImage(EditorCamera* pCamera, TabImageIdx index)
{
    return LayerOf(pCamera->mCameraImageandLayers, index);
}

bool CameraManager::SetCameraImageForAutomation(EditorTab* pTab, int camX, int camY, TabImageIdx index, QPixmap img)
{
    EditorCamera* camModel = pTab->GetModel().CameraAt(camX, camY);
    if (!camModel)
    {
        return false;
    }

    // Never shown/exec()'d - just here to borrow CreateCamera() (targeting (camX, camY) the same
    // way a real "Edit camera" -> "Select image" click would) instead of re-implementing its
    // image validation/scaling, on-disk save and command-dispatch logic a second time. Same
    // never-shown-dialog idiom EditorGraphicsView::dropEvent already uses for drag-and-drop
    // image drops.
    const QPoint openedPos(camX * pTab->GetModel().CameraGridWidth(), camY * pTab->GetModel().CameraGridHeight());
    CameraManager cameraManager(nullptr, pTab, &openedPos);
    if (cameraManager.ui->lstCameras->selectedItems().isEmpty())
    {
        return false;
    }
    cameraManager.ui->tabWidget->setCurrentIndex(static_cast<int>(index));

    // CreateCamera reports failure via QMessageBox rather than a return value - since nothing
    // here drives one, a failure (bad image, no free camera ids, ...) surfaces as this returning
    // false (the layer's image is unchanged) rather than a dialog appearing.
    const ImageRef before = CameraLayerImage(camModel, index);
    cameraManager.CreateCamera(false, img);
    return CameraLayerImage(camModel, index) != before;
}
