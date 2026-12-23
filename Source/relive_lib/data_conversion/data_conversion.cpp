#include "stdafx.h"
#include "data_conversion.hpp"
#include "FmvList.hpp"
#include "GameConfig.hpp"
#include "LegacyOutputs.hpp"
#include "PathMeta.hpp"
#include "PathAreaBoards.hpp"
#include "PathPlacement.hpp"
#include "file_system.hpp"
#include "../../AliveLibAO/PathData.hpp"
#include "original_tables/AEOriginalTables.hpp"
#include "original_tables/AOOriginalTables.hpp"
#include "../../AliveLibAO/Path.hpp"
#include "../../relive_lib/Font.hpp"
#include "../AnimResources.hpp"
#include "../Animation.hpp"
#include "../MapWrapper.hpp"
#include <algorithm>
#include <cctype>

#include "nlohmann/json.hpp"
#include "LvlReader.hpp"
#include "CamConverter.hpp"
#include "PathCamerasEnumerator.hpp"
#include "FG1PngReader.hpp"
#include "../Collisions.hpp"
#include "AnimationConverter.hpp"
#include "SpritePageWriter.hpp"
#include "relive_tlvs_conversion.hpp"
#include "Collisions.hpp"
#include "AnimConversionInfo.hpp"
#include "PaletteFit.hpp"
#include "../SpriteMask.hpp"
#include "PNGFile.hpp"
#include "AOSaveConverter.hpp"
#include "AESaveConverter.hpp"
#include "../BinaryPath.hpp"
#include "../../relive_lib/ResourceManager.hpp"
#include "fmv_converter.hpp"
#include "file_system.hpp"
#include "ThreadPool.hpp"
#include "TLVConverter.hpp"
#include "../Themes.hpp"
#include "CollisionLineConverter.hpp"
#include "PathDataExtensionsTypes.hpp"
#include "../../AliveLibAO/DemoPlayback.hpp"
#include "AOSaveSerialization.hpp"
#include "string_util.hpp"
#include <chrono>
#include <thread>

// levels that have a different level id but are part of the same .lvl file
static bool IsCombinedEnderLevel(::LevelIds levelId)
{
    return levelId == ::LevelIds::eMudancheeVault_Ender_7 ||
           levelId == ::LevelIds::eMudomoVault_Ender_11 ||
           levelId == ::LevelIds::eBarracks_Ender_13 ||
           levelId == ::LevelIds::eBonewerkz_Ender_14 ||
           levelId == ::LevelIds::eFeeCoDepot_Ender_12;
}

// couldn't come up with a better name but the idea is that we take a non ender level id
// and convert it to the ender id if it's an ender path id.
// this is needed during sound conversion so we can obtain the correct sound file for the current path.
static EReliveLevelIds GetLevelIdFromPathId(EReliveLevelIds levelId, u32 pathId)
{
    return PathMeta::RecordLevel(levelId, pathId);
}

static bool ReadLvlFileInto(LvlReader& archive, const char_type* fileName, std::vector<u8>& fileBuffer)
{
    if (!archive.ReadFileInto(fileBuffer, fileName))
    {
        fileBuffer.clear();
        return false;
    }
    return true;
}

static void to_json(nlohmann::json& j, const CameraEntry& p)
{
    j = nlohmann::json{
        {"x", p.mX},
        {"y", p.mY},
        {"id", p.mId}, // TODO: Can probably get rid of this in the future
        {"name", p.mName},
    };
}

// vh_file/vb_file/seq_files live once per theme in sounds/<theme>/sound_info.json (written by
// ConvertPath below) rather than being duplicated into every path.json that shares the theme.
static void to_json(nlohmann::json& j, const PathSoundInfo& p)
{
    j = nlohmann::json{
        {"sound_theme", p.mSoundTheme},
    };
}

bool SaveJson(const nlohmann::json& j, FileSystem& fs, const char_type* path)
{
    std::string jsonStr = j.dump(4);

    std::vector<u8> data;
    data.resize(jsonStr.length());
    data.assign(jsonStr.begin(), jsonStr.end());
    return fs.Save(path, data);
}

bool SaveJson(const nlohmann::json& j, FileSystem& fs, const FileSystem::Path& path)
{
    return SaveJson(j, fs, path.GetPath().c_str());
}

namespace AO { 
extern OpenSeqHandle g_SeqTable_4C9E70[165];
}
extern SeqHandleTable sSeqData;

static void HashBSQTable(OpenSeqHandle* pTable, s32 size)
{
    for (s32 i = 0; i < size; i++)
    {
        if (pTable[i].field_0_mBsqName)
        {
            pTable[i].field_4_generated_res_id = ResourceManager::SEQ_HashName(pTable[i].field_0_mBsqName);
        }
    }
}

static const char_type* FileNameFromSEQId(OpenSeqHandle* pTable, s32 size, s32 id)
{
    for (s32 i = 0; i < size; i++)
    {
        if (pTable[i].field_4_generated_res_id == id)
        {
            return pTable[i].field_0_mBsqName;
        }
    }
    ALIVE_FATAL("Unknown SEQ id");
}

static std::vector<std::string> ConvertBSQ(const FileSystem::Path& dataDir, const char_type* pBSQName, LvlReader& lvlReader, bool isAo)
{
    auto bsqData = lvlReader.ReadFile(pBSQName);
    if (!bsqData)
    {
        ALIVE_FATAL("Missing BSQ");
    }

    static bool seqNamesHashed = false;
    if (!seqNamesHashed)
    {
        if (isAo)
        {
            HashBSQTable(AO::g_SeqTable_4C9E70, ALIVE_COUNTOF(AO::g_SeqTable_4C9E70));
        }
        else
        {
            HashBSQTable(sSeqData.mSeqs, ALIVE_COUNTOF(sSeqData.mSeqs));
        }
        seqNamesHashed = true;
    }

    std::vector<std::string> seqs;
    ChunkedLvlFile bsq(*bsqData);
    for (u32 i = 0u; i < bsq.ChunkCount(); i++)
    {
        const LvlFileChunk& chunk = bsq.ChunkAt(i);
        if (chunk.Header().mResourceType == ResourceManager::Resource_Seq)
        {
            const char_type* pSeqName = nullptr;
            if (isAo)
            {
                pSeqName = FileNameFromSEQId(AO::g_SeqTable_4C9E70, ALIVE_COUNTOF(AO::g_SeqTable_4C9E70), chunk.Header().field_C_id);
            }
            else
            {
                pSeqName = FileNameFromSEQId(sSeqData.mSeqs, ALIVE_COUNTOF(sSeqData.mSeqs), chunk.Header().field_C_id);
            }
            seqs.push_back(pSeqName);

            FileSystem::Path filePath = dataDir;
            filePath.Append(pSeqName);

            FileSystem fs;
            fs.Save(filePath, chunk.Data());
        }
    }
    return seqs;
}

// Level dirs live under a "levels" layer (dataDir/levels/<levelName>/...) rather than as direct
// children of dataDir, so the editor/engine can enumerate "what levels exist" without also
// seeing animations/fmvs/palettes/sounds/etc - all of which stay as direct dataDir children.
template <typename LevelIdType>
static FileSystem::Path LevelDir(const FileSystem::Path& dataDir, LevelIdType lvlIdx)
{
    FileSystem::Path p = dataDir;
    p.Append("levels").Append(ToString(lvlIdx));
    return p;
}

// VH/VB/SEQ sound files live under a shared, level-identity-independent sounds/<theme>/ dir
// (dataDir/sounds/<theme>/...) so a mod can point a path's sound_info at any theme - its own, or
// one it doesn't have and falls back to the base game's (see ResourceManager::
// LoadSoundFile) - rather than being forced to duplicate a whole level just to reuse its sounds.
static FileSystem::Path SoundsThemeDir(const FileSystem::Path& dataDir, const std::string& theme)
{
    FileSystem::Path p = dataDir;
    p.Append("sounds").Append(theme);
    return p;
}

static void ConvertDemo(FileSystem& fs, const std::string& fileName, const FileSystem::Path& dataDir, LvlReader& lvlReader, std::vector<u8>& fileBuffer, bool isAo)
{
    ReadLvlFileInto(lvlReader, fileName.c_str(), fileBuffer);

    // In the game's own data, not the game directory: that's where the saves are, which the load menus list
    FileSystem::Path demosDir = dataDir;
    demosDir.Append(DataConversion::DataVersions::kDemosDir);

    fs.CreateDirectory(demosDir);

    nlohmann::json commandsArray = nlohmann::json::array();

    const u32* pData = reinterpret_cast<const u32*>(fileBuffer.data() + sizeof(ResourceHeader));

    u32 idx;
    if (isAo)
    {
        auto pSaveData = reinterpret_cast<const AO::AOData::SaveData*>(fileBuffer.data() + sizeof(ResourceHeader));
        AOSaveConverter saveConverter;
        auto convSave = saveConverter.Convert(*pSaveData);

        // Zero out bly data because it is no longer in sync with OG's path tlv's since we removed all unused ones.
        // NOTE: Some demo's crash! Figure out if it has something to do with this or if it's caused by something else.
        memset(convSave.field_2B0_pSaveBuffer + sizeof(gSwitchStates.mData), 0, sizeof(convSave.field_2B0_pSaveBuffer) - sizeof(gSwitchStates.mData));

        nlohmann::json saveJson;
        to_json(saveJson, convSave);

        u32 demoId = std::stoi(fileName.substr(6, 2));

        char_type name[32];
        sprintf(name, "ATTR%04d.SAV.json", demoId);
        FileSystem::Path savePath = demosDir;
        savePath.Append(name);
        SaveJson(saveJson, fs, savePath);
        // Where an older conversion put it
        std::remove(name);
        idx = 2051; // skip save game data in demo file + random seed?
    }
    else
    {
        idx = 2; // skip random seed data?
    }


    for (;;)
    {
        if (idx >= fileBuffer.size())
        {
            ALIVE_FATAL("Trying to read demo playback file buffer out of bounds. (expected tmp & 0x8000 before end)");
        }

        nlohmann::json commandObj = nlohmann::json::object();

        u32 tmp = pData[idx++];

        u32 commandBits = tmp >> 16;
        u32 commandDuration = tmp & 0xFFFF;

        commandObj["command_bits"] = commandBits;
        commandObj["command_duration"] = commandDuration;

        commandsArray.push_back(commandObj);

        // End demo/quit command
        // Important: this needs to be tmp and can't be command or else we exit the loop too early! 
        if (tmp & 0x8000)
        {
            break;
        }
    }

    nlohmann::json playbackJson =
    {
        {"commands", commandsArray}
    };

    FileSystem::Path playbackPath = demosDir;
    playbackPath.Append(fileName + ".json");
    SaveJson(playbackJson, fs, playbackPath);
    // Where an older conversion put it
    std::remove((fileName + ".json").c_str());
}

