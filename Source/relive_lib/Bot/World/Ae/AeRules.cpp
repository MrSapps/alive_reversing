#include "AeSide.hpp"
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

// NOT DONE: Exoddus pulls the lever whose object's box holds the point a cell ahead of him (Abe::HandleDoAction_455BD0): that box is the object's, not
// the TLV's. Until it is read from the lever's object no lever is offered.
bool AeSide::PullsALeverFrom(s32, s32, s32, const FP&, bool) const
{
    return false;
}

Placement::Game AeSide::PlacementRules() const
{
    return Placement::Game::eAe;
}

} // namespace Bot
