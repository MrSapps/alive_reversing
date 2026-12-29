#include "stdafx.h"
#include "ResourceManager.hpp"
#include "GameConfigMerge.hpp"
#include "LevelColours.hpp"
#include "LevelRegistry.hpp"
#include "Sound/Ps1SoundData.hpp"
#include "GameType.hpp"
#include "Psx.hpp"

#include "data_conversion/file_system.hpp"

#include "data_conversion/data_conversion.hpp"
#include "data_conversion/PathPlacement.hpp"
#include "data_conversion/PathMeta.hpp"
#include "data_conversion/GameConfig.hpp"
#include "data_conversion/AnimConversionInfo.hpp"
#include "data_conversion/PNGFile.hpp"
#include "data_conversion/SpritePageWriter.hpp"
#include "data_conversion/AnimationConverter.hpp"

#include "BinaryPath.hpp"
#include "data_conversion/guid.hpp"
#include "BaseGameAutoPlayer.hpp"
#include "FmvInfo.hpp"
#include "nlohmann/json.hpp"
#include "Sys.hpp"
#include "ThreadPool.hpp"
#include <FatalError.hpp>
#include <string>
#include <chrono>
#include <thread>
#include "IniFile.hpp"
#include <algorithm>

std::atomic<u32> UniqueResId::mGlobalId{1};

ResourceManager::ResourceManager(FileSystem& fs, const std::string& modPath)
    : mFs(fs)
    , mThreadPool(std::make_unique<ThreadPool>())
{
    AddSearchPaths(modPath);
}

std::string ResourceManager::LoadSettingsIniText()
{
    return mFs.LoadToString(kSettingsIniPath);
}

IniFile ResourceManager::LoadSettingsIni()
{
    return IniFile::Parse(LoadSettingsIniText());
}

bool ResourceManager::SaveSettingsIni(const IniFile& ini)
{
    return ini.Save(mFs, kSettingsIniPath);
}

std::string ResourceManager::LoadOwnGameFile(const char_type* dir, const std::string& fileName)
{
    // The mod's and the game's own, not the other game's: the two games' files have the same names
    std::vector<std::string> paths = BuildSearchPaths(GetGameType(), mModPath);
    paths.pop_back();
    for (const std::string& basePath : paths)
    {
        FileSystem::Path filePath(basePath);
        filePath.Append(dir);
        filePath.Append(fileName);
        if (mFs.FileExists(filePath.GetPath().c_str()))
        {
            return mFs.LoadToString(filePath);
        }
    }
    LOG_WARNING("%s/%s is missing", dir, fileName.c_str());
    return {};
}

std::string ResourceManager::LoadDemoFile(const std::string& fileName)
{
    return LoadOwnGameFile(DataConversion::DataVersions::kDemosDir, fileName);
}

std::string ResourceManager::LoadPathSkipSave(const std::string& fileName)
{
    return LoadOwnGameFile(DataConversion::DataVersions::kPathSkipSavesDir, fileName);
}

std::vector<std::string> ResourceManager::BuildSearchPaths(GameType gameType, const std::string& modPath)
{
    // Root of all data
    FileSystem::Path reliveDataPath;
    reliveDataPath.Append("relive_data");

    // Where the base dir of the game type we are running is
    FileSystem::Path primaryBaseGamePath = reliveDataPath;

    // Where the base dir of the opposite game might be - we check here if primary fails
    FileSystem::Path backupBaseGamePath = reliveDataPath;
    if (gameType == GameType::eAe)
    {
        primaryBaseGamePath.Append("ae");
        backupBaseGamePath.Append("ao");
    }
    else
    {
        primaryBaseGamePath.Append("ao");
        backupBaseGamePath.Append("ae");
    }

    std::vector<std::string> paths;
    if (!modPath.empty())
    {
        paths.push_back(modPath);
    }

    paths.push_back(primaryBaseGamePath.GetPath());
    paths.push_back(backupBaseGamePath.GetPath());
    return paths;
}

void ResourceManager::AddSearchPaths(const std::string& modPath)
{
    mModPath = modPath;
    mSearchPaths = BuildSearchPaths(GetGameType(), modPath);
    // Every folder of levels/ in the data or in the mod is a level (the registry numbers the ones the game has not got from 3000)
    for (const std::string& searchPath : mSearchPaths)
    {
        LevelRegistry::Scan(mFs, searchPath);
    }
}


void ResourceManager::SetPs1SoundData(std::unique_ptr<Ps1SoundData> pData)
{
    mPs1SoundData = std::move(pData);
}

// Out of line so unique_ptr<ThreadPool> can be destroyed with an incomplete ThreadPool type
ResourceManager::~ResourceManager() = default;

// A level whose paths and cameras are in another level's folder (AE's "ender" levels that share a .lvl file with their main level are
// converted into the main level's folder, see IterateAELvls in data_conversion.cpp) is sent there by the level registry
static EReliveLevelIds LvlWithData(EReliveLevelIds lvlId)
{
    return LevelRegistry::DataLevel(lvlId);
}

static std::string LvlDirName(EReliveLevelIds lvlId)
{
    return LevelRegistry::DataFolder(lvlId);
}

static FileSystem::Path PerLvlBasePath(const std::string& basePath, EReliveLevelIds lvlId)
{
    FileSystem::Path filePath(basePath);
    filePath.Append("levels");
    filePath.Append(LvlDirName(lvlId));
    return filePath;
}

class AnimationLoaderJob final : public IJob
{
private:
    static std::string GetAnimPath(const std::string& basePath, AnimId animId, const std::string& themeName)
    {
        // One huge blocking func for now - needs to work like OG res man
        FileSystem::Path filePath(basePath);

        filePath.Append("animations");

        const char_type* groupName = AnimRecGroupName(animId);
        filePath.Append(groupName);

        if (!themeName.empty())
        {
            filePath.Append(themeName);
        }

        const char_type* animName = AnimRecName(animId);
        filePath.Append(animName);

        return filePath.GetPath();
    }

    std::string Describe() const
    {
        std::string desc = std::string("Animation \"") + AnimRecName(mAnimId) + "\"";
        if (!mThemeName.empty())
        {
            desc += " (theme \"" + mThemeName + "\")";
        }
        return desc;
    }

public:
    explicit AnimationLoaderJob(ResourceManager* pResMan, AnimId anim, const std::string& themeName)
        : mResMan(pResMan), mAnimId(anim), mThemeName(themeName)
    {

    }

