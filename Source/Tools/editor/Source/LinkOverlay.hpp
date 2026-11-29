#pragma once

#include "Model.hpp"
#include "SwitchGraph.hpp"
#include "LinkTargets.hpp"
#include <QGraphicsItem>
#include <QFileSystemWatcher>
#include <QObject>
#include <QTimer>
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
    void OnMove(const QPointF& scenePos);
    bool OnRelease(const QPointF& scenePos);
    // The object whose link handle is at a scene point (a selected object that sets a switch), or nullptr
    MapObjectBase* HandleObjectAt(const QPointF& scenePos);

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
    EditorTab& mTab;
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
