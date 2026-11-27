#include "ImageStore.hpp"
#include <QDir>
#include <QFile>
#include <algorithm>
#include <map>
#include <set>

// Everything the records and the store share; records keep a weak pointer so one can outlive the
// store (an undo history destroyed after the editor's store).
class ImageStoreState final
{
public:
    QString mDirectory;
    qint64 mBudget = 0;
    quint64 mClock = 0;
    int mNextRecordId = 1;
    int mNextTabId = 1;
    std::set<ImageRecord*> mRecords;
    std::map<int, const IShownImages*> mTabs;

    QString TabDirectory(int tabId) const
    {
        return mDirectory + "/tab" + QString::number(tabId);
    }
};

class ImageRecord final
{
public:
    ImageRecord(const std::shared_ptr<ImageStoreState>& state, int tabId, const QPixmap& pixmap)
        : mState(state), mId(state->mNextRecordId++), mTab(tabId), mPixels(pixmap), mBytes(Measure(pixmap)), mLastUse(++state->mClock)
    {
        state->mRecords.insert(this);
    }

    ~ImageRecord()
    {
        if (auto state = mState.lock())
        {
            state->mRecords.erase(this);
        }
        if (!mSpillPath.isEmpty())
        {
            QFile::remove(mSpillPath);
        }
    }

    static qint64 Measure(const QPixmap& pixmap)
    {
        return static_cast<qint64>(pixmap.width()) * pixmap.height() * pixmap.depth() / 8;
    }

    QPixmap Pixels()
    {
        if (auto state = mState.lock())
        {
            mLastUse = ++state->mClock;
        }
        if (!mInMemory)
        {
            mPixels = QPixmap(mSpillPath);
            mInMemory = true;
        }
        return mPixels;
    }

    // Writes the pixels to the tab's directory and drops them. False if it could not be written
    // (the pixels stay).
    bool Spill(const ImageStoreState& state)
    {
        if (!mInMemory)
        {
            return true;
        }
        if (mSpillPath.isEmpty())
        {
            const QString dir = state.TabDirectory(mTab);
            QDir().mkpath(dir);
            mSpillPath = dir + "/" + QString::number(mId) + ".png";
        }
        if (!mPixels.save(mSpillPath, "PNG"))
        {
            return false;
        }
        mPixels = QPixmap();
        mInMemory = false;
        return true;
    }

    std::weak_ptr<ImageStoreState> mState;
    int mId = 0;
    int mTab = 0;
    QPixmap mPixels;
    bool mInMemory = true;
    qint64 mBytes = 0;
    quint64 mLastUse = 0;
    QString mSpillPath;
};

QPixmap ImageRef::Pixmap() const
{
    return mRecord ? mRecord->Pixels() : QPixmap();
}

qint64 ImageRef::Bytes() const
{
    return mRecord ? mRecord->mBytes : 0;
}

bool ImageRef::InMemory() const
{
    return mRecord && mRecord->mInMemory;
}

ImageStore::ImageStore(const QString& directory, qint64 historyBudgetBytes)
    : mState(std::make_shared<ImageStoreState>())
{
    mState->mDirectory = directory;
    mState->mBudget = historyBudgetBytes;
}

ImageStore::~ImageStore()
{
    // What this put in the directory goes; a record that is still alive finds nothing to remove.
    for (const auto& [tabId, pShown] : mState->mTabs)
    {
        QDir(mState->TabDirectory(tabId)).removeRecursively();
    }
    for (ImageRecord* pRecord : mState->mRecords)
    {
        if (!pRecord->mSpillPath.isEmpty())
        {
            QFile::remove(pRecord->mSpillPath);
            pRecord->mSpillPath.clear();
        }
    }
}

int ImageStore::RegisterTab(const IShownImages* pShown)
{
    const int id = mState->mNextTabId++;
    mState->mTabs[id] = pShown;
    return id;
}

void ImageStore::UnregisterTab(int tabId)
{
    mState->mTabs.erase(tabId);
    QDir(mState->TabDirectory(tabId)).removeRecursively();
}

ImageRef ImageStore::Create(int tabId, const QPixmap& pixmap)
{
    if (pixmap.isNull())
    {
        return ImageRef();
    }
    return ImageRef(std::make_shared<ImageRecord>(mState, tabId, pixmap));
}

std::set<const ImageRecord*> ImageStore::ShownRecords(const ImageStoreState& state)
{
    std::set<const ImageRecord*> shown;
    for (const auto& [tabId, pShown] : state.mTabs)
    {
        pShown->ForEachShownImage([&](const ImageRef& ref)
            {
                shown.insert(ref.mRecord.get());
            });
    }
    shown.erase(nullptr);
    return shown;
}

void ImageStore::Enforce()
{
    const auto shown = ShownRecords(*mState);

    std::vector<ImageRecord*> candidates;
    qint64 bytes = 0;
    for (ImageRecord* pRecord : mState->mRecords)
    {
        if (pRecord->mInMemory && !shown.count(pRecord))
        {
            candidates.push_back(pRecord);
            bytes += pRecord->mBytes;
        }
    }

    std::sort(candidates.begin(), candidates.end(), [](const ImageRecord* a, const ImageRecord* b)
        {
            return a->mLastUse < b->mLastUse;
        });
    for (ImageRecord* pRecord : candidates)
    {
        if (bytes <= mState->mBudget)
        {
            break;
        }
        if (pRecord->Spill(*mState))
        {
            bytes -= pRecord->mBytes;
        }
    }
}

qint64 ImageStore::HistoryOnlyBytes() const
{
    const auto shown = ShownRecords(*mState);
    qint64 bytes = 0;
    for (const ImageRecord* pRecord : mState->mRecords)
    {
        if (pRecord->mInMemory && !shown.count(pRecord))
        {
            bytes += pRecord->mBytes;
        }
    }
    return bytes;
}

qint64 ImageStore::MemoryBytes() const
{
    qint64 bytes = 0;
    for (const ImageRecord* pRecord : mState->mRecords)
    {
        if (pRecord->mInMemory)
        {
            bytes += pRecord->mBytes;
        }
    }
    return bytes;
}

int ImageStore::SpilledCount() const
{
    int count = 0;
    for (const ImageRecord* pRecord : mState->mRecords)
    {
        if (!pRecord->mInMemory)
        {
            count++;
        }
    }
    return count;
}

qint64 ImageStore::Budget() const
{
    return mState->mBudget;
}

void ImageStore::SetBudget(qint64 bytes)
{
    mState->mBudget = bytes;
}

QString ImageStore::TabDirectory(int tabId) const
{
    return mState->TabDirectory(tabId);
}
