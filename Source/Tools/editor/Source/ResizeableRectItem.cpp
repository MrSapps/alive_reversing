#include "ResizeableRectItem.hpp"
#include <set>
#include "../../relive_lib/SpriteFx.hpp"
#include "../../relive_lib/ObjectInit/RectUse.hpp"
#include "../../relive_lib/LevelColours.hpp"
#include "CameraLayersItem.hpp"
#include <algorithm>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsSceneMoveEvent>
#include <QPainter>
#include <QTimer>
#include <QPointF>
#include <QCursor>
#include <QDebug>
#include <QStyleOptionGraphicsItem>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QPixmapCache>
#include "GridSnapSettings.hpp"
#include "Model.hpp"
#include "EditorGraphicsScene.hpp"
#include "SpriteLoader.hpp"
#include <nlohmann/json.hpp>
#include "../../relive_lib/Types.hpp"
#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"

// Lines are as many screen pixels wide at any zoom (a scene-wide pen is a blob at 32x)
static QPen ScreenPen(const QColor& colour, int width, Qt::PenStyle style)
{
    QPen pen(colour, width, style);
    pen.setCosmetic(true);
    return pen;
}

const quint32 ResizeableRectItem::kMinRectSize = 10;

ResizeableRectItem::ResizeableRectItem(QGraphicsView* pView, MapObjectBase* pMapObject, Model& model, int transparency, GridSnapSettings& snapSettings, IGridPointSnapper& snapper, std::shared_ptr<SpriteContext> sprites)
      : mView(pView), mMapObject(pMapObject), mModel(model), mSnapSettings(snapSettings), mPointSnapper(snapper), mSprites(std::move(sprites))
{
    mPointObject = RectUse::IsNotAnArea(mMapObject->mBaseTlv->mTlvType, mModel.Game());
    ReadGeometry();

    Init();
    setZValue(3.0 + CalcZPos());

    SetTransparency(this, transparency);
}

// TODO: Re-calc on new w/h
qreal ResizeableRectItem::CalcZPos() const
{
    // Why isn't area == 1 ?
    const QRectF outline = OutlineRect();
    float area = ((float)outline.width() * (float)outline.height()) / 4294836225.0f;
    float percentArea = area * 100.0f;

    qreal zpos = 999999.0f - (percentArea*1000.0f);
    // Negative zpos underflows and breaks resize/selection.
    if (zpos < 0)
    {
        zpos = 0;
    }
    return zpos;
}

void ResizeableRectItem::mousePressEvent( QGraphicsSceneMouseEvent* aEvent )
{
    mSpriteDrag = false;
    if (aEvent->button() == Qt::LeftButton && HasOwnPosition())
    {
        ResolveSprite();
        if (mSpriteState == SpriteState::eShown && mSpriteRect.contains(aEvent->pos()))
        {
            // The picture: its own position is what is dragged (the rectangle is not moved or resized)
            mSpriteDrag = true;
            m_ResizeMode = eResize_None;
            mPressOwnX = static_cast<int>(std::lround(mSpriteObjX));
            mPressOwnY = static_cast<int>(std::lround(mSpriteObjY));
            SetViewCursor(Qt::ClosedHandCursor);
            QGraphicsItem::mousePressEvent(aEvent);
            return;
        }
    }
    if (aEvent->button() == Qt::LeftButton && QGraphicsItem::isSelected())
    {
        m_ResizeMode = getResizeLocation(aEvent->pos(), RectBounds());
        if (m_ResizeMode == eResize_None)
        {
            SetViewCursor(Qt::ClosedHandCursor);
        }
    }

    // Where the object is now: a body drag puts it at this plus how far the mouse has gone.
    mPressX = mMapObject->XPos();
    mPressY = mMapObject->YPos();

    QGraphicsItem::mousePressEvent( aEvent );
}

void ResizeableRectItem::mouseMoveEvent( QGraphicsSceneMouseEvent* aEvent )
{
    if (!(aEvent->buttons() & Qt::LeftButton))
    {
        return;
    }

    // The first move after the press opens the edit; false once it was cancelled (Escape, focus
    // loss) until the button is pressed again.
    auto* pScene = static_cast<EditorGraphicsScene*>(scene());
    if (!pScene->EnsureGeometryEdit())
    {
        return;
    }

    if (mSpriteDrag)
    {
        const QPointF total = aEvent->scenePos() - aEvent->buttonDownScenePos(Qt::LeftButton);
        const int wantedX = mPointSnapper.SnapX(mSnapSettings.MapObjectSnapping().mSnapX, static_cast<int>(mPressOwnX + total.x()));
        const int wantedY = mPointSnapper.SnapY(mSnapSettings.MapObjectSnapping().mSnapY, static_cast<int>(mPressOwnY + total.y()));
        mModel.SetOwnPosition(mMapObject, wantedX, wantedY);
        pScene->MarkOwnPositionMoved();
        return;
    }

    if ( m_ResizeMode != eResize_None )
    {
        onResize(mView->mapToParent(aEvent->scenePos().toPoint()));
        return;
    }

    // Where the grabbed object should be: the same truncation to whole pixels and grid snap a move
    // always had. The model moves the whole selection by what that takes and clamps it as a
    // group.
    const QPointF total = aEvent->scenePos() - aEvent->buttonDownScenePos(Qt::LeftButton);
    const int wantedX = mPointSnapper.SnapX(mSnapSettings.MapObjectSnapping().mSnapX, static_cast<int>(mPressX + total.x()));
    const int wantedY = mPointSnapper.SnapY(mSnapSettings.MapObjectSnapping().mSnapY, static_cast<int>(mPressY + total.y()));
    pScene->MoveSelectionBy(wantedX - mMapObject->XPos(), wantedY - mMapObject->YPos());
}

void ResizeableRectItem::mouseReleaseEvent( QGraphicsSceneMouseEvent* aEvent )
{
    if ( aEvent->button() == Qt::LeftButton )
    {
        m_ResizeMode = eResize_None;
        mSpriteDrag = false;
    }
    QGraphicsItem::mouseReleaseEvent( aEvent );
}

