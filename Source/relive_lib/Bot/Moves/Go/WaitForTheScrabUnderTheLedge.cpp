#include <cmath>
#include "../../Actions/TaskBase.hpp"
#include "../../Actions/Items/Disarm.hpp"
#include "../GoTo.hpp"
#include "../../Actions/Mudokons/Recruit.hpp"
#include "../../Actions/Mudokons/Rescue.hpp"
#include "../../Actions/Bridge.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Actions/Sligs/TrapSlig.hpp"
#include "../../Actions/Use/Use.hpp"
#include "../../BeatWay.hpp"
#include "../../ZWindow.hpp"
#include "../../Bot.hpp"
#include "../../Domain.hpp"
#include "../../ThrowArc.hpp"
#include "../../FartFlight.hpp"
#include "../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../Actions/TaskHelpers.hpp"


namespace Bot {

// A hop that ends hanging from a ledge with a Scrab loose just under it: not while the Scrab is by that ledge.
std::optional<TaskStep> GoToTask::WaitForTheScrabUnderTheLedge(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;
    const NavEdge& first = *going.mFirst;

    // A hop that ends hung from a ledge, with a Scrab loose on a floor just under it: not while the Scrab is by
    // that ledge or on its way to it. Hung, his feet are in its reach. (The Scrab vault's path 6, in a run from
    // the Mines: hung at 2912,1140 with the Scrab of the pen under it at 2880 on the floor at 1240 and coming.
    // Begun 60 frames earlier in a run of that path alone, it was 50 short of him and he was up.)
    // (a hop of four cells over a gap is one: it comes down short and he catches the edge. One of three clears
    // it: the Scrab vault's path 1, over the pen at 512,460, where the Scrab is under him whenever he goes.)
    going.mOverGap = first.mKind == EdgeKind::eHop && std::abs(nav.Nodes()[first.mTo].mY - nav.Nodes()[cur].mY) <= 10 &&
                         std::abs(nav.Nodes()[first.mTo].mX - nav.Nodes()[cur].mX) >= 4 * NavGraph::GridStep(nav.Nodes()[cur].mHalf) &&
                         nav.NodeAt((nav.Nodes()[first.mTo].mX + nav.Nodes()[cur].mX) / 2, nav.Nodes()[cur].mY, nav.Nodes()[cur].mHalf, 12) < 0;
    const bool& overGap = going.mOverGap;
    if (overGap && mScrabUnderWaits < 900)
    {
        const NavNode& ledge = nav.Nodes()[first.mTo];
        const s32 scale = ledge.mHalf ? 2 : 1;
        for (const ScrabAt& scrab : bot.GetWorld().mScrabs)
        {
            const s32 off = scrab.mX - ledge.mX;
            const bool coming = (off < 0) == !scrab.mFacesLeft;
            if (!scrab.mPossessed && scrab.mHalf == ledge.mHalf && scrab.mY > ledge.mY + 20 && (scrab.mY - ledge.mY) * scale <= 130 && std::abs(off) * scale < (coming ? 450 : 150))
            {
                if (mScrabUnderWaits++ == 0)
                {
                    bot.Log("a Scrab under the ledge at " + std::to_string(ledge.mX) + "," + std::to_string(ledge.mY) + ": waiting for it to be gone from there");
                }
                mSteps--;
                return TaskStep::Do(Prim::Wait(1));
            }
        }
    }
    return std::nullopt;
}

} // namespace Bot
