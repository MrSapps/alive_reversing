#include "ResizeableArrowItem.hpp"
#include <QCursor>
#include <QPainter>
#include <QStyleOptionGraphicsItem>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsView>
#include "Model.hpp"
#include "GridSnapSettings.hpp"
#include "EditorGraphicsScene.hpp"
#include "GridPlacement.hpp"
#include <QDebug>
#include <algorithm>
#include <cmath>

// Lines are as many screen pixels wide at any zoom (a scene-wide pen is a blob at 32x)
static QPen ScreenPen(const QColor& colour, int width, Qt::PenStyle style)
{
    QPen pen(colour, width, style);
    pen.setCosmetic(true);
    return pen;
}

ResizeableArrowItem::ResizeableArrowItem(QGraphicsView* pView, CollisionObject* pLine, Model& model, int transparency, GridSnapSettings& snapSettings, IGridPointSnapper& snapper)
    : mView(pView)
    , mLine(pLine)
    , mModel(model)
    
    , mSnapSettings(snapSettings)
    , mSnapper(snapper)
{
    ReadGeometry();

    Init();
    setZValue(2.0);
    SetTransparency(this, transparency);
}

void ResizeableArrowItem::hoverLeaveEvent( QGraphicsSceneHoverEvent* aEvent )
{
    SetViewCursor( Qt::ArrowCursor );
    QGraphicsItem::hoverLeaveEvent( aEvent );
}

void ResizeableArrowItem::hoverMoveEvent( QGraphicsSceneHoverEvent* aEvent )
{
    if ( !m_MouseIsDown )
    {
        m_MouseDownLine = line();
        CalcWhichEndOfLineClicked( aEvent->pos(), aEvent->modifiers() );
        if ( m_endOfLineClicked == eLinePoints_None )
        {
            SetViewCursor( Qt::OpenHandCursor );
        }
        else
        {
            SetViewCursor( Qt::CrossCursor );
        }
        return;
    }
    QGraphicsItem::hoverMoveEvent( aEvent );
}

void ResizeableArrowItem::mousePressEvent( QGraphicsSceneMouseEvent* aEvent )
{
    if ( aEvent->button() == Qt::LeftButton )
    {
        m_MouseIsDown = true;
        SetViewCursor( Qt::ClosedHandCursor );
        CalcWhichEndOfLineClicked( aEvent->pos(), aEvent->modifiers() );

        // Where the line is now: a body drag puts its bounding box at this plus how far the
        // mouse has gone.
        mPressLeft = std::min(mLine->X1(), mLine->X2());
        mPressTop = std::min(mLine->Y1(), mLine->Y2());
        m_MouseDownLine = line();
    }
    QGraphicsLineItem::mousePressEvent( aEvent );
}

void ResizeableArrowItem::mouseMoveEvent( QGraphicsSceneMouseEvent* aEvent )
{
    if (!(aEvent->buttons() & Qt::LeftButton))
    {
        return;
    }

    // The first move after the press opens the edit; false once it was cancelled (Escape, focus
    // loss) until the button is pressed again.
    auto* pScene = static_cast<EditorGraphicsScene*>(scene());
    if ( !pScene->EnsureGeometryEdit() )
    {
        return;
    }

    if ( m_endOfLineClicked == eLinePoints_None )
    {
        // Snap the whole line's bounding box to the grid as a rigid unit, the same way a single
        // rect's body drag snaps (ResizeableRectItem::mouseMoveEvent) - snapping each endpoint
        // independently could distort the line's angle. The model moves the whole selection by
        // what that takes and clamps it as a group.
        const QPointF total = aEvent->scenePos() - aEvent->buttonDownScenePos(Qt::LeftButton);
        const int wantedLeft = mSnapper.SnapX(mSnapSettings.CollisionSnapping().mSnapX, static_cast<int>(mPressLeft + total.x()));
        const int wantedTop = mSnapper.SnapY(mSnapSettings.CollisionSnapping().mSnapY, static_cast<int>(mPressTop + total.y()));
        pScene->MoveSelectionBy(wantedLeft - std::min(mLine->X1(), mLine->X2()), wantedTop - std::min(mLine->Y1(), mLine->Y2()));
        return;
    }

    QLineF newLine = m_endOfLineClicked == eLinePoints_P1  ? QLineF( aEvent->pos(), m_AnchorPoint ) : QLineF( m_AnchorPoint, aEvent->pos() );
    const auto kMinLineLength = 15;
    if ( newLine.length() <= kMinLineLength )
    {
        if ( m_endOfLineClicked == eLinePoints_P2 )
        {
            newLine.setLength( kMinLineLength );
        }
        else
        {
            newLine = QLineF( newLine.p2(), newLine.p1() );
            newLine.setLength( kMinLineLength );
            newLine = QLineF( newLine.p2(), newLine.p1() );
        }
    }

    // Only the dragged end moves (the other end is anchored); snapped here, kept inside the map
    // by the model. The item's p1 is the model line's end 2 and its p2 is end 1.
    const QPoint dragged = m_endOfLineClicked == eLinePoints_P1 ? newLine.p1().toPoint() : newLine.p2().toPoint();
    const int x = mSnapper.SnapX(mSnapSettings.CollisionSnapping().mSnapX, dragged.x());
    const int y = mSnapper.SnapY(mSnapSettings.CollisionSnapping().mSnapY, dragged.y());
    mModel.SetCollisionEndpoint(mLine, m_endOfLineClicked == eLinePoints_P1 ? 2 : 1, x, y);
}

