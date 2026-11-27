#include "CameraManager.hpp"
#include "ui_CameraManager.h"
#include "EditorTab.hpp"
#include "EditorGraphicsScene.hpp"
#include <QDebug>
#include <QFileDialog>
#include <QMessageBox>
#include <QBuffer>
#include <QGraphicsItem>
#include <QFile>
#include <QTextStream>
#include "CameraGraphicsItem.hpp"
#include "SelectionSaver.hpp"
#include "ResizeableRectItem.hpp"
#include "Model.hpp"

/*
static QPixmap Base64ToPixmap(const std::string& s)
{
    QPixmap tmp;
    tmp.loadFromData(QByteArray::fromBase64(QByteArray(s.c_str(), static_cast<int>(s.length()))));
    return tmp;
}
*/

/*
static std::string PixmapToBase64PngString(QPixmap img)
{
    QPixmap pixmap;
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    img.save(&buffer, "PNG");
    buffer.close();

    return bytes.toBase64().toStdString();
}
*/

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

// Writes the "<camName>.json" sidecar that tells the engine which optional FG1 layers (fg,
// fg_well, bg, bg_well - never the main image) exist for a camera, listing the exact filenames
// SaveCameraImage wrote them under. CameraGraphicsItem::Load is the reader for this file; before
// this function existed nothing ever wrote it, so a camera's FG1 layers loaded fine in the same
// session but silently vanished on reopening the path.
static void SaveCameraLayersJson(const QString& pathDirectory, const std::string& camName, const EditorCamera::CameraImageAndLayers& layers)
{
    nlohmann::json layerNames = nlohmann::json::array();
    if (!layers.mForegroundLayer.isNull())
    {
        layerNames.push_back(camName + "fg.png");
    }
    if (!layers.mForegroundWellLayer.isNull())
    {
        layerNames.push_back(camName + "fg_well.png");
    }
    if (!layers.mBackgroundLayer.isNull())
    {
        layerNames.push_back(camName + "bg.png");
    }
    if (!layers.mBackgroundWellLayer.isNull())
    {
        layerNames.push_back(camName + "bg_well.png");
    }

    nlohmann::json j;
    j["layers"] = layerNames;

    const QString savePath = pathDirectory + QString("/%1.json").arg(QString::fromStdString(camName));
    QFile f(savePath);
    if (f.open(QFile::WriteOnly | QFile::Text))
    {
        QTextStream out(&f);
        out << QString::fromStdString(j.dump(4));
    }
}

class NewCameraCommand final : public QUndoCommand
{
public:
    NewCameraCommand(CameraGraphicsItem* pCameraGraphicsItem, QPixmap newImage, EditorTab* pEditorTab, const std::string& newCamName, int newCamId)
        : mItem(pCameraGraphicsItem), mCamImage(newImage), mTab(pEditorTab), mNewCamName(newCamName), mNewCamId(newCamId)
    {
        int pathIdShifted = mTab->GetModel().GetPathId() * 100;
        mNewCamId += pathIdShifted;
        QString posStr = QString::number(pCameraGraphicsItem->GetCamera()->mX) + "," + QString::number(pCameraGraphicsItem->GetCamera()->mY);

        setText("Create new camera at " + posStr);
    }
    
    void redo() override
    {
        mItem->GetCamera()->mId = mNewCamId;
        mItem->GetCamera()->mName = mNewCamName;

        mItem->SetImage(mCamImage);
        mItem->GetCamera()->mCameraImageandLayers.mCameraImage = mCamImage;

        mTab->GetScene().update();

        // Update camera manager UI if open
        CameraManager* pMgr = mTab->GetCameraManagerDialog();
        if (pMgr)
        {
            pMgr->OnCameraIdChanged(mItem->GetCamera());
        }
    }

    void undo() override
    {
        mItem->GetCamera()->mId = 0;
        mItem->GetCamera()->mName.clear();

        mItem->SetImage(QPixmap());
        mItem->GetCamera()->mCameraImageandLayers.mCameraImage = QPixmap();

        mTab->GetScene().update();

        // Update camera manager UI if open
        CameraManager* pMgr = mTab->GetCameraManagerDialog();
        if (pMgr)
        {
            pMgr->OnCameraIdChanged(mItem->GetCamera());
        }
    }

private:
    CameraGraphicsItem* mItem = nullptr;
    QPixmap mCamImage;
    EditorTab* mTab = nullptr;
    std::string mNewCamName;
    int mNewCamId = 0;
};

