#include "EditorGraphicsView.hpp"
#include "EditorTab.hpp"
#include "EditorGraphicsScene.hpp"
#include "CameraManager.hpp"
#include "LinkTargets.hpp"
#include "ResizeableRectItem.hpp"
#include "CameraGraphicsItem.hpp"
#include <QDebug>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QUrl>

EditorGraphicsView::EditorGraphicsView(EditorTab* editorTab)
    : mEditorTab(editorTab)
{
    setAcceptDrops(true);
}

void EditorGraphicsView::mousePressEvent(QMouseEvent* pEvent)
{
    if (pEvent->button() != Qt::LeftButton)
    {
        // prevent band dragging on other buttons
        qDebug() << "Ignore non left press";
        pEvent->ignore();
        return;
    }

    qDebug() << "view mouse press (left)";
    QGraphicsView::mousePressEvent(pEvent);
}

void EditorGraphicsView::mouseReleaseEvent(QMouseEvent* pEvent)
{
    if (pEvent->button() != Qt::LeftButton)
    {
        qDebug() << "Ignore non left release";
        pEvent->ignore();
        return;
    }

    qDebug() << "view mouse release (left)";
    QGraphicsView::mouseReleaseEvent(pEvent);
}

void EditorGraphicsView::wheelEvent(QWheelEvent* pEvent)
{
    if (pEvent->modifiers() == Qt::Modifier::CTRL)
    {
        pEvent->ignore();
        return;
    }
    QGraphicsView::wheelEvent(pEvent);
}


// TODO: implement proper ScrollHandDrag mode.
// you should be able to move around by pressing and holding the middle mouse button.
void EditorGraphicsView::keyPressEvent(QKeyEvent* pEvent)
{
    if (pEvent->key() == Qt::Key::Key_Shift)
    {
        setDragMode(DragMode::ScrollHandDrag);
        setInteractive(false);
        pEvent->ignore();
        return;
    }
    QGraphicsView::keyPressEvent(pEvent);
}

void EditorGraphicsView::keyReleaseEvent(QKeyEvent* pEvent)
{
    if (pEvent->key() == Qt::Key::Key_Shift)
    {
        setDragMode(DragMode::RubberBandDrag);
        setInteractive(true);
        pEvent->ignore();
        return;
    }
    QGraphicsView::keyPressEvent(pEvent);
}

void EditorGraphicsView::focusOutEvent(QFocusEvent* pEvent)
{
    if (pEvent->lostFocus())
    {
        // prevents ScrollHandDrag getting "stuck" when losing focus while holding shift
        setDragMode(DragMode::RubberBandDrag);
        setInteractive(true);

        // Cancel an in-progress "add collision" click-to-place (e.g. alt-tabbing away,
        // switching tabs, minimizing) - nothing is committed to the model/undo stack until the
        // second click, so there's nothing worth preserving through an interruption, unlike an
        // actual in-progress drag (which is rolled back below).
        mEditorTab->GetScene().CancelPlaceCollisionLine();

        // A drag or resize that is going on is given up: the object goes back to where it was.
        mEditorTab->GetScene().CancelGeometryEdit();
    }
    QGraphicsView::focusOutEvent(pEvent);
}

void EditorGraphicsView::leaveEvent(QEvent* pEvent)
{
    // Same reasoning as focusOutEvent: the mouse leaving the view entirely means there's no
    // sensible "second point" to keep waiting for.
    mEditorTab->GetScene().CancelPlaceCollisionLine();
    QGraphicsView::leaveEvent(pEvent);
}