    void Execute() override
    {
        if (mResMan->mDebugLoadDelayMs)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(mResMan->mDebugLoadDelayMs));
        }

        Load();

        {
            std::unique_lock<std::mutex> lock(mResMan->mLoadingMutex);
            mResMan->mPendingAnimations.erase(std::make_pair(mThemeName, mAnimId));
        }
        mResMan->mResourceLoaded.notify_all();
    }

    void Load()
    {
        // One huge blocking func for now - needs to work like OG res man

        FileSystem& fs = mResMan->mFs;
        std::string jsonStr;
        std::string filePath;
        // The search path the json was found in
        std::string winningBase;
        std::vector<std::string> searchedJsonPaths;
        std::size_t winningIndex = 0;
        for (std::size_t i = 0; i < mResMan->mSearchPaths.size(); i++)
        {
            const std::string& basePath = mResMan->mSearchPaths[i];
            filePath = GetAnimPath(basePath, mAnimId, mThemeName);
            const std::string jsonPath = filePath + ".json";
            searchedJsonPaths.push_back(jsonPath);
            jsonStr = fs.LoadToString(jsonPath.c_str());
            if (!jsonStr.empty())
            {
                winningBase = basePath;
                winningIndex = i;
                break;
            }
        }

        // Not found under any search path - report it (rather than letting PNGFile::Load below
        // hard-abort the process, possibly from one of several ThreadPool worker threads at
        // once) and bail out without touching the (non-existent) png or parsing an empty json
        // string. LookUp() will keep reporting this animation as not loaded, same as
        // if this job had never run.
        if (jsonStr.empty())
        {
            mResMan->ReportMissingResource(Describe(), searchedJsonPaths);
            return;
        }

        // The sprite page the animation is on, if it was packed. The first data directory with a
        // packed json for it wins, but not one below the directory its sheet is in: a mod's pages
        // have the game's animations on them too, whereas the game's pages have nothing of the
        // mod's. So a mod's sheet is never drawn from the game's pages, and a mod without pages
        // uses the game's.
        std::string pagesBase = winningBase;
        std::string packedJsonStr;
        for (std::size_t i = 0; i <= winningIndex && packedJsonStr.empty(); i++)
        {
            packedJsonStr = fs.LoadToString((GetAnimPath(mResMan->mSearchPaths[i], mAnimId, mThemeName) + SpritePageWriter::kPackedJsonExtension).c_str());
            if (!packedJsonStr.empty())
            {
                pagesBase = mResMan->mSearchPaths[i];
            }
        }
        auto pAnimationAttributesAndFrames = std::make_shared<AnimationAttributesAndFrames>(packedJsonStr.empty() ? jsonStr : packedJsonStr);

        std::shared_ptr<PngData> pPngData;
        if (!pAnimationAttributesAndFrames->mAttributes.mSheet.empty())
        {
            // On a sprite page, shared with the other animations of its group
            pPngData = mResMan->LoadSheetPage(pagesBase, pAnimationAttributesAndFrames->mAttributes.mSheet, Describe());
            if (!pPngData)
            {
                return;
            }
        }
        else
        {
            const std::string pngPath = filePath + ".png";
            if (!fs.FileExists(pngPath.c_str()))
            {
                mResMan->ReportMissingResource(Describe(), {pngPath});
                return;
            }

            pPngData = std::make_shared<PngData>();
            PNGFile pngFile;
            pngFile.LoadSprite(fs, pngPath.c_str(), pPngData->mRgba, pPngData->mWidth, pPngData->mHeight, mResMan->mSpritePixels);
            if (mResMan->mSpritePixels)
            {
                pngFile.LoadMask(fs, pngPath, pPngData->mMask, pPngData->mWidth, pPngData->mHeight);
            }

            if (!pAnimationAttributesAndFrames->mAttributes.mHasLuma && mResMan->mSpritePixels)
            {
                // A sheet that isn't from the data conversion (a mod's)
                SpriteFx::ComputeLuma(pPngData->mRgba, pAnimationAttributesAndFrames->mAttributes.mLuma);
                pAnimationAttributesAndFrames->mAttributes.mHasLuma = true;
            }
        }

        AnimResource newRes;
        newRes.mId = mAnimId;
        newRes.mJsonPtr = pAnimationAttributesAndFrames;
        newRes.mPngPtr = pPngData;

        std::unique_lock<std::mutex> lock(mResMan->mLoadingMutex);
        if (!mResMan->mSpritePixels)
        {
            mResMan->mKeptAnimations.push_back(newRes); // (small without the pixels, and asked for again with every camera)
        }

        const auto key = std::make_pair(mThemeName, mAnimId);
        mResMan->mLoadedAnimations[key] = {pAnimationAttributesAndFrames, pPngData, pPngData->mId};

        // Pinned while it loaded, keep it loaded
        auto pin = mResMan->mPinnedAnimations.find(key);
        if (pin != mResMan->mPinnedAnimations.end())
        {
            pin->second.mAnimAttributes = pAnimationAttributesAndFrames;
            pin->second.mAnimPng = pPngData;
        }
    }

private:
    ResourceManager* mResMan = nullptr;
    AnimId mAnimId;
    std::string mThemeName;
};


inline void from_json(const nlohmann::json& j, Point32& p)
{
    j.at("x").get_to(p.x);
    j.at("y").get_to(p.y);
}

inline void from_json(const nlohmann::json& j, IndexedPoint& p)
{
    j.at("index").get_to(p.mIndex);
    j.at("point").get_to(p.mPoint);
}

inline void from_json(const nlohmann::json& j, PerFrameInfo& p)
{
    j.at("x_offset").get_to(p.mXOffset);
    j.at("y_offset").get_to(p.mYOffset);
    j.at("width").get_to(p.mWidth);
    j.at("height").get_to(p.mHeight);
    j.at("sprite_width").get_to(p.mSpriteWidth);
    j.at("sprite_height").get_to(p.mSpriteHeight);
    j.at("sprite_sheet_x").get_to(p.mSpriteSheetX);
    j.at("sprite_sheet_y").get_to(p.mSpriteSheetY);
    j.at("bound_max").get_to(p.mBoundMax);
    j.at("bound_min").get_to(p.mBoundMin);
    j.at("points_count").get_to(p.mPointCount);

    if (p.mPointCount > 0)
    {
        j.at("points").get_to(p.mPoints);
    }
}

inline void from_json(const nlohmann::json& j, AnimAttributes& p)
{
    j.at("frame_rate").get_to(p.mFrameRate);
    j.at("flip_x").get_to(p.mFlipX);
    j.at("flip_y").get_to(p.mFlipY);
    j.at("loop").get_to(p.mLoop);
    j.at("loop_start_frame").get_to(p.mLoopStartFrame);
    j.at("max_width").get_to(p.mMaxWidth);
    j.at("max_height").get_to(p.mMaxHeight);
    if (j.contains("palette_depth"))
    {
        j.at("palette_depth").get_to(p.mPaletteDepth);
    }
    if (j.contains("sheet"))
    {
        j.at("sheet").get_to(p.mSheet);
    }
    if (j.contains("luma"))
    {
        const auto& luma = j.at("luma");
        for (u32 i = 0; i < SpriteFx::kLumaPoints && i < luma.size(); i++)
        {
            luma[i].get_to(p.mLuma[i]);
        }
        p.mHasLuma = true;
    }
}

AnimationAttributesAndFrames::AnimationAttributesAndFrames(const std::string& jsonData)
{
    nlohmann::json j = nlohmann::json::parse(jsonData);
    mFrames.resize(j["frames"].size());
    u32 i = 0;
    for (auto& frame : j["frames"])
    {
        from_json(frame, mFrames[i]);
        i++;
    }

    from_json(j["attributes"], mAttributes);
}

std::shared_ptr<PngData> ResourceManager::LoadSheetPage(const std::string& basePath, const std::string& page, const std::string& description)
{
    const std::string pngPath = FileSystem::Path(basePath).Append(page + ".png").GetPath();

    // Animations on a page are loaded at the same time: the first loads it, the others wait for that
    std::unique_lock<std::mutex> lock(mSheetPagesMutex);
    if (std::shared_ptr<PngData> loaded = mSheetPages[pngPath].lock())
    {
        return loaded;
    }

    if (!mFs.FileExists(pngPath.c_str()))
    {
        ReportMissingResource(description + "'s sprite page", {pngPath});
        return nullptr;
    }

    auto pPngData = std::make_shared<PngData>();
    PNGFile pngFile;
    pngFile.LoadSprite(mFs, pngPath.c_str(), pPngData->mRgba, pPngData->mWidth, pPngData->mHeight, mSpritePixels);
    if (mSpritePixels)
    {
        pngFile.LoadMask(mFs, pngPath, pPngData->mMask, pPngData->mWidth, pPngData->mHeight);
    }
    mSheetPages[pngPath] = pPngData;
    return pPngData;
}

const ResourceManager::ResolvedTheme& ResourceManager::ResolveTheme(ThemedType type, const std::string& theme, const char* what, const Guid& id)
{
    const auto key = std::make_pair(type, theme);
    auto it = mResolvedThemes.find(key);
    if (it != mResolvedThemes.end())
    {
        return it->second;
    }

    const bool isAo = GetGameType() == GameType::eAo;
    std::string name = theme;
    if (!Themes::Exists(mFs, mSearchPaths, type, name))
    {
        const std::string fallback = Themes::DefaultTheme(type, isAo);
        if (mReportedThemes.insert(key).second)
        {
            LOG_ERROR("%s %s has theme \"%s\" of %s, which no data directory has: using \"%s\"", what, id.ToString().c_str(), theme.c_str(), Themes::TypeName(type), fallback.c_str());
        }
        name = fallback;
    }

    ResolvedTheme resolved;
    resolved.mName = name;
    resolved.mData = Themes::LoadData(mFs, mSearchPaths, type, name);
    resolved.mImages = resolved.mData.mImagesFrom.empty() ? name : resolved.mData.mImagesFrom;
    if (type == ThemedType::eLiftPoint || type == ThemedType::ePullRingRope)
    {
        const std::string rope = resolved.mData.mRope.empty() ? Themes::DefaultTheme(ThemedType::eRope, isAo) : resolved.mData.mRope;
        resolved.mRopeImages = ResolveTheme(ThemedType::eRope, rope, "Rope of a lift or pull ring", id).mImages;
    }
    return mResolvedThemes.emplace(key, std::move(resolved)).first->second;
}

