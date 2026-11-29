#pragma once

#include "Model.hpp"
#include "SwitchGraph.hpp"
#include "LinkTargets.hpp"
#include <QGraphicsItem>
#include <QObject>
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
    QRectF RectOf(const MapObjectBase* object) const;
    QRectF CameraRect(int cellX, int cellY) const;
    std::vector<VisibleExit> ExitsOf(const std::vector<MapObjectBase*>& objects, bool resolveOtherPaths);

    EditorTab& mTab;
    TargetResolver mResolver;
    std::unique_ptr<Observer> mObserver;
    Mode mMode = Mode::Selection;
    SwitchGraph mGraph;
    bool mGraphValid = false;
    qint64 mLastBuildMicros = 0;
    std::vector<VisibleExit> mDrawnExits; // for hit testing, from the last paint
};
