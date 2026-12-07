#pragma once

#include <QDockWidget>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <memory>
#include <string>
#include <vector>

class EditorTab;
class MapObjectBase;
class Model;
class QListWidget;
class QLabel;

// What the engine looks for at the end of an exit: the arrival object (a door with an id, a well, a teleporter, a bird portal exit) in one camera of one path
struct ArrivalQuery final
{
    std::string mLevel;
    int mPath = 0;
    int mCamera = 0;
    std::string mKind;    // "door", "teleporter", "well", "bird_portal_exit"
    int mId = 0;          // the id the exit asks for (ignored for the portal exit)
    std::string mDescribe;
};

struct LeadSource final
{
    QString mFile;
    std::string mLevel;
    int mPath = 0;
    bool mFromMod = false;
    std::string mTlv;
    int mX = 0;
    int mY = 0;
    std::string mLabel;     // "enabled"/"disabled" for a well
    std::string mDescribe;  // "Door at (330,200) in feeco_depot p3 -> p4 c5 door 3"
};

// The question "what leads here?" for the selected arrival object, and the scan of the path files of the open mod, the folder the path is in and the game's data that answers it: one file a turn of the
// event loop (no nested loop), so the editor stays alive on the ~170 paths of a game (about 5 to 20 ms each).
class LeadsHereScanner final : public QObject
{
    Q_OBJECT
public:
    // The query for an object of `model` (an arrival object): empty kind if the object cannot be arrived at
    static ArrivalQuery QueryFor(MapObjectBase& object, const Model& model);
    // The path files to look in: levels/<level>/<path>/path.json of each root (the first root with a path wins)
    struct File final
    {
        QString mPath;
        std::string mLevel;
        int mPathId = 0;
        bool mFromMod = false;
    };
    static std::vector<File> FilesIn(const QStringList& levelRoots, const QString& modLevelsRoot);

    LeadsHereScanner(ArrivalQuery query, std::vector<File> files, QObject* parent = nullptr);
    void Start();
    bool IsDone() const
    {
        return mNext >= mFiles.size();
    }
    int Scanned() const
    {
        return static_cast<int>(mNext);
    }
    int Total() const
    {
        return static_cast<int>(mFiles.size());
    }
    const std::vector<LeadSource>& Results() const
    {
        return mResults;
    }
    const ArrivalQuery& Query() const
    {
        return mQuery;
    }

signals:
    void Progress();

private:
    void Step();
    ArrivalQuery mQuery;
    std::vector<File> mFiles;
    size_t mNext = 0;
    std::vector<LeadSource> mResults;
    QTimer mTimer;
};

// The dock of a tab that lists the results; a double click follows one (the window opens that path and selects the object)
class LeadsHerePanel final : public QDockWidget
{
    Q_OBJECT
public:
    explicit LeadsHerePanel(EditorTab* tab);
    // Starts a scan for the arrival object (shows the dock); false (with a message) if the object cannot be arrived at
    bool Find(MapObjectBase* object, const QStringList& levelRoots, const QString& modLevelsRoot);
    const LeadsHereScanner* Scanner() const
    {
        return mScanner.get();
    }

signals:
    void FollowRequested(LeadSource source);

private:
    void Refresh();
    EditorTab* mTab = nullptr;
    QLabel* mStatus = nullptr;
    QListWidget* mList = nullptr;
    std::unique_ptr<LeadsHereScanner> mScanner;
};