// The sprite, flipped and blended as the game draws it: PSX semi transparency modes 0 (half of each), 1 (added), 2 (subtracted: approximated by the difference) and 3 (a quarter of the sprite added)
void ResizeableRectItem::DrawSprite(QPainter* aPainter) const
{
    aPainter->save();
    // What a spawner will make is dimmed
    if (mSpriteDimmed)
    {
        aPainter->setOpacity(aPainter->opacity() * 0.7);
    }
    // The sprites too are scaled by the nearest pixel past 4x
    aPainter->setRenderHint(QPainter::SmoothPixmapTransform, aPainter->worldTransform().m11() < 4.0);
    if (mSpriteFlipX)
    {
        aPainter->translate(mSpriteRect.left() + mSpriteRect.right(), 0);
        aPainter->scale(-1, 1);
    }
    switch (mSpriteBlend)
    {
        case 0:
            aPainter->setOpacity(aPainter->opacity() * 0.5);
            break;
        case 1:
            aPainter->setCompositionMode(QPainter::CompositionMode_Plus);
            break;
        case 2:
            aPainter->setCompositionMode(QPainter::CompositionMode_Difference);
            break;
        case 3:
            aPainter->setCompositionMode(QPainter::CompositionMode_Plus);
            aPainter->setOpacity(aPainter->opacity() * 0.25);
            break;
        default:
            break;
    }
    if (mSpriteRects.size() > 1)
    {
        for (const QRectF& rect : mSpriteRects)
        {
            aPainter->drawImage(rect, ColouredSprite());
        }
    }
    else
    {
        aPainter->drawImage(mSpriteRect, ColouredSprite());
    }
    aPainter->restore();
}

const QImage& ResizeableRectItem::ColouredSprite() const
{
    if (!mSprites || !mMapObject)
    {
        return mSpriteImage;
    }
    // The colour the level gives objects of this class (LevelColours, the code the game asks), then the shadow zones add theirs on top, as in the game
    s16 r = 127, g = 127, b = 127;
    QString effectFile;
    float matrix[3][4] = {};
    bool hasEffect = false;
    {
        const char* tintClass = LevelColours::ClassOf(mMapObject->mBaseTlv->mTlvType);
        u8 tr = 0, tg = 0, tb = 0;
        if (*tintClass && LevelColours::Tint(mModel.ColourInfo(), tintClass, tr, tg, tb))
        {
            r = tr;
            g = tg;
            b = tb;
        }
        if (*tintClass)
        {
            // The level's recolour of the class (its "palettes" entry, a .pal file: a colour change matrix since sprites are true colour), applied before the tint as the renderers do
            effectFile = QString::fromStdString(LevelColours::Palette(mModel.ColourInfo(), tintClass));
            hasEffect = !effectFile.isEmpty() && mSprites->LoaderFor(mModel.Game()).ColourEffect(effectFile, matrix);
        }
    }
    const auto* editorScene = dynamic_cast<const EditorGraphicsScene*>(scene());
    const bool isAe = mModel.Game() == GameType::eAe;
    if (mSprites->ShadowZonesShown() && editorScene && !editorScene->ShadowZones().empty() && ShadowZoneColour::ObjectApplies(mMapObject->mBaseTlv->mTlvType, isAe))
    {
        // The game looks at the object's x and at the middle of its bounding box (the frame's, scaled and added to its y): BaseAnimatedWithPhysicsGameObject::VRender
        const FP scale = mSpriteScale < 0.75 ? FP_FromDouble(0.5) : FP_FromInteger(1);
        const s32 top = FP_GetExponent(FP_FromInteger(mSpriteBoundMinY) * scale) + static_cast<s32>(mSpriteObjY);
        const s32 bottom = FP_GetExponent(FP_FromInteger(mSpriteBoundMaxY) * scale) + static_cast<s32>(mSpriteObjY);
        ShadowZoneColour::Calculate(editorScene->ShadowZones(), static_cast<s32>(mSpriteObjX), (top + bottom) / 2, mSpriteScale < 0.75, r, g, b);
    }
    const int rgb = (r << 16) | (g << 8) | b;
    if (r == 127 && g == 127 && b == 127 && !hasEffect)
    {
        return mSpriteImage;
    }
    if (mTintRgb != rgb || mTintedFor != mSpriteImage.cacheKey() || mTintEffect != effectFile)
    {
        // The renderer's order (Sdl3Texture::ConvertTexel): the colour change matrix (SpriteFx::ApplyMatrix, the renderers' own sum), then the shading by colour / 127.5, less where the sheet's mask says
        // the texel glows
        mTintedImage = SpriteShading::Apply(mSpriteImage, mSpriteMask, hasEffect ? matrix : nullptr, r, g, b);
        mTintRgb = rgb;
        mTintedFor = mSpriteImage.cacheKey();
        mTintEffect = effectFile;
    }
    return mTintedImage;
}

bool ResizeableRectItem::PairSelected() const
{
    // the pulley of a selected lift, or a lift of a selected pulley: the pair is lit together
    const auto* editorScene = dynamic_cast<const EditorGraphicsScene*>(scene());
    if (!editorScene || !mMapObject)
    {
        return false;
    }
    std::vector<const MapObjectBase*> others;
    if (mMapObject->mBaseTlv->mTlvType == ReliveTypes::ePulley)
    {
        others = mModel.Pulleys().LiftsOf(mMapObject);
    }
    else if (mMapObject->mBaseTlv->mTlvType == ReliveTypes::eLiftPoint)
    {
        if (const PulleyPairs::LiftEnd* end = mModel.Pulleys().ForLift(mMapObject))
        {
            if (end->mPulley)
            {
                others.push_back(end->mPulley);
            }
        }
    }
    for (const MapObjectBase* other : others)
    {
        if (const ResizeableRectItem* item = editorScene->ItemForObject(other))
        {
            if (item->isSelected())
            {
                return true;
            }
        }
    }
    return false;
}

void ResizeableRectItem::PaintRopes(QPainter* aPainter) const
{
    // A lift's two ropes at rest, from its pulley (or the top of the screen: the top of its camera) down to the platform (PulleyInit::RopesAtRest, the game's numbers): two thin lines
    if (!mMapObject || mMapObject->mBaseTlv->mTlvType != ReliveTypes::eLiftPoint)
    {
        return;
    }
    const PulleyPairs::LiftEnd* end = mModel.Pulleys().ForLift(mMapObject);
    if (!end)
    {
        return;
    }
    const qreal top = end->mHasPulley ? end->mRopes.mTop : std::max(0, static_cast<int>(y()) / static_cast<int>(mModel.CameraGridHeight()) * static_cast<int>(mModel.CameraGridHeight()));
    QPen pen(QColor(120, 90, 50), 2.0);
    pen.setCosmetic(true);
    aPainter->save();
    aPainter->setPen(pen);
    const bool highlight = isSelected() || PairSelected();
    if (highlight)
    {
        aPainter->setPen(QPen(QColor(255, 200, 0), 3.0));
    }
    for (const int x : {end->mRopes.mX1, end->mRopes.mX2})
    {
        aPainter->drawLine(QPointF(x - this->x(), top - this->y()), QPointF(x - this->x(), end->mRopes.mBottom - this->y()));
    }
    aPainter->restore();
}