const ResourceManager::ResolvedTheme& ResourceManager::ResolveSack(const std::string& tlvTheme, PathThrowable pathThrowable, PathThrowable ownKind, const Guid& id)
{
    std::string name = Themes::SackThemeName(tlvTheme, pathThrowable, ownKind);
    if (tlvTheme.empty() && !Themes::Exists(mFs, mSearchPaths, ThemedType::eSack, name))
    {
        // Nothing in this game looks like what the path gives: it is its own kind's sack
        name = Themes::SackThemeName("", ownKind, ownKind);
    }
    return ResolveTheme(ThemedType::eSack, name, "Sack", id);
}

void ResourceManager::PendAnimation(AnimId animId, const std::string& theme)
{
    {
        std::unique_lock<std::mutex> lock(mLoadingMutex);
        const AnimCacheKey key = std::make_pair(theme, animId);
        PinAnim(key);
        if (mActiveAnimPins)
        {
            mActiveAnimPins->push_back(key);
        }

        AnimResource res;
        if (LookUp(key, res) || !mPendingAnimations.insert(key).second)
        {
            // Already loaded or loading
            return;
        }
    }

    mThreadPool->AddJob(std::make_unique<AnimationLoaderJob>(this, animId, theme));
}

void ResourceManager::PinAnim(const AnimCacheKey& key)
{
    AnimPin& pin = mPinnedAnimations[key];
    pin.mCount++;
    if (!pin.mAnimPng)
    {
        // Already loaded? Otherwise AnimationLoaderJob sets these once it is.
        AnimResource res;
        if (LookUp(key, res))
        {
            pin.mAnimAttributes = res.mJsonPtr;
            pin.mAnimPng = res.mPngPtr;
        }
    }
}

void ResourceManager::BeginAnimPins(AnimPins& pins)
{
    mActiveAnimPins = &pins;
}

void ResourceManager::EndAnimPins()
{
    mActiveAnimPins = nullptr;
}

void ResourceManager::UnpinAnims(AnimPins& pins)
{
    std::unique_lock<std::mutex> lock(mLoadingMutex);
    for (const auto& key : pins)
    {
        auto pin = mPinnedAnimations.find(key);
        if (pin != mPinnedAnimations.end() && --pin->second.mCount == 0)
        {
            // Freed now unless something still uses it
            mPinnedAnimations.erase(pin);
        }
    }
    pins.clear();
}

void ResourceManager::RequestLoadingWait(LoadingIcon icon)
{
    mLoadingWaitRequested = true;
    if (icon == LoadingIcon::eNow)
    {
        mShowLoadingIconNow = true;
    }
}

void ResourceManager::EndLoadingWait()
{
    mLoadingWaitRequested = false;
    mShowLoadingIconNow = false;

    // This batch of async loading has fully finished (successfully or not), so this is the
    // natural place to surface anything PendAnimation's worker-thread jobs couldn't find.
    FlushMissingResourceReports();
}

bool ResourceManager::IsLoading()
{
    std::unique_lock<std::mutex> lock(mLoadingMutex);
    return !mPendingAnimations.empty() || !mPendingCams.empty() || !mPendingFg1s.empty() || !mPendingLevelPaths.empty() || !mPendingSoundFiles.empty() || !mPendingFonts.empty();
}

// A path's json as it is in the file, empty if there is none. The level the loader takes is the first with a level_info.json, and its path files
// are next to it.
static std::string FindPathJson(FileSystem& fs, const std::vector<std::string>& searchPaths, EReliveLevelIds level, u32 pathId, std::string& foundBase)
{
    for (const std::string& basePath : searchPaths)
    {
        FileSystem::Path pathDir = PerLvlBasePath(basePath, level);
        FileSystem::Path levelInfo = pathDir;
        levelInfo.Append("level_info.json");
        if (!fs.LoadToString(levelInfo).empty())
        {
            foundBase = basePath;
            FileSystem::Path pathFile = pathDir;
            pathFile.Append(std::to_string(pathId)).Append("path.json");
            return fs.LoadToString(pathFile);
        }
    }
    return {};
}

bool ResourceManager::HasCamera(EReliveLevelIds level, s32 pathId, s32 camera)
{
    if (level == EReliveLevelIds::eNone || pathId < 0)
    {
        return false;
    }
    std::string foundBase;
    const nlohmann::json whole = nlohmann::json::parse(FindPathJson(mFs, mSearchPaths, level, static_cast<u32>(pathId), foundBase), nullptr, false);
    if (!whole.is_object() || !whole.contains("map") || !whole["map"].contains("cameras"))
    {
        return false;
    }
    for (const nlohmann::json& cam : whole["map"]["cameras"])
    {
        // (as the map looks for it: by its name, which is its number)
        const std::string name = cam.value("name", std::string());
        if (!name.empty() && std::atoi(name.c_str()) == camera)
        {
            return true;
        }
    }
    return false;
}

PathThrowable ResourceManager::PeekThrowable(EReliveLevelIds level, u32 pathId)
{
    const auto key = std::make_pair(static_cast<s32>(level), pathId);
    auto cached = mPeekedThrowables.find(key);
    if (cached != mPeekedThrowables.end())
    {
        return cached->second;
    }

    PathThrowable result = PathThrowable::eNone;
    std::string foundBase;
    const nlohmann::json whole = nlohmann::json::parse(FindPathJson(mFs, mSearchPaths, level, pathId, foundBase), nullptr, false);
    if (!whole.is_discarded() && whole.contains("map"))
    {
        // Just what the throwable needs, and what the loader would add to a file from before it was there
        nlohmann::json small = {{"game", GetGameType() == GameType::eAo ? "AO" : "AE"}, {"map", {{"path_id", pathId}}}};
        if (whole["map"].contains("throwable"))
        {
            small["map"]["throwable"] = whole["map"]["throwable"];
        }
        else if (foundBase != mModPath)
        {
            PathMeta::UpgradePathByFolderName(small, LvlDirName(level));
        }
        result = PathThrowableFromString(small["map"].value("throwable", std::string("none")), "A path");
    }
    mPeekedThrowables[key] = result;
    return result;
}

const LevelInfo& ResourceManager::PeekLevelColours(EReliveLevelIds level)
{
    const auto key = static_cast<s32>(level);
    auto cached = mPeekedLevelColours.find(key);
    if (cached != mPeekedLevelColours.end())
    {
        return cached->second;
    }
    LevelInfo info;
    for (const auto& basePath : mSearchPaths)
    {
        FileSystem::Path levelInfo = PerLvlBasePath(basePath, level);
        levelInfo.Append("level_info.json");
        const std::string text = mFs.LoadToString(levelInfo);
        if (text.empty())
        {
            continue;
        }
        nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
        if (!j.is_discarded())
        {
            // Level info from before the keys is the original game's
            if (basePath != mModPath)
            {
                PathMeta::UpgradeLevelInfo(j, GetGameType() == GameType::eAo, LvlWithData(level));
            }
            LevelColours::Read(j, info);
        }
        break;
    }
    return mPeekedLevelColours.emplace(key, std::move(info)).first->second;
}

