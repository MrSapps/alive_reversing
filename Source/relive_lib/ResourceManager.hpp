#pragma once

#include "GameType.hpp"

#include "AnimResources.hpp"
#include "SpriteFx.hpp"
#include "Themes.hpp"
#include "PathInfoTypes.hpp"
#include <mutex>
#include <memory>
#include <condition_variable>
#include <set>
#include <atomic>
#include <tuple>
#include <map>

enum class AnimId;
enum class EReliveLevelIds : s16;

class BinaryPath;
class Guid;

class UniqueResId final
{
public:
    UniqueResId()
        : mId(NextGlobalId())
    {
    }

    u32 Id() const
    {
        return mId;
    }

private:
    static u32 NextGlobalId()
    {
        return ++mGlobalId;
    }

    u32 mId = 0;
    // Atomic because resources are made on ThreadPool worker threads too
    static std::atomic<u32> mGlobalId;
};

// A sprite sheet or a font: a true colour image, and its optional mask (SpriteMask.hpp)
struct PngData final
{
    // The renderers' texture for the sheet is kept by this: the animations on a sprite page share
    // its PngData, so they share the texture
    UniqueResId mId;
    std::vector<u8> mRgba;
    // The same size as mRgba, or empty if the sheet has no mask
    std::vector<u8> mMask;
    u32 mWidth = 0;
    u32 mHeight = 0;

    bool HasMask() const
    {
        return !mMask.empty();
    }

};

struct Point32 final
{
    s32 x = 0;
    s32 y = 0;
};

struct IndexedPoint final
{
    u32 mIndex = 0;
    Point32 mPoint;
};

struct PerFrameInfo final
{
    s32 mXOffset = 0;
    s32 mYOffset = 0;
    u32 mWidth = 0;
    u32 mHeight = 0;
    u32 mSpriteWidth = 0;
    u32 mSpriteHeight = 0;
    u32 mSpriteSheetX = 0;
    u32 mSpriteSheetY = 0;
    Point32 mBoundMin;
    Point32 mBoundMax;
    u32 mPointCount = 0;
    IndexedPoint mPoints[2] = {};
};

struct AnimAttributes final
{
    u32 mFrameRate = 0;
    bool mFlipX = false;
    bool mFlipY = false;
    bool mLoop = false;
    u32 mLoopStartFrame = 0;
    u32 mMaxWidth = 0;
    u32 mMaxHeight = 0;
    // How many entries the original palette had: 16, 64 or 256
    u32 mPaletteDepth = 64;
    // The brightness of the colours of the animation, see SpriteFx::mLuma: an even ramp until
    // the json's (or the sheet's, if the json has none) is set
    f32 mLuma[SpriteFx::kLumaPoints] = {};
    bool mHasLuma = false;
    // The page the sprite sheet is on (animations/pages/abe_0, the png and mask are named like
    // it), or empty if the animation has a sheet of its own (name.png). The frames' positions are
    // on that sheet or page.
    std::string mSheet;

    AnimAttributes()
    {
        for (u32 i = 0; i < SpriteFx::kLumaPoints; i++)
        {
            mLuma[i] = static_cast<f32>(i) / (SpriteFx::kLumaPoints - 1);
        }
    }
};

class AnimationAttributesAndFrames final
{
public:
    // For animations made in code (see ResourceManager::AddAnimation)
    AnimationAttributesAndFrames() = default;
    explicit AnimationAttributesAndFrames(const std::string& jsonData);
    AnimAttributes mAttributes = {};
    std::vector<PerFrameInfo> mFrames;
};

// What a PalId is now that sprites have no palettes:
// - for an animation, the change of colours that takes a sprite to the colours of the palette
// - for a font, the font's sheet in the colours of the palette
class PalResource final
{
public:
    PalId mId = PalId::Default;
    SpriteFx mFx;
    std::shared_ptr<PngData> mFontSheet;
    UniqueResId mFontSheetId;
};

class RgbaData final
{
public:
    u32 mWidth = 0;
    u32 mHeight = 0;
    std::shared_ptr<std::vector<u8>> mPixels;
};

class CamResource final
{
public:
    UniqueResId mUniqueId;
    RgbaData mData;
};

