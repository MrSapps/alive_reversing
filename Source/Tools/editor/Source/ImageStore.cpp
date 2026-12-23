#include "ImageStore.hpp"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QTimer>
#include <chrono>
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
    qint64 mDecodedBudget = Q_INT64_C(1) << 60;
    int mCurrentTab = 0;
    // One picture per file
    std::map<QString, std::weak_ptr<ImageRecord>> mByFile;
    // Pictures a view asked for and that are not decoded yet
    std::vector<std::weak_ptr<ImageRecord>> mRequested;
    // Pictures asked for while a paint is in progress are decoded at once for a few ms (so a tab switch or a scroll to cached-out cameras does not flash placeholders); the rest wait for an idle step
    std::chrono::steady_clock::time_point mWindowStart{};
    int mSyncMs = 25;
    int mPlaceholders = 0;
    int mSyncDecodes = 0;
    // Asks the notifier to decode what was requested (set by the store)
    std::function<void()> mWake;

    qint64 DecodedBytes() const;
    // Drops the least recently used decoded pictures until the total is within the decoded budget (never `keep`)
    void EvictToDecodedBudget(const ImageRecord* keep);

    QString TabDirectory(int tabId) const
    {
        return mDirectory + "/tab" + QString::number(tabId);
    }
};

class ImageRecord final : public std::enable_shared_from_this<ImageRecord>
{
public:
    ImageRecord(const std::shared_ptr<ImageStoreState>& state, int tabId, const QPixmap& pixmap)
        : mState(state), mId(state->mNextRecordId++), mTab(tabId), mPixels(pixmap), mBytes(Measure(pixmap)), mLastUse(++state->mClock)
    {
        state->mRecords.insert(this);
    }

    // A picture of a file, not decoded: only its size is known
    ImageRecord(const std::shared_ptr<ImageStoreState>& state, int tabId, const QString& source, const QSize& size)
        : mState(state), mId(state->mNextRecordId++), mTab(tabId), mInMemory(false), mBytes(static_cast<qint64>(size.width()) * size.height() * 4), mLastUse(++state->mClock), mSource(source)
    {
        state->mRecords.insert(this);
    }

