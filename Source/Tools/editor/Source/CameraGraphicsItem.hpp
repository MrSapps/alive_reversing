#pragma once

#include <QGraphicsRectItem>
#include <QPixmap>
#include <functional>
#include "ImageStore.hpp"

struct EditorCamera;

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
