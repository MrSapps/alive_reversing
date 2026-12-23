#include "LinkRoute.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>

QPointF LinkRoute::EdgePoint(const QRectF& r, const QPointF& towards)
{
    const QPointF c = r.center();
    const QPointF d = towards - c;
    if (std::abs(d.x()) < 0.001 && std::abs(d.y()) < 0.001)
    {
        return c;
    }
    const qreal sx = std::abs(d.x()) < 0.001 ? 1e9 : (r.width() / 2) / std::abs(d.x());
    const qreal sy = std::abs(d.y()) < 0.001 ? 1e9 : (r.height() / 2) / std::abs(d.y());
    return c + d * std::min(sx, sy);
}

bool LinkRoute::SegmentCrosses(const QPointF& a, const QPointF& b, const QRectF& rect)
{
    // Liang-Barsky: does the segment have a part inside the rectangle
    qreal t0 = 0.0;
    qreal t1 = 1.0;
    const qreal dx = b.x() - a.x();
    const qreal dy = b.y() - a.y();
    const qreal p[4] = {-dx, dx, -dy, dy};
    const qreal q[4] = {a.x() - rect.left(), rect.right() - a.x(), a.y() - rect.top(), rect.bottom() - a.y()};
    for (int i = 0; i < 4; ++i)
    {
        if (std::abs(p[i]) < 1e-12)
        {
            if (q[i] < 0)
            {
                return false;
            }
        }
        else
        {
            const qreal t = q[i] / p[i];
            if (p[i] < 0)
            {
                t0 = std::max(t0, t);
            }
            else
            {
                t1 = std::min(t1, t);
            }
            if (t0 > t1)
            {
                return false;
            }
        }
    }
    return true;
}

bool LinkRoute::Crosses(const Polyline& line, const QRectF& rect)
{
    for (size_t i = 1; i < line.size(); ++i)
    {
        if (SegmentCrosses(line[i - 1], line[i], rect))
        {
            return true;
        }
    }
    return false;
}

qreal LinkRoute::Length(const Polyline& line)
{
    qreal total = 0;
    for (size_t i = 1; i < line.size(); ++i)
    {
        total += std::hypot(line[i].x() - line[i - 1].x(), line[i].y() - line[i - 1].y());
    }
    return total;
}

QPointF LinkRoute::PointAt(const Polyline& line, qreal t)
{
    if (line.empty())
    {
        return QPointF();
    }
    const qreal total = Length(line);
    qreal want = std::clamp(t, 0.0, 1.0) * total;
    for (size_t i = 1; i < line.size(); ++i)
    {
        const qreal len = std::hypot(line[i].x() - line[i - 1].x(), line[i].y() - line[i - 1].y());
        if (want <= len || i + 1 == line.size())
        {
            const qreal f = len > 1e-9 ? std::min(1.0, want / len) : 0.0;
            return line[i - 1] + (line[i] - line[i - 1]) * f;
        }
        want -= len;
    }
    return line.back();
}

qreal LinkRoute::NearestT(const Polyline& line, const QPointF& point, qreal* distance)
{
    qreal best = std::numeric_limits<qreal>::max();
    qreal bestAlong = 0;
    qreal along = 0;
    const qreal total = std::max(1e-9, Length(line));
    for (size_t i = 1; i < line.size(); ++i)
    {
        const QPointF a = line[i - 1];
        const QPointF b = line[i];
        const QPointF d = b - a;
        const qreal len2 = d.x() * d.x() + d.y() * d.y();
        const qreal f = len2 > 1e-12 ? std::clamp(((point.x() - a.x()) * d.x() + (point.y() - a.y()) * d.y()) / len2, 0.0, 1.0) : 0.0;
        const QPointF q = a + d * f;
        const qreal dist = std::hypot(point.x() - q.x(), point.y() - q.y());
        if (dist < best)
        {
            best = dist;
            bestAlong = along + std::sqrt(len2) * f;
        }
        along += std::sqrt(len2);
    }
    if (distance)
    {
        *distance = best;
    }
    return bestAlong / total;
}

