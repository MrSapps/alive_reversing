#pragma once

#include "Model.hpp"
#include "SwitchGraph.hpp"
#include "LinkTargets.hpp"
#include "LinkRoute.hpp"
#include "LinkRouteStore.hpp"
#include <QGraphicsItem>
#include <QFileSystemWatcher>
#include <QObject>
#include <QTimer>
#include <map>
#include <memory>
#include <vector>

class EditorTab;

// Links drawn on the path view itself: arrows from the writers of a switch to its readers (green), and from a door, well or teleporter to where it leads (violet), with a badge naming the destination
// when it is another path. A pure view of the model: it reads the SwitchGraph and the exits worked out from the objects, follows the model through the observer and the tab's selection, and changes
// nothing. By default it draws the links of the selected objects; "show all" draws the whole path's.
class LinkOverlay final : public QObject, public QGraphicsItem
{
    Q_OBJECT
    Q_INTERFACES(QGraphicsItem)
public:
    enum class Mode
    {
        Off,
        Selection,
        All,
    };

    LinkOverlay(EditorTab& tab, TargetResolver::FindFile findFile);
    ~LinkOverlay() override;

    void SetMode(Mode mode);
    Mode GetMode() const
    {
        return mMode;
    }

    // The switches of the path (rebuilt if the model changed since)
    const SwitchGraph& Graph();
    // How long the last rebuild of the switch graph took, in microseconds (for measuring on big paths)
    // Paths still to be loaded to check the exits of "show all" (done one a turn of the event loop)
    int PendingExits() const;
    qint64 LastBuildMicros() const
    {
        return mLastBuildMicros;
    }

    // What is drawn now: the switch links (of the selected objects, or all), and the exits
    std::vector<SwitchGraph::Link> VisibleSwitchLinks();
    struct VisibleExit final
    {
        MapObjectBase* mObject = nullptr;
        ExitTarget mTarget;
        ResolvedTarget mResolved;
        QRectF mBadge; // where the badge is drawn (scene units), empty if the exit has none (an arrow to an object of this path instead)
    };
    std::vector<VisibleExit> VisibleExits();
    // The objects (of the selected ones, or all) that have a problem the overlay shows a marker for (switch problems, broken exits), with the text
    struct Marker final
    {
        MapObjectBase* mObject = nullptr;
        std::string mText;
    };
    std::vector<Marker> Markers();
    // The global switches of the focused objects (a name cannot be drawn as a link across the path): one tag per field, "sets beat_a" or "reads beat_a"
    struct GlobalTag final
    {
        MapObjectBase* mObject = nullptr;
        std::string mText;
        std::string mName;
        SwitchRole mRole = SwitchRole::Reads;
    };
    std::vector<GlobalTag> GlobalTags();

    // Connecting by a switch: a drag from the link handle (drawn at the right of a selected writer) to a reader, or "Connect to..." from the context menu and a click on the reader. Each ends in
    // EditorTab::ConnectSwitch (one undo step).
    bool IsConnecting() const
    {
        return mConnectFrom != nullptr;
    }
    // Starts connecting from a writer's field (empty label: the only one); false (with a message) if it cannot
    bool BeginConnect(MapObjectBase* writer, const std::string& writerLabel, bool armed);
    void CancelConnect();
    bool OnPress(const QPointF& scenePos);
    // What a press at a scene point would do, for the cursor and the highlight: nothing, move a bend point, add a bend on a line, or move a label. Sets the view's cursor
    enum class HoverKind { eNone, eHandle, eLine, eLabel };
    HoverKind HoverAt(const QPointF& scenePos);
    // How near (screen pixels) a press must be to a link line to count as on it, to a bend handle, and the wider band in which a miss does not drop the selection
    static constexpr qreal kLineTolerancePx = 10.0;
    static constexpr qreal kHandleTolerancePx = 12.0;
    static constexpr qreal kMissShieldPx = 18.0;
    void OnMove(const QPointF& scenePos);
    bool OnRelease(const QPointF& scenePos);
    // The object whose link handle is at a scene point (a selected object that sets a switch), or nullptr
    MapObjectBase* HandleObjectAt(const QPointF& scenePos);

    // Dragging a link line to a manual route, and a link's label along its line (the mouse is the overlay's from a press on a link line or label of a switch link until the release; one
    // undo step per drag). Reset puts the link back to the automatic route.
    bool IsRouting() const
    {
        return mDrag.mActive;
    }
    // The key of the switch link whose line or label is at a scene point (empty ids if none)
    bool LinkAt(const QPointF& scenePos, LinkRouteStore::Entry& key, bool* onLabel = nullptr);
    void ResetRoute(const LinkRouteStore::Entry& key);
    // Whether the link has a manual route or label that applies (its two objects are where they were when it was made)
    bool HasManualRoute(const LinkRouteStore::Entry& key) const;

