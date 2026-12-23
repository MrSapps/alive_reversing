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


namespace BotAe {

// AE: a hop onto a floor where a Slig is awake: wait for quiet to follow it.
std::optional<TaskStep> GoToTask::HopOntoAFloorASligWalks(Going& going)
{
    Bot& bot = going.mBot;
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    std::vector<s32>& path = going.mPath;

    // (AE, saving them: a hop onto a floor a Slig awake walks, level or down, the same as HopStep's: with quiet for what
    // comes after. BombStep times the hop for the flying mines alone. The Barracks' path 5, Secret 19: hopped from
    // 2687,2179 to 2762,2180 as the mines let him, with the Slig of 2937..2987 walking at him; shot as he landed, 81 times.
    // "Once the Slig leaves, hop across the ledges".)
    if (bot.GetBombCycle().Any() && bot.IsAe() && bot.SavesMudokons() && !bot.GetWorld().mInvisible && nav.Edges()[path[0]].mKind == EdgeKind::eHop && mHopWaits < 3000)
    {
        const NavNode& to = nav.Nodes()[nav.Edges()[path[0]].mTo];
        // (not where he stands is no better: in the open on a floor a Slig walks too, he goes on rather than wait to be
        // shot. The same path 5, back from Secret 19: out of the shadow at 3012 behind the Slig of 2937..3037, waited for
        // it at 2937 to leave the floor he hops onto and shot as it turned, 63 times.)
        // (a Slig's beat on him is one within 100 of him on his floor: from 2687,2179 the Slig of 2937..3037 sees him too, and
        // there the wait is what keeps him alive, 2762 and 2837 hopped onto as it walked at him, 87 deaths)
        const AbeState& me = bot.Abe();
        bool beat = false;
        for (const SligAt& slig : bot.GetWorld().mSligs)
        {
            beat = beat || (!slig.mPossessed && !slig.mAsleep && slig.mHalf == me.mHalfScale && std::abs(slig.mY - me.mY) <= 45 && std::abs(slig.mX - me.mX) < 100);
        }
        // (but hidden where he stands, out only once every Slig awake on his floor has its back to him: the same path 5,
        // back from Secret 19, in the shadow at 3062 with the Slig of 2937..3037 walking at him 125 off, he hopped out to
        // 3137 in front of it, was shot and knocked down to 3212,2300.)
        bool facing = false;
        for (const SligAt& slig : bot.GetWorld().mSligs)
        {
            facing = facing || (!slig.mPossessed && !slig.mAsleep && slig.mHalf == me.mHalfScale && std::abs(slig.mY - me.mY) <= 45 && std::abs(slig.mX - me.mX) < 375 &&
                                slig.mFacingLeft == (me.mX < slig.mX));
        }
        // (and hidden, out only once the flying mines of the way on from where he hops to are known: the same path 5, out of
        // the shadow at 3062 to 3137 as the Slig turned its back, he stood there "watching where they go", the mine of
        // 3071,2274 under him not seen for a lap yet, and the Slig came back and shot him.)
        bool unknown = false;
        if (nav.Nodes()[cur].mHidden)
        {
            std::vector<Body> ahead;
            Bodies(nav, path, 0, std::min<std::size_t>(path.size(), 3), false, true, ahead);
            for (const Body& b : ahead)
            {
                unknown = unknown || bot.GetBombCycle().Watching(b.mHalf, BombBody(b)) || bot.GetBombCycle().Missing(b.mHalf, BombBody(b));
            }
        }
        if (nav.Nodes()[cur].mHidden && (facing || unknown) && mHopWaits < 1500)
        {
            if (mHopWaits++ == 0)
            {
                bot.Log("hidden at " + std::to_string(me.mX) + "," + std::to_string(me.mY) + (facing ? " with a Slig of his floor facing him: the hop out when it has its back to him" : " with flying mines ahead not known yet: watched from here"));
            }
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
        if (!to.mHidden && SligSeesIn(bot, to.mX, to.mY, to.mHalf) < 120 && !beat)
        {
            if (mHopWaits++ == 0)
            {
                bot.Log("a Slig walks the floor he hops onto at " + std::to_string(to.mX) + "," + std::to_string(to.mY) + ", with flying mines about: when it has left");
            }
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
        mHopWaits = 0;
    }
    return std::nullopt;
}

} // namespace BotAe