void ResizeableRectItem::PaintLcd(QPainter* aPainter) const
{
    if (!mLcd.Empty())
    {
        aPainter->save();
        if (mLcd.mFaded)
        {
            aPainter->setOpacity(aPainter->opacity() * 0.4);
        }
        for (const auto& poly : mLcd.mPolys)
        {
            // The game's Poly_G4 is two triangles, (0, 1, 2) and (1, 3, 2): the corners are in Z order, not around the quad (drawn round, the bar was a bow tie). Each triangle gets the average of its corners' colours
            const QPointF origin(x(), y());
            const int tris[2][3] = {{0, 1, 2}, {1, 3, 2}};
            aPainter->setPen(Qt::NoPen);
            for (const auto& tri : tris)
            {
                const QPolygonF shape(QVector<QPointF>{poly.mPoints[tri[0]] - origin, poly.mPoints[tri[1]] - origin, poly.mPoints[tri[2]] - origin});
                const int r = (poly.mColours[tri[0]].red() + poly.mColours[tri[1]].red() + poly.mColours[tri[2]].red()) / 3;
                const int g = (poly.mColours[tri[0]].green() + poly.mColours[tri[1]].green() + poly.mColours[tri[2]].green()) / 3;
                aPainter->setBrush(QColor(r, g, 0));
                aPainter->drawPolygon(shape);
            }
        }
        if (mLcd.mHasClip)
        {
            aPainter->setClipRect(mLcd.mClip.translated(-x(), -y()));
        }
        for (const auto& q : mLcd.mQuads)
        {
            aPainter->drawImage(q.mDest.translated(-x(), -y()), mLcdSheet, q.mSource);
        }
        aPainter->restore();
    }
}

void ResizeableRectItem::PaintOutline(QPainter* aPainter) const
{
    if (mSprites && !mSprites->OverlaysShown())
    {
        return;
    }
    QPen pen = ScreenPen(Qt::black, 2, Qt::SolidLine);
    if (isSelected())
    {
        pen = ScreenPen(Qt::red, 2, Qt::DashLine);
    }
    else if (!PlacementProblem().isEmpty())
    {
        pen = ScreenPen(QColor(220, 0, 200), 3, Qt::SolidLine);
    }
    else if (mSpriteState == SpriteState::eError)
    {
        pen = ScreenPen(QColor(255, 140, 0), 2, Qt::SolidLine);
    }
    else
    {
        // A thin light line inside the black one: the black alone is lost on a dark foreground
        aPainter->setPen(ScreenPen(QColor(255, 255, 255, 170), 4, Qt::SolidLine));
        aPainter->setBrush(Qt::NoBrush);
        aPainter->drawRect(OutlineRect());
    }
    aPainter->setPen(pen);
    aPainter->setBrush(Qt::NoBrush);
    aPainter->drawRect(OutlineRect());
}