class Fg1Layer final
{
public:
    UniqueResId mUniqueId;
    RgbaData mImage;
};

class Fg1Resource final
{
public:
    u32 mFg1ResBlockCount = 0;
    Fg1Layer mFg;
    Fg1Layer mFgWell;
    Fg1Layer mBg;
    Fg1Layer mBgWell;

    bool Any() const
    {
        return mFg.mImage.mPixels || mFgWell.mImage.mPixels || mBg.mImage.mPixels || mBgWell.mImage.mPixels;
    }
    // AO's well layers are drawn by the AO::Well objects themselves (there is no FG1 object for them: an object more in a camera moves the others in the object list,
    // which changes what the objects that use the random numbers do), so a camera with only those has no FG1 object
    bool AnyOutsideWells() const
    {
        return mFg.mImage.mPixels || mBg.mImage.mPixels;
    }
};

class AnimResource final
{
public:
    AnimResource()
    {

    }

    AnimResource(AnimId id, std::shared_ptr<AnimationAttributesAndFrames>& jsonRes, std::shared_ptr<PngData>& pngRes)
        : mId(id)
        , mJsonPtr(jsonRes)
        , mPngPtr(pngRes)
    {
    }

    void Clear()
    {
        mId = AnimId::None;
        mJsonPtr = nullptr;
        mPngPtr = nullptr;
    }

public:
    UniqueResId mUniqueId;
    AnimId mId = AnimId::None;
    std::shared_ptr<AnimationAttributesAndFrames> mJsonPtr;
    // The theme the animation was loaded with ("" for an animation that has none)
    std::string mTheme;
    std::shared_ptr<PngData> mPngPtr;
    // The colour effects on the sprite
    SpriteFx mFx;
};

enum class FontType
{
    None,
    PauseMenu,
    LcdFont,
    Debug,
};

class FontResource final
{
public:
    FontResource() = default;

    FontResource(FontType id, std::shared_ptr<PngData>& pngPtr)
        : mId(id), mPngPtr(pngPtr)
    {
    }

    UniqueResId mUniqueId;
    FontType mId = FontType::None;
    // TODO: Font atlas json ptpr
    std::shared_ptr<PngData> mPngPtr;
};


class ThreadPool;
class Ps1SoundData;
class FileSystem;
class IniFile;

// Temp adapter interface
// When the main loop shows the loading icon while waiting, see
// ResourceManager::RequestLoadingWait
enum class LoadingIcon
{
    eIfSlow, // once the wait has taken a while
    eNow,    // straight away, even if nothing is loading
};

class ResourceManager final
{
public:
    ResourceManager(FileSystem& fs, const std::string& modPath);

    // The data directories the game looks in for a game and a mod (empty if there is none): the
    // mod's first, then the game's, then the other game's
    static std::vector<std::string> BuildSearchPaths(GameType gameType, const std::string& modPath);

    // The data directories the game looks in, the mod's (if there is one) first
    const std::vector<std::string>& SearchPaths() const
    {
        return mSearchPaths;
    }

    // The active mod's data directory, empty if there isn't one
    const std::string& ModPath() const
    {
        return mModPath;
    }

    // The user's settings - input bindings and display settings - in relive.ini in the game
    // directory (not looked up through the search paths).
    // The raw text is for GameAutoPlayer::RestoreFileBuffer, so recordings replay the settings
    // they were recorded with.
    std::string LoadSettingsIniText();
    IniFile LoadSettingsIni();
    bool SaveSettingsIni(const IniFile& ini);

    // A demo's recorded input (PLAYBK*.JOY.json) or starting save (ATTR*.SAV.json), in the demos folder of the mod's or
    // the game's data. Empty if it's missing.
    std::string LoadDemoFile(const std::string& fileName);
    // One of the saves AE's path skip cheat loads (NXTP*.SAV.json), in the mod's or the game's data. Empty if it's missing.
    std::string LoadPathSkipSave(const std::string& fileName);
    ~ResourceManager();

