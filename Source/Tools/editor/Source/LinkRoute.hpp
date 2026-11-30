#pragma once

#include <QPointF>
#include <QRectF>
#include <optional>
#include <vector>

// Where the link lines of the path view go and where their labels sit. Pure geometry (scene units, no Qt widgets), the same answer for the same input: no random numbers, no hash
// order, ties broken by coordinates.
namespace LinkRoute
{
    using Polyline = std::vector<QPointF>;

    // A straight line from the edge of the first rectangle to the edge of the second if nothing is in the way; otherwise a bent line (horizontal and vertical parts) around the
    // obstacles, a shortest one with the fewest turns. The two end rectangles are not obstacles (the caller leaves them out). `spread` of `spreadCount` parallel links between the same
    // two objects are each shifted to their own place. Never empty; a route that cannot be found is the straight line.
    Polyline Auto(const QRectF& from, const QRectF& to, const std::vector<QRectF>& obstacles, int spread, int spreadCount, qreal clearance = 4.0);

    // The route that goes through the given bend points (a manual route): the edge of each end towards its neighbouring point
    Polyline Through(const QRectF& from, const QRectF& to, const std::vector<QPointF>& bends);

    // The grid search around a given set of obstacles (empty if there is no way); Auto's inner step
    Polyline RouteAround(const QPointF& from, const QPointF& to, const QRectF& region, const std::vector<QRectF>& obstacles);

    qreal Length(const Polyline& line);
    // The point a fraction t (0 to 1) of the way along the line
    QPointF PointAt(const Polyline& line, qreal t);
    // The fraction of the line nearest to a point, and how far the point is from it
    qreal NearestT(const Polyline& line, const QPointF& point, qreal* distance);
    bool Crosses(const Polyline& line, const QRectF& rect);
    bool SegmentCrosses(const QPointF& a, const QPointF& b, const QRectF& rect);

    // Where a label of this size goes along its own line: the preferred fraction if given and free, else the nearest free one to the middle. Free: no blocker rectangle (objects, tags,
    // other labels) and none of the other lines touches the label's box. nullopt if there is no free place.
    std::optional<qreal> PlaceLabel(const Polyline& line, qreal width, qreal height, std::optional<qreal> preferred, const std::vector<QRectF>& blockers, const std::vector<const Polyline*>& otherLines);
    QRectF LabelBox(const QPointF& centre, qreal width, qreal height);

    // The point where the line from the rectangle's centre towards `towards` leaves the rectangle
    QPointF EdgePoint(const QRectF& rect, const QPointF& towards);
}