void ResizeableRectItem::paint( QPainter* aPainter, const QStyleOptionGraphicsItem* /*aOption*/, QWidget* /*aWidget*/)
{
    ResolveSprite();
    QRectF cRect = OutlineRect();
    bool spriteShown = mSpriteState == SpriteState::eShown;
    if (spriteShown && mSprites && !mSprites->OnlyObject().isEmpty() && QString::fromStdString(mMapObject->mBaseTlv->mId.ToString()) != mSprites->OnlyObject())
    {
        // The drawing audit's picture of one object: no other object draws
        return;
    }

    // Where the game puts it against the camera's layers: a half scale object (the background) is under the background layer, the others over it
    const qreal wantedZ = spriteShown && mSpriteScale < 0.75 ? CameraLayersItem::kHalfScaleSpriteZ + CalcZPos() * 1e-9 : 3.0 + CalcZPos();
    if (zValue() != wantedZ)
    {
        const_cast<ResizeableRectItem*>(this)->setZValue(wantedZ);
    }

    if (mSprites && !mSprites->OverlaysShown())
    {
        // Only what the game would draw: the sprite and the LCD text, no rectangle
        if (spriteShown)
        {
            DrawSprite(aPainter);
            PaintLcd(aPainter);
        }
        return;
    }

    if ( isSelected() )
    {
        aPainter->setPen( ScreenPen( Qt::red, 2, Qt::DashLine ) );
    }
    else if (PairSelected())
    {
        aPainter->setPen( ScreenPen( QColor(255, 200, 0), 2, Qt::DashLine ) );
    }
    else if (!PlacementProblem().isEmpty())
    {
        // Not where its type's rule puts it (no floor under it, or the floor moved): a magenta outline, and the tooltip says why
        aPainter->setPen( ScreenPen( QColor(220, 0, 200), 3, Qt::SolidLine ) );
    }
    else if (mSpriteState == SpriteState::eError)
    {
        // The sprite could not be loaded: an outline in another colour (the tooltip says why).
        aPainter->setPen( ScreenPen( QColor(255, 140, 0), 2, Qt::SolidLine ) );
    }
    else
    {
        // Draw normal rect
        aPainter->setPen( ScreenPen( Qt::black, 2, Qt::SolidLine ) );
    }
    
    if (spriteShown && mPointObject)
    {
        // Only a point of the rectangle matters to the game: what is outlined is the picture
        aPainter->setBrush( Qt::NoBrush );
    }
    else if (spriteShown)
    {
        // The sprite says what the object is: the icon is not drawn under it. The rectangle stays what is selected, dragged and resized: an outline with a light
        // translucent fill.
        aPainter->setBrush( QColor( 255, 255, 255, 40 ) );
    }
    else if ( m_Pixmap.isNull() )
    {
        aPainter->setBrush( Qt::darkGray );
    }
    else
    {
       // aPainter->setBrush( QBrush() );
        aPainter->drawPixmap( cRect.x(), cRect.y(), cRect.width(), cRect.height(), m_Pixmap );
    }

    // A ring of pictures (the bird portal's doves): the area rectangle is a real area but is drawn thin and subdued; what is outlined, selected and linked is the ring
    const bool ring = spriteShown && mSpriteRects.size() > 1;
    const QPen itemPen = aPainter->pen();
    if (ring)
    {
        aPainter->setPen(ScreenPen(isSelected() ? QColor(255, 120, 120) : QColor(150, 150, 150), 1, Qt::DotLine));
        aPainter->setBrush(Qt::NoBrush);
    }

    // Draw the rect outline.
    aPainter->drawRect(cRect);

    if (spriteShown)
    {
        PaintRopes(aPainter);
        // On top of the rectangle; the outline is drawn again over it so the rectangle stays what is seen as the item.
        DrawSprite(aPainter);

        aPainter->setBrush(Qt::NoBrush);
        if (ring)
        {
            const qreal pad = 3.0 / std::max<qreal>(0.01, aPainter->worldTransform().m11());
            aPainter->setPen(itemPen);
            aPainter->drawRect(mSpriteRect.adjusted(-pad, -pad, pad, pad));
        }
        else
        {
            aPainter->drawRect(cRect);
        }

        PaintLcd(aPainter);
    }

    // The picture is far from the rectangle: a thin line from the rectangle (or the anchor) to it, and for a type that draws no rectangle the anchor itself, which is where it is dragged
    if (spriteShown && SpriteFar())
    {
        const qreal unit = 1.0 / std::max<qreal>(0.01, aPainter->worldTransform().m11());
        const QColor colour = isSelected() ? QColor(Qt::red) : QColor(40, 40, 40);
        QPen leader(colour, 1.5, Qt::DashLine);
        leader.setCosmetic(true);
        aPainter->setPen(leader);
        aPainter->setBrush(Qt::NoBrush);
        aPainter->drawLine(AnchorPoint(), LeaderEnd());
        if (PointShown())
        {
            QPen pen(colour, 2);
            pen.setCosmetic(true);
            aPainter->setPen(pen);
            aPainter->setBrush(QColor(255, 255, 255, 200));
            const QPointF a = AnchorPoint();
            const qreal r = 6 * unit;
            QPolygonF diamond;
            diamond << QPointF(a.x(), a.y() - r) << QPointF(a.x() + r, a.y()) << QPointF(a.x(), a.y() + r) << QPointF(a.x() - r, a.y());
            aPainter->drawPolygon(diamond);
        }
    }

    // Draw the object name on the rect if no image is provided
    if (m_Pixmap.isNull() && !spriteShown)
    {
        if (mNoIconObjectName.isEmpty())
        {
            // TODO: This seems like a huge hack, obj name should come from the object properties
            // and be localised etc
            //mNoIconObjectName = ObjectNameInTitleCase();
        }

        for (int sizeCandidate = 8; sizeCandidate > 1; sizeCandidate--)
        {
            QFont f = aPainter->font();
            f.setPointSize(sizeCandidate);
            aPainter->setFont(f);
            QFontMetricsF fm(f);
            const auto textRect = fm.boundingRect(cRect, Qt::AlignCenter | Qt::TextWrapAnywhere, mNoIconObjectName);

            if (textRect.width() < cRect.width() &&
                textRect.height() < cRect.height())
            {
                break;
            }
        }
        aPainter->drawText(cRect, Qt::AlignCenter | Qt::TextWrapAnywhere, mNoIconObjectName);
    }
}

QRectF ResizeableRectItem::RectBounds() const
{
    qreal penWidth = 2;
    QRectF rect = OutlineRect();
    if (AnchorShown())
    {
        // the anchor and the line to the picture are part of the item too
        const qreal half = 7.0 / std::max<qreal>(0.01, mView ? mView->transform().m11() : 1.0);
        rect = rect.united(QRectF(AnchorPoint().x() - half, AnchorPoint().y() - half, half * 2, half * 2));
    }
    return QRectF(rect.x() - penWidth / 2, rect.y() - penWidth / 2, rect.width() + penWidth, rect.height() + penWidth);
}

bool ResizeableRectItem::HasOwnPosition() const
{
    int x = 0;
    int y = 0;
    return mMapObject->OwnPosition(x, y);
}

bool ResizeableRectItem::SpriteFar() const
{
    ResolveSprite();
    return mSpriteState == SpriteState::eShown && !mFarNote.isEmpty();
}

QPointF ResizeableRectItem::LeaderEnd() const
{
    const QPointF a = AnchorPoint();
    return QPointF(std::clamp(a.x(), mSpriteRect.left(), mSpriteRect.right()), std::clamp(a.y(), mSpriteRect.top(), mSpriteRect.bottom()));
}

bool ResizeableRectItem::PointShown() const
{
    if (!mPointObject)
    {
        return false;
    }
    ResolveSprite();
    return mSpriteState == SpriteState::eShown && !mSpriteRect.isEmpty();
}

QRectF ResizeableRectItem::ShownSceneRect() const
{
    // What the user sees as the object: the rectangle, or the outline of the picture when the rectangle is not drawn (not the anchor and the line to a far picture)
    return OutlineRect().translated(x(), y());
}

QRectF ResizeableRectItem::OutlineRect() const
{
    if (!PointShown())
    {
        return QRectF(0, 0, mWidth, mHeight);
    }
    // The part of the picture that has pixels, but never smaller than 14 screen pixels across (a tiny picture is still something to click)
    QRectF rect = VisibleSpriteRect();
    const qreal minimum = 14.0 / std::max<qreal>(0.01, mView ? mView->transform().m11() : 1.0);
    if (rect.width() < minimum)
    {
        rect.adjust(-(minimum - rect.width()) / 2, 0, (minimum - rect.width()) / 2, 0);
    }
    if (rect.height() < minimum)
    {
        rect.adjust(0, -(minimum - rect.height()) / 2, 0, (minimum - rect.height()) / 2);
    }
    return rect;
}

void ResizeableRectItem::ViewScaleChanged()
{
    if (mPointObject || !mFarNote.isEmpty())
    {
        prepareGeometryChange();
        update();
    }
}

