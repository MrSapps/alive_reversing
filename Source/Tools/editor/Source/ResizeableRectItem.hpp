#pragma once

#include <QGraphicsRectItem>
#include <QGraphicsView>
#include "IGraphicsItem.hpp"

class MapObjectBase;
class Model;
class ISyncPropertiesToTree;
class GridSnapSettings;
class IGridPointSnapper;

class ResizeableRectItem final : public IGraphicsItem, public QGraphicsItem
{
public:
    ResizeableRectItem(QGraphicsView* pView, MapObjectBase* pMapObject, Model& model, ISyncPropertiesToTree& propSyncer, int transparency, GridSnapSettings& snapSettings, IGridPointSnapper& snapper);
    enum { Type = UserType + 1 };
    int type() const override { return Type; }
    QRectF CurrentRect() const;
    MapObjectBase* GetMapObject() const { return mMapObject; }
 
    // Takes the geometry from the model (and tells the property tree). The only way an item's
    // rectangle changes; the scene calls it when the model says the object changed.
    void SyncFromModel();

    // For the property commands, which write a field into the model directly: restores the
    // model's invariants for the object (so a typed out-of-range value is clamped) and then takes
    // the geometry from it. Goes when they become transactions (stage 4).
    void SyncInternalObject() override;

    void Visit(IReflector& f) override;

private:  // From QGraphicsItem
    void mousePressEvent(QGraphicsSceneMouseEvent* aEvent) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent* aEvent) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* aEvent) override;
    void paint(QPainter* aPainter, const QStyleOptionGraphicsItem* aOption, QWidget* aWidget = nullptr) override;
    void hoverMoveEvent(QGraphicsSceneHoverEvent* aEvent) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent* aEvent) override;
    QRectF boundingRect() const override;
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
    ISyncPropertiesToTree& mPropSyncer;
    int mWidth = 0;
    int mHeight = 0;

    GridSnapSettings& mSnapSettings;
    IGridPointSnapper& mPointSnapper;

    QString mNoIconObjectName = "";
    QString mIconPath;
};
