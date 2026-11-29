#pragma once

#include <QString>
#include <QStringList>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// What is known about one recovery copy (see RecoveryStore).
struct RecoveryInfo final
{
    // The directory name; also what identifies the document while the editor runs.
    QString mDocumentId;
    // The path file the document belongs to, empty for a path that was never saved.
    QString mOriginalPath;
    bool mNeverSaved = false;
    // What the tab was called ("New Path 0.json" for a never saved path).
    QString mName;
    QString mGame;
    // "path" (a path.json), or "level" (the values of a level_info.json: model.json holds that file's text)
    QString mKind = QStringLiteral("path");
    // When the copy was written, milliseconds since the epoch.
    qint64 mTimeMs = 0;
    // The editor that wrote it: its process id and a token that tells that process from another one
    // that got the same id later (its start time).
    qint64 mPid = 0;
    QString mStartToken;
    // Cells (x, y) of the cameras whose layers were edited since the path was saved.
    std::vector<std::pair<int, int>> mLayerCells;
};

// The recovery copies of the documents an editor has open: one subdirectory per document in the
// recovery directory, holding info.json, model.json (the path json, as a save writes it) and, for a
// path that was never saved, images/ (its camera images, which have nowhere else to live until the
// first save). A copy that is there when an editor starts means the editor that wrote it did not
// close that document cleanly.
//
// A copy belongs to the editor process whose id and start token it holds, and only the stale
// ones (no such live process) are listed for recovery, so a second running editor never offers or
// deletes the first one's.
class RecoveryStore final
{
public:
    explicit RecoveryStore(QString rootDirectory)
        : mRoot(std::move(rootDirectory))
    {
    }

    // <AppDataLocation>/recovery
    static QString DefaultRoot();

    const QString& Root() const
    {
        return mRoot;
    }

    static QString NewDocumentId();
    QString DocumentDirectory(const QString& documentId) const;
    QString ImagesDirectory(const QString& documentId) const;

    // Writes model.json and then info.json, each by writing a temporary file next to it and renaming
    // it over the old one, so the copy that was there is intact if the editor dies in the middle.
    bool WriteDocument(const RecoveryInfo& info, const std::string& modelJson) const;
    bool ReadModelJson(const QString& documentId, std::string& out) const;
    void RemoveDocument(const QString& documentId) const;

    // The copies whose editor is not running (any document with an info file whose process is gone).
    std::vector<RecoveryInfo> FindStale() const;
    // All copies, whoever they belong to.
    std::vector<RecoveryInfo> FindAll() const;

    // Writes `data` to `path` so that `path` is always either the old or the new contents.
    static bool WriteFileAtomically(const QString& path, const std::string& data);
    // The two halves of it, for a test that stops in the middle: the temporary file's name is
    // path + ".tmp", and a leftover one is ignored by everything here.
    static bool WriteTemporary(const QString& path, const std::string& data);
    static bool CommitTemporary(const QString& path);

    // This process, and whether the process an info file names is still the same running process.
    static qint64 OwnPid();
    static QString StartTokenOf(qint64 pid);
    static bool IsLive(qint64 pid, const QString& startToken);

private:
    bool ReadInfo(const QString& documentId, RecoveryInfo& out) const;

    QString mRoot;
};