QRectF LinkRoute::LabelBox(const QPointF& centre, qreal width, qreal height)
{
    return QRectF(centre.x() - width / 2, centre.y() - height / 2, width, height);
}

std::optional<qreal> LinkRoute::PlaceLabel(const Polyline& line, qreal width, qreal height, std::optional<qreal> preferred, const std::vector<QRectF>& blockers, const std::vector<const Polyline*>& otherLines)
{
    auto free = [&](qreal t)
    {
        const QRectF box = LabelBox(PointAt(line, t), width, height);
        for (const QRectF& b : blockers)
        {
            if (b.intersects(box))
            {
                return false;
            }
        }
        for (const Polyline* other : otherLines)
        {
            if (other != &line && Crosses(*other, box))
            {
                return false;
            }
        }
        return true;
    };
    if (preferred && free(*preferred))
    {
        return preferred;
    }
    // From the middle outwards, in steps of a twentieth of the line
    for (int k = 0; k <= 9; ++k)
    {
        for (const int side : {-1, 1})
        {
            const qreal t = 0.5 + side * 0.05 * k;
            if (k == 0 && side == 1)
            {
                continue;
            }
            if (t >= 0.03 && t <= 0.97 && free(t))
            {
                return t;
            }
        }
    }
    return std::nullopt;
}

LinkRoute::Polyline LinkRoute::Through(const QRectF& from, const QRectF& to, const std::vector<QPointF>& bends)
{
    Polyline line;
    const QPointF towardsFirst = bends.empty() ? to.center() : bends.front();
    const QPointF towardsLast = bends.empty() ? from.center() : bends.back();
    line.push_back(EdgePoint(from, towardsFirst));
    for (const QPointF& b : bends)
    {
        line.push_back(b);
    }
    line.push_back(EdgePoint(to, towardsLast));
    return line;
}

namespace
{
    static bool Inside(const QRectF& r, qreal x, qreal y)
    {
        return x > r.left() && x < r.right() && y > r.top() && y < r.bottom();
    }

    static std::vector<qreal> SortedUnique(std::vector<qreal> values)
    {
        std::sort(values.begin(), values.end());
        values.erase(std::unique(values.begin(), values.end(), [](qreal a, qreal b)
                         { return std::abs(a - b) < 0.01; }),
            values.end());
        return values;
    }
}