bool ResourceManager::PeekKeepSoundChannels(EReliveLevelIds level)
{
    const auto key = static_cast<s32>(level);
    auto cached = mPeekedKeepSoundChannels.find(key);
    if (cached != mPeekedKeepSoundChannels.end())
    {
        return cached->second;
    }
    bool keep = false;
    for (const auto& basePath : mSearchPaths)
    {
        FileSystem::Path levelInfo = PerLvlBasePath(basePath, level);
        levelInfo.Append("level_info.json");
        const std::string text = mFs.LoadToString(levelInfo);
        if (text.empty())
        {
            continue;
        }
        nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
        if (!j.is_discarded())
        {
            // Level info from before the key is the original game's
            if (basePath != mModPath)
            {
                PathMeta::UpgradeLevelInfo(j, GetGameType() == GameType::eAo, LvlWithData(level));
            }
            keep = j.contains("world_rules") && j["world_rules"].value("keep_sound_channels", false);
        }
        break;
    }
    mPeekedKeepSoundChannels[key] = keep;
    return keep;
}

ResourceManager::FmvEntry ResourceManager::LookUpFmv(const std::string& fmvName)
{
    if (!mFmvEntriesLoaded)
    {
        mFmvEntriesLoaded = true;
        // The last search path first, so the first one overwrites what the others say
        for (auto it = mSearchPaths.rbegin(); it != mSearchPaths.rend(); ++it)
        {
            FileSystem::Path file(*it);
            file.Append("fmvs.json");
            const std::string text = mFs.LoadToString(file);
            if (text.empty())
            {
                continue;
            }
            const nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
            if (j.is_discarded() || !j.contains("fmvs") || !j["fmvs"].is_object())
            {
                LOG_ERROR("%s is not a movie list: ignored", file.GetPath().c_str());
                continue;
            }
            for (auto& [name, v] : j["fmvs"].items())
            {
                FmvEntry e;
                e.mFile = v.value("file", name);
                e.mStopMusic = v.value("stop_music", false);
                e.mPutDispEnv = v.value("put_disp_env", false);
                mFmvEntries[name] = std::move(e);
            }
        }
    }

    auto it = mFmvEntries.find(fmvName);
    if (it != mFmvEntries.end())
    {
        return it->second;
    }
    FmvEntry e;
    e.mFile = fmvName;
    return e;
}

std::string ResourceManager::GameConfigText()
{
    // The mod's file (if it has one) over the game's, section by section (GameConfigMerge.hpp, DATA_DRIVEN.md section 16). The game's is the first file of the
    // data directories that is not the mod's.
    std::vector<std::string> layers;
    std::string gameText;
    for (const auto& basePath : mSearchPaths)
    {
        FileSystem::Path file(basePath);
        file.Append("game_config.json");
        std::string text = mFs.LoadToString(file);
        if (text.empty())
        {
            continue;
        }
        if (basePath == mModPath)
        {
            layers.push_back(std::move(text));
            continue;
        }
        // A file of the converted data from before the start, menu and credits (version 1 or 2) is the original game's own, which has them now
        const nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
        if (!j.is_discarded() && j.value("version", 0) < 5)
        {
            break;
        }
        gameText = std::move(text);
        break;
    }
    // Converted data from before the file, which is the original game's
    if (gameText.empty())
    {
        gameText = GameConfig::OriginalText(GetGameType() == GameType::eAo);
    }
    layers.push_back(std::move(gameText));
    if (layers.size() == 1)
    {
        return layers[0];
    }
    const GameConfigMerge::Result merged = GameConfigMerge::MergeLayers(layers);
    if (!merged.mError.empty())
    {
        LOG_ERROR("%s", merged.mError.c_str());
    }
    return merged.mText;
}

std::vector<std::string> ResourceManager::GlobalSwitchNames()
{
    const std::string text = GameConfigText();
    std::vector<std::string> names;
    const nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.contains("global_switches") || !j["global_switches"].is_array())
    {
        LOG_ERROR("game_config.json is not a game config: no global switches");
        return names;
    }
    for (const auto& name : j["global_switches"])
    {
        if (name.is_string())
        {
            names.push_back(name.get<std::string>());
        }
    }
    return names;
}

std::string ResourceManager::FmvPath(const std::string& fmvName)
{
    const std::string webmName = relive::FmvNameWithoutExtension(fmvName) + ".webm";
    std::vector<std::string> searched;
    for (const auto& basePath : mSearchPaths)
    {
        FileSystem::Path filePath(basePath);
        filePath.Append("fmvs");
        filePath.Append(webmName);
        if (mFs.FileExists(filePath.GetPath().c_str()))
        {
            return filePath.GetPath();
        }
        searched.push_back(filePath.GetPath());
    }

    // The game's own movie, as the conversion copied it
    for (const auto& basePath : mSearchPaths)
    {
        FileSystem::Path filePath(basePath);
        filePath.Append("fmvs");
        filePath.Append(fmvName);
        if (mFs.FileExists(filePath.GetPath().c_str()))
        {
            return filePath.GetPath();
        }
        searched.push_back(filePath.GetPath());
    }

    // The original file in the working directory, or no movie at all: said once, and the movie is skipped
    if (!fmvName.empty() && !mFs.FileExists(fmvName.c_str()))
    {
        if (mReportedMissingFmvs.insert(fmvName).second)
        {
            std::string list;
            for (const auto& p : searched)
            {
                list += "\n  " + p;
            }
            LOG_ERROR("Movie \"%s\" not found, skipped. Searched:%s", fmvName.c_str(), list.c_str());
        }
        return {};
    }
    return fmvName;
}

void ResourceManager::AddAnimation(AnimId anim, std::shared_ptr<AnimationAttributesAndFrames> attributesAndFrames, std::shared_ptr<PngData> png)
{
    std::unique_lock<std::mutex> lock(mLoadingMutex);
    const AnimCacheKey key = std::make_pair(std::string(), anim);

    AnimCache& cached = mLoadedAnimations[key];
    cached.mAnimAttributes = attributesAndFrames;
    cached.mAnimPng = png;

    // Pinned, as nothing could load it again once it's freed
    AnimPin& pin = mPinnedAnimations[key];
    pin.mCount++;
    pin.mAnimAttributes = std::move(attributesAndFrames);
    pin.mAnimPng = std::move(png);
}

AnimResource ResourceManager::LoadAnimation(AnimId anim, const std::string& themeName)
{
    const AnimCacheKey key = std::make_pair(themeName, anim);
    AnimResource res;
    {
        // Still loading on a worker thread, wait for it rather than loading it again
        std::unique_lock<std::mutex> lock(mLoadingMutex);
        mResourceLoaded.wait(lock, [&]() { return mPendingAnimations.count(key) == 0; });
        if (LookUp(key, res))
        {
            return res;
        }

        // TODO: Remove this when all of factory etc is updated (since it will always already be loaded here)
        if (static_cast<s32>(anim) <= 908) // ignore background animations for now
        {
            LOG_ERROR("Animation %d wasn't pended (or was freed) before calling LoadAnimation", static_cast<s32>(anim));
        }

        // Nothing pended it, so like PendAnimation with no pin list it stays loaded for the rest
        // of the game
        PinAnim(key);
        mPendingAnimations.insert(key);
    }

    AnimationLoaderJob hack(this, anim, themeName);
    hack.Execute();

    // hack.Execute() only records a report and returns if the resource is missing (see
    // AnimationLoaderJob::Execute) - unlike PendAnimation's async jobs, this can't wait for
    // the next loading wait to surface it, since the caller needs the animation right now, so
    // flush (and fatally abort, listing every location searched) immediately if it did.
    FlushMissingResourceReports();

    std::unique_lock<std::mutex> lock(mLoadingMutex);
    if (LookUp(key, res))
    {
        return res;
    }

    ALIVE_FATAL("Json or PNG resources have gone out of scope");
}

// The palettes of the fonts are whole sheets (the font in the palette's colours), the others
// are the change of colours from the sprite's own palette to this one
static bool IsFontPal(PalId pal)
{
    switch (pal)
    {
        case PalId::MainMenuFont_MainMenu:
        case PalId::MainMenuFont_PauseMenu:
        case PalId::LedFont_ColourfulMeter:
        case PalId::LedFont_1:
        case PalId::LedFont_2:
        case PalId::LedFont_Red:
            return true;

        default:
            return false;
    }
}

