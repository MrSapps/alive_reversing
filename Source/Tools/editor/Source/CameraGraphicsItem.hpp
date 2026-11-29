#pragma once

#include <QGraphicsRectItem>
#include <QGraphicsSceneMouseEvent>
#include <QPixmap>
#include <functional>
#include "ImageStore.hpp"

struct EditorCamera;

// Where AO's camera picture is in its 1024 by 480 cell: the game's screen is 368 wide and starts 256 along (the camera is at cell x + 440, half a screen (184) back, AO Map and
// ScreenManager.cpp); down from the top it is 120 (camera y + 240, half a screen of 120 back; the pictures of AO objects are then drawn SpriteDrawOffset lower). The 258 and 114 this was before put every AO sprite about 2 units too far left of the picture, and the audit found the y too: 115 fitted most objects because most of them are drawn 5 lower
constexpr int kAoPictureOffsetX = 256;
constexpr int kAoPictureOffsetY = 120;

class CameraGraphicsItem final : public QGraphicsRectItem
{
public:
    CameraGraphicsItem(EditorCamera* pCamera, int xpos, int ypos, int width, int height, int transparency);
    // The outline and the name of the camera (off with the overlays)
    void SetOutlineShown(bool shown)
    {
        if (mShowOutline == shown)
        {
            return;
        }
        mShowOutline = shown;
        // Without the outline the picture is drawn as it is: fully opaque
        if (!shown)
        {
            mSavedOpacity = opacity();
            setOpacity(1.0);
        }
        else
        {
            setOpacity(mSavedOpacity);
        }
        update();
    }
    // Clicking the camera's name label selects the camera (its properties show); the callback is the tab's. A press anywhere else on the camera is not taken: it is a rubber band start or a click on what is above it.
    void SetLabelClickedHandler(std::function<void(EditorCamera*)> handler)
    {
        mLabelClicked = std::move(handler);
    }
    // The label is as big on the screen whatever the zoom (kLabelWidth x kLabelHeight pixels, smaller only when the camera itself gets smaller than about 3 labels); LabelRect() is where it is now
    QRectF LabelRect() const;
    // The outline and the name label, without the picture: drawn again over the camera's foreground layer (EditorInfoLayer)
    void PaintInfo(QPainter* aPainter, const QStyleOptionGraphicsItem* aOption);
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void paint(QPainter* aPainter, const QStyleOptionGraphicsItem* aOption, QWidget* aWidget) override;

    const EditorCamera* GetCamera() const
    {
        return mCamera;
    }
    
    EditorCamera* GetCamera()
    {
        return mCamera;
    }

    // Reads the images of the camera from the files next to the path; makeImage puts one in the
    // ImageStore.
    void Load(QString basePath, const std::function<ImageRef(const QString&)>& makeImage);

private:
    // Scene units per screen pixel as of the last paint (the label's size)
    mutable qreal mUnit = 1.0;
    EditorCamera* mCamera = nullptr;
    bool mShowOutline = true;
    std::function<void(EditorCamera*)> mLabelClicked;
    qreal mSavedOpacity = 1.0;
};