LinkRoute::Polyline LinkRoute::Auto(const QRectF& from, const QRectF& to, const std::vector<QRectF>& obstacles, int spread, int spreadCount, qreal clearance)
{
    // Parallel links between the same two objects: each port is shifted along its edge so they do not lie on one another
    QPointF p1 = EdgePoint(from, to.center());
    QPointF p2 = EdgePoint(to, from.center());
    if (spreadCount > 1)
    {
        const QPointF d = to.center() - from.center();
        const qreal len = std::max(1e-6, std::hypot(d.x(), d.y()));
        const QPointF n(-d.y() / len, d.x() / len);
        const QPointF shift = n * ((spread - (spreadCount - 1) / 2.0) * 9.0);
        auto moved = [&](const QRectF& r, QPointF p)
        {
            const bool onVerticalEdge = std::abs(p.x() - r.left()) < 0.01 || std::abs(p.x() - r.right()) < 0.01;
            if (onVerticalEdge)
            {
                p.setY(std::clamp(p.y() + shift.y(), r.top(), r.bottom()));
            }
            else
            {
                p.setX(std::clamp(p.x() + shift.x(), r.left(), r.right()));
            }
            return p;
        };
        p1 = moved(from, p1);
        p2 = moved(to, p2);
    }
    Polyline straight{p1, p2};

    // What is in the way (grown by the clearance); an obstacle that holds an end is not (the object the end touches)
    std::vector<QRectF> blocking;
    for (const QRectF& o : obstacles)
    {
        const QRectF grown = o.adjusted(-clearance, -clearance, clearance, clearance);
        if (Inside(grown, p1.x(), p1.y()) || Inside(grown, p2.x(), p2.y()))
        {
            continue;
        }
        blocking.push_back(grown);
    }
    bool blocked = false;
    for (const QRectF& b : blocking)
    {
        if (SegmentCrosses(p1, p2, b))
        {
            blocked = true;
            break;
        }
    }
    if (!blocked)
    {
        return straight;
    }

    // Only what is near the two ends matters at first; the route is checked against all of the obstacles and what it crosses is added (a few rounds), so a crowded path stays cheap
    const QRectF region = QRectF(p1, p2).normalized().adjusted(-160, -160, 160, 160);
    std::vector<QRectF> near;
    for (const QRectF& b : blocking)
    {
        if (b.intersects(region))
        {
            near.push_back(b);
        }
    }
    const QPointF mid = (p1 + p2) / 2;
    std::sort(near.begin(), near.end(), [&](const QRectF& a, const QRectF& b)
        {
            const qreal da = std::hypot(a.center().x() - mid.x(), a.center().y() - mid.y());
            const qreal db = std::hypot(b.center().x() - mid.x(), b.center().y() - mid.y());
            if (da != db)
            {
                return da < db;
            }
            if (a.left() != b.left())
            {
                return a.left() < b.left();
            }
            return a.top() < b.top();
        });
    if (near.size() > 30)
    {
        near.resize(30);
    }
    for (int round = 0; round < 4; ++round)
    {
        const Polyline found = RouteAround(p1, p2, region, near);
        if (found.empty())
        {
            return straight;
        }
        // Anything the route crosses that the grid did not know of joins it
        bool added = false;
        for (const QRectF& b : blocking)
        {
            if (Crosses(found, b) && std::find(near.begin(), near.end(), b) == near.end())
            {
                near.push_back(b);
                added = true;
            }
        }
        if (!added || round == 3)
        {
            return added ? straight : found;
        }
    }
    return straight;
}

