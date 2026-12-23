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

#include "OffTheScreen.hpp"

namespace Bot {

// The cells off the portal's screen that have a way back to a cell out of reach of its doves; in the Barracks, with
// none level with it, back to another floor of its screen.
std::optional<TaskStep> RescueTask::FindTheCellsOffTheScreenToComeBackFrom(Rescuing& r, OffTheScreen& away)
{
    Bot& bot = r.mBot;
    const NavGraph*& g = away.mG;
    const World*& w = away.mW;
    const s32& cam = away.mCam;
    const s32& left = away.mLeft;
    const s32& py = away.mPy;
    const s32& scale = away.mScale;
    const bool& half = away.mHalf;
    const s32& from = away.mFrom;

    const NavGraph::EdgeCost cost = bot.EdgeCostFn();
    std::vector<char> off(g->Nodes().size(), 0);
    if (from >= 0)
    {
        std::vector<s32> none;
        g->FindPath(from, [g, cam, &off](s32 n)
                    {
                        off[n] = g->CameraOf(g->Nodes()[n].mX, g->Nodes()[n].mY - 5) != cam ? 1 : 0;
                        return false;
                    }, cost, none);
    }
    const auto inReach = [left, py, scale, half](const NavNode& at)
    { return at.mHalf == half && std::abs(at.mX - left) * scale < 75 + 2 && std::abs(at.mY - py) * scale < 30; };
    away.mClean = std::make_shared<std::vector<char>>(g->Nodes().size(), 0);
    std::shared_ptr<std::vector<char>>& clean = away.mClean;
    away.mCleanCount = 0;
    s32& cleanCount = away.mCleanCount;
        for (s32 n = 0; n < static_cast<s32>(off.size()); n++)
    {
        std::vector<s32> back;
        if (!off[n] || !g->FindPath(n, [g, w, cam, left, py, scale](s32 m)
                                     { return DovesSpot(*g, *w, m, cam, left, py, scale, 75 + 4); }, cost, back))
        {
            continue;
        }
        bool through = false;
        for (const s32 e : back)
        {
            through = through || inReach(g->Nodes()[g->Edges()[e].mTo]);
            // (AE, saving them: nor a way back that comes onto the portal's screen by a way he can't stop on, into a
            // drill's reach: the drill isn't about until its screen is, and that way is banned then. Bonewerkz'
            // Secret 24: off by the well of 1037,880, its way back lands at 937,980 under the drill of 926..949.)
            through = through;
        }
        // (and the way there likewise: off by the well of 1037,880 and on, the way went back down onto the portal's
        // screen under the drill, and was banned half way)
        std::vector<s32> there;
        
        if (!through)
        {
            (*clean)[n] = 1;
            cleanCount++;
        }
    }
    // (AE, saving them, the Barracks: none level with it: back to another floor of its screen, DovesSpotAny)
    
    return std::nullopt;
}

} // namespace Bot
