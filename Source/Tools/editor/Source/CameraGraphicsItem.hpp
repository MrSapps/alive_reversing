#pragma once

#include <QGraphicsRectItem>
#include <QPixmap>
#include <functional>
#include "ImageStore.hpp"

struct EditorCamera;

// Where AO's camera picture is in its 1024 by 480 cell: the game's screen is 368 wide and starts 256 along (the camera is at cell x + 440, half a screen (184) back, AO Map and
// ScreenManager.cpp); down from the top it is 115, as the drawing audit measured it against the game's screenshots (the 258 and 114 this was before put every AO sprite about 2 units too far left of the picture)
constexpr int kAoPictureOffsetX = 256;
constexpr int kAoPictureOffsetY = 115;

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
    void Load(QString basePath, const std::function<ImageRef(const QPixmap&)>& makeImage);

private:
    EditorCamera* mCamera = nullptr;
    bool mShowOutline = true;
    qreal mSavedOpacity = 1.0;
};
