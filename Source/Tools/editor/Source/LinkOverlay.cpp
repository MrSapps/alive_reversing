#include "LinkOverlay.hpp"
#include "EditorTab.hpp"
#include "EditorGraphicsScene.hpp"
#include "EditorCamera.hpp"
#include "Selection.hpp"
#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"
#include <QElapsedTimer>
#include <QPainter>
#include <QPainterPath>
#include <QStyleOptionGraphicsItem>
#include <cmath>
#include <set>

static const QColor kSwitchColour(110, 235, 70);
static const QColor kExitColour(175, 120, 255);
static const QColor kWarnColour(255, 200, 30);
static const QColor kBrokenColour(255, 70, 70);

class LinkOverlay::Observer final : public IModelObserver
{
public:
    explicit Observer(LinkOverlay& o)
        : mOverlay(o)
    {
    }
    void OnObjectAdded(MapObjectBase*) override { mOverlay.MarkDirty(); }
    void OnObjectRemoved(MapObjectBase*) override { mOverlay.MarkDirty(); }
    void OnObjectChanged(MapObjectBase*) override { mOverlay.MarkDirty(); }
    void OnObjectDestroyed(MapObjectBase*) override { mOverlay.MarkDirty(); }
    void OnMapSizeChanged() override { mOverlay.MarkDirty(); }
    void OnCameraChanged(int, int) override { mOverlay.MarkDirty(); }

private:
    LinkOverlay& mOverlay;
};

LinkOverlay::LinkOverlay(EditorTab& tab, TargetResolver::FindFile findFile)
    : mTab(tab), mResolver(std::move(findFile)), mObserver(std::make_unique<Observer>(*this))
{
    setZValue(1900000.0);
    setFlag(QGraphicsItem::ItemHasNoContents, false);
    setAcceptedMouseButtons(Qt::NoButton);
    mTab.GetModel().AddObserver(mObserver.get());
}

LinkOverlay::~LinkOverlay()
{
    mTab.GetModel().RemoveObserver(mObserver.get());
}

void LinkOverlay::SetMode(Mode mode)
{
    mMode = mode;
    update();
}

void LinkOverlay::MarkDirty()
{
    // The graph holds pointers to objects: drop it now (an object that was removed may be gone), rebuild at the next question
    mGraph = SwitchGraph();
    mGraphValid = false;
    update();
    emit GraphChanged();
}

void LinkOverlay::Invalidate()
{
    update();
}

const SwitchGraph& LinkOverlay::Graph()
{
    if (!mGraphValid)
    {
        QElapsedTimer timer;
        timer.start();
        mGraph = SwitchGraph::Build(mTab.GetModel());
        mLastBuildMicros = timer.nsecsElapsed() / 1000;
        mGraphValid = true;
    }
    return mGraph;
}

std::vector<MapObjectBase*> LinkOverlay::Focus()
{
    std::vector<MapObjectBase*> out;
    if (mMode == Mode::All)
    {
        for (const auto& camera : mTab.GetModel().GetCameras())
        {
            for (const auto& object : camera->mMapObjects)
            {
                out.push_back(object.get());
            }
        }
    }
    else if (mMode == Mode::Selection)
    {
        for (const SelectionHandle& h : mTab.GetSelection().Handles())
        {
            if (h.mObject && mTab.GetModel().HasObject(h.mObject))
            {
                out.push_back(h.mObject);
            }
        }
    }
    return out;
}

QRectF LinkOverlay::RectOf(const MapObjectBase* object) const
{
    return QRectF(object->XPos(), object->YPos(), std::max(object->Width(), 8), std::max(object->Height(), 8));
}

QRectF LinkOverlay::CameraRect(int cellX, int cellY) const
{
    const Model& m = mTab.GetModel();
    return QRectF(cellX * static_cast<qreal>(m.CameraGridWidth()), cellY * static_cast<qreal>(m.CameraGridHeight()), m.CameraGridWidth(), m.CameraGridHeight());
}