    ~ImageRecord()
    {
        if (auto state = mState.lock())
        {
            state->mRecords.erase(this);
            if (!mSource.isEmpty())
            {
                const auto it = state->mByFile.find(mSource);
                if (it != state->mByFile.end() && it->second.expired())
                {
                    state->mByFile.erase(it);
                }
            }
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

    // Decodes if needed (a spill file first, else the file the picture came from); a null pixmap if neither can be read
    QPixmap Pixels()
    {
        std::shared_ptr<ImageStoreState> state = mState.lock();
        if (state)
        {
            mLastUse = ++state->mClock;
        }
        if (!mInMemory)
        {
            QPixmap loaded;
            if (!mSpillPath.isEmpty() && QFileInfo::exists(mSpillPath))
            {
                loaded = QPixmap(mSpillPath);
            }
            else if (!mSource.isEmpty())
            {
                loaded = QPixmap::fromImage(QImageReader(mSource).read());
            }
            if (loaded.isNull())
            {
                return QPixmap();
            }
            mPixels = loaded;
            mInMemory = true;
            if (state)
            {
                state->EvictToDecodedBudget(this);
            }
        }
        return mPixels;
    }

    // Drops the pixels so that they can come back: from the spill file or the file the picture came from. A picture made in the editor is written first. False if it could not be kept.
    bool Evict(const ImageStoreState& state)
    {
        if (!mInMemory)
        {
            return true;
        }
        if (!mSpillPath.isEmpty() || !mSource.isEmpty())
        {
            mPixels = QPixmap();
            mInMemory = false;
            return true;
        }
        return Spill(state);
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
    // The file the picture was decoded from (empty: made in the editor)
    QString mSource;
};

QPixmap ImageRef::Pixmap() const
{
    return mRecord ? mRecord->Pixels() : QPixmap();
}

void ImageRef::BackUp() const
{
    if (!mRecord || mRecord->mSource.isEmpty() || !mRecord->mSpillPath.isEmpty())
    {
        return;
    }
    if (auto state = mRecord->mState.lock())
    {
        const QPixmap pixels = mRecord->Pixels();
        if (!pixels.isNull())
        {
            // (Spill writes mPixels and drops them; the picture is decoded again when asked for)
            mRecord->Spill(*state);
        }
    }
}

QPixmap ImageRef::TryPixmap(bool* ready) const
{
    if (!mRecord)
    {
        if (ready)
        {
            *ready = true;
        }
        return QPixmap();
    }
    if (mRecord->mInMemory)
    {
        if (ready)
        {
            *ready = true;
        }
        return mRecord->Pixels();
    }
    if (auto state = mRecord->mState.lock())
    {
        // A miss more than 60 ms after the last window opens a new one of 25 ms: misses inside it are decoded now
        const auto now = std::chrono::steady_clock::now();
        if (now - state->mWindowStart > std::chrono::milliseconds(60))
        {
            state->mWindowStart = now;
        }
        if (now - state->mWindowStart < std::chrono::milliseconds(state->mSyncMs))
        {
            const QPixmap pixels = mRecord->Pixels();
            if (!pixels.isNull())
            {
                ++state->mSyncDecodes;
                if (ready)
                {
                    *ready = true;
                }
                return pixels;
            }
        }
        ++state->mPlaceholders;
    }
    if (ready)
    {
        *ready = false;
    }
    if (auto state = mRecord->mState.lock())
    {
        state->mRequested.push_back(mRecord);
        if (state->mWake)
        {
            state->mWake();
        }
    }
    return QPixmap();
}

qint64 ImageRef::Bytes() const
{
    return mRecord ? mRecord->mBytes : 0;
}

bool ImageRef::InMemory() const
{
    return mRecord && mRecord->mInMemory;
}

qint64 ImageStoreState::DecodedBytes() const
{
    qint64 bytes = 0;
    for (const ImageRecord* r : mRecords)
    {
        if (r->mInMemory)
        {
            bytes += r->mBytes;
        }
    }
    return bytes;
}

void ImageStoreState::EvictToDecodedBudget(const ImageRecord* keep)
{
    qint64 bytes = DecodedBytes();
    if (bytes <= mDecodedBudget)
    {
        return;
    }
    std::vector<ImageRecord*> decoded;
    for (ImageRecord* r : mRecords)
    {
        if (r->mInMemory && r != keep)
        {
            decoded.push_back(r);
        }
    }
    std::sort(decoded.begin(), decoded.end(), [](const ImageRecord* a, const ImageRecord* b)
        {
            return a->mLastUse < b->mLastUse;
        });
    for (ImageRecord* r : decoded)
    {
        if (bytes <= mDecodedBudget)
        {
            break;
        }
        if (r->Evict(*this))
        {
            bytes -= r->mBytes;
        }
    }
}

ImageStoreNotifier::ImageStoreNotifier(std::weak_ptr<ImageStoreState> state)
    : mState(std::move(state))
{
}

void ImageStoreNotifier::Wake()
{
    if (!mScheduled && QCoreApplication::instance())
    {
        mScheduled = true;
        QTimer::singleShot(0, this, &ImageStoreNotifier::DecodeSome);
    }
}

// One turn of the event loop decodes what has been asked for for a few milliseconds, then lets the events run
void ImageStoreNotifier::DecodeSome()
{
    mScheduled = false;
    auto state = mState.lock();
    if (!state)
    {
        return;
    }
    const auto start = std::chrono::steady_clock::now();
    bool any = false;
    while (!state->mRequested.empty())
    {
        std::shared_ptr<ImageRecord> record = state->mRequested.back().lock();
        state->mRequested.pop_back();
        if (record && !record->mInMemory)
        {
            record->Pixels();
            any = true;
        }
        if (std::chrono::steady_clock::now() - start > std::chrono::milliseconds(8))
        {
            break;
        }
    }
    if (any)
    {
        emit Decoded();
    }
    if (!state->mRequested.empty())
    {
        Wake();
    }
}

ImageStore::ImageStore(const QString& directory, qint64 historyBudgetBytes, qint64 decodedBudgetBytes)
    : mState(std::make_shared<ImageStoreState>()), mNotifier(std::make_unique<ImageStoreNotifier>(mState))
{
    mState->mDirectory = directory;
    mState->mBudget = historyBudgetBytes;
    mState->mDecodedBudget = decodedBudgetBytes;
    ImageStoreNotifier* notifier = mNotifier.get();
    mState->mWake = [notifier]()
    {
        notifier->Wake();
    };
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

ImageRef ImageStore::CreateFromFile(int tabId, const QString& fileName)
{
    const QString key = QFileInfo(fileName).absoluteFilePath();
    const auto found = mState->mByFile.find(key);
    if (found != mState->mByFile.end())
    {
        if (auto existing = found->second.lock())
        {
            return ImageRef(existing);
        }
    }
    QImageReader reader(key);
    const QSize size = reader.size();
    if (!size.isValid())
    {
        // (a format that does not tell its size without decoding: decode once)
        const QPixmap pixmap = QPixmap::fromImage(QImageReader(key).read());
        if (pixmap.isNull())
        {
            return ImageRef();
        }
        auto record = std::make_shared<ImageRecord>(mState, tabId, key, pixmap.size());
        mState->mByFile[key] = record;
        return ImageRef(record);
    }
    auto record = std::make_shared<ImageRecord>(mState, tabId, key, size);
    mState->mByFile[key] = record;
    return ImageRef(record);
}

void ImageStore::SetCurrentTab(int tabId)
{
    mState->mCurrentTab = tabId;
    if (qEnvironmentVariableIsSet("RELIVE_EDITOR_EAGER_PICTURES"))
    {
        return; // (the measurement switch that behaves as the editor did before: nothing is dropped when a tab is left)
    }
    // What the current tab shows stays; everything else decoded is dropped (it comes back from its file or its backing file when needed)
    std::set<const ImageRecord*> keep;
    const auto it = mState->mTabs.find(tabId);
    if (it != mState->mTabs.end())
    {
        it->second->ForEachShownImage([&](const ImageRef& ref)
            {
                keep.insert(ref.mRecord.get());
            });
    }
    for (ImageRecord* r : std::vector<ImageRecord*>(mState->mRecords.begin(), mState->mRecords.end()))
    {
        if (r->mInMemory && !keep.count(r))
        {
            r->Evict(*mState);
        }
    }
}

void ImageStore::RebasePaths(const QString& from, const QString& to)
{
    const QString prefix = QDir::cleanPath(QFileInfo(from).absoluteFilePath()) + "/";
    const QString target = QDir::cleanPath(QFileInfo(to).absoluteFilePath()) + "/";
    std::map<QString, std::weak_ptr<ImageRecord>> moved;
    for (ImageRecord* r : mState->mRecords)
    {
        if (r->mSource.startsWith(prefix))
        {
            mState->mByFile.erase(r->mSource);
            r->mSource = target + r->mSource.mid(prefix.size());
        }
    }
}

qint64 ImageStore::DecodedBudget() const
{
    return mState->mDecodedBudget;
}

void ImageStore::SetDecodedBudget(qint64 bytes)
{
    mState->mDecodedBudget = bytes;
    mState->EvictToDecodedBudget(nullptr);
}

void ImageStore::SetSyncDecodeWindowMs(int ms)
{
    mState->mSyncMs = ms;
}

int ImageStore::PlaceholderCount() const
{
    return mState->mPlaceholders;
}

int ImageStore::SyncDecodeCount() const
{
    return mState->mSyncDecodes;
}

int ImageStore::RecordCount() const
{
    return static_cast<int>(mState->mRecords.size());
}

int ImageStore::DecodedCount() const
{
    int n = 0;
    for (const ImageRecord* r : mState->mRecords)
    {
        n += r->mInMemory ? 1 : 0;
    }
    return n;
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

    // A picture that came from a file and that no model shows any more (an edit replaced it) is written to the backing file now: the file it came from can be overwritten by the next save
    for (ImageRecord* pRecord : std::vector<ImageRecord*>(mState->mRecords.begin(), mState->mRecords.end()))
    {
        if (!pRecord->mSource.isEmpty() && pRecord->mSpillPath.isEmpty() && !shown.count(pRecord))
        {
            const bool wasInMemory = pRecord->mInMemory;
            const QPixmap pixels = pRecord->Pixels();
            if (!pixels.isNull())
            {
                if (!wasInMemory)
                {
                    pRecord->mPixels = pixels;
                }
                pRecord->Spill(*mState);
            }
        }
    }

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
    mState->EvictToDecodedBudget(nullptr);
    if (!mState->mRequested.empty())
    {
        mNotifier->Wake();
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
