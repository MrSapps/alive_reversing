#include <cmath>
#include "../../TaskBase.hpp"
#include "../../Mudokons/Recruit.hpp"
#include "../ScrabWary.hpp"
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

namespace BotAe {

// AO: down past the Scrab as it turns at the end of its beat under his ledge, and on at once by a running jump to the
// ledge across (the Stock Yards' path 6).
std::optional<TaskStep> ScrabWaryTask::GoDownPastTheScrabAsItTurnsAtTheEndOfItsBeat(Waiting& waiting)
{
    Bot& bot = waiting.mBot;
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const s32& cur = waiting.mCur;
    const std::vector<char>& hot = waiting.mHot;
    const Entity*& entity = waiting.mEntity;
    s32& lo = waiting.mLo;
    s32& hi = waiting.mHi;
    s32& out = waiting.mOut;
    s32& count = waiting.mCount;

    // (AO: down past the Scrab as it turns at the end of its beat under the ledge he waits on, and on at once by a running
    // jump to the ledge across: it turns twice more as it sees him, and he is up before it is at him. The Stock Yards'
    // path 6, the pit of 2363..2588 at 339 whose Scrab runs end to end: "Wait for the Scrab to get beneath you on the
    // right side then jump to the bottom of the pit and immediately do a running jump to the left ledge and pull up just in
    // time." Measured both ways (build-bot/sh3/sy): the hop begun on its turn's frames 4 to 12 got him up every time; on
    // frames 1 to 3, or once it stood, it had him. Waited for, a moment it was far enough off never came, its beat being
    // the whole pit, and he went anyway: 69 deaths there in the run of 12-06.)
    // (and while there is such a moment to wait for, no going anyway at another for a good while: the Stock Yards' path 6,
    // gone anyway before the Scrab came to turn under him, it saw him and was at him as he came down)
    waiting.mGuideArmed = false;
    if (!bot.IsAe() && !entity && mWentAt == 0 && abe.mMove == Move::eIdle && abe.Settled())
    {
        const NavNode& at = nav.Nodes()[cur];
        for (s32 k = at.mFirstEdge; k < at.mFirstEdge + at.mEdgeCount; k++)
        {
            const NavEdge& hop = nav.Edges()[k];
            if (hop.mKind != EdgeKind::eHop || !hot[hop.mTo] || hop.mLeft != abe.mFacingLeft)
            {
                continue;
            }
            const NavNode& land = nav.Nodes()[hop.mTo];
            if (const std::optional<TaskStep> outcome = FindTheEndsOfTheFloorHeComesDownOn(waiting, hop, land))
            {
                return *outcome;
            }
            waiting.mEnd = hop.mLeft ? hi : lo;
            const s32& end = waiting.mEnd;
            if (std::abs(land.mX - end) < 100 / (land.mHalf ? 2 : 1))
            {
                continue;
            }
            if (const std::optional<TaskStep> outcome = FindTheRunningJumpOffThatFloorAndTheScrabsOnIt(waiting, hop, land))
            {
                return *outcome;
            }
            if (out < 0 || count != 1)
            {
                continue;
            }
            if (const std::optional<TaskStep> outcome = WatchTheScrabTurnAtTheEndOfItsFloor(waiting))
            {
                return *outcome;
            }
            // (as early in it as is safe: from the hop's start to his pull up is some 60 frames, and a Scrab that has seen
            // him before is at him sooner. Gone at frames 3 to 6 of the turn, the hop began at its frame 8 and he was taken
            // as he pulled up.)
            if (mTurnFrom == 0 || abe.mFrame < mTurnFrom + 2 || abe.mFrame > mTurnFrom + 5)
            {
                continue;
            }
            waiting.mOn = std::vector<s32>{k, out};
            const s32 up = nav.Edges()[out].mTo;
            waiting.mRest = {};
            std::vector<s32>& rest = waiting.mRest;
            if (up != mGoal && !nav.FindPath(up, mGoal, bot.EdgeCostFn(true), rest))
            {
                continue;
            }
            if (const std::optional<TaskStep> outcome = GoDownPastTheScrabAndUpAcrossAtOnce(waiting, land))
            {
                return *outcome;
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