void ResizeableArrowItem::mouseReleaseEvent( QGraphicsSceneMouseEvent* aEvent )
{
    if ( aEvent->button() == Qt::LeftButton )
    {
        m_MouseIsDown = false;
    }
    QGraphicsLineItem::mouseReleaseEvent( aEvent );
}

void ResizeableArrowItem::paint( QPainter* aPainter, const QStyleOptionGraphicsItem* aOption, QWidget* aWidget /*= nullptr*/ )
{
    Q_UNUSED( aWidget );

    // Only draw what is required
    aPainter->setClipRect( aOption->exposedRect );
    switch (mLine->mLine.mLineType)
    {
        case eLineTypes::eArt_9:
            aPainter->setBrush(QColor(100, 100, 100, 255));
            break;

        case eLineTypes::eBackgroundFloor_4:
        case eLineTypes::eBackgroundWallLeft_5:
        case eLineTypes::eBackgroundWallRight_6:
        case eLineTypes::eBackgroundCeiling_7:
            aPainter->setBrush(QColor(150, 150, 75, 255));
            break;

        case eLineTypes::eTrackLine_8:
            aPainter->setBrush(QColor(0, 215, 215, 255));
            break;

        case eLineTypes::eBulletWall_10:
            aPainter->setBrush(QColor(255, 70, 70, 255));
            break;

        case eLineTypes::eMineCarFloor_11:
        case eLineTypes::eMineCarWall_12:
        case eLineTypes::eMineCarCeiling_13:
        case eLineTypes::eBackgroundMineCarFloor_14:
        case eLineTypes::eBackgroundMineCarWall_15:
        case eLineTypes::eBackgroundMineCarCeiling_16:
            aPainter->setBrush(QColor(190, 70, 255, 255));
            break;

        case eLineTypes::eFlyingObjectWall_17:
        case eLineTypes::eBackgroundFlyingObjectWall_18:
            aPainter->setBrush(QColor(30, 200, 15, 255));
            break;

        case eLineTypes::eFloor_0:
        case eLineTypes::eWallLeft_1:
        case eLineTypes::eWallRight_2:
        case eLineTypes::eCeiling_3:
        default:
            aPainter->setBrush(QColor(255, 255, 100, 255));
            break;
    }

    // Change the pen depending on selection
    if ( isSelected() )
    {
        aPainter->setPen( ScreenPen(Qt::red, 2, Qt::DashLine)  );
    }
    else
    {
        QPen p = ScreenPen(Qt::black, 2, Qt::SolidLine);
        p.setJoinStyle( Qt::RoundJoin );
        aPainter->setPen( p );
    }

    // Use the painter path for rendering
    aPainter->drawPath( shape() );
}

