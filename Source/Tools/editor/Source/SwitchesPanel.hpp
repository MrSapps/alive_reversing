#pragma once

#include <QDockWidget>
#include <QTimer>
#include <string>
#include <vector>

class EditorTab;
class LinkOverlay;
class QTreeWidget;
class QLabel;
class MapObjectBase;

// The "Switches" dock of a path: one row per switch id in use (writers, readers, a note when it has a problem), and which id is free. Clicking a row selects and frames the objects that use the id.
class SwitchesPanel final : public QDockWidget
{
    Q_OBJECT

public:
    SwitchesPanel(EditorTab* tab, LinkOverlay* overlay);

    struct Row final
    {
        std::string mId;
        std::string mWriters; // "Lever (100,200), Door (300,200)"
        std::string mReaders;
        int mWriterCount = 0;
        int mReaderCount = 0;
        std::string mNote;
    };
    // The rows as the panel shows them (for tests and automation)
    std::vector<Row> Rows() const;
    int LowestFreeId() const
    {
        return mFreeId;
    }
    // Selects and frames the objects of a row, as clicking it does
    bool ActivateId(const std::string& id);

private:
    void Rebuild();
    void ScheduleRebuild();
    std::string NameOf(const MapObjectBase* object) const;

    EditorTab* mTab = nullptr;
    LinkOverlay* mOverlay = nullptr;
    QTreeWidget* mTree = nullptr;
    QLabel* mFree = nullptr;
    QTimer mTimer;
    std::vector<Row> mRows;
    int mFreeId = -1;
};