class ChangeCameraImageCommand final : public QUndoCommand
{
public:
    ChangeCameraImageCommand(CameraGraphicsItem* pCameraGraphicsItem, QPixmap newImage, TabImageIdx imgIdx, EditorTab* pEditorTab)
        : mCameraGraphicsItem(pCameraGraphicsItem), mEditorTab(pEditorTab),  mNewImage(newImage), mImgIdx(imgIdx)
    {
        // todo: set correctly
        QString posStr = QString::number(mCameraGraphicsItem->GetCamera()->mX) + "," + QString::number(mCameraGraphicsItem->GetCamera()->mY);


        switch (mImgIdx)
        {
        case Main:
            mOldImage = pCameraGraphicsItem->GetImage();
            setText("Change camera image at " + posStr);
            break;

        case Foreground:
            mOldImage = mCameraGraphicsItem->GetCamera()->mCameraImageandLayers.mForegroundLayer;
            setText("Change camera foreground image at " + posStr);
            break;

        case Background:
            mOldImage = mCameraGraphicsItem->GetCamera()->mCameraImageandLayers.mBackgroundLayer;
            setText("Change camera background image at " + posStr);
            break;

        case ForegroundWell:
            mOldImage = mCameraGraphicsItem->GetCamera()->mCameraImageandLayers.mForegroundWellLayer;
            setText("Change camera foreground well image at " + posStr);
            break;

        case BackgroundWell:
            mOldImage = mCameraGraphicsItem->GetCamera()->mCameraImageandLayers.mBackgroundWellLayer;
            setText("Change camera background well image at " + posStr);
            break;
        }
    }

    void undo() override
    {
        UpdateImage(mOldImage);
    }

    void redo() override
    {
        UpdateImage(mNewImage);
    }

private:
    void UpdateImage(QPixmap img)
    {
        switch (mImgIdx)
        {
        case Main:
            mCameraGraphicsItem->SetImage(img);
            mEditorTab->GetScene().invalidate();
            mCameraGraphicsItem->GetCamera()->mCameraImageandLayers.mCameraImage = img;
            break;

        case Foreground:
            mCameraGraphicsItem->GetCamera()->mCameraImageandLayers.mForegroundLayer = img;
            break;

        case Background:
            mCameraGraphicsItem->GetCamera()->mCameraImageandLayers.mBackgroundLayer = img;
            break;

        case ForegroundWell:
            mCameraGraphicsItem->GetCamera()->mCameraImageandLayers.mForegroundWellLayer = img;
            break;

        case BackgroundWell:
            mCameraGraphicsItem->GetCamera()->mCameraImageandLayers.mBackgroundWellLayer = img;
            break;
        };

        if (mImgIdx != Main)
        {
            SaveCameraLayersJson(mEditorTab->GetPathDirectory(), mCameraGraphicsItem->GetCamera()->mName, mCameraGraphicsItem->GetCamera()->mCameraImageandLayers);
        }
    }

    CameraGraphicsItem* mCameraGraphicsItem = nullptr;
    EditorTab* mEditorTab;

    QPixmap mNewImage;
    QPixmap mOldImage;

    TabImageIdx mImgIdx = {};
};

class DeleteCameraCommand final : public QUndoCommand
{
    Q_DECLARE_TR_FUNCTIONS(DeleteCameraCommand)

public:
    DeleteCameraCommand(EditorTab* pTab, CameraGraphicsItem* pItem)
        : mSelectionSaver(pTab), mTab(pTab), mCameraOriginal(pItem)
    {
        setText(tr("Delete camera at %1,%2").arg(pItem->GetCamera()->mX).arg(pItem->GetCamera()->mY));

        mEmptyCameraModel = std::make_unique<EditorCamera>();
        mEmptyCameraModel->mX = pItem->GetCamera()->mX;
        mEmptyCameraModel->mY = pItem->GetCamera()->mY;

        mEmptyCamera = mTab->MakeCameraGraphicsItem(
            mEmptyCameraModel.get(),
            mTab->GetModel().CameraGridWidth() * mEmptyCameraModel->mX,
            mTab->GetModel().CameraGridHeight() * mEmptyCameraModel->mY,
            mTab->GetModel().CameraGridWidth(),
            mTab->GetModel().CameraGridHeight());

        mGraphicsItemMapObjects = mTab->GetScene().MapObjectsForCamera(mCameraOriginal);
    }

