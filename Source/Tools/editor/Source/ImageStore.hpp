#pragma once

#include <QObject>
#include <QPixmap>
#include <QString>
#include <cstdint>
#include <functional>
#include <memory>
#include <set>

class ImageRecord;
class ImageStoreState;

// Tells the views that a picture they asked for (ImageRef::TryPixmap) is decoded now
class ImageStoreNotifier final : public QObject
{
    Q_OBJECT
public:
    explicit ImageStoreNotifier(std::weak_ptr<ImageStoreState> state);
    // A picture was asked for: decode the asked for ones one at a time between events
    void Wake();
signals:
    void Decoded();
private:
    void DecodeSome();
    std::weak_ptr<ImageStoreState> mState;
    bool mScheduled = false;
};

// A camera image. Cheap to copy; a copy is another handle to the same image. The pixels are not
// held here but by the ImageStore, which may have moved them to disk: Pixmap() brings them back.
// A null ref is "no image". Two refs are equal when they are the same image.
class ImageRef final
{
public:
    ImageRef() = default;

    bool IsNull() const
    {
        return !mRecord;
    }

    // The pixels, loaded back from disk if the store had spilled them (or decoded now if they never were: a blocking call; painting uses TryPixmap).
    QPixmap Pixmap() const;
    // The pixels if they are decoded; else a null pixmap, and the picture is asked for: the store decodes it in an idle step of the event loop and tells ImageStore::Notifier() (so a view
    // paints a placeholder and draws again). `ready` says which.
    QPixmap TryPixmap(bool* ready = nullptr) const;
    // Writes a picture that came from a file to the backing file now, if it was not yet. Call before the file is overwritten (an edit saves the new picture over it): undo gets the old one back.
    void BackUp() const;

    // Size of the pixels in memory, and whether they are there right now.
    qint64 Bytes() const;
    bool InMemory() const;
    // Tells two images apart (for logging and tests); 0 for no image.
    std::uintptr_t Identity() const
    {
        return reinterpret_cast<std::uintptr_t>(mRecord.get());
    }

    bool operator==(const ImageRef& rhs) const
    {
        return mRecord == rhs.mRecord;
    }
    bool operator!=(const ImageRef& rhs) const
    {
        return mRecord != rhs.mRecord;
    }

private:
    friend class ImageStore;
    explicit ImageRef(std::shared_ptr<ImageRecord> record)
        : mRecord(std::move(record))
    {
    }

    std::shared_ptr<ImageRecord> mRecord;
};

// Implemented by whatever shows images (a tab's model): which images it shows right now.
class IShownImages
{
public:
    virtual ~IShownImages() = default;
    virtual void ForEachShownImage(const std::function<void(const ImageRef&)>& fn) const = 0;
};

// The one place that knows where camera images are. There is one store for the whole editor, shared
// by every tab.
//
// Two budgets, both across all tabs:
//  * the DECODED budget (a setting of the editor, 256 MiB by default): the pixels of every picture the editor holds, shown or not. A picture is decoded when something asks for its pixels (a
//    view that paints it: lazily, between events), the least recently used are dropped when the total is over, and decoded again on demand. A picture loaded from a file (CreateFromFile) is
//    dropped for free: it comes back from its file. A picture made in the editor (Create: an edited camera picture, not saved yet) is first written to a PNG in the tab's subdirectory of the store's
//    directory, so an eviction never loses it. Identical files are one picture (shared by file). SetCurrentTab drops what the other tabs hold.
//  * the HISTORY budget (32 MiB): of the pictures that only an undo history refers to (replaced pictures, pictures of deleted cameras), the least recently used are written to the backing
//    PNG and dropped, as before. A loaded picture that an edit replaces is written to the backing file at that moment (the file it came from may be overwritten by the next save).
class ImageStore final
{
public:
    // directory is where the spilled files go (it must exist; the caller removes it, the store
    // removes what it put in it).
    ImageStore(const QString& directory, qint64 historyBudgetBytes, qint64 decodedBudgetBytes = Q_INT64_C(1) << 60);
    ~ImageStore();
    ImageStore(const ImageStore&) = delete;
    ImageStore& operator=(const ImageStore&) = delete;

    // A tab: what it shows counts as in use. Returns the id to pass to Create.
    int RegisterTab(const IShownImages* pShown);
    // Forgets the tab and removes its subdirectory. Images of the tab that are still referenced
    // keep their pixels if they had them.
    void UnregisterTab(int tabId);

    // Makes an image of the pixels (a null ref for a null pixmap).
    ImageRef Create(int tabId, const QPixmap& pixmap);
    // A picture of a file, not decoded yet (only its size is read); the same file is the same picture however many cameras and tabs use it. A null ref if it cannot be read.
    ImageRef CreateFromFile(int tabId, const QString& fileName);
    // The tab that is on screen: what the other tabs' pictures hold in memory is dropped (they come back when the tab is current and paints)
    void SetCurrentTab(int tabId);
    // The files of the pictures moved from `from` to `to` (a recovered path's pictures when it is first saved)
    void RebasePaths(const QString& from, const QString& to);

    qint64 DecodedBudget() const;
    void SetDecodedBudget(qint64 bytes);
    // How many pictures the store knows, and how many are decoded
    int RecordCount() const;
    // Paints that showed a placeholder, and pictures decoded at once inside a paint (see ImageRef::TryPixmap), for measurements
    // How long (ms) after a miss pictures are decoded inside the paint; 0: always a placeholder first (a test)
    void SetSyncDecodeWindowMs(int ms);
    int PlaceholderCount() const;
    int SyncDecodeCount() const;
    int DecodedCount() const;
    ImageStoreNotifier* Notifier() const
    {
        return mNotifier.get();
    }

    // Spills until the history-only images are within the budget. Call after something that can
    // add one (an edit was pushed).
    void Enforce();

    // The history-only images in memory, all images in memory, how many were spilled to disk.
    qint64 HistoryOnlyBytes() const;
    qint64 MemoryBytes() const;
    int SpilledCount() const;

    qint64 Budget() const;
    void SetBudget(qint64 bytes);

    // Where a tab's spilled files go.
    QString TabDirectory(int tabId) const;

private:
    static std::set<const ImageRecord*> ShownRecords(const ImageStoreState& state);

    std::shared_ptr<ImageStoreState> mState;
    std::unique_ptr<ImageStoreNotifier> mNotifier;
};