    // TODO: Remove/unify when both games resource managers are merged into one object
    enum ResourceType : u32
    {
        Resource_PBuf = 0x66754250,
        Resource_CHNK = 0x4B4E4843,
        Resource_DecompressionBuffer = 0x66754244,
        Resource_VLC = 0x20434C56,
        Resource_Animation = 0x6D696E41,
        Resource_VabHeader = 0x48424156,
        Resource_VabBody = 0x42424156,
        Resource_Font = 0x746E6F46,
        Resource_Path = 0x68746150,
        Resource_Palt = 0x746C6150,
        Resource_FG1 = 0x20314746,
        Resource_Bits = 0x73746942,
        Resource_Blood = 0x64756C42,
        Resource_Sprx = 0x78727053,
        Resource_FntP = 0x50746E46,
        Resource_3DGibs = 0x65444433,
        Resource_HintFly = 0x796C4648,
        Resource_Spline = 0x6e6c7053,
        Resource_Wave = 0x65766157,
        Resource_Free = 0x65657246,
        Resource_Pend = 0x646E6550,
        Resource_End = 0x21646E45,
        Resource_Plbk = 0x6B626C50,
        Resource_Play = 0x79616C50,
        Resource_Seq = 0x20716553,
        Resource_SEQp = 0x53455170,
        Resource_Pxtd = 0x50787464, // Added for relive path extension blocks
    };


    // == new res manager interface ==

    // The HD webm of the movie if there is one, else the game's own file copied by the data
    // conversion, else the name as it is (the original file in the working directory)
    std::string FmvPath(const std::string& fmvName);

    // The names of the game's global switches (game_config.json, GameConfigText: the mod's names, then the game's it does not list). Converted data from before the file
    // gets the original game's list.
    std::vector<std::string> GlobalSwitchNames();
    // The text of the game's game_config.json: the mod's file laid over the game's section by section (GameConfigMerge.hpp), or the game's alone; the original game's
    // if the converted data has none
    std::string GameConfigText();

    // What a movie named in a TLV (or by the game) is: the file to play and how the camera swapper treats it.
    // Read from the "fmvs.json" of the data directories (the converter writes the originals' movies there; a mod
    // can add its own, or change one). A name no fmvs.json has is a movie as it is, with no flags: its file is
    // looked for like any other, and a missing file is reported once and skipped.
    struct FmvEntry final
    {
        std::string mFile;           // what FmvPath() is given: the name itself unless the entry has "file"
        bool mStopMusic = false;     // AO: the background music stops while it plays
        bool mPutDispEnv = false;    // the camera swapper puts its display env back for it (see CameraSwapper)
    };
    FmvEntry LookUpFmv(const std::string& fmvName);

    // The throwable path.json says for a path of a level whose paths may not be loaded (the next level at the start of a change of level): the file is read for it,
    // once per path. none if there is no such path.
    PathThrowable PeekThrowable(EReliveLevelIds level, u32 pathId);

    // Whether the data has this camera, read from the path's file (nothing is loaded or reported)
    bool HasCamera(EReliveLevelIds level, s32 pathId, s32 camera);
    // Whether the level's level_info.json says the sound channels go on into it (world_rules keep_sound_channels), read before the level is loaded
    bool PeekKeepSoundChannels(EReliveLevelIds level);
    // The tints and palettes a level says of its objects (what Abe takes from the next level on the way into it), read before the level is loaded
    const LevelInfo& PeekLevelColours(EReliveLevelIds level);

    FileSystem& Fs() { return mFs; }

    // The theme an object is to use (see Themes.hpp). `theme` is the one in its TLV. If no data directory has it, that is reported once (what it is, the
    // theme's name) and the type's default theme is used, so a bad name never stops the game
    struct ResolvedTheme final
    {
        std::string mName;   // the theme the object has
        std::string mImages; // the theme its animations are loaded with (mName unless its theme.json says imagesFrom)
        ThemeData mData;
        std::string mRopeImages; // lifts and pull ring ropes: the theme of the ropes' animations
    };
    // The theme of a sack, bone bag or boom machine pipe (see Themes::SackThemeName): falls back to its own kind's when this game has no art for what the path gives
    const ResolvedTheme& ResolveSack(const std::string& tlvTheme, PathThrowable pathThrowable, PathThrowable ownKind, const Guid& id);
    const ResolvedTheme& ResolveTheme(ThemedType type, const std::string& theme, const char* what, const Guid& id);

