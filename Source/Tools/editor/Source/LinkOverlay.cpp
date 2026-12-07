#include "Dialogs.hpp"
#include "LinkOverlay.hpp"
#include <map>
#include "EditorTab.hpp"
#include "EditorGraphicsScene.hpp"
#include "EditorCamera.hpp"
#include "Selection.hpp"
#include "ResizeableRectItem.hpp"
#include "PendingEdit.hpp"
#include "PathProperties.hpp"
#include <QElapsedTimer>
#include <QFontMetricsF>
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
    void OnPathPropertiesChanged() override { mOverlay.MarkDirty(); }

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
    mFullTimer.setSingleShot(true);
    mFullTimer.setInterval(180);
    connect(&mFullTimer, &QTimer::timeout, this, [this]()
        {
            mFullNow = true;
            update();
        });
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
    mLayoutValid = false;
    update();
}

void LinkOverlay::MarkDirty()
{
    // The graph holds pointers to objects: drop it now (an object that was removed may be gone), rebuild at the next question
    mGraph = SwitchGraph();
    mGraphValid = false;
    mRouteCache.clear();
    mLayoutValid = false;
    update();
    emit GraphChanged();
}

void LinkOverlay::Invalidate()
{
    mLayoutValid = false;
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
    // The object's shown bounds: what the user sees as the object. The rectangle for a type that shows it; the outline of the picture for one that does not (a point or position-only type: its TLV
    // rectangle is not drawn and nothing here may use it). The editor's objects keep their size in the bottom right fields (the panel's "width" and "height"), not a corner.
    if (const ResizeableRectItem* item = mTab.GetScene().ItemForObject(object))
    {
        if (item->OutlinedByPicture())
        {
            return item->ShownSceneRect();
        }
    }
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

// Text in screen pixels whatever the zoom (an annotation of the editor, not part of the level): the size of its box in screen pixels
static QSizeF TextSize(const QString& text)
{
    QFont f;
    f.setPixelSize(13);
    f.setBold(true);
    const QFontMetricsF fm(f);
    return QSizeF(fm.horizontalAdvance(text) + 8, 18);
}

static void DrawTextBox(QPainter* p, const QRectF& box, const QString& text, const QColor& colour, qreal u)
{
    QFont f;
    f.setPixelSize(13);
    f.setBold(true);
    p->save();
    p->translate(box.topLeft());
    p->scale(u, u);
    p->setFont(f);
    p->setBrush(QColor(0, 0, 0, 190));
    p->setPen(Qt::NoPen);
    const QRectF local(0, 0, box.width() / u, box.height() / u);
    p->drawRoundedRect(local, 3, 3);
    p->setPen(colour.lighter(130));
    p->drawText(local, Qt::AlignCenter, text);
    p->restore();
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

static void DrawLine(QPainter* p, const LinkRoute::Polyline& line, const QColor& colour, bool dashed, qreal u)
{
    if (line.size() < 2)
    {
        return;
    }
    QPen pen(colour, 2.5, dashed ? Qt::DashLine : Qt::SolidLine);
    pen.setCosmetic(true);
    pen.setJoinStyle(Qt::RoundJoin);
    p->setPen(pen);
    p->setBrush(Qt::NoBrush);
    QPainterPath path(line.front());
    for (size_t i = 1; i < line.size(); ++i)
    {
        path.lineTo(line[i]);
    }
    p->drawPath(path);
    // the head follows the last part of the line that is long enough to give a direction
    QPointF from = line[line.size() - 2];
    for (size_t i = line.size() - 1; i-- > 0;)
    {
        from = line[i];
        if (std::hypot(line.back().x() - from.x(), line.back().y() - from.y()) > 2.0 * u)
        {
            break;
        }
    }
    DrawHead(p, line.back(), from, colour, u, LinkRoute::Length(line));
}

QRectF LinkOverlay::DrawnBoxOf(const MapObjectBase* object) const
{
    // The shown bounds and the picture the object draws
    QRectF box = RectOf(object);
    if (const ResizeableRectItem* item = mTab.GetScene().ItemForObject(object))
    {
        if (!item->OutlinedByPicture())
        {
            box = box.united(item->VisibleSpriteSceneRect());
        }
    }
    return box;
}

void LinkOverlay::BuildLayout(qreal u, bool labels, bool farOut, bool full)
{
    QElapsedTimer timer;
    timer.start();
    mLayoutIsFull = true;
    if (full)
    {
        mRouteCache.clear();
    }
    mLayout = Layout();
    const Model& model = mTab.GetModel();
    if (model.Properties().mEditorData != mRoutesText)
    {
        mRoutesText = model.Properties().mEditorData;
        mRoutes = LinkRouteStore::Read(mRoutesText);
    }

    // The boxes of all objects (the lines go around them)
    std::vector<std::pair<const MapObjectBase*, QRectF>> boxes;
    for (const auto& camera : model.GetCameras())
    {
        for (const auto& object : camera->mMapObjects)
        {
            boxes.push_back({object.get(), DrawnBoxOf(object.get())});
            mLayout.mObjectBoxes.push_back(boxes.back().second);
        }
    }
    auto boxOf = [&](const MapObjectBase* o)
    {
        for (const auto& b : boxes)
        {
            if (b.first == o)
            {
                return b.second;
            }
        }
        return RectOf(o);
    };

    // The tags of global switches (under their object, one line a field)
    std::vector<QRectF> tagBoxes;
    if (!farOut)
    {
        std::map<const MapObjectBase*, int> lines;
        for (const GlobalTag& tag : GlobalTags())
        {
            const QRectF r = boxOf(tag.mObject);
            const int line = lines[tag.mObject]++;
            const QString text = QString::fromStdString(tag.mText);
            const QSizeF size = TextSize(text);
            const QRectF box = LinkRoute::LabelBox(QPointF(r.center().x(), r.bottom() + (14 + 20 * line) * u), size.width() * u, size.height() * u);
            mLayout.mTags.push_back({box, text});
            tagBoxes.push_back(box);
        }
    }

    // The links to draw
    struct Wanted
    {
        DrawnLink mLink;
        QRectF mFrom;
        QRectF mTo;
        bool mToIsObject = false;
    };
    std::vector<Wanted> wanted;
    if (!farOut)
    {
        for (const SwitchGraph::Link& l : VisibleSwitchLinks())
        {
            Wanted w;
            w.mLink.mIsSwitch = true;
            w.mLink.mFrom = l.mWriter->mObject;
            w.mLink.mTo = l.mReader->mObject;
            w.mLink.mColour = kSwitchColour;
            w.mLink.mKey.mFromId = l.mWriter->mObject->mBaseTlv->mId.ToString();
            w.mLink.mKey.mFromField = l.mWriter->mField;
            w.mLink.mKey.mToId = l.mReader->mObject->mBaseTlv->mId.ToString();
            w.mLink.mKey.mToField = l.mReader->mField;
            QString label = QString::fromStdString(l.mWriter->mId.ToString());
            if (!l.mWriter->mOperation.empty())
            {
                label += QStringLiteral(" ") + QString::fromStdString(l.mWriter->mOperation).replace('_', ' ');
            }
            w.mLink.mLabel = label;
            w.mFrom = boxOf(w.mLink.mFrom);
            w.mTo = boxOf(w.mLink.mTo);
            {
                // A mostly empty picture (an open trap door): the link ends at its opaque pixel nearest to the other end, not in the void of the frame
                const QRectF fromBox = w.mFrom;
                const QRectF toBox = w.mTo;
                const auto aim = [&](const MapObjectBase* object, QRectF& mine, const QRectF& other)
                {
                    const ResizeableRectItem* item = mTab.GetScene().ItemForObject(object);
                    if (item && item->SparsePicture())
                    {
                        const QPointF p = item->NearestOpaqueScenePoint(other.center());
                        mine = QRectF(p.x() - 4, p.y() - 4, 8, 8);
                    }
                };
                aim(w.mLink.mFrom, w.mFrom, toBox);
                aim(w.mLink.mTo, w.mTo, fromBox);
            }
            w.mToIsObject = true;
            wanted.push_back(std::move(w));
        }
    }
    const std::string thisLevel = model.LevelName();
    for (VisibleExit& e : VisibleExits())
    {
        const QRectF from = boxOf(e.mObject);
        const bool broken = e.mResolved.mResult == ResolvedTarget::Result::NoPath || e.mResolved.mResult == ResolvedTarget::Result::NoCamera || e.mResolved.mResult == ResolvedTarget::Result::NoObject;
        Wanted w;
        w.mLink.mFrom = e.mObject;
        w.mLink.mColour = broken ? kBrokenColour : kExitColour;
        w.mLink.mLabel = e.mTarget.mLabel.empty() ? QString() : QString::fromStdString(e.mTarget.mLabel);
        w.mFrom = from;
        if (e.mTarget.mHasPoint)
        {
            w.mTo = QRectF(e.mTarget.mX, e.mTarget.mY, 1, 1);
            w.mLink.mDashed = e.mTarget.mLabel == "disabled";
        }
        else if (e.mResolved.mSamePath && e.mResolved.mResult == ResolvedTarget::Result::Found)
        {
            QRectF to;
            const MapObjectBase* toObject = nullptr;
            if (e.mResolved.mHasObject)
            {
                to = QRectF(e.mResolved.mObjectX, e.mResolved.mObjectY, 24, 24);
                for (const auto& camera : model.GetCameras())
                {
                    for (const auto& o : camera->mMapObjects)
                    {
                        if (o->XPos() == e.mResolved.mObjectX && o->YPos() == e.mResolved.mObjectY)
                        {
                            toObject = o.get();
                            to = boxOf(o.get());
                        }
                    }
                }
            }
            else
            {
                to = CameraRect(e.mResolved.mCameraX, e.mResolved.mCameraY);
            }
            w.mTo = to;
            w.mLink.mTo = const_cast<MapObjectBase*>(toObject);
            w.mToIsObject = toObject != nullptr;
            w.mLink.mDashed = !e.mResolved.mHasObject;
        }
        else
        {
            continue;
        }
        wanted.push_back(std::move(w));
    }

    // Parallel links between the same two things are told apart
    std::map<std::pair<const void*, const void*>, int> groupSize;
    auto groupKey = [](const Wanted& w)
    {
        const void* a = w.mLink.mFrom;
        const void* b = w.mLink.mTo ? static_cast<const void*>(w.mLink.mTo) : static_cast<const void*>(&w);
        return a < b ? std::make_pair(a, b) : std::make_pair(b, a);
    };
    for (const Wanted& w : wanted)
    {
        if (w.mLink.mTo)
        {
            ++groupSize[groupKey(w)];
        }
    }
    std::map<std::pair<const void*, const void*>, int> groupIndex;

    // The routes: the manual one if the two objects are where they were when it was made, else around the objects
    for (Wanted& w : wanted)
    {
        DrawnLink& link = w.mLink;
        const LinkRouteStore::Entry* manual = nullptr;
        LinkRouteStore::Entry dragged;
        if (link.mIsSwitch)
        {
            const QPointF fromAt(link.mFrom->XPos(), link.mFrom->YPos());
            const QPointF toAt(link.mTo->XPos(), link.mTo->YPos());
            if (mDrag.mActive && mDrag.mEntry.SameLink(link.mKey))
            {
                dragged = mDrag.mEntry;
                manual = &dragged;
            }
            else
            {
                for (const LinkRouteStore::Entry& e : mRoutes)
                {
                    if (e.SameLink(link.mKey) && e.mFromAt == fromAt && e.mToAt == toAt)
                    {
                        manual = &e;
                        break;
                    }
                }
            }
        }
        std::vector<QRectF> obstacles;
        obstacles.reserve(boxes.size() + tagBoxes.size());
        for (const auto& b : boxes)
        {
            if (b.first != link.mFrom && b.first != link.mTo)
            {
                obstacles.push_back(b.second);
            }
        }
        obstacles.insert(obstacles.end(), tagBoxes.begin(), tagBoxes.end());
        if (manual && !manual->mPoints.empty())
        {
            link.mLine = LinkRoute::Through(w.mFrom, w.mTo, manual->mPoints);
            link.mManualRoute = true;
        }
        else
        {
            int index = 0;
            int count = 1;
            if (link.mTo)
            {
                const auto key = groupKey(w);
                count = groupSize[key];
                index = groupIndex[key]++;
            }
            // The route of the last full build if there is one for this link (zoom and selection do not change it); else the straight line while the model is changing, or the real route
            char signature[256];
            std::snprintf(signature, sizeof(signature), "%p|%p|%s|%s|%d|%d|%d|%.0f,%.0f,%.0f,%.0f", static_cast<const void*>(link.mFrom), static_cast<const void*>(link.mTo), link.mKey.mFromField.c_str(), link.mKey.mToField.c_str(), link.mIsSwitch ? 1 : 0, index, count, w.mTo.x(), w.mTo.y(), w.mTo.width(), w.mTo.height());
            const auto cached = mRouteCache.find(signature);
            if (!full && cached != mRouteCache.end())
            {
                link.mLine = cached->second;
            }
            else if (!full && mComputeMissing)
            {
                // A selection or zoom step (the model did not change): the real route of a link that has none yet is made now (a few links, a few ms), so there is no straight-line flash
                link.mLine = LinkRoute::Auto(w.mFrom, w.mTo, obstacles, index, count);
                mRouteCache[signature] = link.mLine;
            }
            else if (!full)
            {
                link.mLine = LinkRoute::Auto(w.mFrom, w.mTo, {}, index, count);
                mLayoutIsFull = false;
            }
            else
            {
                link.mLine = LinkRoute::Auto(w.mFrom, w.mTo, obstacles, index, count);
                mRouteCache[signature] = link.mLine;
            }
            // Two objects side by side: the straight arrow would be a few pixels; it goes over the top in an arc so there is always an arrow to follow
            if (link.mLine.size() == 2 && w.mToIsObject && u <= 2.0 && LinkRoute::Length(link.mLine) < 60.0 * u)
            {
                const QPointF from(w.mFrom.center().x(), w.mFrom.top());
                QPointF to(w.mTo.center().x(), w.mTo.top());
                if (std::hypot(to.x() - from.x(), to.y() - from.y()) < 14.0 * u)
                {
                    to.setX(to.x() + 14.0 * u);
                }
                const QPointF ctrl((from.x() + to.x()) / 2, std::min(from.y(), to.y()) - 52.0 * u);
                link.mLine.clear();
                for (int i = 0; i <= 12; ++i)
                {
                    const qreal t = i / 12.0;
                    link.mLine.push_back(from * (1 - t) * (1 - t) + ctrl * (2 * (1 - t) * t) + to * (t * t));
                }
            }
        }
        if (manual && manual->mLabel)
        {
            link.mLabelT = *manual->mLabel;
            link.mManualLabel = true;
        }
        mLayout.mLinks.push_back(std::move(link));
    }

    // The labels, one after the other: on their own line, off every object, tag and other label, and no other line through them
    if (labels)
    {
        std::vector<const LinkRoute::Polyline*> lines;
        for (const DrawnLink& l : mLayout.mLinks)
        {
            lines.push_back(&l.mLine);
        }
        std::vector<QRectF> placed = tagBoxes;
        std::vector<size_t> order;
        for (size_t i = 0; i < mLayout.mLinks.size(); ++i)
        {
            if (mLayout.mLinks[i].mManualLabel)
            {
                order.push_back(i);
            }
        }
        for (size_t i = 0; i < mLayout.mLinks.size(); ++i)
        {
            if (!mLayout.mLinks[i].mManualLabel)
            {
                order.push_back(i);
            }
        }
        for (const size_t i : order)
        {
            DrawnLink& l = mLayout.mLinks[i];
            if (l.mLabel.isEmpty())
            {
                continue;
            }
            const QSizeF size = TextSize(l.mLabel);
            std::vector<QRectF> blockers = placed;
            blockers.insert(blockers.end(), mLayout.mObjectBoxes.begin(), mLayout.mObjectBoxes.end());
            std::optional<qreal> preferred;
            if (l.mManualLabel)
            {
                preferred = l.mLabelT;
            }
            std::optional<qreal> t = LinkRoute::PlaceLabel(l.mLine, size.width() * u, size.height() * u, preferred, blockers, lines);
            if (!t)
            {
                // over an object rather than nowhere: still off every line, tag and label
                t = LinkRoute::PlaceLabel(l.mLine, size.width() * u, size.height() * u, preferred, placed, lines);
            }
            if (t)
            {
                l.mLabelT = *t;
                l.mLabelBox = LinkRoute::LabelBox(LinkRoute::PointAt(l.mLine, *t), size.width() * u, size.height() * u);
                placed.push_back(l.mLabelBox);
            }
        }
    }
    mLastLayoutMicros = timer.nsecsElapsed() / 1000;
}

LinkOverlay::Timing LinkOverlay::MeasureLayouts(qreal u)
{
    Timing t;
    BuildLayout(u, true, false, true);
    t.mFull = mLastLayoutMicros;
    BuildLayout(u * 1.1, true, false, false);
    t.mZoomStep = mLastLayoutMicros;
    mRouteCache.clear();
    BuildLayout(u, true, false, false);
    t.mModelChangeStep = mLastLayoutMicros;
    mFullNow = true;
    mLayoutValid = false;
    return t;
}

const LinkOverlay::Layout& LinkOverlay::LayoutFor(qreal u, bool labels, bool farOut)
{
    const quint64 counter = mTab.GetModel().ChangeCounter();
    const bool changed = !mLayoutValid || std::abs(mLayoutUnit - u) > 1e-9 || mLayoutLabels != labels || mLayoutFarOut != farOut || mLayoutCounter != counter || mLayoutDragSerial != mDrag.mSerial || mFullNow;
    if (changed)
    {
        const bool full = mFullNow;
        if (mLayoutCounter != counter)
        {
            // The model changed: the routes are not valid any more
            mRouteCache.clear();
        }
        // Only a change of the model or a drag leaves the missing routes straight for a moment; a selection or zoom change makes them at once
        mComputeMissing = mLayoutCounter == counter && !mDrag.mActive && mLayoutDragSerial == mDrag.mSerial;
        BuildLayout(u, labels, farOut, full);
        mComputeMissing = false;
        mLayoutValid = true;
        mLayoutUnit = u;
        mLayoutLabels = labels;
        mLayoutFarOut = farOut;
        mLayoutCounter = counter;
        mLayoutDragSerial = mDrag.mSerial;
        if (full)
        {
            mFullNow = false;
            mFullUnit = u;
        }
        else if (!mLayoutIsFull || (mFullUnit > 0 && (u / mFullUnit > 1.6 || mFullUnit / u > 1.6)))
        {
            // Straight lines (or routes made for a very different zoom, whose tags were another size) are shown now; the real routes are built once nothing changes for a moment
            mFullTimer.start();
        }
    }
    return mLayout;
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
    // Far out in "show all" the switch links are a cluster nobody can read: only the exits (which connect the cameras) and the warnings are drawn; the switch links are back from a quarter of the size
    const bool farOut = mMode == Mode::All && scale < 0.25;
    const Layout& layout = LayoutFor(u, labels, farOut);

    // Lines first, the labels and the tags over them
    std::set<const MapObjectBase*> ends;
    for (const DrawnLink& l : layout.mLinks)
    {
        const QRectF bounds = QRectF(l.mLine.front(), l.mLine.back()).normalized().adjusted(-80 * u, -80 * u, 80 * u, 80 * u);
        QRectF lineBounds = bounds;
        for (const QPointF& pt : l.mLine)
        {
            lineBounds = lineBounds.united(QRectF(pt, QSizeF(1, 1)));
        }
        if (!exposed.intersects(lineBounds))
        {
            continue;
        }
        DrawLine(painter, l.mLine, l.mColour, l.mDashed, u);
        if (l.mIsSwitch && mHoverKind != HoverKind::eNone && l.mKey.SameLink(mHoverKey))
        {
            // the link a press would take hold of: drawn again wider and lighter
            QPen hover(l.mColour.lighter(150), 5.0);
            hover.setCosmetic(true);
            painter->setPen(hover);
            painter->setBrush(Qt::NoBrush);
            painter->drawPolyline(QPolygonF(QVector<QPointF>(l.mLine.begin(), l.mLine.end())));
        }
        if (l.mIsSwitch)
        {
            ends.insert(l.mFrom);
            ends.insert(l.mTo);
        }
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
    // The bend points of a manual route of a selected or dragged link are handles
    for (const DrawnLink& l : layout.mLinks)
    {
        if (!l.mManualRoute || !exposed.intersects(QRectF(l.mLine.front(), l.mLine.back()).normalized().adjusted(-200 * u, -200 * u, 200 * u, 200 * u)))
        {
            continue;
        }
        QPen pen(l.mColour.darker(150), 1.5);
        pen.setCosmetic(true);
        painter->setPen(pen);
        painter->setBrush(l.mColour);
        for (size_t i = 1; i + 1 < l.mLine.size(); ++i)
        {
            const bool hot = mHoverKind == HoverKind::eHandle && l.mKey.SameLink(mHoverKey) && static_cast<int>(i) == mHoverPoint;
            painter->drawEllipse(l.mLine[i], (hot ? 7 : 5) * u, (hot ? 7 : 5) * u);
        }
    }
    for (const DrawnLink& l : layout.mLinks)
    {
        if (!l.mLabelBox.isEmpty() && exposed.intersects(l.mLabelBox))
        {
            DrawTextBox(painter, l.mLabelBox, l.mLabel, l.mColour, u);
        }
    }
    for (const TagBox& tag : layout.mTags)
    {
        if (exposed.intersects(tag.mBox))
        {
            DrawTextBox(painter, tag.mBox, tag.mText, kGlobalColour, u);
        }
    }

    // Exits: a badge for another path
    mDrawnExits = VisibleExits();
    const std::string thisLevel = mTab.GetModel().LevelName();
    for (VisibleExit& e : mDrawnExits)
    {
        const bool broken = e.mResolved.mResult == ResolvedTarget::Result::NoPath || e.mResolved.mResult == ResolvedTarget::Result::NoCamera || e.mResolved.mResult == ResolvedTarget::Result::NoObject;
        const QColor colour = broken ? kBrokenColour : kExitColour;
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

bool LinkOverlay::LinkAt(const QPointF& scenePos, LinkRouteStore::Entry& key, bool* onLabel)
{
    if (mMode == Mode::Off || mLayoutUnit <= 0)
    {
        return false;
    }
    const Layout& layout = mLayout;
    // A label first (it is over its line)
    for (const DrawnLink& l : layout.mLinks)
    {
        if (l.mIsSwitch && !l.mLabelBox.isEmpty() && l.mLabelBox.contains(scenePos))
        {
            key = l.mKey;
            key.mFromAt = QPointF(l.mFrom->XPos(), l.mFrom->YPos());
            key.mToAt = QPointF(l.mTo->XPos(), l.mTo->YPos());
            if (onLabel)
            {
                *onLabel = true;
            }
            return true;
        }
    }
    // A line, not over an object (a click on an object is the object's)
    for (const QRectF& box : layout.mObjectBoxes)
    {
        if (box.contains(scenePos))
        {
            return false;
        }
    }
    const DrawnLink* best = nullptr;
    qreal bestDistance = kLineTolerancePx * mLayoutUnit;
    for (const DrawnLink& l : layout.mLinks)
    {
        if (!l.mIsSwitch)
        {
            continue;
        }
        qreal distance = 0;
        LinkRoute::NearestT(l.mLine, scenePos, &distance);
        if (distance < bestDistance)
        {
            bestDistance = distance;
            best = &l;
        }
    }
    if (!best)
    {
        return false;
    }
    key = best->mKey;
    key.mFromAt = QPointF(best->mFrom->XPos(), best->mFrom->YPos());
    key.mToAt = QPointF(best->mTo->XPos(), best->mTo->YPos());
    if (onLabel)
    {
        *onLabel = false;
    }
    return true;
}

void LinkOverlay::CommitRoute(const LinkRouteStore::Entry& entry, const QString& text)
{
    // One undo step: the editor block of the path changes inside a model edit
    const std::string label = text.toStdString();
    PendingEdit pending = mTab.BeginEdit(label);
    mTab.GetModel().EditProperties([&](PathProperties& p)
        {
            std::vector<LinkRouteStore::Entry> entries = LinkRouteStore::Read(p.mEditorData);
            std::vector<LinkRouteStore::Entry> kept;
            for (const LinkRouteStore::Entry& e : entries)
            {
                // Stale entries go (an end was moved, deleted or made again), and the old entry of this link
                bool live = false;
                std::pair<bool, bool> found{false, false};
                for (const auto& camera : mTab.GetModel().GetCameras())
                {
                    for (const auto& o : camera->mMapObjects)
                    {
                        const std::string id = o->mBaseTlv->mId.ToString();
                        if (id == e.mFromId && QPointF(o->XPos(), o->YPos()) == e.mFromAt)
                        {
                            found.first = true;
                        }
                        if (id == e.mToId && QPointF(o->XPos(), o->YPos()) == e.mToAt)
                        {
                            found.second = true;
                        }
                    }
                }
                live = found.first && found.second;
                if (live && !e.SameLink(entry))
                {
                    kept.push_back(e);
                }
            }
            if (!entry.mPoints.empty() || entry.mLabel)
            {
                kept.push_back(entry);
            }
            p.mEditorData = LinkRouteStore::Write(p.mEditorData, kept);
        });
    mTab.CommitEdit(pending, mTab.GetSelection().Handles(), label);
}

bool LinkOverlay::HasManualRoute(const LinkRouteStore::Entry& key) const
{
    for (const LinkRouteStore::Entry& e : mRoutes)
    {
        if (e.SameLink(key) && e.mFromAt == key.mFromAt && e.mToAt == key.mToAt)
        {
            return true;
        }
    }
    return false;
}

void LinkOverlay::ResetRoute(const LinkRouteStore::Entry& key)
{
    LinkRouteStore::Entry gone = key;
    gone.mPoints.clear();
    gone.mLabel.reset();
    CommitRoute(gone, QObject::tr("Reset link route"));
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
    // A link line or label of a switch link: dragged to a route of its own (the label along its line)
    LinkRouteStore::Entry key;
    bool onLabel = false;
    if (!mConnectFrom && LinkAt(scenePos, key, &onLabel))
    {
        const DrawnLink* link = nullptr;
        for (const DrawnLink& l : mLayout.mLinks)
        {
            if (l.mIsSwitch && l.mKey.SameLink(key))
            {
                link = &l;
                break;
            }
        }
        if (!link)
        {
            return false;
        }
        // The saved entry of the link if it applies, else a new one that keeps the line as it is drawn now (its bends become the manual ones)
        LinkRouteStore::Entry entry = key;
        bool saved = false;
        for (const LinkRouteStore::Entry& e : mRoutes)
        {
            if (e.SameLink(key) && e.mFromAt == key.mFromAt && e.mToAt == key.mToAt)
            {
                entry = e;
                saved = true;
            }
        }
        (void)saved;
        mDrag = Drag();
        mDrag.mActive = true;
        mDrag.mLabel = onLabel;
        mDrag.mStart = scenePos;
        if (!onLabel)
        {
            if (entry.mPoints.empty())
            {
                for (size_t i = 1; i + 1 < link->mLine.size(); ++i)
                {
                    entry.mPoints.push_back(link->mLine[i]);
                }
            }
            // The bend point under the mouse, or a new one in the segment it is on
            int point = -1;
            const qreal grab = kHandleTolerancePx * mLayoutUnit;
            for (size_t i = 0; i < entry.mPoints.size(); ++i)
            {
                if (std::hypot(entry.mPoints[i].x() - scenePos.x(), entry.mPoints[i].y() - scenePos.y()) <= grab)
                {
                    point = static_cast<int>(i);
                    break;
                }
            }
            if (point < 0)
            {
                const LinkRoute::Polyline line = LinkRoute::Through(RectOf(link->mFrom), RectOf(link->mTo), entry.mPoints);
                size_t segment = 0;
                qreal bestDistance = 1e18;
                for (size_t i = 1; i < line.size(); ++i)
                {
                    qreal distance = 0;
                    LinkRoute::NearestT(LinkRoute::Polyline{line[i - 1], line[i]}, scenePos, &distance);
                    if (distance < bestDistance)
                    {
                        bestDistance = distance;
                        segment = i - 1;
                    }
                }
                entry.mPoints.insert(entry.mPoints.begin() + static_cast<std::ptrdiff_t>(segment), scenePos);
                point = static_cast<int>(segment);
            }
            mDrag.mPoint = point;
        }
        mDrag.mEntry = entry;
        ++mDrag.mSerial;
        update();
        return true;
    }
    // A miss close to a shown link line (not over an object) is swallowed: it neither drags nor drops the selection, so a slightly missed line does not make the links disappear
    if (!mConnectFrom && mMode != Mode::Off && mLayoutUnit > 0)
    {
        bool overObject = false;
        for (const QRectF& box : mLayout.mObjectBoxes)
        {
            overObject = overObject || box.contains(scenePos);
        }
        if (!overObject)
        {
            for (const DrawnLink& l : mLayout.mLinks)
            {
                qreal distance = 1e18;
                if (l.mIsSwitch && l.mLine.size() >= 2)
                {
                    LinkRoute::NearestT(l.mLine, scenePos, &distance);
                }
                if (distance < kMissShieldPx * mLayoutUnit)
                {
                    return true;
                }
            }
        }
    }
    return false;
}

bool LinkOverlay::NearHandle(const QPointF& scenePos, const DrawnLink& link, int* point) const
{
    if (!link.mManualRoute)
    {
        return false;
    }
    for (size_t i = 1; i + 1 < link.mLine.size(); ++i)
    {
        if (std::hypot(link.mLine[i].x() - scenePos.x(), link.mLine[i].y() - scenePos.y()) <= kHandleTolerancePx * mLayoutUnit)
        {
            *point = static_cast<int>(i);
            return true;
        }
    }
    return false;
}

LinkOverlay::HoverKind LinkOverlay::HoverAt(const QPointF& scenePos)
{
    HoverKind kind = HoverKind::eNone;
    LinkRouteStore::Entry key;
    int point = -1;
    if (!mDrag.mActive && !mConnectFrom && mMode != Mode::Off && mLayoutUnit > 0)
    {
        bool onLabel = false;
        if (LinkAt(scenePos, key, &onLabel))
        {
            kind = onLabel ? HoverKind::eLabel : HoverKind::eLine;
            if (!onLabel)
            {
                for (const DrawnLink& l : mLayout.mLinks)
                {
                    if (l.mIsSwitch && l.mKey.SameLink(key) && NearHandle(scenePos, l, &point))
                    {
                        kind = HoverKind::eHandle;
                    }
                }
            }
        }
    }
    if (kind != mHoverKind || point != mHoverPoint || !(key.SameLink(mHoverKey)))
    {
        mHoverKind = kind;
        mHoverPoint = point;
        mHoverKey = key;
        update();
    }
    const auto views = scene() ? scene()->views() : QList<QGraphicsView*>();
    if (!views.isEmpty())
    {
        if (kind != HoverKind::eNone)
        {
            views.first()->viewport()->setCursor(kind == HoverKind::eHandle ? Qt::SizeAllCursor : kind == HoverKind::eLabel ? Qt::OpenHandCursor : Qt::PointingHandCursor);
            mCursorSet = true;
        }
        else if (mCursorSet)
        {
            views.first()->viewport()->unsetCursor();
            mCursorSet = false;
        }
    }
    return kind;
}

void LinkOverlay::OnMove(const QPointF& scenePos)
{
    if (mDrag.mActive)
    {
        const QPointF at(std::round(scenePos.x()), std::round(scenePos.y()));
        if (!mDrag.mMoved && std::hypot(scenePos.x() - mDrag.mStart.x(), scenePos.y() - mDrag.mStart.y()) < 3.0 * mLayoutUnit)
        {
            return;
        }
        mDrag.mMoved = true;
        if (mDrag.mLabel)
        {
            // along the line as it is drawn
            for (const DrawnLink& l : mLayout.mLinks)
            {
                if (l.mIsSwitch && l.mKey.SameLink(mDrag.mEntry))
                {
                    qreal distance = 0;
                    mDrag.mEntry.mLabel = LinkRoute::NearestT(l.mLine, scenePos, &distance);
                    break;
                }
            }
        }
        else if (mDrag.mPoint >= 0 && mDrag.mPoint < static_cast<int>(mDrag.mEntry.mPoints.size()))
        {
            mDrag.mEntry.mPoints[static_cast<size_t>(mDrag.mPoint)] = at;
        }
        ++mDrag.mSerial;
        update();
        return;
    }
    mConnectPos = scenePos;
    update();
}

bool LinkOverlay::OnRelease(const QPointF& scenePos)
{
    if (mDrag.mActive)
    {
        OnMove(scenePos);
        const bool moved = mDrag.mMoved;
        const LinkRouteStore::Entry entry = mDrag.mEntry;
        const bool label = mDrag.mLabel;
        mDrag = Drag();
        ++mDrag.mSerial;
        mLayoutValid = false;
        if (moved)
        {
            CommitRoute(entry, label ? QObject::tr("Move link label") : QObject::tr("Move link route"));
        }
        update();
        return true;
    }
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