template <typename LevelIdType>
static void SaveFileFromLvlDirect(const char_type* pFileName, const FileSystem::Path& dataDir, LvlReader& lvlReader, LevelIdType lvlIdxAsLvl, std::vector<u8>& fileBuffer)
{
    ReadLvlFileInto(lvlReader, pFileName, fileBuffer);

    FileSystem::Path filePath = LevelDir(dataDir, lvlIdxAsLvl);

    FileSystem fs;
    fs.CreateDirectory(filePath);
    filePath.Append(pFileName);

    fs.Save(filePath, fileBuffer);
}

static void SetCollisionInfoFromPathExt(CollisionInfo& pColInfo, PerPathExtension* pathExt)
{
    pColInfo.mLeft = 0;
    pColInfo.mRight = 0;
    pColInfo.mTop = static_cast<s16>(pathExt->mXSize * pathExt->mGridWidth);
    pColInfo.mBottom = static_cast<s16>(pathExt->mYSize * pathExt->mGridHeight);
    pColInfo.mCollisionOffset = pathExt->mCollisionOffset;
    pColInfo.mNumCollisionItems = pathExt->mNumCollisionLines;
    pColInfo.mGridWidth = pathExt->mGridWidth;
    pColInfo.mGridHeight = pathExt->mGridHeight;
}

template <typename TlvType, typename LevelIdType>
static void ConvertPath(FileSystem& fs, const FileSystem::Path& path, const LvlFileChunk& pathBndChunk, EReliveLevelIds reliveLvl, LevelIdType lvlIdx, LvlReader& lvlReader, std::vector<u8>& fileBuffer, bool isAo, PerPathExtension* pPathExt, ConversionProgress& progress)
{
    auto level = (isAo ? ToString(MapWrapper::ToAO(reliveLvl)) : ToString(MapWrapper::ToAE(reliveLvl)));
    LOG_INFO("Converting: %s; path %d", level, pathBndChunk.Id());

    s32 width = 0;
    s32 height = 0;
    CollisionInfo collisionInfo = {};
    s32 indexTableOffset = 0;
    s32 objectOffset = 0;
    u8 overlayId = 0;

    if (pPathExt)
    {
        width = pPathExt->mXSize;
        height = pPathExt->mYSize;

        objectOffset = pPathExt->mObjectOffset;
        indexTableOffset = pPathExt->mIndexTableOffset;

        SetCollisionInfoFromPathExt(collisionInfo, pPathExt);
    }
    else
    {
        if (isAo)
        {
            const AO::PathBlyRec* pBlyRec = AO::Path_Get_Bly_Record(reliveLvl, static_cast<u16>(pathBndChunk.Id()));

            // Save cameras and map objects
            width = (pBlyRec->mPathData->mTop - pBlyRec->mPathData->mLeft) / pBlyRec->mPathData->mGridWidth;
            height = (pBlyRec->mPathData->mBottom - pBlyRec->mPathData->mRight) / pBlyRec->mPathData->mGridHeight;
            collisionInfo = *pBlyRec->mCollisionData;
            indexTableOffset = pBlyRec->mPathData->mObjectIndexTableOffset;
            objectOffset = pBlyRec->mPathData->mObjectOffset;
            overlayId = pBlyRec->mOverlayId & 0xFF;
        }
        else
        {
            const relive::PathBlyRec* pBlyRec = ::Path_Get_Bly_Record(reliveLvl, static_cast<u16>(pathBndChunk.Id()));

            // Save cameras and map objects
            width = (pBlyRec->mPathData->mTop - pBlyRec->mPathData->mLeft) / pBlyRec->mPathData->mGridWidth;
            height = (pBlyRec->mPathData->mBottom - pBlyRec->mPathData->mRight) / pBlyRec->mPathData->mGridHeight;
            collisionInfo = *pBlyRec->mCollisionData;
            indexTableOffset = pBlyRec->mPathData->mObjectIndexTableOffset;
            objectOffset = pBlyRec->mPathData->mObjectOffset;
            overlayId = pBlyRec->mOverlayId & 0xFF;
        }
    }

    nlohmann::json camerasArray = nlohmann::json::array();
    PathCamerasEnumerator cameraEnumerator(width, height, pathBndChunk.Data());
    cameraEnumerator.Enumerate([&](const CameraEntry& tmpCamera)
                               {
        // Save map objects
        nlohmann::json mapObjectsArray = nlohmann::json::array();
        const u32 indexTableIdx = To1dIndex(width, tmpCamera.mX, tmpCamera.mY);
        //LOG_INFO(indexTableIdx);
        ConvertPathTLVs<TlvType>(mapObjectsArray, pathBndChunk.Id(), lvlIdx, indexTableOffset, objectOffset, pathBndChunk.Data(), indexTableIdx, overlayId);

        // Its possible to have a camera with no objects (-1 index table)
        // But its also possible to have a blank camera with objects (blank camera name, non -1 index table)
        if (!tmpCamera.mName.empty() || !mapObjectsArray.empty())
        {
            // Chop the camera name down to just the camera number MIP01C36 -> 36
            CameraEntry updatedName = tmpCamera;
            if (!updatedName.mName.empty())
            {
                updatedName.mName = std::to_string(std::stoi(updatedName.mName.substr(6)));
            }

            nlohmann::json camJson;
            to_json(camJson, updatedName);
            camJson["map_objects"] = mapObjectsArray;
            camerasArray.push_back(camJson);
        } });

    // Save collisions
    nlohmann::json collisionsArray = nlohmann::json::array();
    ConvertPathCollisions(collisionsArray, collisionInfo, pathBndChunk.Data(), isAo);

    // Save sound info (per path rather than per LVL) - VH/VB/SEQ all live in a shared
    // sounds/<theme>/ dir (not this path's own level dir - see SoundsThemeDir), so a mod can
    // point a path at any theme, including one it doesn't have a copy of itself (falls back to
    // the base game's, see ResourceManager::LoadSoundFile). The theme is the level a
    // path's sound actually comes from - for AE's combined "ender" paths that's not the same as
    // the path's own level dir, so reuse the same GetLevelIdFromPathId selection sound loading
    // already needs, so an ender path shares its theme with its non-ender counterpart instead of
    // getting a separate copy of the same sounds.
    PathSoundInfo soundInfo;
    std::string soundTheme;
    if (isAo)
    {
        const AO::SoundBlockInfo* pSoundBlock = AO::Path_Get_MusicInfo(reliveLvl);
        soundInfo.mVhFile = pSoundBlock->mVabHeaderName;
        soundInfo.mVbFile = pSoundBlock->mVabBodyName;
        soundTheme = ToString(MapWrapper::ToAO(reliveLvl));
        soundInfo.mSeqFiles = ConvertBSQ(SoundsThemeDir(path, soundTheme), AO::Path_Get_BsqFileName(reliveLvl), lvlReader, isAo);
    }
    else
    {
        EReliveLevelIds soundLevel = GetLevelIdFromPathId(reliveLvl, pathBndChunk.Id());
        const relive::SoundBlockInfo* pSoundBlock = Path_Get_MusicInfo(soundLevel);

        // TODO: Convert to AO format instead of using sounds.dat for now (in the vh/vb/bsq copy)
        soundInfo.mVhFile = pSoundBlock->mVabHeaderName;
        soundInfo.mVbFile = pSoundBlock->mVabBodyName;
        soundTheme = ToString(MapWrapper::ToAE(soundLevel));

        soundInfo.mSeqFiles = ConvertBSQ(SoundsThemeDir(path, soundTheme), Path_Get_BsqFileName(soundLevel), lvlReader, isAo);

        // TODO
        //Path_Get_BackGroundMusicId(reliveLvl);
        //Path_Get_Reverb(reliveLvl);

        // TODO: Makes more sense to calculate this on loading by summing up the mud count(s)?
        //Path_GetMudsInLevel(reliveLvl, pathBndChunk.Id());
    }
    soundInfo.mSoundTheme = soundTheme;

    {
        const FileSystem::Path soundsDir = SoundsThemeDir(path, soundTheme);
        fs.CreateDirectory(soundsDir);
        for (const std::string& vabFile : {soundInfo.mVhFile, soundInfo.mVbFile})
        {
            ReadLvlFileInto(lvlReader, vabFile.c_str(), fileBuffer);
            FileSystem::Path filePath = soundsDir;
            filePath.Append(vabFile);
            fs.Save(filePath, fileBuffer);
        }

        // Every path sharing this theme writes the same sound_info.json (see the "OK: every
        // (theme, vb_file, vh_file) triple has exactly one seq_files set" invariant this
        // relies on) - so it's fine for a later path to just overwrite an earlier one's copy.
        const nlohmann::json soundInfoJson = {
            {"vh_file", soundInfo.mVhFile},
            {"vb_file", soundInfo.mVbFile},
            {"seq_files", soundInfo.mSeqFiles},
        };
        FileSystem::Path soundInfoJsonPath = soundsDir;
        soundInfoJsonPath.Append("sound_info.json");
        SaveJson(soundInfoJson, fs, soundInfoJsonPath);
    }

    if (!isAo)
    {
        PathAreaBoards::ToCameras(camerasArray, pathBndChunk.Id());
    }

    nlohmann::json j = {
        {"path_version", DataConversion::DataVersions::LatestVersion().mPathVersion},
        {"game", isAo ? "AO" : "AE"},
        {"map", {
            {"path_id", pathBndChunk.Id()}, // TODO: Try to remove this in the future, ids make adding new paths a bit more tricky
            {"cameras", camerasArray},
            {"collisions", collisionsArray},
            {"sound_info", soundInfo},
        }}
    };

    // The size of the camera grid and the throwable, which the engine reads from here (see PathMeta.hpp)
    {
        nlohmann::json& jmap = j["map"];
        if (pPathExt)
        {
            jmap["x_size"] = width;
            jmap["y_size"] = height;
            jmap["grid_width"] = pPathExt->mGridWidth;
            jmap["grid_height"] = pPathExt->mGridHeight;
            jmap["throwable"] = "none";
        }
        else
        {
            PathMeta::WritePathKeys(jmap, isAo, reliveLvl, static_cast<u16>(pathBndChunk.Id()));
            // And the keys of the objects the original games' code treated differently in one level
            PathMeta::WriteObjectKeys(j, isAo, reliveLvl, false);
        }
    }

    // The switches of the story the original games' code set where a TLV was
    PathMeta::WriteStorySwitches(j, isAo, reliveLvl);

    // Where each floor-standing thing stands is worked out here, once (see PathPlacement.hpp)
    PathPlacement::Report placementReport;
    PathPlacement::PlaceOriginals(j, &placementReport);

    FileSystem::Path pathJsonFile = LevelDir(path, lvlIdx);
    pathJsonFile.Append(std::to_string(pathBndChunk.Id()));
    fs.CreateDirectory(pathJsonFile);

    // The conversion report: what was placed where, with the reason for what has no floor and the authoring fixes used
    {
        FileSystem::Path reportFile = pathJsonFile;
        reportFile.Append("placement_report.tsv");
        const std::string text = placementReport.ToTsv();
        fs.Save(reportFile, std::vector<u8>(text.begin(), text.end()));
    }
    if (!placementReport.mProblems.empty())
    {
        for (const std::string& problem : placementReport.mProblems)
        {
            LOG_ERROR("Placement report: %s", problem.c_str());
        }
        ALIVE_FATAL("The placement report of %s path %d has problems: see placement_report.tsv next to its path.json and the log", level, static_cast<s32>(pathBndChunk.Id()));
    }

    pathJsonFile.Append("path.json");
    SaveJson(j, fs, pathJsonFile);

    progress.AddCompleted(ConversionCategory::Paths, 1);
    progress.ReportItemFinished(std::string(level) + "/" + std::to_string(pathBndChunk.Id()));
}