std::vector<SwitchGraph::Link> LinkOverlay::VisibleSwitchLinks()
{
    if (mMode == Mode::Off)
    {
        return {};
    }
    if (mMode == Mode::All)
    {
        return Graph().AllLinks();
    }
    std::vector<SwitchGraph::Link> out;
    std::set<std::pair<const SwitchEndpoint*, const SwitchEndpoint*>> seen;
    for (MapObjectBase* object : Focus())
    {
        for (const SwitchGraph::Link& l : Graph().LinksOf(object))
        {
            if (seen.insert({l.mWriter, l.mReader}).second)
            {
                out.push_back(l);
            }
        }
    }
    return out;
}

std::vector<LinkOverlay::VisibleExit> LinkOverlay::ExitsOf(const std::vector<MapObjectBase*>& objects, bool resolveOtherPaths)
{
    std::vector<VisibleExit> out;
    const Model& model = mTab.GetModel();
    for (MapObjectBase* object : objects)
    {
        const std::vector<ExitTarget> targets = LinkTargets::Of(*object);
        for (const ExitTarget& t : targets)
        {
            VisibleExit e;
            e.mObject = object;
            e.mTarget = t;
            const bool samePath = t.mHasPoint || ((t.mLevel.empty() || t.mLevel == model.LevelName()) && (t.mPath < 0 || t.mPath == model.GetPathId()));
            if (samePath || resolveOtherPaths)
            {
                e.mResolved = mResolver.Resolve(t, model);
            }
            else
            {
                e.mResolved.mSamePath = false;
            }
            out.push_back(std::move(e));
        }
    }
    return out;
}

std::vector<LinkOverlay::VisibleExit> LinkOverlay::VisibleExits()
{
    if (mMode == Mode::Off)
    {
        return {};
    }
    // Other paths are loaded only for the selected objects (a path file each): "show all" names the destinations without checking them
    std::vector<VisibleExit> exits = ExitsOf(Focus(), mMode == Mode::Selection);
    const QFontMetricsF fm{QFont()};
    for (VisibleExit& e : exits)
    {
        if (!e.mResolved.mSamePath && !e.mTarget.mHasPoint)
        {
            const std::string text = LinkTargets::Describe(e.mTarget, mTab.GetModel().LevelName(), mTab.GetModel().GetPathId());
            const QRectF r = RectOf(e.mObject);
            e.mBadge = QRectF(r.left(), r.bottom() + 4, 12.0 * static_cast<qreal>(text.size()) * 0.62 + 14.0, 16.0);
        }
    }
    return exits;
}

std::vector<LinkOverlay::Marker> LinkOverlay::Markers()
{
    std::vector<Marker> out;
    if (mMode == Mode::Off)
    {
        return out;
    }
    const std::vector<MapObjectBase*> focus = Focus();
    const std::set<MapObjectBase*> inFocus(focus.begin(), focus.end());
    for (const SwitchGraph::Problem& p : Graph().Problems())
    {
        if (inFocus.count(p.mObject))
        {
            out.push_back({p.mObject, p.mText});
        }
    }
    for (const VisibleExit& e : VisibleExits())
    {
        if (e.mResolved.mResult == ResolvedTarget::Result::NoPath || e.mResolved.mResult == ResolvedTarget::Result::NoCamera || e.mResolved.mResult == ResolvedTarget::Result::NoObject)
        {
            out.push_back({e.mObject, "Broken exit: " + e.mResolved.mMessage});
        }
    }
    return out;
}

QRectF LinkOverlay::boundingRect() const
{
    const Model& m = mTab.GetModel();
    return QRectF(-2000, -2000, static_cast<qreal>(m.CameraGridWidth()) * m.XSize() + 4000, static_cast<qreal>(m.CameraGridHeight()) * m.YSize() + 4000);
}