    ~DeleteCameraCommand()
    {
        if (mAdded)
        {
            delete mEmptyCamera;
        }
        else
        {
            delete mCameraOriginal;

            // The map objects die with mRemovedMapObjects/mCameraOriginalModel. Their items belong
            // to the scene (which keeps them for as long as the object lives), so tell it the
            // objects are going rather than deleting the items here.
            for (auto& item : mGraphicsItemMapObjects)
            {
                mTab->GetScene().DiscardItemFor(item->GetMapObject());
            }
        }
    }

    void undo() override
    {
        // Remove "blank" graphics item
        mTab->GetScene().removeItem(mEmptyCamera);
        mEmptyCameraModel = mTab->GetModel().RemoveCamera(mEmptyCamera->GetCamera());

        // Move the objects parked in this command back onto the restored camera. They're kept
        // here rather than on mEmptyCameraModel itself so that, while the camera is deleted, the
        // still-nameless placeholder camera that occupies its grid cell is genuinely empty -
        // Model::ToJson() keeps any camera that still has map objects (so a real map object
        // added before a camera ever gets an image round-trips through save/load), and this
        // placeholder having "orphaned" objects parked on it for undo's sake used to make a
        // deleted camera's objects reappear in the saved JSON despite the camera itself being gone.
        mCameraOriginalModel->mMapObjects = std::move(mRemovedMapObjects);

        // Add back the original camera
        mTab->GetModel().AddCamera(std::move(mCameraOriginalModel));
        mTab->GetScene().addItem(mCameraOriginal);

        // Add map objects back to the graphics scene
        for (auto& item : mGraphicsItemMapObjects)
        {
            mTab->GetScene().addItem(item);
        }

        // Update camera manager UI if open
        CameraManager* pMgr = mTab->GetCameraManagerDialog();
        if (pMgr)
        {
            pMgr->OnCameraSwapped(mEmptyCamera->GetCamera(), mCameraOriginal->GetCamera());
        }
        mSelectionSaver.undo();

        mAdded = true;
    }

    void redo() override
    {
        // Remove original camera
        mCameraOriginalModel = mTab->GetModel().RemoveCamera(mCameraOriginal->GetCamera());
        mTab->GetScene().removeItem(mCameraOriginal);

        // Park the original camera's map objects on the command itself (not on
        // mEmptyCameraModel - see the comment in undo()), purely so undo can put them back.
        mRemovedMapObjects = std::move(mCameraOriginalModel->mMapObjects);

        // Remove map object graphics items
        for (auto& item : mGraphicsItemMapObjects)
        {
            mTab->GetScene().removeItem(item);
        }
        // Add "blank" camera
        mTab->GetScene().addItem(mEmptyCamera);
        mTab->GetModel().AddCamera(std::move(mEmptyCameraModel));

        // Update camera manager UI if open
        CameraManager* pMgr = mTab->GetCameraManagerDialog();
        if (pMgr)
        {
            pMgr->OnCameraSwapped(mCameraOriginal->GetCamera(), mEmptyCamera->GetCamera());
        }

        mSelectionSaver.redo();

        mAdded = false;
    }

private:

    QList<ResizeableRectItem*> mGraphicsItemMapObjects;

    SelectionSaver mSelectionSaver;
    EditorTab* mTab = nullptr;
    CameraGraphicsItem* mCameraOriginal = nullptr;
    std::unique_ptr<EditorCamera> mCameraOriginalModel;

    CameraGraphicsItem* mEmptyCamera = nullptr;
    std::unique_ptr<EditorCamera> mEmptyCameraModel;

    std::vector<UP_MapObjectBase> mRemovedMapObjects;

    bool mAdded = false;
};

class CameraListItem final : public QListWidgetItem
{
public:
    CameraListItem(QListWidget* pParent, EditorCamera* pCamera)
        : QListWidgetItem(pParent), mCamera(pCamera)
    {
        SetLabel();
    }