template <typename LevelIdType>
static void SaveLevelInfoJson(const FileSystem::Path& dataDir, EReliveLevelIds reliveLvl, LevelIdType lvlIdxAsLvl, FileSystem& fs, const ChunkedLvlFile& pathBndFile, bool isAo)
{
    // No separate "paths" subdir under the level - a level's content already *is* its paths (see
    // LevelDir), so that layer was purely redundant nesting.
    FileSystem::Path pathDir = LevelDir(dataDir, lvlIdxAsLvl);
    fs.CreateDirectory(pathDir);

    FileSystem::Path pathJsonFile = pathDir;
    pathJsonFile.Append("level_info.json");

    nlohmann::json jsonPathFilesArray;

    // Convert hard coded path data json
    for (u32 j = 0; j < pathBndFile.ChunkCount(); j++)
    {
        const LvlFileChunk& pathBndChunk = pathBndFile.ChunkAt(j);
        if (pathBndChunk.Header().mResourceType == ResourceManager::Resource_Path)
        {
            nlohmann::json pathInfoObj = nlohmann::json::object();

            std::string pathId = std::to_string(pathBndChunk.Header().field_C_id);
            pathInfoObj["path_id"] = pathId;

            // Write out what paths exist so the game knows what files to load
            jsonPathFilesArray.push_back(pathInfoObj);
        }
    }

    nlohmann::json levelKeys = nlohmann::json::object();
    PathMeta::WriteLevelKeys(levelKeys, isAo, reliveLvl);

    // TODO: Colour tints per object in this lvl

    // TODO: Music info - incl each SEQ name
    /*
    AO::SoundBlockInfo* pSoundBlock = AO::Path_Get_MusicInfo(reliveLvl);
    pSoundBlock->
    */

    nlohmann::json j = levelKeys;
    j["paths"] = jsonPathFilesArray;

    SaveJson(j, fs, pathJsonFile);
}

extern PalRecConversionInfo kPalConversionInfo[18];

static void LogNonConvertedPals(bool isAo)
{
    for (auto& rec : kPalConversionInfo)
    {
        if (!rec.mConverted)
        {
            const auto palDetails = isAo ? AO::PalRec(rec.mPalId) : PalRec(rec.mPalId);
            if (palDetails.mBanName)
            {
                LOG_INFO("MISSING PAL: %s", ToString(rec.mPalId));
            }
        }
    }
}

static void ConvertPals(std::vector<u8>& fileBuffer, LvlReader& lvlReader, bool isAo, ConversionProgress& progress)
{
    for (auto& rec : kPalConversionInfo)
    {
        if (!rec.mConverted)
        {
            const auto palDetails = isAo ? AO::PalRec(rec.mPalId) : PalRec(rec.mPalId);
            if (palDetails.mBanName)
            {
                // Not every file is in every LVL - we might get it from a later LVL
                if (ReadLvlFileInto(lvlReader, palDetails.mBanName, fileBuffer))
                {
                    // A BAN/BND can have multiple chunks, make sure we pick the right one
                    ChunkedLvlFile palFile(fileBuffer);
                    for (u32 i = 0; i < palFile.ChunkCount(); i++)
                    {
                        const auto& res = palFile.ChunkAt(i);
                        if (res.Header().mResourceType == ResourceManager::Resource_Palt && static_cast<s32>(res.Header().field_C_id) == palDetails.mResourceId)
                        {
                            LOG_INFO("Converting PAL: %s", ToString(rec.mPalId));

                            const auto& palData = res.Data();
                            u32 palLen = *reinterpret_cast<const u32*>(palData.data());
                            const u16* pPalData = reinterpret_cast<const u16*>(palData.data()) + 2;

                            // Fitted to the sprite's palette once all the animations are converted
                            PaletteFit::AddVariantPalette(rec.mPalId, pPalData, palLen);
                            rec.mConverted = true;

                            progress.AddCompleted(ConversionCategory::Misc, 1);
                            progress.ReportItemFinished(ToString(rec.mPalId));
                        }
                    }
                }
            }
        }
    }
}

// The data of the themes that is not an image (see Themes.hpp): what the old code added by level, as the theme's own. The animations of the themes are written with the rest
// of the animations (AnimConversionInfo.cpp)
static void ConvertThemeData(const FileSystem::Path& dataDir, FileSystem& fs, bool isAo)
{
    struct ThemeDataRec final
    {
        ThemedType mType;
        const char* mTheme;
        ThemeData mData;
    };

    static const ThemeDataRec kAe[] = {
        // Their exits sit lower than the frame of the others'. Barracks' metal doors (a level overlay) sit as the others'
        {ThemedType::eDoor, "Barracks", {14, 0, "", ""}},
        {ThemedType::eDoor, "Bonewerkz", {10, 0, "", ""}},
        {ThemedType::eLiftPoint, "Mines", {0, 0, "Default", ""}},
        {ThemedType::eLiftPoint, "Necrum", {0, 0, "Default", ""}},
        {ThemedType::ePullRingRope, "Industrial", {0, 0, "Default", ""}},
        // Breaks into sticks and an explosion when it lands
        {ThemedType::eFallingItem, "Crate", {0, 0, "", "", {0, 0}, true}},
        // The meat sack has one hit
        {ThemedType::eSack, "Meat", {0, 0, "", "", {0, 0}, false, false}},
    };

    static const ThemeDataRec kAo[] = {
        {ThemedType::eLiftPoint, "RuptureFarms", {0, 0, "R1", ""}},
        {ThemedType::eLiftPoint, "Lines", {0, 0, "Lines", ""}},
        {ThemedType::eLiftPoint, "Desert", {0, 0, "R1", "", {2, 1}}},
        {ThemedType::eLiftPoint, "Desert2", {0, 0, "R1", "", {2, 1}}},
        {ThemedType::eLiftPoint, "Forest", {0, 0, "Lines", ""}},
        // Where the ring sits on its rope
        {ThemedType::ePullRingRope, "Farms", {0, -2, "R1", ""}},
        {ThemedType::ePullRingRope, "Desert", {0, 2, "R1", ""}},
        {ThemedType::ePullRingRope, "Desert2", {0, 0, "R1", "Desert"}},
        {ThemedType::ePullRingRope, "Default", {0, 0, "Lines", "Desert"}},
        // The meat sack has one hit
        {ThemedType::eSack, "Meat", {0, 0, "", "", {0, 0}, false, false}},
    };

    const auto write = [&](const ThemeDataRec& rec)
    {
        FileSystem::Path dir = dataDir;
        dir.Append("animations").Append(Themes::TypeName(rec.mType)).Append(rec.mTheme);
        fs.CreateDirectory(dir);
        dir.Append(Themes::kDataFileName);
        const std::string text = Themes::ToJson(rec.mData);
        fs.Save(dir, std::vector<u8>(text.begin(), text.end()));
    };

    if (isAo)
    {
        for (const auto& rec : kAo)
        {
            write(rec);
        }
    }
    else
    {
        for (const auto& rec : kAe)
        {
            write(rec);
        }
    }
}

