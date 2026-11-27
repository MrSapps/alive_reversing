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
};
