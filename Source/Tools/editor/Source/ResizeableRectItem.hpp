#pragma once

#include <QGraphicsRectItem>
#include <QGraphicsView>
#include <QImage>
#include "LcdPreview.hpp"
#include <QPainterPath>
#include "IGraphicsItem.hpp"
#include "SpritePlacement.hpp"
#include <memory>

class MapObjectBase;
class Model;
class GridSnapSettings;
class IGridPointSnapper;
class SpriteContext;

class ResizeableRectItem final : public IGraphicsItem, public QGraphicsItem
{
public:
    ResizeableRectItem(QGraphicsView* pView, MapObjectBase* pMapObject, Model& model, int transparency, GridSnapSettings& snapSettings, IGridPointSnapper& snapper, std::shared_ptr<SpriteContext> sprites = nullptr);
    enum { Type = UserType + 1 };
    int type() const override { return Type; }
    QRectF CurrentRect() const;
    MapObjectBase* GetMapObject() const { return mMapObject; }
 
    // Takes the geometry from the model. The only way an item's
    // rectangle changes; the scene calls it when the model says the object changed.
    void SyncFromModel();
    const Model& GetModelForAutomation() const
    {
        return mModel;
    }

    // The sprites were switched on or off, or the data they come from changed.
    void SpritesChanged();
    void PaintLcd(QPainter* aPainter) const;
    void DrawSprite(QPainter* aPainter) const;

    // What the item shows besides its rectangle: "off" (sprites are switched off), "none" (the type has
    // no sprite), "shown" or "error" (the sprite could not be loaded; the tooltip says why).
    const char* SpriteStateName() const;
    // Why the object is not where its type's rule puts it (see Model::PlacementProblem); empty if it is
    QString PlacementProblemText() const
    {
        return PlacementProblem();
    }
    // The level data this object's place depends on changed (a track line, a floor, a platform): the sprite is worked out again if it is drawn where the game will
    // put the object (Model::DisplaySpot)
    void DisplayDependenciesChanged();
    // What the tooltip says about where the game puts it (a run time position), or empty
    QString DisplayNoteText() const
    {
        PlacementProblem();
        return mNote;
    }
    // Whether the object has an icon, and whether it is drawn (not when the sprite is: it replaces it)
    bool HasIcon() const
    {
        return !m_Pixmap.isNull();
    }
    bool IconShown() const
    {
        ResolveSprite();
        return !m_Pixmap.isNull() && mSpriteState != SpriteState::eShown;
    }
    // The sprite's rectangle in the scene (empty unless shown).
    QRectF SpriteSceneRect() const;
    // The animation the sprite is drawn from ("group/name") and whether it is flipped; empty when no sprite is shown
    QString SpriteAnimation() const;
    bool SpriteFlipped() const;


private:  // From QGraphicsItem
    void mousePressEvent(QGraphicsSceneMouseEvent* aEvent) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent* aEvent) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* aEvent) override;
    void paint(QPainter* aPainter, const QStyleOptionGraphicsItem* aOption, QWidget* aWidget = nullptr) override;
    void hoverMoveEvent(QGraphicsSceneHoverEvent* aEvent) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent* aEvent) override;
    QRectF boundingRect() const override;
    // Only the rectangle is the item for clicks, drags and resizes; the sprite is drawn on it but is not hit.
    QPainterPath shape() const override;
private:
    enum eResize
    {
        eResize_None,
        eResize_TopLeftCorner,
        eResize_TopRightCorner,
        eResize_BottomLeftCorner,
        eResize_BottomRightCorner,
        eResize_Top,
        eResize_Left,
        eResize_Right,
        eResize_Bottom
    };
    void Init();
    void UpdateIcon();
    eResize getResizeLocation( QPointF aPos, QRectF aRect );
    bool IsNear( qreal xP1, qreal xP2 );
    void onResize( QPointF aPos );
    void SetViewCursor(Qt::CursorShape cursor);
    qreal CalcZPos() const;
    void ReadGeometry();
    
    void setWidth(int width)
    {
        if (mWidth != width)
        {
            prepareGeometryChange();
            mWidth = width;
        }
    }

    void setHeight(int height)
    {
        if (mHeight != height)
        {
            prepareGeometryChange();
            mHeight = height;
        }
    }

    QString ObjectNameInTitleCase();

    // Why the object is not where its type's rule puts it (empty if it is, or there is no rule): cached until the model changes.
    const QString& PlacementProblem() const;
    void UpdateToolTip() const;
    // The rectangle with its pen: where the item is picked and resized.
    QRectF RectBounds() const;

    enum class SpriteState
    {
        eUnknown, // not looked at yet (it is resolved the first time it is needed)
        eOff,
        eNone,
        eShown,
        eError
    };
    void ResolveSprite() const;
    void InvalidateSprite();

private:
    eResize m_ResizeMode = eResize_None;
    static const quint32 kMinRectSize;
    QPixmap m_Pixmap;
    QGraphicsView* mView = nullptr;
    MapObjectBase* mMapObject = nullptr;
    Model& mModel;
    // Where the object was when the button went down.
    int mPressX = 0;
    int mPressY = 0;
    int mWidth = 0;
    int mHeight = 0;

    GridSnapSettings& mSnapSettings;
    IGridPointSnapper& mPointSnapper;

    QString mNoIconObjectName = "";
    QString mIconPath;

    std::shared_ptr<SpriteContext> mSprites;
    mutable SpriteState mSpriteState = SpriteState::eUnknown;
    // In the item's coordinates (shown only).
    mutable QRectF mSpriteRect;
    mutable QImage mSpriteImage;
    mutable bool mSpriteFlipX = false;
    mutable QString mSpriteAnimation;
    mutable double mSpriteScale = 1.0;
    // The PSX semi transparency mode the sprite is drawn with (0 to 3), or -1 for none
    mutable int mSpriteBlend = -1;
    mutable unsigned mSpriteGeneration = 0;
    mutable QString mSpriteError;
    mutable QString mProblem;
    mutable QString mNote;
    // The LCD text of the object (screens, boards, counters), with the font sheet it is cut from; drawn above the sprite
    mutable LcdPreview mLcd;
    mutable QImage mLcdSheet;
    mutable bool mDisplayDependent = false;
    mutable quint64 mProblemCounter = ~quint64(0);
};