static u32 GetHighestFrameTableOffset(const std::string& bndName, bool isAo)
{
    u32 highestFrameTableOffset = 0;
    for (auto& rec : kAnimRecords)
    {
        const auto animDetails = isAo ? rec.mAOData : rec.mAEData;
        if (animDetails.mBanName && std::string(animDetails.mBanName) == bndName)
        {
            if (animDetails.mFrameTableOffset > highestFrameTableOffset)
            {
                highestFrameTableOffset = animDetails.mFrameTableOffset;
            }
        }
    }
    return highestFrameTableOffset;
}

// The palette entries of the AE Sligs and Glukkons that are their glowing eyes: lit up whatever
// the light the creature is in
static std::vector<u8> GlowingEyeIndices(EAnimGroup group, const char* banName, bool isAo)
{
    if (isAo)
    {
        return {};
    }

    switch (group)
    {
        case EAnimGroup::Slig:
            return {61, 62};

        case EAnimGroup::FlyingSlig:
        case EAnimGroup::CrawlingSlig:
            return {60, 62};

        case EAnimGroup::Glukkons:
        {
            const std::string ban = banName;
            return {static_cast<u8>(ban == "ASLIK.BND" || ban == "PHLEG.BND" ? 63 : 62)};
        }

        default:
            return {};
    }
}

void ConvertAnimations(const FileSystem::Path& dataDir, FileSystem& fs, std::vector<u8>& fileBuffer, LvlReader& lvlReader, EReliveLevelIds reliveLvl, bool isAo, ConversionProgress& progress)
{
    // Convert animations that exist in this LVL
    for (auto& rec : kAnimRecConversionInfo)
    {
        const auto animDetails = isAo ? AO::AnimRec(rec.mAnimId) : AnimRec(rec.mAnimId);

        // Skip animations that are only present in AO or AE
        if ((isAo && rec.mAoLvl == EReliveLevelIds::eNone) || (!isAo && rec.mAeLvl == EReliveLevelIds::eNone))
        {
            continue;
        }

        // Animation is in this LVL and not yet converted
        if (!rec.mConverted)
        {
            if ((isAo && rec.mAoLvl == reliveLvl) || (!isAo && rec.mAeLvl == reliveLvl))
            {
                // Not every file is in every LVL - we might get it from a later LVL
                if (ReadLvlFileInto(lvlReader, animDetails.mBanName, fileBuffer))
                {
                    // A BAN/BND can have multiple chunks, make sure we pick the right one
                    ChunkedLvlFile animFile(fileBuffer);

                    auto res = animFile.ChunkById(animDetails.mResourceId);
                    if (res)
                    {
                        // Use the remapped anim id if we have one
                        const char_type* animName = AnimRecName(rec.mThemeInfo.mAnimIdRemapTo != AnimId::None ? rec.mThemeInfo.mAnimIdRemapTo : rec.mAnimId);
                        const char_type* groupName = AnimRecGroupName(rec.mAnimId);

                        FileSystem::Path filePath = dataDir;
                        filePath.Append("animations");

                        // e.g "abe"
                        filePath.Append(groupName);

                        if (rec.mThemeInfo.mThemeName)
                        {
                            // e.g "RuptureFarms" (theme of a door/switch/lift etc)
                            filePath.Append(rec.mThemeInfo.mThemeName);
                        }

                        // Ensure the containing directory exists
                        fs.CreateDirectory(filePath);

                        // e.g "arm_gib"
                        filePath.Append(animName);

                        LOG_INFO("Converting: %s", filePath.GetPath().c_str());

                        auto fixedDetails = animDetails;
                        if (!isAo && std::string(fixedDetails.mBanName) == "ASLIK.BND")
                        {
                            bool skip = false;
                            switch(fixedDetails.mId)
                            {
                                case AnimId::Aslik_Arm_Gib:
                                case AnimId::Aslik_Head_Gib:
                                case AnimId::Aslik_Body_Gib:
                                    skip = true;
                                    break;
                            }

                            if (!skip)
                            {
                                auto firstAnim = animFile.ChunkByType(ResourceManager::ResourceType::Resource_Animation);
                                auto frameTableOffsetFirst = reinterpret_cast<const AnimationFileHeader*>(firstAnim->Data().data())->field_4_frame_table_offset;
                                auto animHighestFrameTable = GetHighestFrameTableOffset(animDetails.mBanName, isAo);

                                const auto frameDiff = std::abs(static_cast<s32>(frameTableOffsetFirst) - static_cast<s32>(animHighestFrameTable));                          
                                fixedDetails.mFrameTableOffset -= frameDiff;
                            }
                        }

                        AnimationConverter animationConverter(fixedDetails, res->Data(), isAo, GlowingEyeIndices(rec.mGroup, animDetails.mBanName, isAo));

                        PaletteFit::AddAnimPalette(rec.mAnimId, isAo, animationConverter.Palette(), animationConverter.PaletteDepth());

                        // The sheet is kept, the pages are made from it once all of them are converted
                        SpritePageWriter::SaveSheet(fs, filePath, animationConverter.GetSheet());

                        // Track what is converted so we know what is missing at the end
                        rec.mConverted = true;

                        progress.AddCompleted(ConversionCategory::Animations, 1);
                        progress.ReportItemFinished(animName);
                    }
                }
            }
        }
    }
}

static void LogNonConvertedAnims(bool isAo)
{
    // Log skippeed/missing anims
    for (auto& rec : kAnimRecConversionInfo)
    {
        const auto animDetails = isAo ? AO::AnimRec(rec.mAnimId) : AnimRec(rec.mAnimId);
        if (animDetails.mFrameTableOffset != 0)
        {
            if (!rec.mConverted)
            {
                LOG_INFO("Didn't convert %s", AnimRecName(rec.mAnimId));
            }
        }
    }
}

template <typename LevelIdType, typename TlvType>
static void ConvertPathBND(const FileSystem::Path& dataDir, const std::string& fileName, FileSystem& fs, std::vector<u8>& fileBuffer, LvlReader& lvlReader, LevelIdType lvlIdxAsLvl, EReliveLevelIds reliveLvl, bool isAo, ConversionProgress& progress)
{
    ReadLvlFileInto(lvlReader, fileName.c_str(), fileBuffer);
    ChunkedLvlFile pathBndFile(fileBuffer);

    std::vector<PerPathExtension> pathsWithExt;
    for (u32 i = 0; i < pathBndFile.ChunkCount(); i++)
    {
        const LvlFileChunk& pathBndChunk = pathBndFile.ChunkAt(i);
        
        if (pathBndChunk.Header().mResourceType != ResourceManager::ResourceType::Resource_Pxtd)
        {
            continue;
        }

        auto dataCopy = pathBndChunk.Data();
        auto pExt = reinterpret_cast<PerPathExtension*>(dataCopy.data());
        if (pExt->mSize != sizeof(PerPathExtension))
        {
            LOG_INFO("%s expected size %zu but got %u", pExt->mBlyName, sizeof(PerPathExtension), pExt->mSize);
            continue;
        }

        pathsWithExt.push_back(*pExt);

        auto pChunkData = reinterpret_cast<u8*>(pExt);
        pChunkData += sizeof(PerPathExtension);

        // TODO: do something with the strings
        auto pLCDScreenMsgs = reinterpret_cast<StringTable*>(pChunkData);
        pChunkData = StringTable::MakeTable(pLCDScreenMsgs);

        // Will be empty for AE
        auto pHintFlyMsgs = reinterpret_cast<StringTable*>(pChunkData);
        pChunkData = StringTable::MakeTable(pHintFlyMsgs);
    }

    for (u32 j = 0; j < pathBndFile.ChunkCount(); j++)
    {
        const LvlFileChunk& pathBndChunk = pathBndFile.ChunkAt(j);
        PerPathExtension* pPathExt = nullptr;

        if (pathBndChunk.Header().mResourceType != ResourceManager::Resource_Path)
        {
            continue;
        }

        for (PerPathExtension& extPath : pathsWithExt)
        {
            if (pathBndChunk.Id() == extPath.mPathId)
            {
                pPathExt = &extPath;
                break;
            }
        }

        ConvertPath<TlvType, LevelIdType>(fs, dataDir, pathBndChunk, reliveLvl, lvlIdxAsLvl, lvlReader, fileBuffer, isAo, pPathExt, progress);
    }

    SaveLevelInfoJson(dataDir, reliveLvl, lvlIdxAsLvl, fs, pathBndFile, isAo);
}

/*static*/ void SaveCameraJsonManifest(const std::string& baseName, FG1PngReader& reader, const FileSystem::Path& dataDir, u32 fg1ResBlockCount)
{
    nlohmann::json camManifest;
    nlohmann::json layersArray;
    for (u32 i = 0; i < 4; i++)
    {
        if (reader.LayerUsed(i))
        {
            layersArray.push_back(baseName + reader.NameForLayer(i) + ".png");
        }
    }
    camManifest["layers"] = layersArray;
    if (layersArray.empty())
    {
        // The FG1 blocks result in no actual FG1 data, add yet another fake/dummy
        // block so the FG1 object count matches OG for playbacks
        fg1ResBlockCount++;
    }
    camManifest["fg1_block_count"] = fg1ResBlockCount;

    FileSystem fs;
    SaveJson(camManifest, fs, dataDir);
}

