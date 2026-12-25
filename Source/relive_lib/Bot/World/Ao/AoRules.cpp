#include "AoSide.hpp"
#include "../../../../AliveLibAO/BirdPortal.hpp"
#include "../../../../AliveLibAO/MudokonListens.hpp"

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

} // namespace Bot
