#include "stdafx.h"
#include "QuikSaveTypes.hpp"
#include "BaseMap.hpp"
#include "BitField.hpp"
#include "logger.hpp"
#include "data_conversion/relive_tlvs.hpp"
#include <vector>

static void WriteFlags(SerializedObjectData& pSaveBuffer, const relive::Path_TLV* pTlv, const BitField8<relive::TlvFlags>& flags)
{
    pSaveBuffer.WriteU8(flags.Raw().all);
    pSaveBuffer.WriteU8(pTlv->mTlvSpecificMeaning);
}

// The TLVs whose flags a save has, in the order it has them
static std::vector<relive::Path_TLV*> TlvsOfASave(BaseMap& map)
{
    std::vector<relive::Path_TLV*> tlvs;
    std::vector<relive::Path_TLV*> last;
    std::vector<relive::Path_TLV*> afterLast;
    for (auto& binaryPath : map.GetLoadedPaths())
    {
        for (auto& cam : binaryPath->GetCameras())
        {
            for (auto& pTlv : cam->mTlvs.mTlvs)
            {
                switch (pTlv->mAttribute)
                {
                    case relive::QuiksaveAttribute::eClearTlvFlags_1:
                    case relive::QuiksaveAttribute::eKeepTlvFlags_2:
                        tlvs.push_back(pTlv.get());
                        break;
                    case relive::QuiksaveAttribute::eKeepTlvFlagsLast_3:
                        last.push_back(pTlv.get());
                        break;
                    case relive::QuiksaveAttribute::eKeepTlvFlagsAfterLast_4:
                        afterLast.push_back(pTlv.get());
                        break;
                    case relive::QuiksaveAttribute::eDoNothing_0:
                        break;
                }
            }
        }
    }
    tlvs.insert(tlvs.end(), last.begin(), last.end());
    tlvs.insert(tlvs.end(), afterLast.begin(), afterLast.end());
    return tlvs;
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
}

void BaseMap::RestoreQuicksaveBlyData(SerializedObjectData& pSaveData)
{
    pSaveData.ReadRewind();

    const u32 flagsTotal = pSaveData.ReadU32();
    mRestoredResetTlvs.clear();
    // (some of the original game's demo saves have more flags than are read here, so an exact match can't be asked for)
    std::vector<relive::Path_TLV*> tlvs = TlvsOfASave(*this);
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
}