QRectF ResizeableRectItem::boundingRect() const
{
    // Covers the sprite too, or Qt would clip it and leave pieces of it behind when it moves.
    ResolveSprite();
    QRectF bounds = RectBounds();
    if (mMapObject && mMapObject->mBaseTlv->mTlvType == ReliveTypes::eLiftPoint)
    {
        if (const PulleyPairs::LiftEnd* end = mModel.Pulleys().ForLift(mMapObject))
        {
            // the ropes go up to the pulley (or the top of the camera)
            const qreal top = end->mHasPulley ? end->mRopes.mTop : std::floor(y() / mModel.CameraGridHeight()) * mModel.CameraGridHeight();
            bounds = bounds.united(QRectF(QPointF(std::min(end->mRopes.mX1, end->mRopes.mX2) - x() - 2, top - y() - 2), QPointF(std::max(end->mRopes.mX1, end->mRopes.mX2) - x() + 2, end->mRopes.mBottom - y() + 2)));
        }
    }
    if (mSpriteState == SpriteState::eShown)
    {
        return bounds.united(mSpriteRect.adjusted(-1, -1, 1, 1));
    }
    return bounds;
}

QPainterPath ResizeableRectItem::shape() const
{
    QPainterPath path;
    if (AnchorShown())
    {
        // the picture, the anchor and the thin line between them are all the object (a click or a drag on any of them)
        const qreal unit = 1.0 / std::max<qreal>(0.01, mView ? mView->transform().m11() : 1.0);
        QPainterPath picture;
        picture.addRect(OutlineRect().adjusted(-1, -1, 1, 1));
        QPainterPath anchor;
        anchor.addRect(QRectF(AnchorPoint().x() - 7 * unit, AnchorPoint().y() - 7 * unit, 14 * unit, 14 * unit));
        QPainterPath line(AnchorPoint());
        line.lineTo(LeaderEnd());
        QPainterPathStroker stroker;
        stroker.setWidth(6 * unit);
        // united, not added: the stroke's winding would cancel the anchor box where they overlap and leave a hole at the anchor itself
        return picture.united(anchor).united(stroker.createStroke(line));
    }
    path.addRect(RectBounds());
    ResolveSprite();
    if (mSpriteState == SpriteState::eShown && mSpriteRects.size() > 1)
    {
        // a ring of pictures: all of it is the object
        QPainterPath ring;
        ring.addRect(mSpriteRect);
        path = path.united(ring);
    }
    if (HasOwnPosition())
    {
        // the picture is part of the object too: it is dragged by itself (united: two added rectangles that overlap would leave a hole where they do)
        ResolveSprite();
        if (mSpriteState == SpriteState::eShown)
        {
            QPainterPath picture;
            picture.addRect(mSpriteRect);
            return path.united(picture);
        }
    }
    return path;
}

const QString& ResizeableRectItem::PlacementProblem() const
{
    if (mProblemCounter != mModel.ChangeCounter())
    {
        mProblemCounter = mModel.ChangeCounter();
        mProblem = QString::fromStdString(mModel.PlacementProblem(*mMapObject));
        mNote.clear();
        if (mProblem.isEmpty() && mMapObject->mBaseTlv->mTlvType == ReliveTypes::ePulley && mModel.Pulleys().LiftsOf(mMapObject).empty())
        {
            mProblem = QObject::tr("No lift point uses this pulley: the game's lookup (a lift looks up its column of cameras for a pulley whose x is over the lift's platform) finds no lift under it, so nothing draws a wheel here");
        }
        if (mProblem.isEmpty() && mMapObject->mBaseTlv->mTlvType == ReliveTypes::eLiftPoint)
        {
            const PulleyPairs::LiftEnd* end = mModel.Pulleys().ForLift(mMapObject);
            if (end && end->mPulleysInColumn && !end->mHasPulley)
            {
                mProblem = QObject::tr("There are pulleys in this lift's column of cameras but none is over the lift's platform (x between its left and right, a half grid cell in): the lift has no pulley and its ropes go to the top of the screen");
            }
        }
        if (mProblem.isEmpty())
        {
            // A type the game places from the level data at run time: no track line or floor under it is a problem like a missing floor is; a run time position is only said
            const DisplayPlacement::Spot spot = mModel.DisplaySpot(*mMapObject);
            if (spot.mOutcome == DisplayPlacement::Outcome::eNoHit)
            {
                mProblem = QString::fromStdString(spot.mReason);
            }
            else if (spot.mOutcome == DisplayPlacement::Outcome::eRuntime)
            {
                mNote = QString::fromStdString(spot.mReason);
            }
        }
        UpdateToolTip();
    }
    return mProblem;
}

void ResizeableRectItem::UpdateToolTip() const
{
    QString text = mProblem;
    if (!mLcd.mTooltip.isEmpty())
    {
        text += (text.isEmpty() ? QString() : QStringLiteral("\n")) + mLcd.mTooltip;
    }
    if (!mNote.isEmpty())
    {
        text += (text.isEmpty() ? QString() : QStringLiteral("\n")) + mNote;
    }
    if (!mSpriteError.isEmpty())
    {
        text += (text.isEmpty() ? QString() : QStringLiteral("\n")) + mSpriteError;
    }
    if (!mFarNote.isEmpty())
    {
        text += (text.isEmpty() ? QString() : QStringLiteral("\n")) + mFarNote;
    }
    const_cast<ResizeableRectItem*>(this)->setToolTip(text);
}

void ResizeableRectItem::InvalidateSprite()
{
    prepareGeometryChange();
    mSpriteState = SpriteState::eUnknown;
    mSpriteImage = QImage();
    mSpriteAnimation.clear();
    mSpriteRect = QRectF();
    mSpriteError.clear();
    UpdateToolTip();
}

void ResizeableRectItem::DisplayDependenciesChanged()
{
    if (mDisplayDependent)
    {
        mProblemCounter = ~quint64(0);
        InvalidateSprite();
        update();
    }
}

void ResizeableRectItem::SpritesChanged()
{
    InvalidateSprite();
    update();
}

