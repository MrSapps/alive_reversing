#include <cmath>
#include "../../TaskBase.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Kill.hpp"
#include "../Recruit.hpp"
#include "../Rescue.hpp"
#include "../../Scrabs/ScrabWary.hpp"
#include "../../Use/Use.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

#include "Helpers.hpp"

namespace BotAe {

// (AE, saving them) A cell on the portal's screen level with it, out of reach of its doves (BirdPortal::IsScaredAway: 75
// by its scale from its left), not on a trap door or a lift: where a Mudokon waits for the chant and he chants from
bool DovesSpot(const NavGraph& g, const World& w, s32 n, s32 cam, s32 left, s32 py, s32 scale, s32 minOff)
{
    const NavNode& at = g.Nodes()[n];
    const s32 off = std::abs(at.mX - left) * scale;
    if (g.CameraOf(at.mX, at.mY - 5) != cam || at.mHazard || at.mTrapDoor >= 0 || std::abs(at.mY - py) > 5 || off < minOff || off > 300)
    {
        return false;
    }
    for (const LiftAt& lift : w.mLifts)
    {
        if (at.mX >= lift.mX1 - 4 && at.mX <= lift.mX2 + 4 && std::abs(lift.mY - at.mY) <= 10)
        {
            return false;
        }
    }
    return true;
}

// (AO) A Mudokon on a floor he has no way onto by any way at all, shut or not: told from its screen (Domain's askFrom)
bool AoNoWayOnto(const Bot& bot, const Entity& mud)
{
    // (where it was last seen, else its TLV: one off the screens that are loaded has no object, the Paramonian Temple's path 2,
    // Secret A's three a screen right of where he comes in)
    const NavGraph& g = bot.Nav();
    s32 mx = 0;
    s32 my = 0;
    Domain::MudAt(mud, mx, my);
    const s32 at = g.NodeAt(mx, my, mud.mHalf, 30);
    std::vector<s32> way;
    return !bot.IsAe() && at >= 0 && bot.AbeNode() >= 0 && !g.FindPath(bot.AbeNode(), at, [](const NavEdge& e) -> s32
                                                                        { return e.mCost; }, way);
}

} // namespace BotAe