    // Starts loading anim on a worker thread. Whatever needs it asks the main loop to wait for
    // it with RequestLoadingWait, and uses it with LoadAnimation once that's done.
    // Pins the animation so it stays loaded until it's used: into the pin list set by
    // BeginAnimPins if there is one, or for the rest of the game if not.
    void PendAnimation(AnimId anim, const std::string& theme = "");
    // Waits for anim if it's still being loaded by PendAnimation, or loads it right now if
    // nothing pended it
    AnimResource LoadAnimation(AnimId anim, const std::string& themeName = "");

    PalResource LoadPal(PalId pal);

    // Starts loading a camera image on a worker thread. Whatever needs it asks the main loop to
    // wait for it with RequestLoadingWait, and uses it with LoadCam once that's done.
    void PendCam(EReliveLevelIds lvlId, u32 pathNumber, u32 camNumber);
    // Waits for the camera if it's still being loaded by PendCam, or loads it right now if
    // nothing pended it
    CamResource LoadCam(EReliveLevelIds lvlId, u32 pathNumber, u32 camNumber);
    // Whether the data has a picture of that camera at all: a few of the paths name one there is none of
    bool HasCam(EReliveLevelIds lvlId, u32 pathNumber, u32 camNumber) const;
    // Drops the camera from the cache (unlike animations, camera images are too big to keep)
    void FreeCam(EReliveLevelIds lvlId, u32 pathNumber, u32 camNumber);

    // Same as PendCam/LoadCam/FreeCam for a camera's FG1 layers. A camera with no FG1 loads
    // an empty Fg1Resource.
    void PendFg1(EReliveLevelIds lvlId, u32 pathNumber, u32 camNumber);
    Fg1Resource LoadFg1(EReliveLevelIds lvlId, u32 pathNumber, u32 camNumber);
    void FreeFg1(EReliveLevelIds lvlId, u32 pathNumber, u32 camNumber);

    // Like PendAnimation/LoadAnimation. Each LoadFont returns a new copy of the font image.
    void PendFont(FontType fontId);
    FontResource LoadFont(FontType fontId);

    // Starts loading a level's paths on a worker thread, like PendAnimation
    void PendPaths(EReliveLevelIds lvlId);
    // Waits for the level's paths if PendPaths is still loading them, or loads them right now if
    // nothing pended them. The caller owns them from then on, so they're only cached until this.
    // Doesn't flush missing resource reports, callers on the main thread do that.
    std::vector<std::unique_ptr<BinaryPath>> LoadPaths(EReliveLevelIds lvlId);

    // Starts loading a VH/VB/SEQ sound file from the given theme's shared sounds/<soundTheme>/
    // dir (see PathSoundInfo::mSoundTheme) - not the current level's own dir - like
    // PendAnimation.
    void PendSoundFile(const std::string& fileName, const std::string& soundTheme);
    // Waits for the sound file if PendSoundFile is still loading it, or loads it right now if
    // nothing pended it. The caller owns it from then on, so it's only cached until this.
    std::vector<u8> LoadSoundFile(const std::string& fileName, const std::string& soundTheme);

    // The vh_file/vb_file/seq_files a sounds/<soundTheme>/sound_info.json declares - every path
    // sharing a theme shares one of these too, so it's cached per theme name rather than
    // re-read/re-parsed for every path loaded (see LoadPaths).
    struct SoundThemeInfo final
    {
        std::string mVhFile;
        std::string mVbFile;
        std::vector<std::string> mSeqFiles;
    };
    const SoundThemeInfo& LoadSoundThemeInfo(const std::string& soundTheme);

    // Asks the main loop to wait for everything pended so far before it carries on (see
    // Engine::Game_Loop). Whatever needs those resources carries on from its next update, or
    // returns ScreenChangeResult::eWaiting for a screen change.
    void RequestLoadingWait(LoadingIcon icon = LoadingIcon::eIfSlow);
    bool LoadingWaitRequested() const
    {
        return mLoadingWaitRequested;
    }
    bool ShowLoadingIconNow() const
    {
        return mShowLoadingIconNow;
    }
    // Called by the main loop once nothing is loading any more
    void EndLoadingWait();