    const EditorCamera* GetCamera() const
    {
        return mCamera;
    }

    void SetCamera(EditorCamera* pNew)
    {
        mCamera = pNew;
        SetLabel();
    }

    void SetLabel()
    {
        QString camPos = QString::number(mCamera->mX) + "," + QString::number(mCamera->mY);

        if (!mCamera->mName.empty())
        {
            setText(QString(mCamera->mName.c_str()) + " @ " + camPos);
        }
        else
        {
            setText(camPos + QString(" @ empty"));
        }
    }

private:
    EditorCamera* mCamera = nullptr;
};

CameraManager::CameraManager(QWidget *parent, EditorTab* pParentTab, const QPoint* openedPos) :
    QDialog(parent, Qt::WindowMaximizeButtonHint | Qt::WindowCloseButtonHint),
    ui(new Ui::CameraManager),
    mTab(pParentTab)
{
    ui->setupUi(this);
    
    const Model& model = mTab->GetModel();

    const auto& cameras = model.GetCameras();
    for (const auto& cam : cameras)
    {
        ui->lstCameras->addItem(new CameraListItem(ui->lstCameras, cam.get()));
    }

    if (openedPos)
    {
        // work out which camera x,y was clicked on
        const int camX = openedPos->x() / model.CameraGridWidth();
        const int camY = openedPos->y() / model.CameraGridHeight();
        qDebug() << "Looking for a camera at " << camX << " , " << camY;

        const auto pCamera = mTab->GetModel().CameraAt(camX, camY);
        if (pCamera)
        {
            qDebug() << "Got a camera at " << camX << " , " << camY << " " << pCamera->mName.c_str();
            for (int i = 0; i < ui->lstCameras->count(); i++)
            {
                auto pItem = static_cast<CameraListItem*>(ui->lstCameras->item(i));
                if (pCamera == pItem->GetCamera())
                {
                    ui->lstCameras->clearSelection();
                    pItem->setSelected(true);
                    ui->lstCameras->scrollToItem(pItem);
                    break;
                }
            }
        }
    }
}

CameraManager::~CameraManager()
{
    delete ui;
}

void CameraManager::OnCameraSwapped(EditorCamera* pOld, EditorCamera* pNew)
{
    for (int i = 0; i < ui->lstCameras->count(); i++)
    {
        auto pItem = static_cast<CameraListItem*>(ui->lstCameras->item(i));
        if (pItem->GetCamera() == pOld)
        {
            pItem->SetCamera(pNew);
            CameraGraphicsItem* pCameraGraphicsItem = CameraGraphicsItemByModelPtr(pItem->GetCamera());
            UpdateTabImages(pCameraGraphicsItem);
            break;
        }
    }
}

void CameraManager::OnCameraIdChanged(EditorCamera* pCam)
{
    for (int i = 0; i < ui->lstCameras->count(); i++)
    {
        auto pItem = static_cast<CameraListItem*>(ui->lstCameras->item(i));
        if (pItem->GetCamera() == pCam)
        {
            pItem->SetLabel();
            break;
        }
    }
}