void ResizeableRectItem::ResolveSprite() const
{
    // (an animation tick does not come through here: StepAnimation moves the picture on, outside painting)
    const bool pulleyStale = mMapObject && mMapObject->mBaseTlv->mTlvType == ReliveTypes::ePulley && mPulleyKeySeen != mModel.PulleyKey();
    if (mSpriteState != SpriteState::eUnknown && (!mSprites || mSpriteGeneration == mSprites->Generation()) && !pulleyStale)
    {
        return;
    }
    mSpriteGeneration = mSprites ? mSprites->Generation() : 0;
    mPulleyKeySeen = mModel.PulleyKey();
    mSpriteImage = QImage();
    mSpriteRect = QRectF();
    mSpriteRects.clear();
    mSpriteError.clear();
    mSpriteDimmed = false;
    mFarNote.clear();
    UpdateToolTip();

    if (!mSprites || !mSprites->Enabled())
    {
        mSpriteState = SpriteState::eOff;
        return;
    }

    mDisplayDependent = mModel.DisplaySpot(*mMapObject).mOutcome != DisplayPlacement::Outcome::eNone;
    SpriteSpec spec;
    const EditorCamera* pCamera = mModel.CameraForObject(*mMapObject);
    const int cameraLeft = pCamera ? pCamera->mX * static_cast<int>(mModel.CameraGridWidth()) : 0;
    // The LCD text of a screen, board or counter: drawn from the font's coloured sheet above the sprite (if the type has one)
    mLcd = LcdPreview();
    mLcdSheet = QImage();
    if (LcdPreview::For(*mMapObject, mModel.Game(), mLcd))
    {
        if (!mLcd.mSheet.isEmpty())
        {
            mLcdSheet = mSprites->LoaderFor(mModel.Game()).Sheet(mLcd.mSheet);
            if (mLcdSheet.isNull())
            {
                mLcd.mQuads.clear();
            }
        }
    }
    const int gameFrame = mSprites->Animating() ? mSprites->AnimationTick() : 0;
    if (!SpritePlacement::SpecFor(*mMapObject, mModel.Game(), spec, cameraLeft, &mModel, gameFrame))
    {
        if (!mLcd.Empty())
        {
            // No sprite of its own: the text is what is shown
            mSpriteRect = mLcd.Bounds().translated(-x(), -y());
            mSpriteFlipX = false;
            mSpriteState = SpriteState::eShown;
            UpdateToolTip();
            return;
        }
        mSpriteState = SpriteState::eNone;
        return;
    }

    // Loaded here, the first time the item is shown or measured; the loader keeps what it read, so a path
    // with hundreds of objects reads each animation once.
    const SpriteFrame& frame = CurrentFrame(spec);
    if (!frame.mOk)
    {
        mSpriteState = SpriteState::eError;
        mSpriteError = frame.mError;
        UpdateToolTip();
        return;
    }

    ApplyFrame(spec, frame);
    mSpriteFlipX = spec.mFlipX;
    mSpriteAnimation = QStringLiteral("%1/%2").arg(QString::fromLatin1(spec.mGroup), QString::fromLatin1(spec.mAnim));
    mSpriteScale = spec.mScale;
    mSpriteObjX = spec.mObjX;
    mSpriteObjY = spec.mObjY;
    mSpriteBoundMinY = frame.mBoundMinY;
    mSpriteBoundMaxY = frame.mBoundMaxY;
    mTintRgb = -1;
    mSpriteBlend = spec.mBlend;
    mSpriteDimmed = spec.mDimmed;
    mSpriteState = SpriteState::eShown;
    // Far from the rectangle: the tooltip says why the game puts it there
    {
        const QRectF rect(0, 0, mWidth, mHeight);
        const qreal gapX = std::max({0.0, rect.left() - mSpriteRect.right(), mSpriteRect.left() - rect.right()});
        const qreal gapY = std::max({0.0, rect.top() - mSpriteRect.bottom(), mSpriteRect.top() - rect.bottom()});
        const qreal distance = std::hypot(gapX, gapY);
        if (distance > 40.0)
        {
            const DisplayPlacement::Spot spot = mModel.DisplaySpot(*mMapObject);
            QString why = QString::fromStdString(spot.mWhy);
            if (why.isEmpty())
            {
                why = QStringLiteral("The game puts it where its placement rule says, not at the rectangle.");
            }
            mFarNote = QStringLiteral("%1 (%2 units from its rectangle). Drag either end: the rectangle moves and the picture follows the rule.").arg(why).arg(static_cast<int>(distance));
            if (mSpriteDimmed)
            {
                mFarNote += QStringLiteral(" Shown dimmed: it is made by this spawner.");
            }
        }
    }
    UpdateToolTip();
}

const SpriteFrame& ResizeableRectItem::CurrentFrame(const SpriteSpec& spec) const
{
    SpriteLoader& loader = mSprites->LoaderFor(mModel.Game());
    const QString group = QString::fromLatin1(spec.mGroup);
    const QString anim = QString::fromLatin1(spec.mAnim);
    if (!mSprites->Animating())
    {
        mShownFrame = mSprites->ForcedFrame();
        return loader.Get(group, anim, mSprites->ForcedFrame());
    }
    // The first frame carries the animation's timing; the frame shown is the one the game has got to after as many game frames as the preview has run
    const SpriteFrame& first = loader.Get(group, anim, 0);
    if (!first.mOk)
    {
        return first;
    }
    const int index = first.FrameAfter(mSprites->AnimationTick());
    mShownFrame = index;
    return index == 0 ? first : loader.Get(group, anim, index);
}

void ResizeableRectItem::ApplyFrame(const SpriteSpec& spec, const SpriteFrame& frame) const
{
    mSpriteRect = SpritePlacement::SceneRect(spec, frame, mModel.Game()).translated(-x(), -y());
    mSpriteRects.clear();
    mSpriteRects.push_back(mSpriteRect);
    for (const auto& extra : spec.mExtra)
    {
        SpriteSpec copy;
        copy.mGroup = spec.mGroup;
        copy.mAnim = spec.mAnim;
        copy.mObjX = extra.first;
        copy.mObjY = extra.second;
        copy.mScale = spec.mScale;
        copy.mFlipX = spec.mFlipX;
        copy.mBlend = spec.mBlend;
        const QRectF more = SpritePlacement::SceneRect(copy, frame, mModel.Game()).translated(-x(), -y());
        mSpriteRects.push_back(more);
        mSpriteRect = mSpriteRect.united(more);
    }
    if (!mLcd.Empty())
    {
        mSpriteRect = mSpriteRect.united(mLcd.Bounds().translated(-x(), -y()));
    }
    mSpriteImage = frame.mImage;
    mSpriteMask = frame.mMask;
    mFrameCount = frame.mFrameCount;
    mShownTick = mSprites->AnimationTick();
    if (&spec != &mAnimSpec)
    {
        mAnimSpec.AssignKept(spec); // (a themed group or a made-up animation name points into the spec's own strings)
    }
}

