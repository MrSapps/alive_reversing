#include "stdafx.h"
#include "FmvList.hpp"
#include "../../AliveLibAE/PathData.hpp"
#include "../../AliveLibAO/PathData.hpp"
#include "original_tables/AEOriginalTables.hpp"
#include "original_tables/AOOriginalTables.hpp"
#include "nlohmann/json.hpp"
#include <functional>
#include <set>

static constexpr char kStopSuffix[] = "~STOP";

static void ForEachEntry(bool isAo, const std::function<void(const relive::FmvInfoEntry&)>& f)
{
    const s32 count = isAo ? 16 : 17;
    for (s32 i = 0; i < count; i++)
    {
        const relive::FmvInfoArray& list = isAo ? AO::Path_Get_PathRoot(i)->mFmvArray : ::Path_Get_PathRoot(i)->mFmvArray;
        for (size_t j = 0; list.mArray && j < list.mCount; j++)
        {
            if (list.mArray[j].mName && *list.mArray[j].mName)
            {
                f(list.mArray[j]);
            }
        }
    }
}

// AO only: the music stops for it when the list says so
static bool StopsMusic(bool isAo, const relive::FmvInfoEntry& rec)
{
    return isAo && rec.mFlags != 0;
}

static bool PutsDispEnv(bool isAo, const relive::FmvInfoEntry& rec)
{
    return isAo ? rec.mFlag2 == 1 : rec.mFlags == 1;
}

std::string FmvList::NameInTlv(bool isAo, const relive::FmvInfoEntry& rec)
{
    if (!rec.mName)
    {
        return {};
    }
    bool plainSomewhere = false;
    ForEachEntry(isAo, [&](const relive::FmvInfoEntry& other) {
        if (std::string(other.mName) == rec.mName && StopsMusic(isAo, other) == false)
        {
            plainSomewhere = true;
        }
    });
    if (plainSomewhere && StopsMusic(isAo, rec))
    {
        return std::string(rec.mName) + kStopSuffix;
    }
    return rec.mName;
}

void FmvList::Write(FileSystem& fs, const FileSystem::Path& dataDir, bool isAo)
{
    nlohmann::json fmvs = nlohmann::json::object();
    ForEachEntry(isAo, [&](const relive::FmvInfoEntry& rec) {
        const std::string name = NameInTlv(isAo, rec);
        nlohmann::json e = nlohmann::json::object();
        if (name != rec.mName)
        {
            e["file"] = rec.mName;
        }
        if (isAo)
        {
            e["stop_music"] = StopsMusic(isAo, rec);
        }
        e["put_disp_env"] = PutsDispEnv(isAo, rec);
        fmvs[name] = e;
    });

    nlohmann::json j;
    j["version"] = 1;
    j["fmvs"] = fmvs;

    FileSystem::Path file = dataDir;
    file.Append("fmvs.json");
    const std::string text = j.dump(2);
    fs.Save(file, std::vector<u8>(text.begin(), text.end()));
}