void EditorGraphicsView::contextMenuEvent(QContextMenuEvent* pEvent)
{
    // Child of the main window, not of this view: the menu runs its own event loop, in which the tab
    // (and with it this view) can be closed.
    QMenu menu(window());
    // Named so automation can dismiss it (Escape) after driving one of its actions directly via
    // the "click" command - that bypasses QMenu's own click handling (which would otherwise
    // close the menu itself once an action is chosen), so the automation-driven test flow has to
    // close it explicitly instead. See the "context_menu" automation command.
    menu.setObjectName("graphicsViewContextMenu");

    const QPoint scenePos = mapToScene(pEvent->pos()).toPoint();
    QList<QGraphicsItem*> itemsAtMousePos = scene()->items(scenePos);
    qDebug() << "There are " << itemsAtMousePos.count() << " at the context menu";

    bool cameraAtMenu = false;
    for (int i = 0; i < itemsAtMousePos.count(); i++)
    {
        auto pCameraItem = qgraphicsitem_cast<CameraGraphicsItem*>(itemsAtMousePos[i]);
        if (pCameraItem)
        {
            cameraAtMenu = true;
            break;
        }
    }

    if (cameraAtMenu)
    {
        auto pEditCameraAction = new QAction(tr("Edit camera"), &menu);
        pEditCameraAction->setObjectName("actionEditCamera");
        connect(pEditCameraAction, &QAction::triggered, this, [&]()
                {
                    // Child of the main window, not of this view: the dialog must not die with the tab.
                    CameraManager cameraManager(window(), mEditorTab, &scenePos);
                    cameraManager.exec(); });
        menu.addAction(pEditCameraAction);
    }

    if (cameraAtMenu)
    {
        auto pPlayAction = new QAction(tr("Play from here"), &menu);
        pPlayAction->setObjectName("actionPlayFromHereContext");
        pPlayAction->setToolTip(tr("Start the game at this camera with Abe here, using the path as it is now"));
        connect(pPlayAction, &QAction::triggered, this, [this, scenePos]()
                { mEditorTab->RequestPlayFrom(QPointF(scenePos), true); });
        menu.addAction(pPlayAction);
    }

    // Go to target: a door, well or teleporter under the cursor (or selected) goes to where it leads
    {
        MapObjectBase* exitObject = nullptr;
        for (QGraphicsItem* pItem : itemsAtMousePos)
        {
            if (auto* pRect = qgraphicsitem_cast<ResizeableRectItem*>(pItem))
            {
                if (!LinkTargets::Of(*pRect->GetMapObject()).empty())
                {
                    exitObject = pRect->GetMapObject();
                    break;
                }
            }
        }
        if (exitObject)
        {
            const std::vector<ExitTarget> exits = LinkTargets::Of(*exitObject);
            for (size_t i = 0; i < exits.size(); ++i)
            {
                if (exits[i].mHasPoint)
                {
                    continue;
                }
                auto* pGo = new QAction(tr("Go to target %1").arg(QString::fromStdString(LinkTargets::Describe(exits[i], mEditorTab->GetModel().LevelName(), mEditorTab->GetModel().GetPathId()))), &menu);
                pGo->setObjectName(QString("actionGoToTarget_%1").arg(i));
                connect(pGo, &QAction::triggered, this, [this, exitObject, i]()
                        { mEditorTab->GoToTarget(exitObject, static_cast<int>(i)); });
                menu.addAction(pGo);
            }
        }
    }

    if (scene()->selectedItems().count() > 0)
    {
        // TODO: Cut, Copy, Paste, Delete

        // TODO: Check if the selection has collision items
        // If nothing is selected its impossible to connect collision items
        auto pConnectCollisionsAction = new QAction(tr("Connect collisions"), &menu);
        connect(pConnectCollisionsAction, &QAction::triggered, this, [&]()
                { mEditorTab->ConnectCollisions(); });
        menu.addAction(pConnectCollisionsAction);
    }

    // TODO: Show paste if the global clipboard object owned by MainWindow isn't empty

    if (menu.actions().count() > 0)
    {
        menu.exec(pEvent->globalPos());
    }
}

void EditorGraphicsView::dragEnterEvent(QDragEnterEvent* pEvent)
{
    pEvent->acceptProposedAction();
}

void EditorGraphicsView::dragMoveEvent(QDragMoveEvent* pEvent)
{
    pEvent->acceptProposedAction();
}

void EditorGraphicsView::dropEvent(QDropEvent* pEvent)
{
    // Attempt to load the dropped image
    QUrl imgUrl = pEvent->mimeData()->urls().first();
    QPixmap img;

    if (!imgUrl.isLocalFile())
    {
        QMessageBox::critical(this, "Error", "Reading from remote file systems is unsupported.");
        return;
    }

    if (!img.load(imgUrl.toLocalFile()))
    {
        QMessageBox::critical(this, "Error", "The file dropped could not be understood as an image.");
        return;
    }

    // Image is valid, continue
    const QPoint scenePos = mapToScene(pEvent->pos()).toPoint();
    CameraManager cameraManager(window(), mEditorTab, &scenePos);
    cameraManager.CreateCamera(true, img);
    pEvent->acceptProposedAction();
}
