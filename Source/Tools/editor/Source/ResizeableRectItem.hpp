#pragma once
#include <vector>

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
struct SpriteFrame;

class ResizeableRectItem final : public IGraphicsItem, public QGraphicsItem
{
public:
    // Only the outline of the rectangle (red dashed when selected, magenta for a placement problem, orange for a sprite that did not load, else black): drawn again over the camera's
    // foreground layer so an object under it can always be found and clicked (EditorInfoLayer)
    void PaintOutline(QPainter* aPainter) const;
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
    // One tick of "Animate objects" (the timer calls it for what is in view, outside painting): the picture goes to the frame the game shows by now. Only the frame is loaded again,
    // except for a picture that also moves (a bird portal's doves), which is worked out again.
    void StepAnimation();
    void PaintLcd(QPainter* aPainter) const;
    void PaintRopes(QPainter* aPainter) const;
    bool PairSelected() const;
    void DrawSprite(QPainter* aPainter) const;
    // The sprite as the game draws it where it stands: with the colour the shadow zones around it give it (the picture itself when no zone touches it)
    const QImage& ColouredSprite() const;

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
    // The part of the picture that has pixels (alpha-trimmed, cached per frame): where a link should end and what a point object outlines. The whole picture for a ring or LCD text
    QRectF VisibleSpriteRect() const;
    QRectF VisibleSpriteSceneRect() const;
    // A picture that is mostly empty (an open trap door: a frame and nothing in it): less than a third of its pixels are opaque. A link to it ends at the opaque pixel nearest to where it comes from
    bool SparsePicture() const;
    QPointF NearestOpaqueScenePoint(const QPointF& from) const;
    // The object's shown bounds in the scene (see ResizeableRectItem::ShownSceneRect in the .cpp)
    QRectF ShownSceneRect() const;
    // Where the item is picked and resized, in the scene (the rectangle, or the picture of a type whose game uses only a point of its rectangle)
    QRectF PickSceneRect() const
    {
        return shape().boundingRect().translated(x(), y());
    }
    // The icon drawn when there is no sprite (a resource path, empty for none)
    QString IconPath() const
    {
        return mIconPath;
    }
    bool SpriteDimmed() const
    {
        SpriteFarForAutomation();
        return mSpriteDimmed;
    }
    bool SpriteFarForAutomation() const
    {
        return SpriteFar();
    }
    // True when the anchor and its line to a far picture are shown (a type with no rectangle drawn)
    bool AnchorShown() const
    {
        return PointShown() && SpriteFar();
    }
    // The anchor's box in the scene (empty unless shown)
    QRectF AnchorSceneRect() const
    {
        const qreal half = 7.0 / std::max<qreal>(0.01, mView ? mView->transform().m11() : 1.0);
        return AnchorShown() ? QRectF(x() + mWidth / 2.0 - half, y() + mHeight / 2.0 - half, half * 2, half * 2) : QRectF();
    }
    // True when the picture is what is outlined and picked (RectUse.hpp) and the rectangle is not drawn
    bool OutlinedByPicture() const
    {
        return PointShown();
    }
    // The animation the sprite is drawn from ("group/name") and whether it is flipped; empty when no sprite is shown
    QString SpriteAnimation() const;
    // The frame of that animation shown now (0: the first)
    int SpriteFrameShown() const;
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
    // What is outlined and picked: the rectangle, or the picture for a type whose game uses only a point of its rectangle (RectUse.hpp)
    QRectF OutlineRect() const;
public:
    // The view was zoomed: a picture-sized pick area has a minimum size in screen pixels
    void ViewScaleChanged();
private:
    bool PointShown() const;
    // The shown picture is far from the TLV's rectangle (the game puts the object where its placement rule says, for instance on the end of a track line a camera away): the picture and the
    // rectangle (or the anchor, for a type that draws no rectangle) are joined by a thin line
    bool SpriteFar() const;
    // The anchor: the middle of the TLV's rectangle, in item coordinates
    QPointF AnchorPoint() const
    {
        return QPointF(mWidth / 2.0, mHeight / 2.0);
    }
    // The point of the picture's box nearest to the anchor (where the line ends)
    QPointF LeaderEnd() const;

    enum class SpriteState
    {
        eUnknown, // not looked at yet (it is resolved the first time it is needed)
        eOff,
        eNone,
        eShown,
        eError
    };
    void ResolveSprite() const;
    // The frame of the animation `spec` names that the picture shows now, and the picture's rectangles and image from it
    const SpriteFrame& CurrentFrame(const SpriteSpec& spec) const;
    void ApplyFrame(const SpriteSpec& spec, const SpriteFrame& frame) const;
    void InvalidateSprite();

private:
    eResize m_ResizeMode = eResize_None;
    static const quint32 kMinRectSize;
    QPixmap m_Pixmap;
    QGraphicsView* mView = nullptr;
    MapObjectBase* mMapObject = nullptr;
    bool mPointObject = false;
    Model& mModel;
    // Where the object was when the button went down.
    // A drag that started on the picture of an object with a position of its own (a security door's X and Y) moves that position, not the rectangle
    bool mSpriteDrag = false;
    int mPressOwnX = 0;
    int mPressOwnY = 0;
    bool HasOwnPosition() const;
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
    mutable QImage mSpriteMask;
    mutable QString mTintEffect;
    mutable qint64 mOpaqueKey = 0;
    mutable SpriteSpec mAnimSpec; // what the last full resolve worked out, so a frame step only loads the next frame
    mutable quint64 mPulleyKeySeen = ~0ull;
    mutable int mFrameCount = 1; // of the animation the picture shows
    mutable int mShownTick = -1; // the animation tick the picture was resolved for
    mutable int mShownFrame = 0; // the frame of its animation the picture shows
    mutable QRectF mOpaqueFraction = QRectF(0, 0, 1, 1); // the opaque part of the frame as fractions of it, before any flip
    mutable bool mSpriteFlipX = false;
    mutable QString mSpriteAnimation;
    mutable double mSpriteScale = 1.0;
    // The PSX semi transparency mode the sprite is drawn with (0 to 3), or -1 for none
    mutable int mSpriteBlend = -1;
    mutable bool mSpriteDimmed = false;
    // The rectangle of each copy of the picture when there are several (the doves of a bird portal); mSpriteRect is their union
    mutable std::vector<QRectF> mSpriteRects;
    mutable QString mFarNote;
    // Where the object is and the middle of its frame's bounding box, for the shadow zones (what the game's VRender looks up), and the sprite with a zone's colour applied (kept while the colour is the same)
    mutable double mSpriteObjX = 0.0;
    mutable double mSpriteObjY = 0.0;
    mutable int mSpriteBoundMinY = 0;
    mutable int mSpriteBoundMaxY = 0;
    mutable QImage mTintedImage;
    mutable qint64 mTintedFor = 0;
    mutable int mTintRgb = -1;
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