class ConvertCameraJob final : public IJob
{
public:
    ConvertCameraJob(ThreadPool& tp,
                     FileSystem::Path dirToSaveConvertedCamIn,
                     FileSystem::Path jsonFileName,
                     std::string camNameWithoutExtension,
                     ChunkedLvlFile camFileData,
                     bool isAo,
                     ConversionProgress& progress)
        : mThreadPool(tp)
        , mDirToSaveConvertedCamIn(dirToSaveConvertedCamIn)
        , mJsonFileName(jsonFileName)
        , mCamNameWithoutExtension(camNameWithoutExtension)
        , mCamFileData(camFileData)
        , mIsAo(isAo)
        , mProgress(progress)
    {

    }

    void Execute() override
    {
        // Cameras/paths/etc don't get FMVs' fine-grained per-item resume tracking (see
        // FmvConversionManifest in fmv_converter.cpp) - a cancelled conversion just redoes all of
        // this from scratch next launch (data_version.json only gets stamped once nothing was
        // cancelled - see DataConversionUI::ThreadFunc), so once cancellation's been requested
        // there's no point doing (or finishing) any more of it.
        if (mThreadPool.IsCancelRequested())
        {
            return;
        }

        mProgress.ReportItemStarted(mCamNameWithoutExtension);

        // Convert camera images and FG layers
        CamConverter cc;
        auto fg1ReaderAndBlockCount = cc.Convert(mCamFileData, mDirToSaveConvertedCamIn.GetPath(), mIsAo);
        if (fg1ReaderAndBlockCount.first)
        {
            SaveCameraJsonManifest(mCamNameWithoutExtension, *fg1ReaderAndBlockCount.first, mJsonFileName, fg1ReaderAndBlockCount.second);
        }

        mProgress.AddCompleted(ConversionCategory::Cameras, 1);
        mProgress.ReportItemFinished(mCamNameWithoutExtension);
    }

private:
    ThreadPool& mThreadPool;
    FileSystem::Path mDirToSaveConvertedCamIn;
    FileSystem::Path mJsonFileName;
    std::string mCamNameWithoutExtension;
    ChunkedLvlFile mCamFileData;
    bool mIsAo = false;
    ConversionProgress& mProgress;
};

template <typename LevelIdType>
static void ConvertCamera(ThreadPool& tp, const FileSystem::Path& dataDir, const std::string& fileName, FileSystem& fs, std::vector<u8>& fileBuffer, LvlReader& lvlReader, LevelIdType lvlIdxAsLvl, bool isAo, ConversionProgress& progress)
{
    LOG_INFO("%s", fileName.c_str());
    ReadLvlFileInto(lvlReader, fileName.c_str(), fileBuffer);

    ChunkedLvlFile camFileData(fileBuffer);

    std::string camNameWithoutExtension = fileName.substr(0, fileName.length() - 4); // chop off .CAM

    // extract the path id from the cam name
    std::string pathId = std::to_string(std::stoi(camNameWithoutExtension.substr(3, 2)));

    camNameWithoutExtension = camNameWithoutExtension.substr(6); // Chop off the MIP01C prefix of MIP01C36

    // Convert 05 for example to 5
    camNameWithoutExtension = std::to_string(std::stoi(camNameWithoutExtension));

    FileSystem::Path dirToSaveConvertedCamIn = LevelDir(dataDir, lvlIdxAsLvl);

    FileSystem::Path jsonFileName = dirToSaveConvertedCamIn;
    jsonFileName.Append(pathId).Append(camNameWithoutExtension + ".json");

    dirToSaveConvertedCamIn.Append(pathId);
    fs.CreateDirectory(dirToSaveConvertedCamIn);
    dirToSaveConvertedCamIn.Append(camNameWithoutExtension);

    tp.AddJob(std::make_unique<ConvertCameraJob>(tp, dirToSaveConvertedCamIn, jsonFileName, camNameWithoutExtension, camFileData, isAo, progress));
}

// The palettes the fonts are drawn with that aren't in the font's file. A font is a 4 bit image,
// so a font drawn with another palette is a sheet of its own.
static const u8 kMainMenuFontPal[] = {
    0x00, 0x00, 0x21, 0x84, 0x42, 0x88, 0x63, 0x8C, 0x84, 0x90,
    0xA5, 0x94, 0xE7, 0x9C, 0x08, 0x21, 0x29, 0x25, 0x4A, 0x29,
    0x6B, 0x2D, 0x8C, 0x31, 0xAD, 0x35, 0xEF, 0x3D, 0x10, 0x42,
    0x73, 0x4E};

static const u8 kPauseMenuFontPal[] = {
    0x00, 0x00, 0x21, 0x84, 0x42, 0x88, 0x63, 0x8C, 0x84, 0x90,
    0xA5, 0x14, 0xE7, 0x1C, 0x08, 0x21, 0x29, 0x25, 0x4A, 0x29,
    0x6B, 0x2D, 0x8C, 0x31, 0xAD, 0x35, 0xEF, 0x3D, 0x10, 0x42,
    0x73, 0x4E};

static const u8 kColourfulMeterFontPal[32] = {
    0u, 0u, 1u, 128u, 1u, 132u, 32u, 132u, 33u,
    128u, 32u, 132u, 33u, 132u, 101u, 206u, 101u, 140u,
    140u, 177u, 19u, 148u, 100u, 206u, 101u, 206u, 215u,
    152u, 20u, 161u, 24u, 216u};

static const u8 kLcdScreenFontPal1[] = {
    0x00, 0x00, 0x01, 0x80, 0x01, 0x84, 0x20, 0x84, 0x21, 0x80,
    0x20, 0x84, 0x21, 0x84, 0x65, 0xCE, 0x65, 0x8C, 0x8C, 0xB1,
    0x60, 0x8E, 0x64, 0xCE, 0x65, 0xCE, 0xD7, 0x98, 0x14, 0xA1,
    0x18, 0xD8};

static const u8 kLcdScreenFontPal2[] = {
    0x00, 0x00, 0x01, 0x80, 0x01, 0x84, 0x20, 0x84, 0x21, 0x80,
    0x20, 0x84, 0x21, 0x84, 0x05, 0x84, 0x65, 0x8C, 0x8C, 0xB1,
    0x13, 0x94, 0x64, 0xCE, 0x65, 0xCE, 0xD7, 0x98, 0x14, 0xA1,
    0x18, 0xD8};

static const u8 kLcdStatusBoardFontPal[] = {
    0x00, 0x00, 0x01, 0x80, 0x01, 0x84, 0x20, 0x84, 0x21, 0x80,
    0x20, 0x84, 0x21, 0x84, 0x65, 0xCE, 0x65, 0x8C, 0x8C, 0xB1,
    0x13, 0x94, 0x64, 0xCE, 0x65, 0xCE, 0xD7, 0x98, 0x14, 0xA1,
    0x18, 0xD8};



struct FontPaletteVariant final
{
    PalId mPal;
    const u8* mData; // 16 PSX entries
};

static const FontPaletteVariant kPauseMenuFontVariants[] = {
    {PalId::MainMenuFont_MainMenu, kMainMenuFontPal},
    {PalId::MainMenuFont_PauseMenu, kPauseMenuFontPal},
};

static const FontPaletteVariant kLcdFontVariants[] = {
    {PalId::LedFont_ColourfulMeter, kColourfulMeterFontPal},
    {PalId::LedFont_1, kLcdScreenFontPal1},
    {PalId::LedFont_2, kLcdScreenFontPal2},
    {PalId::LedFont_Red, kLcdStatusBoardFontPal},
};

// The font's pixels (one byte each) in a palette, as a true colour sheet
static void FontSheet(const std::vector<u8>& indices, const u16* pPal16, std::vector<u8>& rgba)
{
    RGBA32 colours[16];
    for (s32 i = 0; i < 16; i++)
    {
        colours[i] = RGBConversion::RGBA555ToTrueColour(pPal16[i]);
    }

    rgba.resize(indices.size() * 4);
    for (std::size_t i = 0; i < indices.size(); i++)
    {
        memcpy(&rgba[i * 4], &colours[indices[i] & 0xF], 4);
    }
}

// Saves a font sheet in a palette
static void SaveFontSheet(FileSystem& fs, PNGFile& png, const std::string& path, const std::vector<u8>& indices, const u16* pPal16, u32 width, u32 height)
{
    std::vector<u8> rgba;
    FontSheet(indices, pPal16, rgba);
    png.SaveSprite(fs, path.c_str(), rgba, width, height);
}