void ResizeableRectItem::StepAnimation()
{
    if (!mSprites || !mSprites->Animating() || mSpriteState != SpriteState::eShown || mShownTick == mSprites->AnimationTick() || mSpriteGeneration != mSprites->Generation() || mAnimSpec.mGroup == nullptr)
    {
        return; // not shown yet (the next paint resolves it at the current tick) or already at this tick
    }
    if (mMapObject && mMapObject->mBaseTlv->mTlvType == ReliveTypes::eBirdPortal)
    {
        SpritesChanged(); // the doves move: worked out again at the next paint
        return;
    }
    if (mFrameCount <= 1)
    {
        mShownTick = mSprites->AnimationTick();
        return;
    }
    const SpriteFrame& frame = CurrentFrame(mAnimSpec);
    if (!frame.mOk || (frame.mImage.cacheKey() == mSpriteImage.cacheKey()))
    {
        mShownTick = mSprites->AnimationTick();
        return; // still on the same frame
    }
    prepareGeometryChange();
    ApplyFrame(mAnimSpec, frame);
    update();
}

int ResizeableRectItem::SpriteFrameShown() const
{
    ResolveSprite();
    return mShownFrame;
}

QString ResizeableRectItem::SpriteAnimation() const
{
    ResolveSprite();
    return mSpriteAnimation;
}

bool ResizeableRectItem::SpriteFlipped() const
{
    ResolveSprite();
    return mSpriteFlipX;
}

const char* ResizeableRectItem::SpriteStateName() const
{
    ResolveSprite();
    switch (mSpriteState)
    {
        case SpriteState::eOff:
            return "off";
        case SpriteState::eNone:
            return "none";
        case SpriteState::eShown:
            return "shown";
        case SpriteState::eError:
            return "error";
        case SpriteState::eUnknown:
            break;
    }
    return "none";
}

QRectF ResizeableRectItem::VisibleSpriteRect() const
{
    if (mSpriteRects.size() > 1 || !mLcd.Empty() || mSpriteImage.isNull())
    {
        return mSpriteRect;
    }
    if (mOpaqueKey != mSpriteImage.cacheKey())
    {
        // the bounds of the pixels that are not (nearly) transparent; a frame with nothing keeps its whole rectangle
        mOpaqueKey = mSpriteImage.cacheKey();
        int minX = mSpriteImage.width(), minY = mSpriteImage.height(), maxX = -1, maxY = -1;
        for (int row = 0; row < mSpriteImage.height(); ++row)
        {
            for (int col = 0; col < mSpriteImage.width(); ++col)
            {
                if (qAlpha(mSpriteImage.pixel(col, row)) > 24)
                {
                    minX = std::min(minX, col);
                    maxX = std::max(maxX, col);
                    minY = std::min(minY, row);
                    maxY = std::max(maxY, row);
                }
            }
        }
        mOpaqueFraction = maxX < 0 ? QRectF(0, 0, 1, 1) : QRectF(static_cast<qreal>(minX) / mSpriteImage.width(), static_cast<qreal>(minY) / mSpriteImage.height(), static_cast<qreal>(maxX + 1 - minX) / mSpriteImage.width(), static_cast<qreal>(maxY + 1 - minY) / mSpriteImage.height());
    }
    QRectF f = mOpaqueFraction;
    if (mSpriteFlipX)
    {
        f = QRectF(1.0 - f.right(), f.top(), f.width(), f.height());
    }
    return QRectF(mSpriteRect.left() + f.left() * mSpriteRect.width(), mSpriteRect.top() + f.top() * mSpriteRect.height(), f.width() * mSpriteRect.width(), f.height() * mSpriteRect.height());
}

bool ResizeableRectItem::SparsePicture() const
{
    ResolveSprite();
    return mSpriteState == SpriteState::eShown && mSpriteRects.size() <= 1 && SpriteOpaque::Sparse(mSpriteImage);
}

QPointF ResizeableRectItem::NearestOpaqueScenePoint(const QPointF& from) const
{
    ResolveSprite();
    const QRectF rect = mSpriteRect.translated(x(), y());
    return mSpriteState == SpriteState::eShown ? SpriteOpaque::NearestPoint(mSpriteImage, rect, mSpriteFlipX, from) : rect.center();
}

QRectF ResizeableRectItem::VisibleSpriteSceneRect() const
{
    ResolveSprite();
    return mSpriteState == SpriteState::eShown ? VisibleSpriteRect().translated(x(), y()) : QRectF();
}

QRectF ResizeableRectItem::SpriteSceneRect() const
{
    ResolveSprite();
    return mSpriteState == SpriteState::eShown ? mSpriteRect.translated(x(), y()) : QRectF();
}

void ResizeableRectItem::hoverMoveEvent( QGraphicsSceneHoverEvent* aEvent )
{ 
    //qDebug("Resize mode = %d", m_ResizeMode);
    if (!(flags() & QGraphicsItem::ItemIsSelectable) || !QGraphicsItem::isSelected())
    {
        SetViewCursor( Qt::OpenHandCursor );
        return;
    }

    const eResize resizeLocation = getResizeLocation( aEvent->pos(), RectBounds() );
    switch ( resizeLocation )
    {
    case eResize_None:
        SetViewCursor( Qt::OpenHandCursor );
        break;

    case eResize_TopLeftCorner:
        SetViewCursor( Qt::SizeFDiagCursor );
        break;

    case eResize_TopRightCorner:
        SetViewCursor( Qt::SizeBDiagCursor );
        break;

    case eResize_BottomLeftCorner:
        SetViewCursor( Qt::SizeBDiagCursor );
        break;

    case eResize_BottomRightCorner:
        SetViewCursor( Qt::SizeFDiagCursor );
        break;

    case eResize_Top:
        SetViewCursor( Qt::SizeVerCursor );
        break;

    case eResize_Left:
        SetViewCursor( Qt::SizeHorCursor );
        break;

    case eResize_Right:
        SetViewCursor( Qt::SizeHorCursor );
        break;

    case eResize_Bottom:
        SetViewCursor( Qt::SizeVerCursor );
        break;
    }
}

void ResizeableRectItem::hoverLeaveEvent( QGraphicsSceneHoverEvent* aEvent )
{
    SetViewCursor( Qt::ArrowCursor );
    QGraphicsItem::hoverLeaveEvent( aEvent );
}

void ResizeableRectItem::Init()
{
    m_ResizeMode = eResize_None;

    setAcceptHoverEvents( true );

    // Change mouse cursor on hover so its easy to see when you can click to move the item
    SetViewCursor( Qt::PointingHandCursor );

    // Allow select and move.
    // Not movable: dragging asks the model to move things and the item then takes its geometry from
    // the model (ReadGeometry), so nothing but the model decides where it is.
    setFlags( ItemIsSelectable );

    UpdateIcon();
}