QPainterPath ResizeableArrowItem::shape() const
{
    // Calc arrow head lines based on the angle of the current line
    QLineF cLine = line();

    // Sizes are screen pixels when zoomed in past 1:1 (a stroke of 4 scene units would be 128 pixels at 32x)
    const qreal unit = ScreenUnit();
    const auto kArrowHeadLength = 8 * unit;
    const auto kArrowHeadAngle = 32;

    const qreal cLineAngle = cLine.angle();
    QLineF head1 = cLine;
    QLineF head2 = cLine;
    head1.setLength( kArrowHeadLength );
    head1.setAngle( cLineAngle+-kArrowHeadAngle );
    head2.setLength( kArrowHeadLength );
    head2.setAngle( cLineAngle+kArrowHeadAngle );

    // Create paths for each section of the arrow
    QPainterPath mainLine;
    mainLine.moveTo( cLine.p2() );
    mainLine.lineTo( cLine.p1() );


    QPainterPath headLine1;
    headLine1.moveTo( cLine.p1() );
    headLine1.lineTo( head1.p2() );

    QPainterPath headLine2;
    headLine2.moveTo( cLine.p1() );
    headLine2.lineTo( head2.p2() );

    QPainterPathStroker stroker;
    stroker.setWidth( 4 * unit );

    // Join them together
    QPainterPath stroke = stroker.createStroke( mainLine );
    stroke.addPath( stroker.createStroke( headLine1 ) );
    stroke.addPath( stroker.createStroke( headLine2 ) );

    return stroke.simplified();
}

QRectF ResizeableArrowItem::boundingRect() const
{
    QPainterPath pPath = shape();

    QRectF bRect = pPath.controlPointRect();

    const qreal pad = ScreenUnit();
    QRectF adjusted( bRect.x()-pad, bRect.y()-pad, bRect.width()+2*pad, bRect.height()+2*pad );

    return adjusted;
}

void ResizeableArrowItem::Init()
{
    setToolTip("Click and drag an edge of the line to resize it, or hold shift and click and drag to move the line");

    QPen p = ScreenPen(Qt::black, 2, Qt::SolidLine);
    p.setJoinStyle( Qt::RoundJoin );
    setPen( p );

    setAcceptHoverEvents( true );

    SetViewCursor( Qt::CrossCursor );

    // Allow select and move.
    // Not movable: dragging asks the model to move things and the item then takes its geometry from
    // the model (ReadGeometry), so nothing but the model decides where it is.
    setFlags( ItemIsSelectable );

    prepareGeometryChange();

    m_endOfLineClicked = eLinePoints_None;
    m_MouseIsDown = false;

    // TODO: Use QPixmapCache instead
    setCacheMode( ItemCoordinateCache );
}

void ResizeableArrowItem::CalcWhichEndOfLineClicked( QPointF aPos, Qt::KeyboardModifiers aMods )
{
    if ( aMods == Qt::ShiftModifier )
    {
        m_endOfLineClicked = eLinePoints_None;
        return;
    }

    // Figure out which part of the line we clicked, either one of the ends or the middle!
    const QPointF mousePos = aPos;

    // Get the distance from each end of the line
    const QLineF p1Distance( mousePos, line().p1() );
    const QLineF p2Distance( mousePos, line().p2() );

    // Ensure the distance is near the end, if not then only allow moving rather than resizing.
    if ( line().length() > 10 )
    {
        const qreal tolerance = 10 * ScreenUnit();
        const qreal shortestDistance = p1Distance.length() > p2Distance.length() ? p2Distance.length() : p1Distance.length();
        if ( shortestDistance > tolerance )
        {
            m_endOfLineClicked = eLinePoints_None;
            return;
        }
    }

    m_endOfLineClicked = p1Distance.length() > p2Distance.length()  ? eLinePoints_P2 : eLinePoints_P1;
    m_AnchorPoint = m_endOfLineClicked == eLinePoints_P2 ? line().p1() : line().p2();
}

qreal ResizeableArrowItem::ScreenUnit() const
{
    return mView ? 1.0 / std::max<qreal>(1.0, mView->transform().m11()) : 1.0;
}

void ResizeableArrowItem::ViewScaleChanged()
{
    prepareGeometryChange();
    update();
}

void ResizeableArrowItem::SetViewCursor(Qt::CursorShape cursor)
{
    mView->setCursor(cursor);
}

void ResizeableArrowItem::ReadGeometry()
{
    // The model is the only place a line comes from; its invariants hold already, so this just
    // copies. The item's p1 is the model line's end 2 and its p2 is end 1.
    setPos(QPointF());
    setLine(mLine->X2(), mLine->Y2(), mLine->X1(), mLine->Y1());
    update();
}

void ResizeableArrowItem::SyncFromModel()
{
    ReadGeometry();
}

