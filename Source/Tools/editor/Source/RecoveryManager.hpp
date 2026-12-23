#pragma once

#include <utility>
#include <vector>
#include <QString>
#include "RecoveryStore.hpp"

// The editor-wide autosave state, owned by EditorMainWindow and shared with every tab (a tab can
// outlive the window's own members, like it does for the ImageStore): where the recovery copies go
// and whether and how soon they are written.
struct RecoveryManager final
{
    explicit RecoveryManager(const QString& rootDirectory)
        : mStore(rootDirectory)
    {
    }

    RecoveryStore mStore;
    bool mEnabled = true;
    int mDelayMs = 5000;
};

// What a tab is told when it is opened from a recovery copy instead of from a path file.
struct TabRecovery final
{
    // The recovery document the tab adopts; empty for a document that was not recovered.
    QString mDocumentId;
    // The tab starts out modified: what it shows is not what is in the path file.
    bool mStartsModified = false;
    // Where the camera images are, when that is neither beside the path file nor the document's
    // own images directory.
    QString mImageDirectory;
    // Cameras whose layers were edited since the last save.
    std::vector<std::pair<int, int>> mLayerCells;
};