PalResource ResourceManager::LoadPal(PalId pal)
{
    // TODO: Cache these
    PalResource newRes;
    newRes.mId = pal;

    const bool isFont = IsFontPal(pal);
    std::string fileName = ToString(pal);
    if (isFont)
    {
        fileName = fileName.substr(0, fileName.size() - 4) + ".png";
    }

    FileSystem::Path filePath;
    std::vector<std::string> searchedPaths;
    bool found = false;
    for (auto& basePath : mSearchPaths)
    {
        filePath = FileSystem::Path(basePath);
        filePath.Append(fileName);
        searchedPaths.push_back(filePath.GetPath());
        if (mFs.FileExists(filePath.GetPath().c_str()))
        {
            found = true;
            break;
        }
    }

    if (!found)
    {
        // The caller needs the palette right now, so (like LoadAnimation) flush and fatally abort
        // immediately instead of waiting for the next loading wait.
        ReportMissingResource(std::string("Palette \"") + ToString(newRes.mId) + "\"", std::move(searchedPaths));
        FlushMissingResourceReports();
    }

    if (isFont)
    {
        newRes.mFontSheet = std::make_shared<PngData>();
        PNGFile pngFile;
        pngFile.LoadSprite(mFs, filePath.GetPath().c_str(), newRes.mFontSheet->mRgba, newRes.mFontSheet->mWidth, newRes.mFontSheet->mHeight, mSpritePixels);
        if (mSpritePixels)
        {
            pngFile.LoadMask(mFs, filePath.GetPath(), newRes.mFontSheet->mMask, newRes.mFontSheet->mWidth, newRes.mFontSheet->mHeight);
        }
        return newRes;
    }

    auto palData = mFs.LoadToVec(filePath.GetPath().c_str());
    if (palData.size() != sizeof(newRes.mFx.mMatrix))
    {
        ALIVE_FATAL("Bad palette data size %zu but expected %zu", palData.size(), sizeof(newRes.mFx.mMatrix));
    }

    memcpy(newRes.mFx.mMatrix, palData.data(), palData.size());

    return newRes;
}


static FileSystem::Path CamBaseName(const std::string& basePath, EReliveLevelIds lvlId, u32 pathNumber, u32 camNumber)
{
    // No separate "paths" subdir under the level - a level's content already *is* its paths.
    FileSystem::Path filePath = PerLvlBasePath(basePath, lvlId);
    filePath.Append(std::to_string(pathNumber));
    filePath.Append(std::to_string(camNumber));
    return filePath;
}

static RgbaData LoadPng(FileSystem& fs, const std::string& filePath, bool pixels)
{
    if (!pixels)
    {
        RgbaData blank;
        blank.mWidth = 1;
        blank.mHeight = 1;
        blank.mPixels = std::make_shared<std::vector<u8>>(4);
        return blank;
    }
    std::vector<u8> vec;
    unsigned int w = 0;
    unsigned int h = 0;
    PNGFile png;

    png.Load(fs, filePath.c_str(), vec, w, h);

    RgbaData data;
    data.mWidth = w;
    data.mHeight = h;
    data.mPixels = std::make_shared<std::vector<u8>>(std::move(vec));
    return data;
}

static std::string DescribeCam(EReliveLevelIds lvlId, u32 pathNumber, u32 camNumber)
{
    return "Camera " + std::to_string(camNumber) + " of path " + std::to_string(pathNumber) + " of level \"" + LvlDirName(lvlId) + "\"";
}

bool ResourceManager::HasCam(EReliveLevelIds lvlId, u32 pathNumber, u32 camNumber) const
{
    return std::any_of(mSearchPaths.begin(), mSearchPaths.end(), [&](const auto& basePath) { return mFs.FileExists((CamBaseName(basePath, lvlId, pathNumber, camNumber).GetPath() + ".png").c_str()); });
}

class CamLoaderJob final : public IJob
{
public:
    CamLoaderJob(ResourceManager* pResMan, EReliveLevelIds lvlId, u32 pathNumber, u32 camNumber)
        : mResMan(pResMan), mLvlId(lvlId), mPathNumber(pathNumber), mCamNumber(camNumber)
    {

    }

    void Execute() override
    {
        if (mResMan->mDebugLoadDelayMs)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(mResMan->mDebugLoadDelayMs));
        }

        RgbaData data = Load();

        {
            // Not pending any more means FreeCam was called while it loaded, so drop it. Missing
            // cameras aren't cached, LoadCam reports them.
            std::unique_lock<std::mutex> lock(mResMan->mLoadingMutex);
            const auto key = std::make_tuple(mLvlId, mPathNumber, mCamNumber);
            if (mResMan->mPendingCams.erase(key) && data.mPixels)
            {
                mResMan->mLoadedCams[key].mData = std::move(data);
            }
        }
        mResMan->mResourceLoaded.notify_all();
    }

private:
    RgbaData Load()
    {
        std::vector<std::string> searchedPaths;
        for (const auto& basePath : mResMan->mSearchPaths)
        {
            const std::string pngPath = CamBaseName(basePath, mLvlId, mPathNumber, mCamNumber).GetPath() + ".png";
            searchedPaths.push_back(pngPath);
            if (mResMan->mFs.FileExists(pngPath.c_str()))
            {
                return LoadPng(mResMan->mFs, pngPath, mResMan->mSpritePixels);
            }
        }

        mResMan->ReportMissingResource(DescribeCam(mLvlId, mPathNumber, mCamNumber), std::move(searchedPaths));
        return {};
    }

    ResourceManager* mResMan = nullptr;
    EReliveLevelIds mLvlId;
    u32 mPathNumber = 0;
    u32 mCamNumber = 0;
};

void ResourceManager::PendCam(EReliveLevelIds lvlId, u32 pathNumber, u32 camNumber)
{
    {
        std::unique_lock<std::mutex> lock(mLoadingMutex);
        const CamCacheKey key = std::make_tuple(lvlId, pathNumber, camNumber);
        if (mLoadedCams.count(key) || !mPendingCams.insert(key).second)
        {
            // Already loaded or loading
            return;
        }
    }

    mThreadPool->AddJob(std::make_unique<CamLoaderJob>(this, lvlId, pathNumber, camNumber));
}

CamResource ResourceManager::LoadCam(EReliveLevelIds lvlId, u32 pathNumber, u32 camNumber)
{
    const CamCacheKey key = std::make_tuple(lvlId, pathNumber, camNumber);
    {
        // Still loading on a worker thread, wait for it rather than loading it again
        std::unique_lock<std::mutex> lock(mLoadingMutex);
        mResourceLoaded.wait(lock, [&]() { return mPendingCams.count(key) == 0; });
        auto it = mLoadedCams.find(key);
        if (it != mLoadedCams.end())
        {
            return it->second;
        }
    }

    // The job couldn't find it
    FlushMissingResourceReports();

    LOG_ERROR("Camera %d of path %d wasn't pended before calling LoadCam", camNumber, pathNumber);

    {
        // Pending so the job keeps what it loads
        std::unique_lock<std::mutex> lock(mLoadingMutex);
        mPendingCams.insert(key);
    }
    CamLoaderJob hack(this, lvlId, pathNumber, camNumber);
    hack.Execute();

    // The caller needs the camera right now, so (like LoadAnimation) flush and fatally abort
    // immediately instead of waiting for the next loading wait.
    FlushMissingResourceReports();

    std::unique_lock<std::mutex> lock(mLoadingMutex);
    return mLoadedCams[key];
}

void ResourceManager::FreeCam(EReliveLevelIds lvlId, u32 pathNumber, u32 camNumber)
{
    if (!mSpritePixels)
    {
        return; // (it has no pixels to free)
    }
    // A camera still loading is dropped once it's loaded (see CamLoaderJob::Execute). If it's
    // pended again before then, a second job loads it and whichever finishes first is kept.
    std::unique_lock<std::mutex> lock(mLoadingMutex);
    const CamCacheKey key = std::make_tuple(lvlId, pathNumber, camNumber);
    mLoadedCams.erase(key);
    mPendingCams.erase(key);
}

class Fg1LoaderJob final : public IJob
{
public:
    Fg1LoaderJob(ResourceManager* pResMan, EReliveLevelIds lvlId, u32 pathNumber, u32 camNumber)
        : mResMan(pResMan), mLvlId(lvlId), mPathNumber(pathNumber), mCamNumber(camNumber)
    {

    }