static void ConvertFont(FileSystem& fs, const FileSystem::Path& dataDir, const std::string& fileName, LvlReader& lvlReader, std::vector<u8>& fileBuffer, bool isPauseMenuFont, bool isAo)
{
    ReadLvlFileInto(lvlReader, fileName.c_str(), fileBuffer);

    ChunkedLvlFile camFile(fileBuffer);

    std::optional<LvlFileChunk> font = camFile.ChunkByType(ResourceManager::Resource_Font);
    if (!font)
    {
        ALIVE_FATAL("Font missing");
    }

    auto fontFile = reinterpret_cast<const File_Font*>(font->Data().data());

    std::vector<u8> newData((fontFile->mWidth / 2) * fontFile->mHeight * 2);

    // Expand 4bit to 8bit
    std::size_t src = 0;
    std::size_t dst = 0;
    while (dst < newData.size())
    {
        newData[dst++] = (fontFile->mPixelBuffer[src] & 0xF);
        newData[dst++] = ((fontFile->mPixelBuffer[src++] & 0xF0) >> 4);
    }

    u32 width = fontFile->mWidth;
    u32 height = fontFile->mHeight;
    if (!isPauseMenuFont)
    {
        // Make it a square texture
        std::vector<u8> newDataTmp(256 * 256);
        for (s32 x = 0; x < fontFile->mWidth; x++)
        {
            for (s32 y = 0; y < fontFile->mHeight; y++)
            {
                const u32 srcIdx = (y * fontFile->mWidth) + x;
                const u32 dstIdx = (y * 256) + x;
                newDataTmp[dstIdx] = newData[srcIdx];
            }
        }
        newData = std::move(newDataTmp);
        width = 256;
        height = 256;
    }

    PNGFile png;

    // In the font's own palette
    FileSystem::Path path = dataDir;
    path.Append(isPauseMenuFont ? "pause_menu_font.png" : "lcd_font.png");
    SaveFontSheet(fs, png, path.GetPath(), newData, fontFile->mPalette, width, height);

    // And in the palettes the game draws it with
    auto saveVariants = [&](const FontPaletteVariant* pVariants, std::size_t count)
    {
        for (std::size_t i = 0; i < count; i++)
        {
            std::string variantName = ToString(pVariants[i].mPal);
            variantName = variantName.substr(0, variantName.size() - 4) + ".png";
            FileSystem::Path variantPath = dataDir;
            variantPath.Append(variantName);

            u16 palette[16];
            memcpy(palette, pVariants[i].mData, sizeof(palette));
            if (isAo && (pVariants[i].mPal == PalId::LedFont_1 || pVariants[i].mPal == PalId::LedFont_2))
            {
                // AO's LCD screens' palettes have a different colour here than AE's
                palette[8] = 0xE739;
            }
            SaveFontSheet(fs, png, variantPath.GetPath(), newData, palette, width, height);
        }
    };
    if (isPauseMenuFont)
    {
        saveVariants(kPauseMenuFontVariants, ALIVE_COUNTOF(kPauseMenuFontVariants));
    }
    else
    {
        saveVariants(kLcdFontVariants, ALIVE_COUNTOF(kLcdFontVariants));
    }

    // TODO: Dump out the atlas for each char
}

static bool IsUnusedSaveFile(const std::string& saveName)
{
     static const char* unusedSaves[] = {
                                         // Demo playback saves
                                         "ATTR0011.SAV",
                                         "ATTR0013.SAV",
                                         "ATTR0020.SAV",
                                         "ATTR0021.SAV",
                                         "ATTR0026.SAV",
                                         
                                         // Path skip cheat saves
                                         "NXTP0000.SAV",
                                         "NXTP0001.SAV",
                                         "NXTP0323.SAV",
                                         "NXTP0422.SAV"};

     for (const auto& unusedSave : unusedSaves)
     {
         if (unusedSave == saveName)
         {
             return true;
         }
     }
     return false;
}

template<typename LevelIdType, typename TlvType>
static void ConvertFilesInLvl(ThreadPool& tp, const FileSystem::Path& dataDir, FileSystem& fs, LvlReader& lvlReader, std::vector<u8>& fileBuffer, LevelIdType lvlIdxAsLvl, EReliveLevelIds reliveLvl, const DataConversion::DataVersions& dv, bool isAo, bool onlySaves, ConversionProgress& progress)
{
    // Iterate and convert specific file types in the LVL
    AESaveConverter::PathsCache pathsCache;
    for (s32 i = 0; i < lvlReader.FileCount(); i++)
    {
        auto fileName = lvlReader.FileNameAt(i);
        if (fileName.empty())
        {
            continue;
        }

        const bool bConvertLcdFont = string_util::endsWith(fileName, ".FNT") && dv.ConvertFonts() && fileName == "LCDFONT.FNT";
        const bool bConvertMenuFonts = dv.ConvertFonts() && (fileName == "S1P01C01.CAM" || fileName == "STP01C06.CAM");
        const bool bConvertDemos = string_util::endsWith(fileName, ".JOY") && dv.ConvertDemos();
        const bool bConvertPaths = string_util::endsWith(fileName, "PATH.BND") && dv.ConvertPaths();
        const bool bConvertCams = dv.ConvertCameras();

        if (onlySaves)
        {
            // caller checks if save conv is enabled
            if (!string_util::endsWith(fileName, ".SAV") || IsUnusedSaveFile(fileName) || isAo)
            {
                continue;
            }

            if (!ReadLvlFileInto(lvlReader, fileName.c_str(), fileBuffer))
            {
                continue;
            }

            // Remove the resource header
            fileBuffer.erase(fileBuffer.begin(), fileBuffer.begin() + sizeof(ResourceHeader));

            // In the game's own data, not the game directory: that's where the player's saves are, which the load menu lists
            const bool isPathSkipSave = fileName.rfind("NXTP", 0) == 0;
            FileSystem::Path savePath = dataDir;
            savePath.Append(isPathSkipSave ? DataConversion::DataVersions::kPathSkipSavesDir : DataConversion::DataVersions::kDemosDir);
            fs.CreateDirectory(savePath);
            savePath.Append(fileName + ".json");

            // TODO: Actually convert at some later point
            AESaveConverter saveConverter(fs);
            saveConverter.Convert(fileBuffer, savePath.GetPath().c_str(), pathsCache);
            // Where an older conversion put it
            std::remove((fileName + ".json").c_str());

            progress.AddCompleted(ConversionCategory::Misc, 1);
            progress.ReportItemFinished(fileName);
        }
        else
        {
            if (bConvertLcdFont)
            {
                ConvertFont(fs, dataDir, fileName, lvlReader, fileBuffer, false, isAo);

                progress.AddCompleted(ConversionCategory::Misc, 1);
                progress.ReportItemFinished(fileName);
            }
            else if (string_util::endsWith(fileName, ".CAM"))
            {
                if (bConvertMenuFonts)
                {
                    ConvertFont(fs, dataDir, fileName, lvlReader, fileBuffer, true, isAo);

                    progress.AddCompleted(ConversionCategory::Misc, 1);
                    progress.ReportItemFinished(fileName);
                }

                if (bConvertCams)
                {
                    ConvertCamera(tp, dataDir, fileName, fs, fileBuffer, lvlReader, lvlIdxAsLvl, isAo, progress);
                }
            }
            else if (bConvertDemos)
            {
                ConvertDemo(fs, fileName, dataDir, lvlReader, fileBuffer, isAo);

                progress.AddCompleted(ConversionCategory::Misc, 1);
                progress.ReportItemFinished(fileName);
            }
            else if (bConvertPaths)
            {
                ConvertPathBND<LevelIdType, TlvType>(dataDir, fileName, fs, fileBuffer, lvlReader, lvlIdxAsLvl, reliveLvl, isAo, progress);
            }
        }
    }
}



// Fast "how much work exists" pre-pass so DataConversionUI can show an accurate percentage from
// the very first frame, instead of the total only growing as real conversion happens to discover
// more of it. Deliberately cheap: table lookups + filename-suffix filtering against the already-
// open lvl TOC, plus one extra (small) PATH.BND read/parse for the path count specifically (the
// same read ConvertPathBND does for real at conversion time - reading it twice is negligible next
// to the per-path TLV decode cost). Mirrors each real dispatch condition in ConvertFilesInLvl/
// ConvertAnimations exactly, so totals line up 1:1 with the AddCompleted calls those make.
static void ScanLevelForProgressTotals(LvlReader& lvlReader, EReliveLevelIds reliveLvl, const DataConversion::DataVersions& dv, bool isAo, std::vector<u8>& fileBuffer, ConversionProgress& progress)
{
    if (dv.ConvertAnimations())
    {
        u32 animCount = 0;
        for (auto& rec : kAnimRecConversionInfo)
        {
            if ((isAo && rec.mAoLvl == reliveLvl) || (!isAo && rec.mAeLvl == reliveLvl))
            {
                animCount++;
            }
        }
        progress.AddToTotal(ConversionCategory::Animations, animCount);
    }

    u32 camCount = 0;
    u32 miscCount = 0;
    for (s32 i = 0; i < lvlReader.FileCount(); i++)
    {
        const auto fileName = lvlReader.FileNameAt(i);
        if (fileName.empty())
        {
            continue;
        }

        if (dv.ConvertFonts() && fileName == "LCDFONT.FNT")
        {
            miscCount++;
        }
        else if (string_util::endsWith(fileName, ".CAM"))
        {
            if (dv.ConvertFonts() && (fileName == "S1P01C01.CAM" || fileName == "STP01C06.CAM"))
            {
                miscCount++;
            }

            if (dv.ConvertCameras())
            {
                camCount++;
            }
        }
        else if (dv.ConvertDemos() && string_util::endsWith(fileName, ".JOY"))
        {
            miscCount++;
        }
        else if (dv.ConvertPaths() && string_util::endsWith(fileName, "PATH.BND"))
        {
            if (ReadLvlFileInto(lvlReader, fileName.c_str(), fileBuffer))
            {
                const ChunkedLvlFile pathBndFile(fileBuffer);
                u32 pathCount = 0;
                for (u32 j = 0; j < pathBndFile.ChunkCount(); j++)
                {
                    if (pathBndFile.ChunkAt(j).Header().mResourceType == ResourceManager::Resource_Path)
                    {
                        pathCount++;
                    }
                }
                progress.AddToTotal(ConversionCategory::Paths, pathCount);
            }
        }
        else if (dv.ConvertSaves() && !isAo && string_util::endsWith(fileName, ".SAV") && !IsUnusedSaveFile(fileName))
        {
            miscCount++;
        }
    }

    progress.AddToTotal(ConversionCategory::Cameras, camCount);
    progress.AddToTotal(ConversionCategory::Misc, miscCount);
}