static QPointF Edge(const QRectF& r, const QPointF& towards)
{
    const QPointF c = r.center();
    const QPointF d = towards - c;
    if (std::abs(d.x()) < 0.001 && std::abs(d.y()) < 0.001)
    {
        return c;
    }
    const qreal sx = std::abs(d.x()) < 0.001 ? 1e9 : (r.width() / 2) / std::abs(d.x());
    const qreal sy = std::abs(d.y()) < 0.001 ? 1e9 : (r.height() / 2) / std::abs(d.y());
    const qreal s = std::min(sx, sy);
    return c + d * s;
}

static void DrawArrow(QPainter* p, const QPointF& from, const QPointF& to, const QColor& colour, bool dashed, const QString& label)
{
    QPen pen(colour, 2.5, dashed ? Qt::DashLine : Qt::SolidLine);
    pen.setCosmetic(true);
    p->setPen(pen);
    p->setBrush(Qt::NoBrush);
    const QPointF mid = (from + to) / 2;
    const QPointF d = to - from;
    const qreal len = std::max<qreal>(1.0, std::hypot(d.x(), d.y()));
    // A gentle bend, so two links between the same objects do not lie on each other
    const QPointF ctrl = mid + QPointF(-d.y(), d.x()) * (18.0 / len);
    QPainterPath path(from);
    path.quadTo(ctrl, to);
    p->drawPath(path);
    // Arrow head at `to`
    const QPointF tangent = to - ctrl;
    const qreal tl = std::max<qreal>(1.0, std::hypot(tangent.x(), tangent.y()));
    const QPointF u = tangent / tl;
    const QPointF n(-u.y(), u.x());
    const qreal h = 12.0;
    QPolygonF head;
    head << to << (to - u * h + n * (h * 0.5)) << (to - u * h - n * (h * 0.5));
    p->setBrush(colour);
    p->setPen(Qt::NoPen);
    p->drawPolygon(head);
    if (!label.isEmpty())
    {
        const QPointF lp = (from + 2 * ctrl + to) / 4;
        QFont f;
        f.setPixelSize(13);
        f.setBold(true);
        p->setFont(f);
        const QRectF box = QFontMetricsF(f).boundingRect(label).adjusted(-4, -2, 4, 2).translated(lp.x() - QFontMetricsF(f).horizontalAdvance(label) / 2, lp.y());
        p->setBrush(QColor(0, 0, 0, 190));
        p->setPen(Qt::NoPen);
        p->drawRoundedRect(box, 3, 3);
        p->setPen(colour.lighter(130));
        p->drawText(box, Qt::AlignCenter, label);
    }
}