    void Execute() override
    {
        if (mResMan->mDebugLoadDelayMs)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(mResMan->mDebugLoadDelayMs));
        }

        Fg1Resource newRes = Load();

        {
            // Not pending any more means FreeFg1 was called while it loaded, so drop it
            std::unique_lock<std::mutex> lock(mResMan->mLoadingMutex);
            const auto key = std::make_tuple(mLvlId, mPathNumber, mCamNumber);
            if (mResMan->mPendingFg1s.erase(key))
            {
                mResMan->mLoadedFg1s[key] = std::move(newRes);
            }
        }
        mResMan->mResourceLoaded.notify_all();
    }

private:
    Fg1Resource Load()
    {
        FileSystem& fs = mResMan->mFs;
        Fg1Resource newRes;

        // Load the json manifest
        for (const auto& basePath : mResMan->mSearchPaths)
        {
            FileSystem::Path filePath = CamBaseName(basePath, mLvlId, mPathNumber, mCamNumber);
            const std::string jsonStr = fs.LoadToString((filePath.GetPath() + ".json").c_str());
            if (!jsonStr.empty())
            {
                nlohmann::json j = nlohmann::json::parse(jsonStr);
                newRes.mFg1ResBlockCount = j["fg1_block_count"];

                // TODO: Make this more sane later
                for (auto& fg1File : j["layers"])
                {
                    std::string s = fg1File;
                    if (s.find("fg_well") != std::string::npos)
                    {
                        newRes.mFgWell.mImage = LoadPng(fs, filePath.GetPath() + "fg_well.png", mResMan->mSpritePixels);
                    }
                    else if (s.find("bg_well") != std::string::npos)
                    {
                        newRes.mBgWell.mImage = LoadPng(fs, filePath.GetPath() + "bg_well.png", mResMan->mSpritePixels);
                    }
                    else if (s.find("fg") != std::string::npos)
                    {
                        newRes.mFg.mImage = LoadPng(fs, filePath.GetPath() + "fg.png", mResMan->mSpritePixels);
                    }
                    else if (s.find("bg") != std::string::npos)
                    {
                        newRes.mBg.mImage = LoadPng(fs, filePath.GetPath() + "bg.png", mResMan->mSpritePixels);
                    }
                }
                break;
            }
        }
        return newRes;
    }

    ResourceManager* mResMan = nullptr;
    EReliveLevelIds mLvlId;
    u32 mPathNumber = 0;
    u32 mCamNumber = 0;
};

void ResourceManager::PendFg1(EReliveLevelIds lvlId, u32 pathNumber, u32 camNumber)
{
    {
        std::unique_lock<std::mutex> lock(mLoadingMutex);
        const CamCacheKey key = std::make_tuple(lvlId, pathNumber, camNumber);
        if (mLoadedFg1s.count(key) || !mPendingFg1s.insert(key).second)
        {
            // Already loaded or loading
            return;
        }
    }

    mThreadPool->AddJob(std::make_unique<Fg1LoaderJob>(this, lvlId, pathNumber, camNumber));
}

Fg1Resource ResourceManager::LoadFg1(EReliveLevelIds lvlId, u32 pathNumber, u32 camNumber)
{
    const CamCacheKey key = std::make_tuple(lvlId, pathNumber, camNumber);
    {
        // Still loading on a worker thread, wait for it rather than loading it again
        std::unique_lock<std::mutex> lock(mLoadingMutex);
        mResourceLoaded.wait(lock, [&]() { return mPendingFg1s.count(key) == 0; });
        auto it = mLoadedFg1s.find(key);
        if (it != mLoadedFg1s.end())
        {
            return it->second;
        }
    }

    LOG_ERROR("FG1 of camera %d of path %d wasn't pended before calling LoadFg1", camNumber, pathNumber);

    {
        // Pending so the job keeps what it loads
        std::unique_lock<std::mutex> lock(mLoadingMutex);
        mPendingFg1s.insert(key);
    }
    Fg1LoaderJob hack(this, lvlId, pathNumber, camNumber);
    hack.Execute();

    std::unique_lock<std::mutex> lock(mLoadingMutex);
    return mLoadedFg1s[key];
}

void ResourceManager::FreeFg1(EReliveLevelIds lvlId, u32 pathNumber, u32 camNumber)
{
    if (!mSpritePixels)
    {
        return;
    }
    // Like FreeCam
    std::unique_lock<std::mutex> lock(mLoadingMutex);
    const CamCacheKey key = std::make_tuple(lvlId, pathNumber, camNumber);
    mLoadedFg1s.erase(key);
    mPendingFg1s.erase(key);
}

static std::string FontName(FontType fontId)
{
    switch (fontId)
    {
        case FontType::LcdFont:
            return "lcd_font";

        case FontType::PauseMenu:
            return "pause_menu_font";

        default:
            ALIVE_FATAL("Can't load font type %d", static_cast<s32>(fontId));
    }
}

class FontLoaderJob final : public IJob
{
public:
    FontLoaderJob(ResourceManager* pResMan, FontType fontId)
        : mResMan(pResMan), mFontId(fontId)
    {

    }

    void Execute() override
    {
        if (mResMan->mDebugLoadDelayMs)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(mResMan->mDebugLoadDelayMs));
        }

        std::shared_ptr<PngData> png = Load();

        {
            // Missing fonts aren't cached, LoadFont reports them
            std::unique_lock<std::mutex> lock(mResMan->mLoadingMutex);
            if (png)
            {
                mResMan->mLoadedFonts[mFontId] = std::move(png);
            }
            mResMan->mPendingFonts.erase(mFontId);
        }
        mResMan->mResourceLoaded.notify_all();
    }

private:
    std::shared_ptr<PngData> Load()
    {
        FileSystem& fs = mResMan->mFs;
        const std::string fontName = FontName(mFontId);

        auto pPngData = std::make_shared<PngData>();
        std::vector<std::string> searchedPaths;
        for (const auto& basePath : mResMan->mSearchPaths)
        {
            FileSystem::Path filePath(basePath);
            filePath.Append(fontName);

            const std::string pngPath = filePath.GetPath() + ".png";
            searchedPaths.push_back(pngPath);
            if (!fs.FileExists(pngPath.c_str()))
            {
                continue;
            }

            PNGFile pngFile;
            if (pngFile.LoadSprite(fs, pngPath.c_str(), pPngData->mRgba, pPngData->mWidth, pPngData->mHeight, mResMan->mSpritePixels))
            {
                if (mResMan->mSpritePixels)
                {
                    pngFile.LoadMask(fs, pngPath, pPngData->mMask, pPngData->mWidth, pPngData->mHeight);
                }
                return pPngData;
            }
        }

        mResMan->ReportMissingResource("Font \"" + fontName + "\"", std::move(searchedPaths));
        return nullptr;
    }

    ResourceManager* mResMan = nullptr;
    FontType mFontId;
};

void ResourceManager::PendFont(FontType fontId)
{
    {
        std::unique_lock<std::mutex> lock(mLoadingMutex);
        if (mLoadedFonts.count(fontId) || !mPendingFonts.insert(fontId).second)
        {
            // Already loaded or loading
            return;
        }
    }

    mThreadPool->AddJob(std::make_unique<FontLoaderJob>(this, fontId));
}

FontResource ResourceManager::LoadFont(FontType fontId)
{
    bool pended = false;
    {
        // Still loading on a worker thread, wait for it rather than loading it again
        std::unique_lock<std::mutex> lock(mLoadingMutex);
        pended = mPendingFonts.count(fontId) != 0;
        mResourceLoaded.wait(lock, [&]() { return mPendingFonts.count(fontId) == 0; });
        pended = pended || mLoadedFonts.count(fontId) != 0;
    }

    if (!pended)
    {
        LOG_ERROR("Font %d wasn't pended before calling LoadFont", static_cast<s32>(fontId));
        {
            std::unique_lock<std::mutex> lock(mLoadingMutex);
            mPendingFonts.insert(fontId);
        }
        FontLoaderJob hack(this, fontId);
        hack.Execute();
    }

    {
        // A copy, callers used to get their own image and palette from each load
        std::unique_lock<std::mutex> lock(mLoadingMutex);
        auto it = mLoadedFonts.find(fontId);
        if (it != mLoadedFonts.end())
        {
            auto pPngData = std::make_shared<PngData>(*it->second);
            return FontResource(fontId, pPngData);
        }
    }

    // The caller needs the font right now, so (like LoadAnimation) flush and fatally abort
    // immediately instead of waiting for the next loading wait.
    FlushMissingResourceReports();
    return {};
}

