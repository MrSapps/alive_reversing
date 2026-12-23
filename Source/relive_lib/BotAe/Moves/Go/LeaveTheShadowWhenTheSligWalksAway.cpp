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

// AO: in a shadow on the floor of a Slig on its beat: leave it only while the Slig walks away with room enough.
std::optional<TaskStep> GoToTask::LeaveTheShadowWhenTheSligWalksAway(Going& going)
{
    Bot& bot = going.mBot;
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;
    const bool& atGoal = going.mAtGoal;
    bool& led = going.mLed;
    bool& zOther = going.mZOther;

    // (AO, saving them: in a shadow on the floor of a Slig awake on its beat on that screen, out of it along that floor to the
    // next way off it: only as it walks away from all of that with room enough, BeatRoom. The landing in the shadow turned it to
    // him (Slig::Brain_Walking turns to any suspicious noise on its screen: Abe's walk, hoist and landing), and he stays unseen
    // there till it walks away again. The Rupture Farms return's path 16, in the shadow of 3458..3534 on the floor of 795 with
    // Slig#9010 walking 3351..3549 of it, out to the way down at 3637: walked out whenever, he was shot on that floor 24 to 79
    // times a seed, "Cross fall 3637,795->3562,1174". Not for the way down onto that floor: the landing is a noise it turns to
    // whichever way it walks, so a wait up there for it to walk away bought nothing; it was tried, the Rupture Farms' path 16
    // first visit lost 3 of 10 to the timing it shifted.)
    if (!atGoal && !led && !zOther && !mDropTimed && !nav.Input().mIsAe && bot.SavesMudokons() && mBeatWaits < 1500 && !bot.GetWorld().mSligs.empty() && !bot.GetWorld().mInvisible &&
        (nav.Nodes()[cur].mHidden || nav.Nodes()[cur].mHiddenStill))
    {
        std::vector<s32> way;
        if (nav.FindPath(cur, mIsGoal, bot.EdgeCostFn(false, true), way) && !way.empty())
        {
            const NavEdge& out = nav.Edges()[static_cast<std::size_t>(way[0])];
            const NavNode& land = nav.Nodes()[cur];
            if (out.mKind == EdgeKind::eWalk && !nav.Nodes()[out.mTo].mHidden && std::abs(nav.Nodes()[out.mTo].mY - land.mY) <= 10)
            {
                // (the walk along that floor after: to where the way leaves it)
                s32 lastX = land.mX;
                bool offFloor = false;
                for (std::size_t k = 0; k < way.size(); k++)
                {
                    const NavEdge& e = nav.Edges()[static_cast<std::size_t>(way[k])];
                    if (e.mKind != EdgeKind::eWalk || std::abs(nav.Nodes()[e.mTo].mY - land.mY) > 10)
                    {
                        offFloor = true;
                        break;
                    }
                    lastX = nav.Nodes()[e.mTo].mX;
                }
                // (only for a walk to a way off that floor on that screen, as to the way down at 3637 there; one
                // on along the floor to another screen is left to the ways as before. The Stock Yards' path 1, from the shadow of
                // 1639,796 on to 2288 and back: 371 frames wanted of the Slig of 1373..1581, waited out each time, 15 deaths for 3.)
                const bool stretchOk = (offFloor && nav.CameraOf(lastX, land.mY - 5) == nav.CameraOf(land.mX, land.mY - 5));
                // (the walk at some 2.7 a frame, and 30 for the way off at the end)
                const s32 need = 30 + std::abs(lastX - land.mX) * 10 / 19;
                const s32 landCam = nav.CameraOf(land.mX, land.mY - 5);
                for (const SligAt& s : stretchOk ? bot.GetWorld().mSligs : std::vector<SligAt>{})
                {
                    // (only on the way off its beat. One whose beat the walk ends on or goes through is never away
                    // from all of it, and is left to the ways as before: the Stock Yards' path 1, from the shadow of 1639,796 along to
                    // the hoist of 1389 and on, through the two Sligs' beat of 1373..1581, waited out 1,500 frames each time, 15
                    // deaths for 3.)
                    if (((lastX >= s.mBeatMin - 25 && lastX <= s.mBeatMax + 25) || (std::min(land.mX, lastX) <= s.mBeatMin && std::max(land.mX, lastX) >= s.mBeatMax)))
                    {
                        continue;
                    }
                    if (s.mAsleep || s.mPossessed || !s.mSeen || s.mHalf != land.mHalf || std::abs(s.mY - land.mY) > 30 || nav.CameraOf(s.mX, s.mY - 5) != landCam || s.mBeatMax <= s.mBeatMin ||
                        BeatRoom(s, std::min(land.mX, lastX), std::max(land.mX, lastX), need))
                    {
                        continue;
                    }
                    if (mBeatWaits == 0)
                    {
                        bot.Log("a Slig walks the floor of the shadow at " + std::to_string(land.mX) + "," + std::to_string(land.mY) + ", at " + std::to_string(s.mX) + " (" + std::to_string(s.mBeatMin) + ".." +
                                std::to_string(s.mBeatMax) + "): out only as it walks away with " + std::to_string(need) + " frames to spare");
                    }
                    mBeatWaits += 3;
                    mSteps--;
                    return TaskStep::Do(Prim::Wait(3));
                }
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
