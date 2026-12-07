#ifndef CAMERAMANAGER_HPP
#define CAMERAMANAGER_HPP

#include <QDialog>
#include <QPixmap>
#include "Model.hpp"

namespace Ui {
class CameraManager;
}

class QPoint;
class EditorTab;
struct EditorCamera;

enum TabImageIdx
{
    Main = 0,
    Foreground = 1,
    Background = 2,
    ForegroundWell = 3,
    BackgroundWell = 4,
};

// Lists the cameras of a tab's path and edits them. Every change is a model edit (one undo step)
// and the dialog follows the model: its list and images update from the model's notifications,
// whoever made the change (this dialog, an undo, the map size). It outlives nothing it watches: if
// the tab closes while it is open it closes too.
class CameraManager : public QDialog, public IModelObserver
{
    Q_OBJECT

public:
    CameraManager(QWidget *parent, EditorTab* pParentTab, const QPoint* openedPos);
    ~CameraManager();

    void CreateCamera(bool dropEvent, QPixmap img);

    // Test/automation-only bypass for this dialog's QFileDialog-driven image picking (see the
    // "set_camera_image" automation command) - a native file picker can't be driven by
    // automation, so this constructs its own (never shown/exec()'d) CameraManager targeting
    // (camX, camY) and delegates to the same CreateCamera() a real "Select image" click would
    // call, rather than re-implementing its image-size normalization/on-disk save/command-
    // dispatch logic here too. Mirrors how EditorGraphicsView::dropEvent already uses a
    // never-shown CameraManager the same way for drag-and-drop image drops.
    static bool SetCameraImageForAutomation(EditorTab* pTab, int camX, int camY, TabImageIdx index, QPixmap img);

private:
    // IModelObserver
    void OnCameraChanged(int x, int y) override;
    void OnModelDestroyed() override;

private slots:
    void on_btnSelectImage_clicked();

    void on_btnDeleteImage_clicked();

    void on_btnSetCameraId_clicked();

    void on_btnDeleteCamera_clicked();

    void on_lstCameras_itemSelectionChanged();

private:
    void SetTabImage(int idx, QPixmap img);
    void UpdateTabImages(const EditorCamera& camera);

    int NextFreeCamId();
    static bool SaveCameraImage(const QPixmap& camImage, const QString& pathDirectory, const std::string& camName, TabImageIdx imgIdx);

    // The camera of the selected list row, or null.
    EditorCamera* SelectedCamera() const;
    void ChangeImage(EditorCamera& camera, TabImageIdx index, const QPixmap& img);

    Ui::CameraManager *ui;
    EditorTab* mTab = nullptr;
    Model* mModel = nullptr;
};

#endif // CAMERAMANAGER_HPP
