#include "Dialogs.hpp"
#include "LinkOverlay.hpp"
#include <map>
#include "EditorTab.hpp"
#include "EditorGraphicsScene.hpp"
#include "EditorCamera.hpp"
#include "Selection.hpp"
#include "SwitchConnect.hpp"
#include <QMenu>
#include <QDebug>
#include <QCursor>
#include "../../relive_lib/data_conversion/EditorMapObjects.hpp"
#include <QElapsedTimer>
#include <QFileInfo>
#include <QPainter>
#include <QPainterPath>
#include <QStyleOptionGraphicsItem>
#include <cmath>
#include <set>

static const QColor kSwitchColour(110, 235, 70);
static const QColor kExitColour(175, 120, 255);
static const QColor kWarnColour(255, 200, 30);
static const QColor kBrokenColour(255, 70, 70);
static const QColor kGlobalColour(120, 200, 255);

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
    setZValue(3000000.0);
    setFlag(QGraphicsItem::ItemHasNoContents, false);
    setAcceptedMouseButtons(Qt::NoButton);
    mTab.GetModel().AddObserver(mObserver.get());
    // Other paths are read one at a time between events, not in a loop of their own
    mPrefetch.setInterval(0);
    mPrefetch.setSingleShot(true);
    connect(&mPrefetch, &QTimer::timeout, this, &LinkOverlay::LoadNextWanted);
    // A path file that changes on disk (saved from another tab, or by hand) is read again
    connect(&mWatcher, &QFileSystemWatcher::fileChanged, this, [this](const QString& file)
        {
            mResolver.ForgetFile(file.toStdString());
            if (QFileInfo::exists(file))
            {
                mWatcher.addPath(file);
            }
            update();
        });
}

void LinkOverlay::UpdateWatches()
{
    for (const std::string& f : mResolver.LoadedFiles())
    {
        if (!mWatcher.files().contains(QString::fromStdString(f)))
        {
            mWatcher.addPath(QString::fromStdString(f));
        }
    }
}

void LinkOverlay::LoadNextWanted()
{
    const bool more = mResolver.LoadOneWanted();
    UpdateWatches();
    update();
    if (more)
    {
        mPrefetch.start();
    }
}