template<typename FnOnLvl>
static void IterateAELvls(FileSystem& fs, FnOnLvl fnOnLvl)
{
    for (s32 lvlIdx = 0; lvlIdx < Path_Get_Paths_Count(); lvlIdx++)
    {
        // Skip entries that have no data
        const ::LevelIds lvlIdxAsLvl = static_cast<::LevelIds>(lvlIdx);
        if (lvlIdxAsLvl == ::LevelIds::eTestLevel_15 || IsCombinedEnderLevel(lvlIdxAsLvl))
        {
            continue;
        }

        // Open the LVL file
        const EReliveLevelIds reliveLvl = MapWrapper::FromAE(lvlIdxAsLvl);

        auto lvName = std::string(::Path_Get_Lvl_Name(reliveLvl)) + ".LVL";
        LvlReader lvlReader(fs, lvName.c_str());

        if (!lvlReader.IsOpen())
        {
            // Fatal, missing LVL file
            ALIVE_FATAL("Couldn't open lvl file %s", lvName.c_str());
        }
        fnOnLvl(lvlReader, reliveLvl, lvlIdxAsLvl);
    }
}

template<typename FnOnLvl>
static void IterateAOLvls(FileSystem& fs, FnOnLvl fnOnLvl)
{
    for (s32 lvlIdx = 0; lvlIdx < AO::Path_Get_Paths_Count(); lvlIdx++)
    {
        // Skip entries that have no data
        const AO::LevelIds lvlIdxAsLvl = static_cast<AO::LevelIds>(lvlIdx);
        if (lvlIdxAsLvl == AO::LevelIds::eRemoved_7 || lvlIdxAsLvl == AO::LevelIds::eRemoved_11)
        {
            continue;
        }

        const EReliveLevelIds reliveLvl = MapWrapper::FromAO(lvlIdxAsLvl);
        const std::string lvName = std::string(AO::Path_Get_Lvl_Name(reliveLvl)) + ".LVL";
        LvlReader lvlReader(fs, lvName.c_str());

        if (!lvlReader.IsOpen())
        {
            // Not fatal (unlike AE) - skip the level
            LOG_WARNING("Couldn't open lvl file %s, skipping it", lvName.c_str());
            continue;
        }

        fnOnLvl(lvlReader, reliveLvl, lvlIdxAsLvl);
    }
}

DataConversion::DataConversion()
{
    mThreadPool = std::make_unique<ThreadPool>();
}

DataConversion::~DataConversion()
{

}

bool DataConversion::AsyncTasksInProgress() const
{
    return mThreadPool->Busy();
}

void DataConversion::RequestCancel()
{
    mThreadPool->RequestCancel();
}

bool DataConversion::IsCancelRequested() const
{
    return mThreadPool->IsCancelRequested();
}

ConversionProgress::Snapshot DataConversion::ProgressSnapshot() const
{
    // 17 matches DataConversionUI::VRender's kMaxListLines - no point returning more than it'll
    // ever display.
    return mProgress.GetSnapshot(17);
}

std::optional<DataConversion::DataVersions> DataConversion::DataVersionAO(u32 spritePageSize)
{
    FileSystem::Path dataDir;
    dataDir.Append("relive_data");
    dataDir.Append("ao");
    DataVersions dv;
    if (!dv.Load(dataDir))
    {
        return std::nullopt;
    }
    dv.mWantedSpritePageSize = spritePageSize;
    dv.mPagesStale = SpritePageWriter::PagesStale(dataDir, spritePageSize);
    return dv;
}

std::optional<DataConversion::DataVersions> DataConversion::DataVersionAE(u32 spritePageSize)
{
    FileSystem::Path dataDir;
    dataDir.Append("relive_data");
    dataDir.Append("ae");
    DataVersions dv;
    if (!dv.Load(dataDir))
    {
        return std::nullopt;
    }
    dv.mWantedSpritePageSize = spritePageSize;
    dv.mPagesStale = SpritePageWriter::PagesStale(dataDir, spritePageSize);
    return dv;
}

// relive_data/mods/ (siblings of ao/ae, shared across both games - a mod's own modinfo.json
// says which game it targets) is where relive::Mods::EnumerateMods/EditorMod-created mods are
// expected to live. Nothing else creates it - it's not tied to converting any particular game's
// data - so ensure it exists as an (idempotent - see FileSystem::CreateDirectory) side effect of
// running the converter at all, same as ao/ae get created below regardless of what actually
// needed reconverting.
static void EnsureModsDirExists(FileSystem& fs)
{
    FileSystem::Path modsDir;
    modsDir.Append("relive_data");
    modsDir.Append("mods");
    fs.CreateDirectory(modsDir);
}

// Palettes aren't scoped to a single level (ConvertPals tries every level's lvlReader until it
// finds whichever one happens to contain a given pal's mBanName), so their total is counted once
// up front here rather than inside ScanLevelForProgressTotals - mirrors LogNonConvertedPals'
// mBanName check.
static void ScanPaletteProgressTotal(bool isAo, ConversionProgress& progress)
{
    u32 count = 0;
    for (auto& rec : kPalConversionInfo)
    {
        const auto palDetails = isAo ? AO::PalRec(rec.mPalId) : PalRec(rec.mPalId);
        if (palDetails.mBanName)
        {
            count++;
        }
    }
    progress.AddToTotal(ConversionCategory::Misc, count);
}

void DataConversion::ConvertAll(GameType game, u32 spritePageSize, const std::vector<std::string>& modLayers, bool encodeWebm, bool removeLegacyOutputs)
{
    mEncodeWebm = encodeWebm;
    mRemoveLegacyOutputs = removeLegacyOutputs;
    DataVersions zeroVersions;
    zeroVersions.mWantedSpritePageSize = spritePageSize;

#if 0
    // Dev hack to control which data files to convert (can force reconvert/force skip)
    zeroVersions = DataVersions::LatestVersion();
    zeroVersions.mFmvVersion = 0;
#endif

    if (game == GameType::eAe)
    {
        ConvertDataAE(DataVersionAE(spritePageSize).value_or(zeroVersions));
    }
    else
    {
        ConvertDataAO(DataVersionAO(spritePageSize).value_or(zeroVersions));
    }

    // ConvertDataAE/AO only *dispatch* work onto the thread pool (FMVs, paths, ...), they don't
    // wait for any of it - don't exit (or, below, declare data_version.json up to date) till it's
    // actually finished.
    while (AsyncTasksInProgress())
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    // Only stamp data_version.json with the versions we were actually converting towards once
    // nothing got cancelled partway through (see ThreadPool::RequestCancel/Engine::Run()'s quit
    // handling) - otherwise this would claim the whole conversion completed when some of it
    // didn't, and a later launch's DataVersions::ConvertFmvs()/ConvertPaths()/etc checks would
    // wrongly skip reconverting the parts that never actually finished. FMV conversion tracks its
    // own finer-grained per-movie progress regardless (see FmvConversionManifest in
    // fmv_converter.cpp), so it alone can still resume efficiently next launch even though this
    // stays unwritten - other categories don't have that yet, so they just fully redo their work
    // next launch, same as a version bump would make them do anyway.
    if (!IsCancelRequested())
    {
        FileSystem::Path dataDir;
        dataDir.Append("relive_data");
        dataDir.Append(game == GameType::eAe ? "ae" : "ao");
        DataVersions::LatestVersion(spritePageSize).Save(dataDir);

        // The mod's pages have the game's animations on them too, so they are made once the game's
        // sheets are final
        if (!modLayers.empty() && SpritePageWriter::PagesStale(modLayers, spritePageSize))
        {
            FileSystem fs;
            SpritePageWriter::Repack(fs, modLayers, spritePageSize);
        }
    }
}