    // True while any pended resource is still loading
    bool IsLoading();

    // The PS1's own sound data (-ps1_data): when set, LoadSoundFile gives its VH, VB and SEQ files in
    // place of the PC's where it has them. Set once at start up, before any sound file is pended.
    void SetPs1SoundData(std::unique_ptr<Ps1SoundData> pData);
    const Ps1SoundData* GetPs1SoundData() const
    {
        return mPs1SoundData.get();
    }

    // For testing slow storage: each resource loaded on a worker thread takes at least this long
    // False: sprite sheets, masks and fonts are loaded without their pixels (mRgba and mMask stay empty, the size is read), cameras and
    // foreground layers are a blank pixel, and all of them stay loaded: said before anything is loaded,
    // for a renderer that draws nothing (the null one). Only the renderer reads the pixels.
    void SetSpritePixels(bool pixels)
    {
        mSpritePixels = pixels;
    }

    void SetDebugLoadDelay(u32 delayMs)
    {
        mDebugLoadDelayMs = delayMs;
    }

    // Thread-safe: records a resource that should always exist (an animation, etc) but
    // couldn't be found at any of the given locations, instead of raising a message box
    // immediately. PendAnimation's (and PendCam's) jobs run in parallel on ThreadPool worker threads, so
    // several failing around the same time would otherwise pop up one modal message box per
    // job, all at once - callers report here and a later FlushMissingResourceReports() call
    // (from the main thread) shows everything collected so far as a single dialog.
    void ReportMissingResource(std::string description, std::vector<std::string> searchedPaths);

    // Must be called from the main thread. Collates every ReportMissingResource() call made
    // since the last flush into one message box - each resource listed with every location
    // searched for it, in the order they were tried - then fatally aborts if anything was
    // recorded. EndLoadingWait already calls this once a batch of async loading has finished;
    // call it from elsewhere too (e.g. a VUpdate) if reports need to surface sooner.
    void FlushMissingResourceReports();

    // Stateless helper, no instance state is used
    static s32 SEQ_HashName(const char_type* seqFileName);


    // Animations are only cached while something uses or pins them. PendAnimation adds what it
    // pends to pins while they're set (e.g. a camera's objects' anims, see
    // BaseMap::Load_Path_Items), and UnpinAnims releases them once they're not needed.
    // TODO: Only what the current and adjacent cameras pin stays loaded, so walking back and forth
    // between two cameras can reload anims that neither needs but the ones next to them do. Keep
    // the cross section of the anims the adjacent cameras need instead.
    using AnimCacheKey = std::pair<std::string, AnimId>;
    using AnimPins = std::vector<AnimCacheKey>;
    void BeginAnimPins(AnimPins& pins);
    void EndAnimPins();
    void UnpinAnims(AnimPins& pins);

    // Adds an animation made in code rather than loaded from disk, e.g. by the render test,
    // which runs without game data. It stays loaded for the rest of the game, and
    // PendAnimation/LoadAnimation return it like any other.
    void AddAnimation(AnimId anim, std::shared_ptr<AnimationAttributesAndFrames> attributesAndFrames, std::shared_ptr<PngData> png);

    template <typename T, int size>
    void PendAnims(const T (&anims)[size])
    {
        for (const auto& anim : anims)
        {
            if (anim != AnimId::None)
            {
                PendAnimation(anim);
            }
        }
    }
    
    std::vector<std::string> mSearchPaths;
    // A file in a folder of the mod's or the game's own data (not the other game's)
    std::string LoadOwnGameFile(const char_type* dir, const std::string& fileName);
    std::string mModPath;
private:
    // fmvs.json of every search path, by movie name; the first search path that names a movie decides it (main thread only)
    std::map<std::pair<s32, u32>, PathThrowable> mPeekedThrowables;
    std::map<s32, bool> mPeekedKeepSoundChannels;
    std::map<s32, LevelInfo> mPeekedLevelColours;
    std::map<std::string, FmvEntry> mFmvEntries;
    bool mFmvEntriesLoaded = false;
    std::set<std::string> mReportedMissingFmvs;
    std::map<std::pair<ThemedType, std::string>, ResolvedTheme> mResolvedThemes;
    std::set<std::pair<ThemedType, std::string>> mReportedThemes;