ResizeableRectItem::eResize ResizeableRectItem::getResizeLocation( QPointF aPos, QRectF aRect )
{
    if (PointShown())
    {
        // Only a point of the rectangle matters: no size to change
        return eResize_None;
    }
    const auto x = aPos.x();
    const auto y = aPos.y();
    const auto& bRect = aRect;

    const bool xPosNearRectX = IsNear( x, bRect.x() );
    const bool yPosNearRectY = IsNear( y, bRect.y() );
    const bool xPosNearRectW = IsNear( x, bRect.x() + bRect.width() );
    const bool yPosNearRectH = IsNear( y, bRect.y() + bRect.height() );

    // Top right corner
    if ( xPosNearRectW && yPosNearRectY )
    {
        return eResize_TopRightCorner;
    }

    // Bottom left corner
    if ( xPosNearRectX && yPosNearRectH )
    {
        return eResize_BottomLeftCorner;
    }

    // Top left corner
    if ( xPosNearRectX && yPosNearRectY )
    {
        return eResize_TopLeftCorner;
    }

    // Bottom right corner
    if ( xPosNearRectW && yPosNearRectH )
    {
        return eResize_BottomRightCorner;
    }

    // Left edge
    if ( xPosNearRectX && !yPosNearRectY )
    {
        return eResize_Left;
    }

    // Top edge
    if ( !xPosNearRectX && yPosNearRectY )
    {
        return eResize_Top;
    }

    // Right edge
    if ( xPosNearRectW && !yPosNearRectH )
    {
        return eResize_Right;
    }

    // Bottom edge
    if ( !xPosNearRectW && yPosNearRectH )
    {
        return eResize_Bottom;
    }

    return eResize_None;
}

bool ResizeableRectItem::IsNear( qreal xP1, qreal xP2 )
{
    // Eight screen pixels, whatever the zoom
    qreal tolerance = mView ? 8 / std::max<qreal>(1.0, mView->transform().m11()) : 8; // aka epsilon
    if ( mWidth <= static_cast<int>(kMinRectSize) || mHeight <= static_cast<int>(kMinRectSize) )
    {
        tolerance = 1;
    }
    if ( abs( xP1-xP2 ) <= tolerance )
    {
        return true;
    }
    return false;
}

void ResizeableRectItem::onResize( QPointF aPos )
{
    const QRectF curRect = CurrentRect();
    const bool isLeft = ( m_ResizeMode == eResize_Left )     || ( m_ResizeMode == eResize_TopLeftCorner )    || ( m_ResizeMode == eResize_BottomLeftCorner );
    const bool isRight = ( m_ResizeMode == eResize_Right )   || ( m_ResizeMode == eResize_TopRightCorner )   || ( m_ResizeMode == eResize_BottomRightCorner );
    const bool isTop = ( m_ResizeMode == eResize_Top )       || ( m_ResizeMode == eResize_TopLeftCorner )    || ( m_ResizeMode == eResize_TopRightCorner );
    const bool isBottom = ( m_ResizeMode == eResize_Bottom ) || ( m_ResizeMode == eResize_BottomLeftCorner ) || ( m_ResizeMode == eResize_BottomRightCorner );

    // Each branch moves exactly one edge while the opposite edge stays anchored. Snapping is
    // worked out here; keeping the edge inside the map and the minimum size is the model's.
    Model::ObjectEdges edges;
    if ( isRight )
    {
        const int newWidth = mPointSnapper.SnapX(mSnapSettings.MapObjectSnapping().mSnapX, static_cast<int>(aPos.x() - curRect.x()));
        edges.mRight = static_cast<int>(curRect.x()) + newWidth;
    }
    else if ( isLeft )
    {
        edges.mLeft = mPointSnapper.SnapX(mSnapSettings.MapObjectSnapping().mSnapX, static_cast<int>(aPos.x()));
    }

    if ( isTop )
    {
        edges.mTop = mPointSnapper.SnapY(mSnapSettings.MapObjectSnapping().mSnapY, static_cast<int>(aPos.y()));
    }
    else if ( isBottom )
    {
        const int newHeight = mPointSnapper.SnapY(mSnapSettings.MapObjectSnapping().mSnapY, static_cast<int>(aPos.y() - curRect.y()));
        edges.mBottom = static_cast<int>(curRect.y()) + newHeight;
    }

    mModel.ResizeObject(mMapObject, edges);
}

void ResizeableRectItem::SetViewCursor(Qt::CursorShape cursor)
{
    mView->setCursor(cursor);
}

QRectF ResizeableRectItem::CurrentRect() const
{
    return QRectF(x(), y(), mWidth, mHeight);
}


void ResizeableRectItem::ReadGeometry()
{
    // The model is the only place a rectangle comes from; its invariants (inside the map, minimum
    // size) hold already, so this just copies.
    setX(mMapObject->XPos());
    setY(mMapObject->YPos());
    setWidth(Model::ObjectWidth(*mMapObject));
    setHeight(Model::ObjectHeight(*mMapObject));
    UpdateIcon();
    // The sprite's place depends on the rectangle (some types are drawn from its middle or bottom).
    InvalidateSprite();
}

void ResizeableRectItem::SyncFromModel()
{
    ReadGeometry();
}

void ResizeableRectItem::UpdateIcon()
{
    // No icon, object name will be shown instead
    if (mMapObject->GetIconPath() == "")
    {
        return;
    }

    QString images_path = ":/object_images/rsc/object_images/";
    const auto lookupPath = images_path + QString::fromStdString(mMapObject->GetIconPath()) + ".png";

    if (!QPixmapCache::find(lookupPath, &m_Pixmap))
    {
        m_Pixmap = QPixmap(lookupPath);
        QPixmapCache::insert(lookupPath, m_Pixmap);
    }

    if (mIconPath != lookupPath)
    {
        mIconPath = lookupPath;

        // repaint if icon changed
        update();
    }
}

QString ResizeableRectItem::ObjectNameInTitleCase()
{
    // e.g turn "my_object_name" into "My Object Name"
    nlohmann::json object = mMapObject->mBaseTlv->mTlvType;
    QString objectName = QString::fromStdString(object);

    if (objectName.contains("_"))
    {
        objectName.replace("_", " ");
    }

    QStringList words = objectName.split(" ");
    for (auto& word : words)
    {
        word.replace(0, 1, word[0].toUpper());
    }

    return words.join(" ");
}
