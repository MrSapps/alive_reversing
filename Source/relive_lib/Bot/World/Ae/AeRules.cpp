#include "AeSide.hpp"
#include <cstdlib>
#include "../../../../AliveLibAE/Abe.hpp"
#include "../../../../AliveLibAE/BirdPortal.hpp"

// Exoddus' rules the core asks by name: each is the game's own test
namespace Bot {

bool AeSide::MudokonRunsIntoAPortal(const FP& absDx, const FP& absDy) const
{
    return ::BirdPortal::MudokonRunsIn(absDx, absDy);
}

bool AeSide::ScaresDoves(ReliveTypes type, const FP& absDx, const FP& absDy, const FP& scale, const FP& portalScale) const
{
    return ::BirdPortal::ScaresDoves(type, absDx, absDy, scale, portalScale);
}

s32 AeSide::CellsAHopIntoAPortal() const
{
    return ::Abe::kCellsIntoAPortal;
}

s32 AeSide::CellsARunJumpIntoAPortal() const
{
    return ::Abe::kCellsIntoAPortal;
}

// Mudokon::LastGameSpeak: a word counts for one on his screen (and at his scale, which the cell's floor says, not this). Its numbers are not shared
// with the game's code yet: the game's line is read, not called.
bool AeSide::MudokonHearsSpeech(bool inCurrentCamera, bool deaf) const
{
    return inCurrentCamera && !deaf;
}

// Exoddus pulls the lever whose object's box holds the point a cell ahead of him (Abe::HandleDoAction_455BD0), from inside its TLV. The object stands at the
// middle of the TLV (LeverInit) and is not there before its screen is: so the cell ahead of him is the one the middle is in. Whether its box is met there the
// try in the game says (the pull's own Until).
bool AeSide::PullsALeverFrom(s32 x, s32 tlvLeft, s32 tlvRight, const FP& gridStep, bool facingLeft) const
{
    const s32 step = FP_GetExponent(gridStep);
    const s32 ahead = x + (facingLeft ? -step : step);
    return std::abs(2 * ahead - (tlvLeft + tlvRight)) < step;
}

Placement::Game AeSide::PlacementRules() const
{
    return Placement::Game::eAe;
}

} // namespace Bot
