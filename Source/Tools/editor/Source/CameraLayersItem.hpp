#pragma once

#include <QGraphicsItem>
#include <QPixmap>
#include <map>
#include "ImageStore.hpp"

class EditorGraphicsScene;

// The camera pictures' foreground and background layers (the game's FG1 layers, FG1.cpp), drawn over the sprites the way the game's ordering table puts them: the background layer (layer 18) over
// the half scale objects and under the full scale ones, the foreground layer (layer 37) over everything. One item of each kind per scene, covering every camera; it takes no mouse input.
class CameraLayersItem final : public QGraphicsItem
{
public:
    CameraLayersItem(EditorGraphicsScene* scene, bool foreground);

    QRectF boundingRect() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;

    // The z values: the half scale sprites are below the background layer, everything else above it, and the foreground layer is above all of them
    static constexpr qreal kHalfScaleSpriteZ = 1.2;
    static constexpr qreal kBackgroundLayerZ = 1.5;
    static constexpr qreal kForegroundLayerZ = 2000000.0;

private:
    // The camera picture cut through each camera's layer mask, kept while neither picture changes
    struct Cached final
    {
        ImageRef mCamera;
        ImageRef mLayer;
        QPixmap mPicture;
    };
    std::map<const void*, Cached> mCache;
    EditorGraphicsScene* mScene = nullptr;
    bool mForeground = false;
};