    // Returns false if the anim isn't loaded (never was, or was freed). Call with mLoadingMutex
    // held.
    bool LookUp(const AnimCacheKey& key, AnimResource& res);
    // Call with mLoadingMutex held
    void PinAnim(const AnimCacheKey& key);

    void AddSearchPaths(const std::string& modPath);

    static constexpr const char* kSettingsIniPath = "relive.ini";

    struct MissingResourceReport final
    {
        std::string mDescription;
        std::vector<std::string> mSearchedPaths;
    };

    std::mutex mMissingResourcesMutex;
    std::vector<MissingResourceReport> mMissingResources;

public:
    // Guards the loaded and pending resources below
    std::mutex mLoadingMutex;
    // TODO: Remove dead entries at some point

    struct AnimCache final
    {
        // Weak, so an anim is freed once nothing uses or pins it
        std::weak_ptr<AnimationAttributesAndFrames> mAnimAttributes;
        std::weak_ptr<PngData> mAnimPng;
        UniqueResId mAnimUniqueId;
    };
    std::map<AnimCacheKey, AnimCache> mLoadedAnimations;

    // What keeps pinned anims loaded, and how many pins each has. The pointers are set once
    // the anim has loaded.
    struct AnimPin final
    {
        std::shared_ptr<AnimationAttributesAndFrames> mAnimAttributes;
        std::shared_ptr<PngData> mAnimPng;
        u32 mCount = 0;
    };
    std::map<AnimCacheKey, AnimPin> mPinnedAnimations;

    // The sprite pages (SpritePageWriter) that are loaded: kept only as long as an animation on
    // one is. Loads the page at basePath/page.png (and its mask), or returns nullptr and reports
    // it missing. Called from the animation loading jobs.
    std::shared_ptr<PngData> LoadSheetPage(const std::string& basePath, const std::string& page, const std::string& description);

private:
    std::mutex mSheetPagesMutex;
    std::map<std::string, std::weak_ptr<PngData>> mSheetPages;

public:

    // Pended animations still loading, guarded by mLoadingMutex. mResourceLoaded is signalled
    // each time a pended animation or camera finishes (whether it was found or not).
    std::set<AnimCacheKey> mPendingAnimations;
    // Loaded and pended cameras, guarded by mLoadingMutex like the animations
    using CamCacheKey = std::tuple<EReliveLevelIds, u32, u32>;
    std::map<CamCacheKey, CamResource> mLoadedCams;
    std::set<CamCacheKey> mPendingCams;
    std::map<CamCacheKey, Fg1Resource> mLoadedFg1s;
    std::set<CamCacheKey> mPendingFg1s;
    std::map<EReliveLevelIds, std::vector<std::unique_ptr<BinaryPath>>> mLoadedLevelPaths;
    std::set<EReliveLevelIds> mPendingLevelPaths;
    // Keyed by sound theme and file name
    using SoundFileKey = std::pair<std::string, std::string>;
    std::map<SoundFileKey, std::vector<u8>> mLoadedSoundFiles;
    std::set<SoundFileKey> mPendingSoundFiles;
    std::map<FontType, std::shared_ptr<PngData>> mLoadedFonts;
    std::set<FontType> mPendingFonts;
    std::condition_variable mResourceLoaded;
    u32 mDebugLoadDelayMs = 0;
    bool mSpritePixels = true;
    // With no pixels: what was loaded stays loaded
    std::vector<AnimResource> mKeptAnimations;

    // FileSystem has no state, so sharing this reference across ThreadPool worker threads is safe.
    FileSystem& mFs;


private:
    // unique_ptr to avoid bringing the header in
    std::unique_ptr<ThreadPool> mThreadPool;

    // Set by BeginAnimPins
    AnimPins* mActiveAnimPins = nullptr;

    bool mLoadingWaitRequested = false;
    bool mShowLoadingIconNow = false;

    std::unique_ptr<Ps1SoundData> mPs1SoundData;

    // LoadSoundThemeInfo is called by PendPaths' jobs on worker threads
    std::mutex mSoundThemeInfoMutex;
    std::map<std::string, SoundThemeInfo> mSoundThemeInfoCache;
};