class PathsLoaderJob final : public IJob
{
public:
    PathsLoaderJob(ResourceManager* pResMan, EReliveLevelIds lvlId)
        : mResMan(pResMan), mLvlId(lvlId)
    {

    }

    void Execute() override
    {
        if (mResMan->mDebugLoadDelayMs)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(mResMan->mDebugLoadDelayMs));
        }

        auto paths = Load();

        {
            std::unique_lock<std::mutex> lock(mResMan->mLoadingMutex);
            mResMan->mLoadedLevelPaths[mLvlId] = std::move(paths);
            mResMan->mPendingLevelPaths.erase(mLvlId);
        }
        mResMan->mResourceLoaded.notify_all();
    }

private:
    std::vector<std::unique_ptr<BinaryPath>> Load()
    {
        std::vector<std::unique_ptr<BinaryPath>> ret;
        std::vector<std::string> searchedLevelInfoPaths;
        bool foundLevelInfo = false;

        for (const auto& basePath : mResMan->mSearchPaths)
        {
            // TODO: Load level_info.json so we know which path jsons to load for this level
            FileSystem::Path pathDir = PerLvlBasePath(basePath, mLvlId);

            FileSystem::Path levelInfo = pathDir;
            levelInfo.Append("level_info.json");
            searchedLevelInfoPaths.push_back(levelInfo.GetPath());

            const std::string jsonStr = mResMan->mFs.LoadToString(levelInfo);
            if (!jsonStr.empty())
            {
                nlohmann::json j = nlohmann::json::parse(jsonStr);
                // A level from before its music, reverb and Mudokon counts were in it: they are what the original game had for it, added here in memory
                // Only the files that were converted from the original game are filled in from its tables; a mod's level without them gets the defaults
                const bool fromOriginalData = basePath != mResMan->mModPath;
                if (fromOriginalData && PathMeta::UpgradeLevelInfo(j, GetGameType() == GameType::eAo, LvlWithData(mLvlId)))
                {
                    LOG_INFO("Level info of %s is of an older version: its music, reverb and Mudokon counts were added on loading", LvlDirName(mLvlId).c_str());
                }
                const auto& paths = j["paths"];
                for (const auto& path : paths)
                {
                    const std::string pathId = path["path_id"];

                    FileSystem::Path pathJsonFile = pathDir;
                    pathJsonFile.Append(pathId).Append("path.json");
                    const std::string pathJsonStr = mResMan->mFs.LoadToString(pathJsonFile);

                    // level_info.json listed this path so it should exist, and it can only live next
                    // to that level_info.json - there is no other search path to fall back to.
                    if (pathJsonStr.empty())
                    {
                        mResMan->ReportMissingResource("Path " + pathId + " of level \"" + LvlDirName(mLvlId) + "\"", {pathJsonFile.GetPath()});
                        continue;
                    }

                    // TODO: set the res ptrs to the parsed json data
                    // TODO: Handle exception on bad data

                    nlohmann::json pathJson = nlohmann::json::parse(pathJsonStr);

                    // A path from before the placement was in the json (an older mod, say) is placed here, in memory, by the same code the converter
                    // runs; the file is left as it is. One that cannot be understood is refused with the reason rather than spawning things in the wrong place.
                    try
                    {
                        if (PathPlacement::UpgradeToCurrent(pathJson, nullptr, LvlDirName(mLvlId), fromOriginalData ? &PathMeta::UpgradePathByFolderName : nullptr))
                        {
                            LOG_INFO("Path %s is of an older version: its floor-standing things were placed on loading", pathId.c_str());
                        }
                    }
                    catch (const std::exception& e)
                    {
                        mResMan->ReportMissingResource("Path " + pathId + " of level \"" + LvlDirName(mLvlId) + "\" is of an older version that cannot be upgraded (" + e.what() + ")", {pathJsonFile.GetPath()});
                        continue;
                    }
                    LOG_INFO("Cam count %zu", pathJson["map"]["cameras"].size());

                    auto pathBuffer = std::make_unique<BinaryPath>(pathJsonFile.GetPath(), pathJson["map"]["path_id"]);
                    pathBuffer->CreateFromJson(pathJson);
                    // The level's own, then what the path says of itself (an ender's path has its own music)
                    pathBuffer->SetLevelInfo(j);
                    pathBuffer->SetLevelInfo(pathJson["map"]);

                    PathSoundInfo& soundInfo = *pathBuffer->GetSoundInfo();
                    const ResourceManager::SoundThemeInfo& themeInfo = mResMan->LoadSoundThemeInfo(soundInfo.mSoundTheme);
                    soundInfo.mVhFile = themeInfo.mVhFile;
                    soundInfo.mVbFile = themeInfo.mVbFile;
                    soundInfo.mSeqFiles = themeInfo.mSeqFiles;

                    ret.emplace_back(std::move(pathBuffer));
                }
                foundLevelInfo = true;
                break;
            }
        }

        if (!foundLevelInfo)
        {
            mResMan->ReportMissingResource("Level info of level \"" + LvlDirName(mLvlId) + "\"", std::move(searchedLevelInfoPaths));
        }

        return ret;
    }

    ResourceManager* mResMan = nullptr;
    EReliveLevelIds mLvlId;
};

void ResourceManager::PendPaths(EReliveLevelIds lvlId)
{
    {
        std::unique_lock<std::mutex> lock(mLoadingMutex);
        if (mLoadedLevelPaths.count(lvlId) || !mPendingLevelPaths.insert(lvlId).second)
        {
            // Already loaded or loading
            return;
        }
    }

    mThreadPool->AddJob(std::make_unique<PathsLoaderJob>(this, lvlId));
}

std::vector<std::unique_ptr<BinaryPath>> ResourceManager::LoadPaths(EReliveLevelIds lvlId)
{
    {
        // Still loading on a worker thread, wait for it rather than loading it again
        std::unique_lock<std::mutex> lock(mLoadingMutex);
        mResourceLoaded.wait(lock, [&]() { return mPendingLevelPaths.count(lvlId) == 0; });
        auto it = mLoadedLevelPaths.find(lvlId);
        if (it != mLoadedLevelPaths.end())
        {
            auto paths = std::move(it->second);
            mLoadedLevelPaths.erase(it);
            return paths;
        }
    }

    LOG_ERROR("Paths of level %d weren't pended before calling LoadPaths", static_cast<s32>(lvlId));
    PathsLoaderJob hack(this, lvlId);
    hack.Execute();

    std::unique_lock<std::mutex> lock(mLoadingMutex);
    auto paths = std::move(mLoadedLevelPaths[lvlId]);
    mLoadedLevelPaths.erase(lvlId);
    return paths;
}

// Doesn't report anything itself - callers decide whether an empty result is fatal right now
// (LoadSoundFile) or just gets recorded for later (LoadSoundThemeInfo, see there).
static std::vector<u8> FindSoundFile(FileSystem& fs, const std::vector<std::string>& searchPaths, const char_type* pFileName, const std::string& soundTheme, std::vector<std::string>& searchedPaths)
{
    for (const auto& basePath : searchPaths)
    {
        FileSystem::Path soundFilePath(basePath);
        soundFilePath.Append("sounds").Append(soundTheme).Append(pFileName);
        searchedPaths.push_back(soundFilePath.GetPath());
        auto vec = fs.LoadToVec(soundFilePath.GetPath().c_str());
        if (!vec.empty())
        {
            return vec;
        }
    }
    return {};
}

static std::string DescribeSoundFile(const std::string& fileName, const std::string& soundTheme)
{
    return "Sound file \"" + fileName + "\" of sound theme \"" + soundTheme + "\"";
}

