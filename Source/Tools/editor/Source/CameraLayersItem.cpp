#include "CameraLayersItem.hpp"
#include "CameraGraphicsItem.hpp"
#include "EditorCamera.hpp"
#include "EditorGraphicsScene.hpp"
#include <QImage>
#include <QPainter>
#include <set>

CameraLayersItem::CameraLayersItem(EditorGraphicsScene* scene, bool foreground)
    : mScene(scene), mForeground(foreground)
{
    setZValue(foreground ? kForegroundLayerZ : kBackgroundLayerZ);
    setAcceptedMouseButtons(Qt::NoButton);
}

QRectF CameraLayersItem::boundingRect() const
{
    return mScene->sceneRect();
}

// What the game does with a layer (Sdl3Texture::FromMask): the layer file is a mask, black where nothing is drawn, and where it is not black the camera picture's own pixel is
static QPixmap MaskedCameraPicture(const QPixmap& camera, const QPixmap& mask)
{
    QImage result = camera.toImage().convertToFormat(QImage::Format_ARGB32);
    QImage maskImage = mask.toImage().convertToFormat(QImage::Format_ARGB32);
    if (maskImage.size() != result.size())
    {
        maskImage = maskImage.scaled(result.size(), Qt::IgnoreAspectRatio, Qt::FastTransformation);
    }
    for (int y = 0; y < result.height(); y++)
    {
        QRgb* out = reinterpret_cast<QRgb*>(result.scanLine(y));
        const QRgb* in = reinterpret_cast<const QRgb*>(maskImage.constScanLine(y));
        for (int x = 0; x < result.width(); x++)
        {
            if ((in[x] & 0x00FFFFFF) == 0)
            {
                out[x] = 0;
            }
        }
    }
    return QPixmap::fromImage(result);
}

void CameraLayersItem::paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget*)
{
    // Past 4x the pictures are scaled by the nearest pixel
    painter->setRenderHint(QPainter::SmoothPixmapTransform, painter->worldTransform().m11() < 4.0);
    std::set<const void*> used;
    for (const auto& entry : mScene->CameraItems())
    {
        const CameraGraphicsItem* item = entry.second;
        if (!item->GetCamera() || !item->sceneBoundingRect().intersects(option->exposedRect))
        {
            continue;
        }
        const auto& layers = item->GetCamera()->mCameraImageandLayers;
        const ImageRef& layer = mForeground ? layers.mForegroundLayer : layers.mBackgroundLayer;
        if (layer.IsNull())
        {
            continue;
        }
        // Where the camera picture is drawn (CameraGraphicsItem::paint, AO's rectangles being bigger than the picture)
        int offX = 0;
        int offY = 0;
        if (item->rect().width() >= 1024)
        {
            offX = kAoPictureOffsetX;
            offY = kAoPictureOffsetY;
        }
        const ImageRef& cameraPicture = layers.mCameraImage;
        if (cameraPicture.IsNull())
        {
            continue;
        }
        Cached& cached = mCache[item->GetCamera()];
        used.insert(item->GetCamera());
        if (cached.mCamera != cameraPicture || cached.mLayer != layer)
        {
            // Both pictures are decoded in an idle step when they are not yet (nothing is drawn until then)
            bool cameraReady = false;
            bool layerReady = false;
            const QPixmap cameraPixels = cameraPicture.TryPixmap(&cameraReady);
            const QPixmap layerPixels = layer.TryPixmap(&layerReady);
            if (!cameraReady || !layerReady)
            {
                continue;
            }
            cached.mCamera = cameraPicture;
            cached.mLayer = layer;
            cached.mPicture = MaskedCameraPicture(cameraPixels, layerPixels);
        }
        painter->drawPixmap(QRect(static_cast<int>(item->rect().x()) + offX, static_cast<int>(item->rect().y()) + offY, 368, 240), cached.mPicture);
    }
    // The masked pictures are copies of decoded pictures: only the cameras painted just now keep one (and at most a few more)
    if (mCache.size() > 6)
    {
        for (auto it = mCache.begin(); it != mCache.end();)
        {
            it = used.count(it->first) ? std::next(it) : mCache.erase(it);
        }
    }
}
