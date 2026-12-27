#include "AoSide.hpp"
#include "../../../../AliveLibAO/BirdPortal.hpp"
#include "../../../../AliveLibAO/MudokonListens.hpp"
#include "../../../BinaryPath.hpp"
#include "../../../data_conversion/relive_tlvs.hpp"

// Oddysee's rules the core asks by name: each is the game's own test
namespace Bot {

bool AoSide::MudokonRunsIntoAPortal(const FP& absDx, const FP& absDy) const
{
    return AO::BirdPortal::MudokonRunsIn(absDx, absDy);
}

bool AoSide::ScaresDoves(ReliveTypes type, const FP& absDx, const FP& absDy, const FP& scale, const FP& portalScale) const
{
    return AO::BirdPortal::ScaresDoves(type, absDx, absDy, scale, portalScale);
}

s32 AoSide::CellsAHopIntoAPortal() const
{
    return AO::Abe::kCellsAHopIntoAPortal;
}

s32 AoSide::CellsARunJumpIntoAPortal() const
{
    return AO::Abe::kCellsARunJumpIntoAPortal;
}

s32 AoSide::CellsAFollowerStopsFromHim() const
{
    return AO::MudokonListens::kCellsNearEnoughToListen;
}

bool AoSide::MudokonHearsSpeech(bool inCurrentCamera, bool deaf) const
{
    return AO::MudokonListens::HearsSpeech(inCurrentCamera, deaf);
}

bool AoSide::PullsALeverFrom(s32 x, s32 tlvLeft, s32 tlvRight, const FP& gridStep, bool facingLeft) const
{
    const AO::Abe::LeverUse use = AO::Abe::LeverUseAt(x, tlvLeft, tlvRight, gridStep, facingLeft);
    return use == AO::Abe::LeverUse::eFromLeft || use == AO::Abe::LeverUse::eFromRight;
}

Placement::Game AoSide::PlacementRules() const
{
    return Placement::Game::eAo;
}

s32 AoSide::AccountsForOnTheWayIn(BinaryPath& path) const
{
    for (auto& camera : path.GetCameras())
    {
        for (std::size_t i = 0; camera && i < camera->mTlvs.mTlvs.size(); i++)
        {
            const relive::Path_TLV& tlv = *camera->mTlvs.mTlvs[i];
            if (tlv.mTlvType == ReliveTypes::eKillUnsavedMuds)
            {
                return static_cast<s32>(static_cast<const relive::Path_KillUnsavedMuds&>(tlv).mMudsToKillCount);
            }
        }
    }
    return 0;
}

} // namespace Bot
