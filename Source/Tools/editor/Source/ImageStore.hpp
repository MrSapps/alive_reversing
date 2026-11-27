#pragma once

#include <QPixmap>
#include <QString>
#include <cstdint>
#include <functional>
#include <memory>
#include <set>

class ImageRecord;
class ImageStoreState;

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

    // The pixels, loaded back from disk if the store had spilled them.
    QPixmap Pixmap() const;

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
// Images a model shows always stay in memory and do not count against the budget. Images that only
// an undo history refers to (replaced images, images of deleted cameras) do: over the budget, the
// least recently used of them, across all tabs, are written to a PNG in the tab's own subdirectory
// of the store's directory and their pixels are dropped. Pixmap() loads one back when an undo or
// redo makes it current again.
class ImageStore final
{
public:
    // directory is where the spilled files go (it must exist; the caller removes it, the store
    // removes what it put in it).
    ImageStore(const QString& directory, qint64 historyBudgetBytes);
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
};
