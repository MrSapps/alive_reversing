#include "stdafx.h"
#include "QuikSaveTypes.hpp"
#include "BaseMap.hpp"
#include "BitField.hpp"
#include "logger.hpp"
#include "data_conversion/relive_tlvs.hpp"
#include <algorithm>
#include <vector>

static void WriteFlags(SerializedObjectData& pSaveBuffer, const relive::Path_TLV* pTlv, const BitField8<relive::TlvFlags>& flags)
{
    pSaveBuffer.WriteU8(flags.Raw().all);
    pSaveBuffer.WriteU8(pTlv->mTlvSpecificMeaning);
}

// The TLVs whose flags a save has, in the order it has them
static std::vector<relive::Path_TLV*> TlvsOfASave(BaseMap& map)
{
    // The original's first; then, each behind all that were in a save before them, those found later: so an older save, which has fewer, still reads
    static const std::vector<relive::QuiksaveAttribute> kInOrder[] = {
        {relive::QuiksaveAttribute::eClearTlvFlags_1, relive::QuiksaveAttribute::eKeepTlvFlags_2},
        {relive::QuiksaveAttribute::eKeepTlvFlagsLast_3},
        {relive::QuiksaveAttribute::eKeepTlvFlagsAfterLast_4},
        {relive::QuiksaveAttribute::eDoNothing_0},
    };
    std::vector<relive::Path_TLV*> tlvs;
    for (const std::vector<relive::QuiksaveAttribute>& kinds : kInOrder)
    {
        for (auto& binaryPath : map.GetLoadedPaths())
        {
            for (auto& cam : binaryPath->GetCameras())
            {
                for (auto& pTlv : cam->mTlvs.mTlvs)
                {
                    if (std::find(kinds.begin(), kinds.end(), pTlv->mAttribute) != kinds.end())
                    {
                        tlvs.push_back(pTlv.get());
                    }
                }
            }
        }
    }
    return tlvs;
}

static std::vector<relive::Path_LiftPoint*> LiftPointsOf(BaseMap& map)
{
    std::vector<relive::Path_LiftPoint*> points;
    for (auto& binaryPath : map.GetLoadedPaths())
    {
        for (auto& cam : binaryPath->GetCameras())
        {
            for (auto& pTlv : cam->mTlvs.mTlvs)
            {
                if (pTlv->mTlvType == ReliveTypes::eLiftPoint)
                {
                    points.push_back(static_cast<relive::Path_LiftPoint*>(pTlv.get()));
                }
            }
        }
    }
    return points;
}

std::vector<s16> BaseMap::LiftNumbers()
{
    std::vector<s16> numbers;
    for (const relive::Path_LiftPoint* pPoint : LiftPointsOf(*this))
    {
        numbers.push_back(pPoint->mLiftPointId);
    }
    return numbers;
}

void BaseMap::RestoreLiftNumbers(const std::vector<s16>& numbers)
{
    if (numbers.empty())
    {
        // A save from before they were kept
        return;
    }
    const std::vector<relive::Path_LiftPoint*> points = LiftPointsOf(*this);
    if (points.size() != numbers.size())
    {
        LOG_WARNING("Save data has the numbers of %d lift points, the loaded paths have %d", static_cast<s32>(numbers.size()), static_cast<s32>(points.size()));
        return;
    }
    for (std::size_t i = 0; i < points.size(); i++)
    {
        points[i]->mLiftPointId = numbers[i];
    }
}

void BaseMap::SaveQuicksaveBlyData(SerializedObjectData& pSaveBuffer)
{
    pSaveBuffer.WriteRewind();

    const std::vector<relive::Path_TLV*> tlvs = TlvsOfASave(*this);
    pSaveBuffer.WriteU32(static_cast<u32>(tlvs.size()));
    for (const relive::Path_TLV* pTlv : tlvs)
    {
        BitField8<relive::TlvFlags> flags = pTlv->mTlvFlags;
        // The flags are cleared for what the load's screen change makes again. That is of the path he is in only: what a TLV of
        // another path of the level was left with (a level loader that took him away stays "created") nothing makes again, so
        // it is kept as it is, and he finds that path as the unsaved game would have it
        const bool ofThisPath = pTlv->mId.GetTlvInfo().pathId == static_cast<u8>(mCurrentPath);
        if (ofThisPath && pTlv->mAttribute == relive::QuiksaveAttribute::eClearTlvFlags_1 && flags.Get(relive::TlvFlags::eBit1_Created))
        {
            flags.Clear(relive::TlvFlags::eBit1_Created);
            flags.Clear(relive::TlvFlags::eBit2_Destroyed);
        }
        WriteFlags(pSaveBuffer, pTlv, flags);
    }
    for (const s16 number : LiftNumbers())
    {
        pSaveBuffer.Write(number);
    }
}

void BaseMap::RestoreQuicksaveBlyData(SerializedObjectData& pSaveData)
{
    pSaveData.ReadRewind();

    const u32 flagsTotal = pSaveData.ReadU32();
    mRestoredResetTlvs.clear();
    // (some of the original game's demo saves have more flags than are read here, so an exact match can't be asked for)
    std::vector<relive::Path_TLV*> tlvs = TlvsOfASave(*this);
    mTlvsNotInTheSave.assign(tlvs.begin() + static_cast<std::ptrdiff_t>(std::min<std::size_t>(flagsTotal, tlvs.size())), tlvs.end());
    if (tlvs.size() > flagsTotal)
    {
        // A path is loaded that the save was made without, or it is of before the last ones were in it: they keep the flags they were loaded with
        LOG_WARNING("Save data has no flags for all the loaded TLVs (%d of %d)", flagsTotal, static_cast<s32>(tlvs.size()));
        tlvs.resize(flagsTotal);
    }
    for (relive::Path_TLV* pTlv : tlvs)
    {
        const bool isLastTlv = pTlv->mTlvFlags.Get(relive::TlvFlags::eBit3_End_TLV_List);

        pTlv->mTlvFlags.Raw().all = pSaveData.ReadU8();

        // OG bug: the bly data can overwrite the end tlv list flag so we restore it
        if (pTlv->mTlvFlags.Get(relive::TlvFlags::eBit3_End_TLV_List) != isLastTlv)
        {
            LOG_WARNING("Bly data load removed end list terminator flag, putting it back");
            pTlv->mTlvFlags.Set(relive::TlvFlags::eBit3_End_TLV_List);
        }

        pTlv->mTlvSpecificMeaning = pSaveData.ReadU8();
        if (pTlv->mTlvFlags.Get(relive::TlvFlags::eBit4_ResetThisVisit))
        {
            mRestoredResetTlvs.push_back(pTlv);
        }
    }

    pSaveData.SkipRead((flagsTotal - static_cast<u32>(tlvs.size())) * 2);
    std::vector<s16> numbers;
    while (pSaveData.CanRead())
    {
        numbers.push_back(*pSaveData.ReadTmpPtr<s16>());
    }
    RestoreLiftNumbers(numbers);
}