int LinkOverlay::PendingExits() const
{
    return mResolver.HasWanted() ? 1 : 0;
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
    // the editor's objects keep their size in the bottom right fields (the panel's "width" and "height"), not a corner
    return QRectF(object->XPos(), object->YPos(), std::max<int>(object->mBaseTlv->mBottomRightX, 8), std::max<int>(object->mBaseTlv->mBottomRightY, 8));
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
            e.mResolved = mResolver.Resolve(t, model, resolveOtherPaths);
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
    // The selected objects' exits load the other paths at once; "show all" asks for them to be loaded between events (they show as checked as they arrive)
    std::vector<VisibleExit> exits = ExitsOf(Focus(), mMode == Mode::Selection);
    if (mResolver.HasWanted() && !mPrefetch.isActive())
    {
        mPrefetch.start();
    }
    UpdateWatches();
    const QFontMetricsF fm{QFont()};
    for (VisibleExit& e : exits)
    {
        if (!e.mResolved.mSamePath && !e.mTarget.mHasPoint)
        {
            const std::string text = LinkTargets::Describe(e.mTarget, mTab.GetModel().LevelName(), mTab.GetModel().GetPathId());
            const QRectF r = RectOf(e.mObject);
            QFont f;
            f.setPixelSize(13);
            const qreal w = QFontMetricsF(f).horizontalAdvance(QString::fromStdString(text)) + 14.0;
            // 16 pixels high, as wide as its text, under the object's left side (a dot of 10 pixels when zoomed far out): in scene units of the zoom it was last drawn at
            e.mBadge = mUnit > 5.0 ? QRectF(r.left(), r.bottom() + 4 * mUnit, 10 * mUnit, 10 * mUnit) : QRectF(r.left(), r.bottom() + 4 * mUnit, w * mUnit, 16 * mUnit);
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

std::vector<LinkOverlay::GlobalTag> LinkOverlay::GlobalTags()
{
    std::vector<GlobalTag> out;
    if (mMode == Mode::Off)
    {
        return out;
    }
    for (MapObjectBase* object : Focus())
    {
        for (const SwitchEndpoint* ep : Graph().EndpointsOf(object))
        {
            if (ep->mId.IsGlobal())
            {
                out.push_back({object, std::string(ep->mRole == SwitchRole::Writes ? "sets " : "reads ") + ep->mId.Name(), ep->mId.Name(), ep->mRole});
            }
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

// Text in screen pixels whatever the zoom (an annotation of the editor, not part of the level), kept off other labels already drawn in this paint
static bool DrawText(QPainter* p, const QPointF& centre, const QString& text, const QColor& colour, qreal u, std::vector<QRectF>* placed)
{
    QFont f;
    f.setPixelSize(13);
    f.setBold(true);
    const QFontMetricsF fm(f);
    const qreal w = fm.horizontalAdvance(text) + 8;
    const qreal h = 18;
    const QRectF box(centre.x() - w * u / 2, centre.y() - h * u / 2, w * u, h * u);
    if (placed)
    {
        for (const QRectF& r : *placed)
        {
            if (r.intersects(box))
            {
                return false;
            }
        }
        placed->push_back(box);
    }
    p->save();
    p->translate(box.topLeft());
    p->scale(u, u);
    p->setFont(f);
    p->setBrush(QColor(0, 0, 0, 190));
    p->setPen(Qt::NoPen);
    p->drawRoundedRect(QRectF(0, 0, w, h), 3, 3);
    p->setPen(colour.lighter(130));
    p->drawText(QRectF(0, 0, w, h), Qt::AlignCenter, text);
    p->restore();
    return true;
}

static void DrawHead(QPainter* p, const QPointF& to, const QPointF& tangentFrom, const QColor& colour, qreal u, qreal armLength)
{
    const QPointF tangent = to - tangentFrom;
    const qreal tl = std::max<qreal>(1.0e-6, std::hypot(tangent.x(), tangent.y()));
    const QPointF dir = tangent / tl;
    const QPointF n(-dir.y(), dir.x());
    // 12 pixels, but not more than a third of the arrow, so a short arrow is still an arrow
    const qreal hLen = std::min(12.0 * u, std::max(armLength / 3.0, 3.0 * u));
    QPolygonF head;
    head << to << (to - dir * hLen + n * (hLen * 0.5)) << (to - dir * hLen - n * (hLen * 0.5));
    p->setBrush(colour);
    p->setPen(Qt::NoPen);
    p->drawPolygon(head);
}

static void DrawArrow(QPainter* p, const QPointF& fromIn, const QPointF& toIn, const QColor& colour, bool dashed, const QString& label, const QRectF& fromRect, const QRectF& toRect, qreal u, std::vector<QRectF>* placed, bool showLabel)
{
    QPointF from = fromIn;
    QPointF to = toIn;
    QPen pen(colour, 2.5, dashed ? Qt::DashLine : Qt::SolidLine);
    pen.setCosmetic(true);
    // Two objects side by side: the straight arrow would be a few pixels. It is drawn from the top of one over to the top of the other in an arc, so there is always an arrow to follow
    const qreal gap = std::hypot((to - from).x(), (to - from).y());
    if (gap < 60.0 * u && u <= 2.0 && !fromRect.isNull() && !toRect.isNull())
    {
        from = QPointF(fromRect.center().x(), fromRect.top());
        to = QPointF(toRect.center().x(), toRect.top());
        if (std::hypot((to - from).x(), (to - from).y()) < 14.0 * u)
        {
            to.setX(to.x() + 14.0 * u);
        }
        p->setPen(pen);
        p->setBrush(Qt::NoBrush);
        const QPointF ctrl((from.x() + to.x()) / 2, std::min(from.y(), to.y()) - 52.0 * u);
        QPainterPath path(from);
        path.quadTo(ctrl, to);
        p->drawPath(path);
        DrawHead(p, to, ctrl, colour, u, std::hypot((to - ctrl).x(), (to - ctrl).y()));
        if (showLabel && !label.isEmpty())
        {
            DrawText(p, QPointF((from.x() + to.x()) / 2, ctrl.y() + 26.0 * u), label, colour, u, placed);
        }
        return;
    }
    p->setPen(pen);
    p->setBrush(Qt::NoBrush);
    const QPointF mid = (from + to) / 2;
    const QPointF d = to - from;
    const qreal len = std::max<qreal>(1.0e-6, std::hypot(d.x(), d.y()));
    // A gentle bend (18 pixels), so two links between the same objects do not lie on each other
    const QPointF ctrl = mid + QPointF(-d.y(), d.x()) * (18.0 * u / len);
    QPainterPath path(from);
    path.quadTo(ctrl, to);
    p->drawPath(path);
    DrawHead(p, to, ctrl, colour, u, len);
    if (showLabel && !label.isEmpty())
    {
        DrawText(p, (from + 2 * ctrl + to) / 4, label, colour, u, placed);
    }
}

void LinkOverlay::paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget*)
{
    mDrawnExits.clear();
    if (mMode == Mode::Off)
    {
        return;
    }
    const qreal scale = std::max(0.0001, painter->worldTransform().m11());
    const qreal u = 1.0 / scale;
    mUnit = u;
    const QRectF exposed = option->exposedRect.adjusted(-60 * u, -60 * u, 60 * u, 60 * u);
    painter->setRenderHint(QPainter::Antialiasing, true);
    // Zoomed far out the labels would pile up: in "show all" they go below a quarter of the real size (the arrows stay), and a label never covers another
    const bool labels = !(mMode == Mode::All && scale < 0.25);
    std::vector<QRectF> placed;

    // Switch links, one per writer and reader of an id, labelled with the id and the operation; both objects of a link get an outline in the link's colour
    std::set<const MapObjectBase*> ends;
    // Far out in "show all" the switch links are a cluster nobody can read: only the exits (which connect the cameras) and the warnings are drawn; the switch links are back from a quarter of the size
    const bool farOut = mMode == Mode::All && scale < 0.25;
    for (const SwitchGraph::Link& l : farOut ? std::vector<SwitchGraph::Link>() : VisibleSwitchLinks())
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
        DrawArrow(painter, Edge(a, b.center()), Edge(b, a.center()), kSwitchColour, false, label, a, b, u, &placed, labels);
        ends.insert(l.mWriter->mObject);
        ends.insert(l.mReader->mObject);
    }

    {
        QPen pen(kSwitchColour, 3.0);
        pen.setCosmetic(true);
        painter->setPen(pen);
        painter->setBrush(Qt::NoBrush);
        for (const MapObjectBase* o : ends)
        {
            painter->drawRect(RectOf(o).adjusted(-3 * u, -3 * u, 3 * u, 3 * u));
        }
    }

    // Global switches: a tag with the name under the object (one line per field)
    if (!farOut)
    {
        std::map<const MapObjectBase*, int> lines;
        for (const GlobalTag& tag : GlobalTags())
        {
            const QRectF r = RectOf(tag.mObject);
            if (!exposed.intersects(r.adjusted(0, 0, 0, 80 * u)))
            {
                continue;
            }
            const int line = lines[tag.mObject]++;
            DrawText(painter, QPointF(r.center().x(), r.bottom() + (14 + 20 * line) * u), QString::fromStdString(tag.mText), kGlobalColour, u, &placed);
        }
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
                DrawArrow(painter, Edge(from, to), to, colour, e.mTarget.mLabel == "disabled", label, QRectF(), QRectF(), u, &placed, labels);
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
                DrawArrow(painter, Edge(from, to.center()), Edge(to, from.center()), colour, !e.mResolved.mHasObject, label, from, to, u, &placed, labels);
            }
        }
        if (!e.mBadge.isEmpty() && exposed.intersects(e.mBadge))
        {
            QPen pen(colour, 1.5);
            pen.setCosmetic(true);
            painter->setPen(pen);
            painter->setBrush(QColor(20, 10, 40, 220));
            if (scale < 0.2)
            {
                // Far out: a dot (a double click on it still follows the exit)
                painter->drawEllipse(e.mBadge);
            }
            else
            {
                const QString text = QString::fromStdString(LinkTargets::Describe(e.mTarget, thisLevel, mTab.GetModel().GetPathId()));
                painter->drawRoundedRect(e.mBadge, 5 * u, 5 * u);
                painter->save();
                painter->translate(e.mBadge.topLeft());
                painter->scale(u, u);
                QFont f;
                f.setPixelSize(13);
                painter->setFont(f);
                painter->setPen(colour.lighter(140));
                painter->drawText(QRectF(0, 0, e.mBadge.width() / u, e.mBadge.height() / u), Qt::AlignCenter, text);
                painter->restore();
            }
        }
    }

    // The link handles of the selected objects that set a switch, and the line being dragged from one
    if (mMode != Mode::Off)
    {
        for (const SelectionHandle& h : mTab.GetSelection().Handles())
        {
            if (h.mObject && mTab.GetModel().HasObject(h.mObject) && !SwitchConnect::WriterFields(Graph(), h.mObject).empty())
            {
                const QRectF hr = HandleRect(h.mObject);
                QPen pen(kSwitchColour, 2.0);
                pen.setCosmetic(true);
                painter->setPen(pen);
                painter->setBrush(QColor(20, 50, 10, 220));
                painter->drawEllipse(hr);
                painter->drawLine(QPointF(hr.left() + 4 * u, hr.center().y()), QPointF(hr.right() - 4 * u, hr.center().y()));
            }
        }
    }
    if (mConnectFrom)
    {
        QPen pen(kSwitchColour, 2.5, Qt::DotLine);
        pen.setCosmetic(true);
        painter->setPen(pen);
        painter->drawLine(RectOf(mConnectFrom).center(), mConnectPos);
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
        const QPointF c(r.right() + 2 * u, r.top() - 2 * u);
        QPolygonF tri;
        tri << c + QPointF(-9, 0) * u << c + QPointF(9, 0) * u << c + QPointF(0, -16) * u;
        painter->setBrush(kWarnColour);
        QPen pen(QColor(60, 40, 0), 1.2);
        pen.setCosmetic(true);
        painter->setPen(pen);
        painter->drawPolygon(tri);
        painter->save();
        painter->translate(c);
        painter->scale(u, u);
        QFont f;
        f.setPixelSize(11);
        f.setBold(true);
        painter->setFont(f);
        painter->setPen(QColor(60, 40, 0));
        painter->drawText(QRectF(-9, -15, 18, 15), Qt::AlignCenter, QStringLiteral("!"));
        painter->restore();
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

QRectF LinkOverlay::HandleRect(const MapObjectBase* object) const
{
    const QRectF r = RectOf(object);
    return QRectF(r.right() + 4 * mUnit, r.center().y() - 8 * mUnit, 16 * mUnit, 16 * mUnit);
}

MapObjectBase* LinkOverlay::HandleObjectAt(const QPointF& scenePos)
{
    if (mMode == Mode::Off)
    {
        return nullptr;
    }
    for (const SelectionHandle& h : mTab.GetSelection().Handles())
    {
        if (h.mObject && mTab.GetModel().HasObject(h.mObject) && HandleRect(h.mObject).adjusted(-3 * mUnit, -3 * mUnit, 3 * mUnit, 3 * mUnit).contains(scenePos) && !SwitchConnect::WriterFields(Graph(), h.mObject).empty())
        {
            return h.mObject;
        }
    }
    return nullptr;
}

bool LinkOverlay::BeginConnect(MapObjectBase* writer, const std::string& writerLabel, bool armed)
{
    std::string label = writerLabel;
    const std::vector<std::string> fields = SwitchConnect::WriterFields(Graph(), writer);
    if (fields.empty())
    {
        mTab.ShowMessage(QObject::tr("%1 does not set a switch").arg(QString::fromStdString(SwitchConnect::NameOf(writer))));
        return false;
    }
    if (label.empty())
    {
        if (fields.size() == 1)
        {
            label = fields[0];
        }
        else
        {
            QMenu menu;
            for (const std::string& f : fields)
            {
                menu.addAction(QString::fromStdString(f))->setData(QString::fromStdString(f));
            }
            QAction* chosen = Dialogs::ExecMenu(menu, QCursor::pos());
            if (!chosen)
            {
                return false;
            }
            label = chosen->data().toString().toStdString();
        }
    }
    mConnectFrom = writer;
    mConnectField = label;
    mConnectArmed = armed;
    mConnectDragging = !armed;
    mConnectPos = RectOf(writer).center();
    mTab.ShowMessage(armed ? QObject::tr("Click the object that should read this switch (Escape cancels)") : QString());
    update();
    return true;
}

void LinkOverlay::CancelConnect()
{
    mConnectFrom = nullptr;
    mConnectArmed = false;
    mConnectDragging = false;
    update();
}

bool LinkOverlay::OnPress(const QPointF& scenePos)
{
    if (mConnectFrom && mConnectArmed)
    {
        FinishConnect(scenePos);
        return true;
    }
    if (MapObjectBase* obj = HandleObjectAt(scenePos))
    {
        return BeginConnect(obj, std::string(), false);
    }
    return false;
}

void LinkOverlay::OnMove(const QPointF& scenePos)
{
    mConnectPos = scenePos;
    update();
}

bool LinkOverlay::OnRelease(const QPointF& scenePos)
{
    if (mConnectFrom && mConnectDragging)
    {
        FinishConnect(scenePos);
        return true;
    }
    return false;
}

void LinkOverlay::FinishConnect(const QPointF& scenePos)
{
    MapObjectBase* writer = mConnectFrom;
    const std::string writerLabel = mConnectField;
    CancelConnect();
    // The reader: the smallest object under the point that reads a switch
    MapObjectBase* reader = nullptr;
    qreal best = 1e18;
    for (const auto& camera : mTab.GetModel().GetCameras())
    {
        for (const auto& o : camera->mMapObjects)
        {
            const QRectF r = RectOf(o.get());
            if (o.get() != writer && r.contains(scenePos) && !SwitchConnect::ReaderFields(Graph(), o.get()).empty() && r.width() * r.height() < best)
            {
                best = r.width() * r.height();
                reader = o.get();
            }
        }
    }
    if (!reader)
    {
        mTab.ShowMessage(QObject::tr("There is no object there that reads a switch"));
        return;
    }
    std::string readerLabel;
    const std::vector<std::string> fields = SwitchConnect::ReaderFields(Graph(), reader);
    if (fields.size() > 1)
    {
        QMenu menu;
        for (const std::string& f : fields)
        {
            menu.addAction(QString::fromStdString(f))->setData(QString::fromStdString(f));
        }
        QAction* chosen = Dialogs::ExecMenu(menu, QCursor::pos());
        if (!chosen)
        {
            return;
        }
        readerLabel = chosen->data().toString().toStdString();
    }
    mTab.ConnectSwitch(writer, writerLabel, reader, readerLabel);
}