void DataConversion::ConvertDataAO(const DataVersions& dv)
{
    FileSystem fs;

    FileSystem::Path dataDir;
    dataDir.Append("relive_data");
    dataDir.Append("ao");
    fs.CreateDirectory(dataDir);
    EnsureModsDirExists(fs);

    // Upfront dry-run pass: cheaply learn how much work each category actually has before
    // dispatching any of it for real, so DataConversionUI's weighted percentage is accurate from
    // the first frame instead of the total only growing as work happens to be discovered.
    if (dv.ConvertPalettes())
    {
        ScanPaletteProgressTotal(true, mProgress);
    }
    if (dv.ConvertAnimations() || dv.RepackPages())
    {
        mProgress.AddToTotal(ConversionCategory::SpritePages, SpritePageWriter::kProgressUnits);
    }
    {
        std::vector<u8> scanFileBuffer;
        IterateAOLvls(fs, [&](LvlReader& lvlReader, EReliveLevelIds reliveLvl, AO::LevelIds /*lvlIdxAsLvl*/)
        {
            ScanLevelForProgressTotals(lvlReader, reliveLvl, dv, true, scanFileBuffer, mProgress);
        });
    }

    if (dv.ConvertFmvs())
    {
        if (mEncodeWebm)
        {
            ConvertFMVs(*mThreadPool, fs, dataDir, true, DataVersions::LatestVersion().mFmvVersion, mProgress);
        }
        else
        {
            CopyFMVs(*mThreadPool, fs, dataDir, true, mProgress);
        }
    }

    // TODO: Prob diff data in AO, check me
    PaletteFit::Reset();

    std::vector<u8> fileBuffer;
    IterateAOLvls(fs, [&](LvlReader& lvlReader, EReliveLevelIds reliveLvl, AO::LevelIds lvlIdxAsLvl)
    {
        // Cameras/paths/etc don't get FMVs' fine-grained per-item resume tracking - a cancelled
        // conversion just redoes all of this from scratch next launch (data_version.json only
        // gets stamped once nothing was cancelled - see DataConversionUI::ThreadFunc), so once
        // cancellation's been requested there's no point starting any more levels' worth of it.
        if (mThreadPool->IsCancelRequested())
        {
            return;
        }

        if (dv.ConvertAnimations())
        {
            ConvertAnimations(dataDir, fs, fileBuffer, lvlReader, reliveLvl, true, mProgress);
        }

        if (dv.ConvertPalettes())
        {
            ConvertPals(fileBuffer, lvlReader, true, mProgress);
        }

        ConvertFilesInLvl<AO::LevelIds, AO::Path_TLV>(*mThreadPool, dataDir, fs, lvlReader, fileBuffer, lvlIdxAsLvl, reliveLvl, dv, true, false, mProgress);
    });

    // The animations' sheets are packed into pages once they are all converted, or again when
    // the pages are for another GPU or older than a sheet
    if (dv.ConvertAnimations())
    {
        ConvertThemeData(dataDir, fs, true);
    }
    if (dv.ConvertPaths())
    {
        FmvList::Write(fs, dataDir, true);
        GameConfig::Write(fs, dataDir, true);
    }
    // Off unless asked for (-clean_legacy_conversion): what an older conversion left that today's does not write (LegacyOutputs.hpp). Before the sprite pages are
    // made, as the sheets of a leftover would be on them
    if (mRemoveLegacyOutputs && !mThreadPool->IsCancelRequested())
    {
        LegacyOutputs::Remove(dataDir.GetPath());
    }

    if ((dv.ConvertAnimations() || dv.RepackPages()) && !mThreadPool->IsCancelRequested())
    {
        SpritePageWriter::Repack(fs, dataDir, dv.mWantedSpritePageSize, &mProgress);
    }

    if (dv.ConvertAnimations() && dv.ConvertPalettes() && !mThreadPool->IsCancelRequested())
    {
        // All the animations are converted, so the palettes can be fitted to them
        PaletteFit::Write(fs, dataDir, true);
    }

    if (dv.ConvertSaves())
    {
        IterateAOLvls(fs, [&](LvlReader& lvlReader, EReliveLevelIds reliveLvl, AO::LevelIds lvlIdxAsLvl)
        {
            if (mThreadPool->IsCancelRequested())
            {
                return;
            }

            ConvertFilesInLvl<AO::LevelIds, AO::Path_TLV>(*mThreadPool, dataDir, fs, lvlReader, fileBuffer, lvlIdxAsLvl, reliveLvl, dv, true, true, mProgress);
        });
    }

    // NOT WriteDataVersion(dataDir) here - see ConvertDataAE's own comment on this, same reason.

    LogNonConvertedAnims(true);
    LogNonConvertedPals(true);
}

void DataConversion::ConvertDataAE(const DataVersions& dv)
{
    FileSystem fs;

    FileSystem::Path dataDir;
    dataDir.Append("relive_data");
    dataDir.Append("ae");
    fs.CreateDirectory(dataDir);
    EnsureModsDirExists(fs);

    // Upfront dry-run pass - see ConvertDataAO's own comment on this, same reason.
    if (dv.ConvertPalettes())
    {
        ScanPaletteProgressTotal(false, mProgress);
    }
    if (dv.ConvertAnimations() || dv.RepackPages())
    {
        mProgress.AddToTotal(ConversionCategory::SpritePages, SpritePageWriter::kProgressUnits);
    }
    {
        std::vector<u8> scanFileBuffer;
        IterateAELvls(fs, [&](LvlReader& lvlReader, EReliveLevelIds reliveLvl, LevelIds /*lvlIdxAsLvl*/)
        {
            ScanLevelForProgressTotals(lvlReader, reliveLvl, dv, false, scanFileBuffer, mProgress);
        });
    }

    if (dv.ConvertFmvs())
    {
        if (mEncodeWebm)
        {
            ConvertFMVs(*mThreadPool, fs, dataDir, false, DataVersions::LatestVersion().mFmvVersion, mProgress);
        }
        else
        {
            CopyFMVs(*mThreadPool, fs, dataDir, false, mProgress);
        }
    }

    PaletteFit::Reset();

    std::vector<u8> fileBuffer;
    IterateAELvls(fs, [&](LvlReader& lvlReader, EReliveLevelIds reliveLvl, LevelIds lvlIdxAsLvl)
    {
        // Cameras/paths/etc don't get FMVs' fine-grained per-item resume tracking - a cancelled
        // conversion just redoes all of this from scratch next launch (data_version.json only
        // gets stamped once nothing was cancelled - see DataConversionUI::ThreadFunc), so once
        // cancellation's been requested there's no point starting any more levels' worth of it.
        if (mThreadPool->IsCancelRequested())
        {
            return;
        }

        if (dv.ConvertAnimations())
        {
            ConvertAnimations(dataDir, fs, fileBuffer, lvlReader, reliveLvl, false, mProgress);
        }

        if (dv.ConvertPalettes())
        {
            ConvertPals(fileBuffer, lvlReader, false, mProgress);
        }

        ConvertFilesInLvl<::LevelIds, ::Path_TLV>(*mThreadPool, dataDir, fs, lvlReader, fileBuffer, lvlIdxAsLvl, reliveLvl, dv, false, false, mProgress);
    });

    // The animations' sheets are packed into pages once they are all converted, or again when
    // the pages are for another GPU or older than a sheet
    if (dv.ConvertAnimations())
    {
        ConvertThemeData(dataDir, fs, false);
    }
    if (dv.ConvertPaths())
    {
        FmvList::Write(fs, dataDir, false);
        GameConfig::Write(fs, dataDir, false);
    }
    // Off unless asked for (-clean_legacy_conversion): what an older conversion left that today's does not write (LegacyOutputs.hpp). Before the sprite pages are
    // made, as the sheets of a leftover would be on them
    if (mRemoveLegacyOutputs && !mThreadPool->IsCancelRequested())
    {
        LegacyOutputs::Remove(dataDir.GetPath());
    }

    if ((dv.ConvertAnimations() || dv.RepackPages()) && !mThreadPool->IsCancelRequested())
    {
        SpritePageWriter::Repack(fs, dataDir, dv.mWantedSpritePageSize, &mProgress);
    }

    if (dv.ConvertAnimations() && dv.ConvertPalettes() && !mThreadPool->IsCancelRequested())
    {
        // All the animations are converted, so the palettes can be fitted to them
        PaletteFit::Write(fs, dataDir, false);
    }

    if (dv.ConvertSaves())
    {
        IterateAELvls(fs, [&](LvlReader& lvlReader, EReliveLevelIds reliveLvl, LevelIds lvlIdxAsLvl)
        {
            if (mThreadPool->IsCancelRequested())
            {
                return;
            }

            ConvertFilesInLvl<::LevelIds, ::Path_TLV>(*mThreadPool, dataDir, fs, lvlReader, fileBuffer, lvlIdxAsLvl, reliveLvl, dv, false, true, mProgress);
        });
    }

    // NOT WriteDataVersion(dataDir) here - everything above this point only *dispatches* work
    // onto mThreadPool (FMVs, and ConvertFilesInLvl's own paths/etc jobs), it doesn't wait for
    // any of it to actually finish, so data_version.json would end up claiming full completion
    // (letting a later launch's dv.ConvertFmvs()/dv.ConvertPaths() skip reconversion entirely)
    // the moment this function returns - almost immediately, nowhere near done. The caller
    // (DataConversionUI::ThreadFunc) already has its own wait for mThreadPool to actually drain;
    // it writes the version file itself once that's done, and only if nothing got cancelled.

    LogNonConvertedAnims(false);
}

void DataConversion::DataVersions::Save(const FileSystem::Path& dataDir) const
{
    auto j = nlohmann::json{
        {"fmv_version", mFmvVersion},
        {"path_version", mPathVersion},
        {"palette_version", mPaletteVersion},
        {"animation_version", mAnimationVersion},
        {"camera_version", mCameraVersion},
        {"save_file_version", mSaveFileVersion},
        {"font_file_version", mFontFileVersion},
        {"demo_file_version", mDemoFileVersion},
        {"sprite_page_size", mSpritePageSize},
    };
    FileSystem fs;
    FileSystem::Path fileName = dataDir;
    fileName.Append(kDataVersionFileName);
    SaveJson(j, fs, fileName);
}

bool DataConversion::DataVersions::Load(const FileSystem::Path& dataDir)
{
    auto path = dataDir;
    path.Append(kDataVersionFileName);

    FileSystem fs;
    if (fs.FileExists(path.GetPath().c_str()))
    {
        const std::string jsonStr = fs.LoadToString(path);
        nlohmann::json j;
        try
        {
            DataVersions dv;
            j = nlohmann::json::parse(jsonStr);
            j.at("fmv_version").get_to(dv.mFmvVersion);
            j.at("path_version").get_to(dv.mPathVersion);
            j.at("palette_version").get_to(dv.mPaletteVersion);
            j.at("animation_version").get_to(dv.mAnimationVersion);
            j.at("camera_version").get_to(dv.mCameraVersion);
            j.at("save_file_version").get_to(dv.mSaveFileVersion);
            j.at("font_file_version").get_to(dv.mFontFileVersion);
            j.at("demo_file_version").get_to(dv.mDemoFileVersion);
            if (j.contains("sprite_page_size"))
            {
                j.at("sprite_page_size").get_to(dv.mSpritePageSize);
            }
            *this = dv;
        }
        catch (const nlohmann::json::exception&)
        {
            return false;
        }

        return true;
    }
    return false;
}