void CameraManager::CreateCamera(bool dropEvent, QPixmap img)
{
    auto pItem = static_cast<CameraListItem*>(ui->lstCameras->selectedItems()[0]);
    CameraGraphicsItem* pCameraGraphicsItem = CameraGraphicsItemByModelPtr(pItem->GetCamera());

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

    if (!pItem->GetCamera()->mName.empty())
    {
        auto index = dropEvent ? TabImageIdx::Main : static_cast<TabImageIdx>(ui->tabWidget->currentIndex());
        if (!SaveCameraImage(img, mTab->GetPathDirectory(), pCameraGraphicsItem->GetCamera()->mName, index))
        {
            return;
        }

        // Update image of existing camera
        mTab->AddCommand(new ChangeCameraImageCommand(pCameraGraphicsItem, img, index, mTab));
        UpdateTabImages(pCameraGraphicsItem);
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

        // Must save under the new camera's name, not pItem->GetCamera()->mName - that's still
        // empty at this point (only NewCameraCommand::redo(), pushed below, sets it), so saving
        // against it wrote the image to "<dir>/.png" instead of "<dir>/<newCamName>.png",
        // silently orphaning it from the camera that's about to be created.
        if (!SaveCameraImage(img, mTab->GetPathDirectory(), newCamName, index))
        {
            return;
        }

        mTab->AddCommand(new NewCameraCommand(pCameraGraphicsItem, img, mTab, newCamName, camId));

        if (!dropEvent)
        {
            UpdateTabImages(pCameraGraphicsItem);
        }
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

CameraGraphicsItem* CameraManager::CameraGraphicsItemByPos(const QPoint& pos)
{
    QList<QGraphicsItem*> itemsAtPos = mTab->GetScene().items(pos);
    CameraGraphicsItem* pCameraGraphicsItem = nullptr;
    for (int i = 0; i < itemsAtPos.count(); i++)
    {
        pCameraGraphicsItem = qgraphicsitem_cast<CameraGraphicsItem*>(itemsAtPos.at(i));
        if (pCameraGraphicsItem)
        {
            break;
        }
    }
    return pCameraGraphicsItem;
}

CameraGraphicsItem* CameraManager::CameraGraphicsItemByModelPtr(const EditorCamera* cam)
{
    QList<QGraphicsItem*> itemsAtPos = mTab->GetScene().items();
    for (int i = 0; i < itemsAtPos.count(); i++)
    {
        CameraGraphicsItem* pCameraGraphicsItem = qgraphicsitem_cast<CameraGraphicsItem*>(itemsAtPos.at(i));
        if (pCameraGraphicsItem)
        {
            if (pCameraGraphicsItem->GetCamera() == cam)
            {
                return pCameraGraphicsItem;
            }
        }
    }
    return nullptr;
}

void CameraManager::on_btnDeleteImage_clicked()
{
    if (!ui->lstCameras->selectedItems().empty())
    {
        auto pItem = static_cast<CameraListItem*>(ui->lstCameras->selectedItems()[0]);
        CameraGraphicsItem* pCameraGraphicsItem = CameraGraphicsItemByModelPtr(pItem->GetCamera());
        if (!pItem->GetCamera()->mName.empty())
        {
            // Don't allow removing of the main camera image, because that makes no sense
            if (ui->tabWidget->currentIndex() != 0)
            {
                mTab->AddCommand(new ChangeCameraImageCommand(pCameraGraphicsItem, QPixmap(), static_cast<TabImageIdx>(ui->tabWidget->currentIndex()), mTab));
                UpdateTabImages(pCameraGraphicsItem);
            }
            else
            {
                on_btnDeleteCamera_clicked();
            }
        }
    }
}

class ChangeCameraIdCommand final : public QUndoCommand
{
    Q_DECLARE_TR_FUNCTIONS(ChangeCameraIdCommand)
public:
    ChangeCameraIdCommand(EditorTab* pTab, CameraGraphicsItem* pItem, int oldId, int newId)
        : mTab(pTab), mItem(pItem), mOldId(oldId), mNewId(newId)
    {
        setText(tr("Change camera id from %1 to %2").arg(oldId).arg(newId));
        const int pathIdShifted = mTab->GetModel().GetPathId() * 100;
        mOldId += pathIdShifted;
        mNewId += pathIdShifted;
    }

    void redo() override
    {
        mItem->GetCamera()->mId = mNewId;
        int pathIdShifted = mTab->GetModel().GetPathId() * 100;
        const int id = mNewId - pathIdShifted;
        mItem->GetCamera()->mName = CameraNameFromId(id);
        
        mTab->GetScene().update();

        // Update camera manager UI if open
        CameraManager* pMgr = mTab->GetCameraManagerDialog();
        if (pMgr)
        {
            pMgr->OnCameraIdChanged(mItem->GetCamera());
        }
    }

    void undo() override
    {
        mItem->GetCamera()->mId = mOldId;
        int pathIdShifted = mTab->GetModel().GetPathId() * 100;
        const int id = mOldId - pathIdShifted;
        mItem->GetCamera()->mName = CameraNameFromId(id);

        mTab->GetScene().update();

        // Update camera manager UI if open
        CameraManager* pMgr = mTab->GetCameraManagerDialog();
        if (pMgr)
        {
            pMgr->OnCameraIdChanged(mItem->GetCamera());
        }
    }

private:
    EditorTab* mTab = nullptr;
    CameraGraphicsItem* mItem = nullptr;
    int mOldId = 0;
    int mNewId = 0;
};

int CameraManager::NextFreeCamId()
{
    for (int i = 0; i < 99; i++)
    {
        bool used = false;
        for (int j = 0; j < ui->lstCameras->count(); j++)
        {
            auto pItem = static_cast<CameraListItem*>(ui->lstCameras->item(j));
            if (CamIdFromCamName(pItem->GetCamera()->mName) == i)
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
    if (!ui->lstCameras->selectedItems().empty())
    {
        auto pItem = static_cast<CameraListItem*>(ui->lstCameras->selectedItems()[0]);
        CameraGraphicsItem* pCameraGraphicsItem = CameraGraphicsItemByModelPtr(pItem->GetCamera());
        if (!pItem->GetCamera()->mName.empty())
        {
            const int newCamId = ui->spnCameraId->value();
            const int oldCamId = CamIdFromCamName(pItem->GetCamera()->mName);
            if (oldCamId != newCamId)
            {
                for (int i = 0; i < ui->lstCameras->count(); i++)
                {
                    auto pItem = static_cast<CameraListItem*>(ui->lstCameras->item(i));
                    if (CamIdFromCamName(pItem->GetCamera()->mName) == newCamId)
                    {
                        QMessageBox::warning(this, "Error", tr("Camera Id already in use"));
                        return;
                    }
                }
                mTab->AddCommand(new ChangeCameraIdCommand(mTab, pCameraGraphicsItem, oldCamId, newCamId));
            }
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

void CameraManager::UpdateTabImages(CameraGraphicsItem* pItem)
{
    SetTabImage(TabImageIdx::Main, pItem->GetImage());
    SetTabImage(TabImageIdx::Foreground, pItem->GetCamera()->mCameraImageandLayers.mForegroundLayer);
    SetTabImage(TabImageIdx::Background, pItem->GetCamera()->mCameraImageandLayers.mBackgroundLayer);
    SetTabImage(TabImageIdx::ForegroundWell, pItem->GetCamera()->mCameraImageandLayers.mForegroundWellLayer);
    SetTabImage(TabImageIdx::BackgroundWell, pItem->GetCamera()->mCameraImageandLayers.mBackgroundWellLayer);
}

void CameraManager::on_btnDeleteCamera_clicked()
{
    if (!ui->lstCameras->selectedItems().isEmpty())
    {
        auto pItem = static_cast<CameraListItem*>(ui->lstCameras->selectedItems()[0]);
        if (!pItem->GetCamera()->mName.empty())
        {
            CameraGraphicsItem* pCameraGraphicsItem = CameraGraphicsItemByModelPtr(pItem->GetCamera());
            mTab->AddCommand(new DeleteCameraCommand(mTab, pCameraGraphicsItem));
        }
    }
}

void CameraManager::on_lstCameras_itemSelectionChanged()
{
    if (!ui->lstCameras->selectedItems().isEmpty())
    {
        CameraListItem* pItem = static_cast<CameraListItem*>(ui->lstCameras->selectedItems()[0]);
        ui->stackedWidget->setCurrentIndex(1);

        CameraGraphicsItem* pCameraGraphicsItem = CameraGraphicsItemByModelPtr(pItem->GetCamera());
        UpdateTabImages(pCameraGraphicsItem);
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

static QPixmap CameraLayerPixmap(const EditorCamera* pCamera, TabImageIdx index)
{
    switch (index)
    {
        case TabImageIdx::Main:
            return pCamera->mCameraImageandLayers.mCameraImage;
        case TabImageIdx::Foreground:
            return pCamera->mCameraImageandLayers.mForegroundLayer;
        case TabImageIdx::Background:
            return pCamera->mCameraImageandLayers.mBackgroundLayer;
        case TabImageIdx::ForegroundWell:
            return pCamera->mCameraImageandLayers.mForegroundWellLayer;
        case TabImageIdx::BackgroundWell:
            return pCamera->mCameraImageandLayers.mBackgroundWellLayer;
    }
    return QPixmap();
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
    // false (the layer's cache key is unchanged) rather than a dialog appearing.
    const qint64 beforeKey = CameraLayerPixmap(camModel, index).cacheKey();
    cameraManager.CreateCamera(false, img);
    return CameraLayerPixmap(camModel, index).cacheKey() != beforeKey;
}