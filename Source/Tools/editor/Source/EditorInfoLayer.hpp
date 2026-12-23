#pragma once

#include <QGraphicsItem>

class EditorGraphicsScene;

// Everything that is information for the editor (outlines of the objects, the collision lines, the cameras' outlines and name labels) drawn again above the camera pictures' foreground layers. The
// layers are a preview of the game's order for the sprites; they must never hide what the editor shows or make an object impossible to find. Draws nothing while the layers are off (the items'
// own drawing is on top of everything then). The link overlay and the motion preview are above this.
class EditorInfoLayer final : public QGraphicsItem
{
public:
    static constexpr qreal kZ = 2500000.0;
    explicit EditorInfoLayer(EditorGraphicsScene* scene);
    QRectF boundingRect() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;

private:
    EditorGraphicsScene* mScene;
};