    // What is drawn, worked out for the current zoom: the lines (routed around the objects' boxes), their labels (placed so no line crosses a label) and the tags. Tests and the screenshots read it.
    struct DrawnLink final
    {
        bool mIsSwitch = false;
        LinkRouteStore::Entry mKey;
        MapObjectBase* mFrom = nullptr;
        MapObjectBase* mTo = nullptr;
        LinkRoute::Polyline mLine;
        QColor mColour;
        bool mDashed = false;
        QString mLabel;
        QRectF mLabelBox; // empty: the label was left out (no free place)
        double mLabelT = 0.5;
        bool mManualRoute = false;
        bool mManualLabel = false;
    };
    struct TagBox final
    {
        QRectF mBox;
        QString mText;
    };
    struct Layout final
    {
        std::vector<DrawnLink> mLinks;
        std::vector<TagBox> mTags;
        std::vector<QRectF> mObjectBoxes;
    };
    // The layout at a zoom (scene units per screen pixel `u`); `labels` false leaves the labels out (far out in show all)
    const Layout& LayoutFor(qreal u, bool labels, bool farOut);
    // Microseconds the last layout took (for measuring)
    // True when the routes are the full ones (not the straight lines shown while the model is changing)
    bool LayoutIsFull() const
    {
        return mLayoutIsFull;
    }
    // Builds the layout now with the full routes (for tests and measuring)
    void BuildFullLayoutNow()
    {
        mFullNow = true;
        mLayoutValid = false;
    }
    // Microseconds of a full build (the routes), of a build at another zoom with the routes kept (a zoom step) and of the first build after a model change (straight lines: an object drag step)
    struct Timing final
    {
        qint64 mFull = 0;
        qint64 mZoomStep = 0;
        qint64 mModelChangeStep = 0;
    };
    Timing MeasureLayouts(qreal u);
    bool LayoutIsFinal() const { return mLayoutIsFull; }
    const Layout& GetLayout() const { return mLayout; }
    qint64 LastLayoutMicros() const
    {
        return mLastLayoutMicros;
    }

    // A double click at a scene point: on a badge, or the end of an exit arrow, it follows the exit (EditorTab::GoToTarget). True if it did.
    bool FollowAt(const QPointF& scenePos);

    // The tab changed what is selected, or the options changed: draw again
    void Invalidate();
    // Something the resolver loaded may have changed (a path file saved)
    TargetResolver& Resolver()
    {
        return mResolver;
    }

    QRectF boundingRect() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;

signals:
    void GraphChanged();

private:
    class Observer;
    std::vector<MapObjectBase*> Focus();
    void MarkDirty();
    void LoadNextWanted();
    void UpdateWatches();
    QRectF RectOf(const MapObjectBase* object) const;
    QRectF CameraRect(int cellX, int cellY) const;
    std::vector<VisibleExit> ExitsOf(const std::vector<MapObjectBase*>& objects, bool resolveOtherPaths);

    QRectF HandleRect(const MapObjectBase* object) const;
    void FinishConnect(const QPointF& scenePos);
    QRectF DrawnBoxOf(const MapObjectBase* object) const;
    bool mComputeMissing = false;
    LinkRouteStore::Entry mHoverKey;
    HoverKind mHoverKind = HoverKind::eNone;
    int mHoverPoint = -1;
    bool mCursorSet = false;
    bool NearHandle(const QPointF& scenePos, const DrawnLink& link, int* point) const;
    void BuildLayout(qreal u, bool labels, bool farOut, bool full);
    void CommitRoute(const LinkRouteStore::Entry& entry, const QString& text);
    EditorTab& mTab;
    // The link route being dragged
    struct Drag final
    {
        bool mActive = false;
        bool mLabel = false; // the label is dragged, not the line
        LinkRouteStore::Entry mEntry;
        int mPoint = -1; // the bend point being moved
        QPointF mStart;
        bool mMoved = false;
        int mSerial = 0;
    };
    Drag mDrag;
    Layout mLayout;
    bool mLayoutValid = false;
    bool mLayoutIsFull = false;
    qreal mLayoutUnit = 0;
    bool mLayoutLabels = true;
    bool mLayoutFarOut = false;
    quint64 mLayoutCounter = 0;
    int mLayoutDragSerial = -1;
    qint64 mLastLayoutMicros = 0;
    // The automatic routes of the last full build, by link: a zoom or a selection change reuses them (only the labels and tags, which are screen-sized, are placed again); a model change
    // drops them, shows straight lines at once and builds the routes again once the changes have stopped (a drag is not slowed by the routing)
    std::map<std::string, LinkRoute::Polyline> mRouteCache;
    QTimer mFullTimer;
    bool mFullNow = false;
    qreal mFullUnit = 0;
    std::string mRoutesText;
    std::vector<LinkRouteStore::Entry> mRoutes;
    MapObjectBase* mConnectFrom = nullptr;
    std::string mConnectField;
    bool mConnectArmed = false; // "Connect to...": waits for a click
    bool mConnectDragging = false;
    QPointF mConnectPos;
    TargetResolver mResolver;
    std::unique_ptr<Observer> mObserver;
    Mode mMode = Mode::Selection;
    SwitchGraph mGraph;
    bool mGraphValid = false;
    qint64 mLastBuildMicros = 0;
    qreal mUnit = 1.0; // scene units per screen pixel as of the last paint: the annotations are a fixed size on the screen
    QTimer mPrefetch;
    QFileSystemWatcher mWatcher;
    std::vector<VisibleExit> mDrawnExits; // for hit testing, from the last paint
};