void LinkOverlay::paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget*)
{
    mDrawnExits.clear();
    if (mMode == Mode::Off)
    {
        return;
    }
    const QRectF exposed = option->exposedRect.adjusted(-60, -60, 60, 60);
    painter->setRenderHint(QPainter::Antialiasing, true);

    // Switch links, one per writer and reader of an id, labelled with the id and the operation
    for (const SwitchGraph::Link& l : VisibleSwitchLinks())
    {
        const QRectF a = RectOf(l.mWriter->mObject);
        const QRectF b = RectOf(l.mReader->mObject);
        if (!exposed.intersects(a.united(b)))
        {
            continue;
        }
        QString label = QString::fromStdString(l.mWriter->mId.ToString());
        if (!l.mWriter->mOperation.empty())
        {
            label += QStringLiteral(" ") + QString::fromStdString(l.mWriter->mOperation).replace('_', ' ');
        }
        DrawArrow(painter, Edge(a, b.center()), Edge(b, a.center()), kSwitchColour, false, label);
    }

    // Exits: an arrow to the arrival object (or the camera) of this path, a badge for another path
    mDrawnExits = VisibleExits();
    const std::string thisLevel = mTab.GetModel().LevelName();
    for (VisibleExit& e : mDrawnExits)
    {
        const QRectF from = RectOf(e.mObject);
        const bool broken = e.mResolved.mResult == ResolvedTarget::Result::NoPath || e.mResolved.mResult == ResolvedTarget::Result::NoCamera || e.mResolved.mResult == ResolvedTarget::Result::NoObject;
        const QColor colour = broken ? kBrokenColour : kExitColour;
        const QString label = e.mTarget.mLabel.empty() ? QString() : QString::fromStdString(e.mTarget.mLabel);
        if (e.mTarget.mHasPoint)
        {
            const QPointF to(e.mTarget.mX, e.mTarget.mY);
            if (exposed.intersects(from.united(QRectF(to, QSizeF(1, 1)))))
            {
                DrawArrow(painter, Edge(from, to), to, colour, e.mTarget.mLabel == "disabled", label);
            }
        }
        else if (e.mResolved.mSamePath)
        {
            QRectF to;
            if (e.mResolved.mResult == ResolvedTarget::Result::Found && e.mResolved.mHasObject)
            {
                to = QRectF(e.mResolved.mObjectX, e.mResolved.mObjectY, 24, 24);
                // the object's own rectangle if we can find it
                for (const auto& camera : mTab.GetModel().GetCameras())
                {
                    for (const auto& o : camera->mMapObjects)
                    {
                        if (o->XPos() == e.mResolved.mObjectX && o->YPos() == e.mResolved.mObjectY)
                        {
                            to = RectOf(o.get());
                        }
                    }
                }
            }
            else
            {
                to = CameraRect(e.mResolved.mCameraX, e.mResolved.mCameraY);
            }
            if (e.mResolved.mResult == ResolvedTarget::Result::Found && exposed.intersects(from.united(to)))
            {
                DrawArrow(painter, Edge(from, to.center()), Edge(to, from.center()), colour, !e.mResolved.mHasObject, label);
            }
        }
        if (!e.mBadge.isEmpty() && exposed.intersects(e.mBadge))
        {
            QFont f;
            f.setPixelSize(13);
            painter->setFont(f);
            const QString text = QString::fromStdString(LinkTargets::Describe(e.mTarget, thisLevel, mTab.GetModel().GetPathId()));
            const qreal w = QFontMetricsF(f).horizontalAdvance(text) + 14;
            e.mBadge.setWidth(w);
            QPen pen(colour, 1.5);
            pen.setCosmetic(true);
            painter->setPen(pen);
            painter->setBrush(QColor(20, 10, 40, 220));
            painter->drawRoundedRect(e.mBadge, 5, 5);
            painter->setPen(colour.lighter(140));
            painter->drawText(e.mBadge, Qt::AlignCenter, text);
        }
    }

    // Markers: an object with a problem the overlay knows of
    std::set<MapObjectBase*> marked;
    for (const Marker& m : Markers())
    {
        if (!marked.insert(m.mObject).second)
        {
            continue;
        }
        const QRectF r = RectOf(m.mObject);
        if (!exposed.intersects(r))
        {
            continue;
        }
        const QPointF c(r.right() + 2, r.top() - 2);
        QPolygonF tri;
        tri << c + QPointF(-9, 0) << c + QPointF(9, 0) << c + QPointF(0, -16);
        painter->setBrush(kWarnColour);
        QPen pen(QColor(60, 40, 0), 1.2);
        pen.setCosmetic(true);
        painter->setPen(pen);
        painter->drawPolygon(tri);
        QFont f;
        f.setPixelSize(11);
        f.setBold(true);
        painter->setFont(f);
        painter->drawText(QRectF(c.x() - 9, c.y() - 15, 18, 15), Qt::AlignCenter, QStringLiteral("!"));
    }
}

bool LinkOverlay::FollowAt(const QPointF& scenePos)
{
    for (const VisibleExit& e : mDrawnExits)
    {
        if (!e.mBadge.isEmpty() && e.mBadge.contains(scenePos))
        {
            // which exit of the object: the index among its exits
            const std::vector<ExitTarget> all = LinkTargets::Of(*e.mObject);
            int index = 0;
            for (size_t i = 0; i < all.size(); ++i)
            {
                if (all[i].mLabel == e.mTarget.mLabel)
                {
                    index = static_cast<int>(i);
                }
            }
            mTab.GoToTarget(e.mObject, index);
            return true;
        }
    }
    return false;
}