class SoundFileLoaderJob final : public IJob
{
public:
    SoundFileLoaderJob(ResourceManager* pResMan, const std::string& fileName, const std::string& soundTheme)
        : mResMan(pResMan), mFileName(fileName), mSoundTheme(soundTheme)
    {

    }

    void Execute() override
    {
        if (mResMan->mDebugLoadDelayMs)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(mResMan->mDebugLoadDelayMs));
        }

        std::vector<std::string> searchedPaths;
        std::vector<u8> data;
        if (const Ps1SoundData* pPs1 = mResMan->GetPs1SoundData())
        {
            // The PS1's file where it has one (a SEQ comes from the BSQ of the theme's LVL)
            if (mFileName.size() > 4 && mFileName.compare(mFileName.size() - 4, 4, ".SEQ") == 0)
            {
                data = pPs1->ReadSeq(mFileName, mResMan->LoadSoundThemeInfo(mSoundTheme).mVhFile);
            }
            else
            {
                data = pPs1->ReadFile(mFileName);
            }
        }
        if (data.empty())
        {
            data = FindSoundFile(mResMan->mFs, mResMan->mSearchPaths, mFileName.c_str(), mSoundTheme, searchedPaths);
        }
        if (data.empty())
        {
            mResMan->ReportMissingResource(DescribeSoundFile(mFileName, mSoundTheme), std::move(searchedPaths));
        }

        {
            // Missing files aren't cached, LoadSoundFile reports them
            std::unique_lock<std::mutex> lock(mResMan->mLoadingMutex);
            const auto key = std::make_pair(mSoundTheme, mFileName);
            if (!data.empty())
            {
                mResMan->mLoadedSoundFiles[key] = std::move(data);
            }
            mResMan->mPendingSoundFiles.erase(key);
        }
        mResMan->mResourceLoaded.notify_all();
    }

private:
    ResourceManager* mResMan = nullptr;
    std::string mFileName;
    std::string mSoundTheme;
};

void ResourceManager::PendSoundFile(const std::string& fileName, const std::string& soundTheme)
{
    {
        std::unique_lock<std::mutex> lock(mLoadingMutex);
        const SoundFileKey key = std::make_pair(soundTheme, fileName);
        if (mLoadedSoundFiles.count(key) || !mPendingSoundFiles.insert(key).second)
        {
            // Already loaded or loading
            return;
        }
    }

    mThreadPool->AddJob(std::make_unique<SoundFileLoaderJob>(this, fileName, soundTheme));
}

std::vector<u8> ResourceManager::LoadSoundFile(const std::string& fileName, const std::string& soundTheme)
{
    const SoundFileKey key = std::make_pair(soundTheme, fileName);
    bool pended = false;
    {
        // Still loading on a worker thread, wait for it rather than loading it again
        std::unique_lock<std::mutex> lock(mLoadingMutex);
        pended = mPendingSoundFiles.count(key) != 0;
        mResourceLoaded.wait(lock, [&]() { return mPendingSoundFiles.count(key) == 0; });
        auto it = mLoadedSoundFiles.find(key);
        if (it != mLoadedSoundFiles.end())
        {
            std::vector<u8> data = std::move(it->second);
            mLoadedSoundFiles.erase(it);
            return data;
        }
    }

    if (!pended)
    {
        LOG_ERROR("Sound file %s wasn't pended before calling LoadSoundFile", fileName.c_str());
        SoundFileLoaderJob hack(this, fileName, soundTheme);
        hack.Execute();

        std::unique_lock<std::mutex> lock(mLoadingMutex);
        auto it = mLoadedSoundFiles.find(key);
        if (it != mLoadedSoundFiles.end())
        {
            std::vector<u8> data = std::move(it->second);
            mLoadedSoundFiles.erase(it);
            return data;
        }
    }

    // Missing. The callers (VH/VB/SEQ loading) dereference the data straight away, so like
    // LoadAnimation flush and fatally abort immediately instead of waiting for the next
    // loading wait.
    FlushMissingResourceReports();
    return {};
}

const ResourceManager::SoundThemeInfo& ResourceManager::LoadSoundThemeInfo(const std::string& soundTheme)
{
    // References to std::map entries stay valid after the lock is released
    std::unique_lock<std::mutex> lock(mSoundThemeInfoMutex);
    const auto existing = mSoundThemeInfoCache.find(soundTheme);
    if (existing != mSoundThemeInfoCache.end())
    {
        return existing->second;
    }

    SoundThemeInfo info;
    std::vector<std::string> searchedPaths;
    const std::vector<u8> bytes = FindSoundFile(mFs, mSearchPaths, "sound_info.json", soundTheme, searchedPaths);
    if (!bytes.empty())
    {
        const nlohmann::json j = nlohmann::json::parse(bytes.begin(), bytes.end());
        j.at("vh_file").get_to(info.mVhFile);
        j.at("vb_file").get_to(info.mVbFile);
        j.at("seq_files").get_to(info.mSeqFiles);
    }
    else
    {
        LOG_ERROR("Missing sound_info.json for sound theme '%s'", soundTheme.c_str());

        // Report only, no flush: our caller (PendPaths' job) runs on a worker thread, where a
        // modal + abort isn't safe - the game's callers flush right after LoadPaths on the main
        // thread.
        ReportMissingResource("Sound info of sound theme \"" + soundTheme + "\"", std::move(searchedPaths));
    }

    return mSoundThemeInfoCache.emplace(soundTheme, std::move(info)).first->second;
}


void ResourceManager::ReportMissingResource(std::string description, std::vector<std::string> searchedPaths)
{
    std::unique_lock<std::mutex> lock(mMissingResourcesMutex);
    mMissingResources.push_back({std::move(description), std::move(searchedPaths)});
}

void ResourceManager::FlushMissingResourceReports()
{
    std::vector<MissingResourceReport> reports;
    {
        std::unique_lock<std::mutex> lock(mMissingResourcesMutex);
        if (mMissingResources.empty())
        {
            return;
        }
        reports = std::move(mMissingResources);
        mMissingResources.clear();
    }

    std::string message = "The following resources should exist but could not be found:\n";
    for (const auto& report : reports)
    {
        message += "\n" + report.mDescription + "\nSearched (in order):\n";
        for (const auto& path : report.mSearchedPaths)
        {
            message += "  " + path + "\n";
        }
    }

    LOG_ERROR("%s", message.c_str());

    // A batch listing every location searched for several missing resources can easily be
    // longer than ALIVE_FATAL's stack buffer - it falls back to a heap one sized to fit rather
    // than truncating, so passing the whole message through here is safe.
    ALIVE_FATAL("%s", message.c_str());
}


s32 ResourceManager::SEQ_HashName(const char_type* seqFileName)
{
    // Clamp max len
    size_t seqFileNameLength = strlen(seqFileName) - 1;
    if (seqFileNameLength > 8)
    {
        seqFileNameLength = 8;
    }

    // Iterate each s8 to calculate hash
    u32 hashId = 0;
    for (size_t index = 0; index < seqFileNameLength; index++)
    {
        char_type letter = seqFileName[index];
        if (letter == '.')
        {
            break;
        }

        const u32 temp = 10 * hashId;
        if (letter < '0' || letter > '9')
        {
            if (letter >= 'a')
            {
                if (letter <= 'z')
                {
                    letter -= ' ';
                }
            }
            hashId = letter % 10 + temp;
        }
        else
        {
            hashId = index || letter != '0' ? temp + letter - '0' : temp + 9;
        }
    }
    return hashId;
}

bool ResourceManager::LookUp(const AnimCacheKey& key, AnimResource& res)
{
    auto it = mLoadedAnimations.find(key);
    if (it == std::end(mLoadedAnimations))
    {
        return false;
    }

    auto jsonPtr = it->second.mAnimAttributes.lock();
    auto pngPtr = it->second.mAnimPng.lock();
    if (!jsonPtr || !pngPtr)
    {
        // Freed
        mLoadedAnimations.erase(it);
        return false;
    }

    res = AnimResource(key.second, jsonPtr, pngPtr);
    res.mUniqueId = it->second.mAnimUniqueId;
    res.mTheme = key.first;
    return true;
}