LinkRoute::Polyline LinkRoute::RouteAround(const QPointF& p1, const QPointF& p2, const QRectF& regionIn, const std::vector<QRectF>& near)
{
    QRectF region = regionIn;
    for (const QRectF& b : near)
    {
        region = region.united(b.adjusted(-2, -2, 2, 2));
    }
    const Polyline straight{p1, p2};

    std::vector<qreal> xs{p1.x(), p2.x(), region.left(), region.right()};
    std::vector<qreal> ys{p1.y(), p2.y(), region.top(), region.bottom()};
    for (const QRectF& b : near)
    {
        xs.push_back(b.left());
        xs.push_back(b.right());
        ys.push_back(b.top());
        ys.push_back(b.bottom());
    }
    xs = SortedUnique(xs);
    ys = SortedUnique(ys);
    const int nx = static_cast<int>(xs.size());
    const int ny = static_cast<int>(ys.size());
    auto indexOf = [](const std::vector<qreal>& v, qreal value)
    {
        return static_cast<int>(std::lower_bound(v.begin(), v.end(), value - 0.011) - v.begin());
    };
    const int sx = indexOf(xs, p1.x());
    const int sy = indexOf(ys, p1.y());
    const int ex = indexOf(xs, p2.x());
    const int ey = indexOf(ys, p2.y());

    // A node is free if no obstacle holds it; a step between neighbours is free if its middle is (an obstacle's edges are grid lines)
    std::vector<char> nodeFree(static_cast<size_t>(nx) * ny, 1);
    for (int j = 0; j < ny; ++j)
    {
        for (int i = 0; i < nx; ++i)
        {
            for (const QRectF& b : near)
            {
                if (Inside(b, xs[i], ys[j]))
                {
                    nodeFree[static_cast<size_t>(j) * nx + i] = 0;
                    break;
                }
            }
        }
    }
    auto stepFree = [&](int i0, int j0, int i1, int j1)
    {
        if (!nodeFree[static_cast<size_t>(j1) * nx + i1])
        {
            return false;
        }
        const qreal mx = (xs[i0] + xs[i1]) / 2;
        const qreal my = (ys[j0] + ys[j1]) / 2;
        for (const QRectF& b : near)
        {
            if (Inside(b, mx, my))
            {
                return false;
            }
        }
        return true;
    };

    // A* over (node, direction); a turn costs as much as 28 units of length, so the fewest turns win among near equal lengths
    struct Item
    {
        qreal mF;
        qreal mG;
        int mState;
        bool operator<(const Item& o) const
        {
            if (mF != o.mF)
            {
                return mF > o.mF;
            }
            if (mG != o.mG)
            {
                return mG < o.mG;
            }
            return mState > o.mState;
        }
    };
    const int states = nx * ny * 5;
    std::vector<qreal> best(states, std::numeric_limits<qreal>::max());
    std::vector<int> prev(states, -1);
    auto stateOf = [&](int i, int j, int dir)
    {
        return (j * nx + i) * 5 + dir;
    };
    std::priority_queue<Item> open;
    const int start = stateOf(sx, sy, 4);
    best[start] = 0;
    open.push({std::abs(xs[ex] - xs[sx]) + std::abs(ys[ey] - ys[sy]), 0, start});
    const int di[4] = {1, 0, -1, 0};
    const int dj[4] = {0, 1, 0, -1};
    int goal = -1;
    int expanded = 0;
    while (!open.empty() && expanded < 60000)
    {
        const Item item = open.top();
        open.pop();
        if (item.mG > best[item.mState])
        {
            continue;
        }
        ++expanded;
        const int dir = item.mState % 5;
        const int node = item.mState / 5;
        const int i = node % nx;
        const int j = node / nx;
        if (i == ex && j == ey)
        {
            goal = item.mState;
            break;
        }
        for (int d = 0; d < 4; ++d)
        {
            const int ni = i + di[d];
            const int nj = j + dj[d];
            if (ni < 0 || nj < 0 || ni >= nx || nj >= ny || !stepFree(i, j, ni, nj))
            {
                continue;
            }
            const qreal length = std::abs(xs[ni] - xs[i]) + std::abs(ys[nj] - ys[j]);
            const qreal g = item.mG + length + (dir != 4 && dir != d ? 28.0 : 0.0);
            const int next = stateOf(ni, nj, d);
            if (g < best[next])
            {
                best[next] = g;
                prev[next] = item.mState;
                open.push({g + std::abs(xs[ex] - xs[ni]) + std::abs(ys[ey] - ys[nj]), g, next});
            }
        }
    }
    if (goal < 0)
    {
        return Polyline();
    }
    Polyline line;
    for (int s = goal; s >= 0; s = prev[s])
    {
        const int node = s / 5;
        line.push_back(QPointF(xs[node % nx], ys[node / nx]));
    }
    std::reverse(line.begin(), line.end());
    // The ends are the true ports; collinear points go
    line.front() = p1;
    line.back() = p2;
    Polyline simple;
    for (const QPointF& p : line)
    {
        if (!simple.empty() && std::abs(simple.back().x() - p.x()) < 0.01 && std::abs(simple.back().y() - p.y()) < 0.01)
        {
            continue;
        }
        while (simple.size() >= 2)
        {
            const QPointF a = simple[simple.size() - 2];
            const QPointF b = simple.back();
            const bool sameX = std::abs(a.x() - b.x()) < 0.01 && std::abs(b.x() - p.x()) < 0.01;
            const bool sameY = std::abs(a.y() - b.y()) < 0.01 && std::abs(b.y() - p.y()) < 0.01;
            if (sameX || sameY)
            {
                simple.pop_back();
            }
            else
            {
                break;
            }
        }
        simple.push_back(p);
    }
    return simple.size() >= 2 ? simple : straight;
}
