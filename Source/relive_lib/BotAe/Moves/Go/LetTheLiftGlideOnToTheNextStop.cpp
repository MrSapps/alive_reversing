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

// On a lift that is between two stops (a ride cut short): wait while it glides on to the next one.
std::optional<TaskStep> GoToTask::LetTheLiftGlideOnToTheNextStop(Going& going)
{
    Bot& bot = going.mBot;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();

    // On a lift that is between two of its stops (a ride that was cut short): it glides on to the next one
    for (const LiftAt& lift : bot.GetWorld().mLifts)
    {
        if (abe.mX < lift.mX1 || abe.mX > lift.mX2 || std::abs(lift.mY - abe.mY) > 6 || mLiftGlide > 150)
        {
            continue;
        }
        bool atStop = false;
        for (const NavNode& n : nav.Nodes())
        {
            atStop = atStop || (n.mLiftStop >= 0 && n.mX >= lift.mX1 && n.mX <= lift.mX2 && std::abs(n.mY - lift.mY) <= 1);
        }
        if (!atStop)
        {
            // (AE's stops where it is when the rope is let go: on to the stop the way goes from, the one it is
            // nearest by when both do. The Barracks' first path: the ride up from 2087,1660 was cut short where
            // the screen changes, with a Slig to see on the new one.)
            mLiftStood = lift.mY == mLiftGlideY ? mLiftStood + 1 : 0;
            mLiftGlideY = lift.mY;
            if (mLiftStood >= 4)
            {
                s32 best = -1;
                s32 bestCost = 0;
                bool holdUp = false;
                for (s32 i = 0; i < static_cast<s32>(nav.Nodes().size()); i++)
                {
                    const NavNode& n = nav.Nodes()[i];
                    std::vector<s32> on;
                    s32 cost = 0;
                    // (AE, saving Mudokons: not on to a stop on a screen whose Sligs in the background don't all have their backs
                    // to it for the ride there and the step off. The Barracks' Block 2, path 5: the ride down lift 33 from 960 cut
                    // short at 1088 as cam 11 came in, Slig #11003 at 1222,1240 facing the shaft: on to 1260 and shot. Back
                    // up to the stop he came from instead, and down again another time.)
                    // (the Sligs of a screen are only seen while he is on it: one turned back from is not gone on to again for a
                    // while from the other, where they are out of sight; up and down between the two screens of the shaft
                    // otherwise, cut short at each)
                    const s32 stopCam = nav.CameraOf(n.mX, n.mY - 5);
                    const bool zSaves = bot.IsAe() && bot.SavesMudokons() && n.mLiftStop >= 0 && !n.mHalf;
                    const bool zFacedNow = zSaves && stopCam == nav.CameraOf(abe.mX, abe.mY - 5) && ZShooterAbout(nav, bot.GetWorld(), n.mX, n.mY) &&
                                           !ZBacksTurnedFor(bot, nav, n, std::abs(n.mY - lift.mY) / 4 + 30);
                    if (zFacedNow)
                    {
                        mLiftFaced[stopCam] = static_cast<s32>(abe.mFrame);
                        // (the Barracks' Block 2, path 5: the ride up lift 33 from 1260 cut short at 1004 as the top screen
                        // came in, its two Sligs at 1300,819 and 1300,899 facing the shaft: back down to 1260, on down to
                        // 1500, and up again, for ever. They turn about now and then: he waits where he is for their backs,
                        // a while, before he goes back down.)
                        holdUp = holdUp || (n.mY < lift.mY && n.mX >= lift.mX1 && n.mX <= lift.mX2 && n.mHalf == abe.mHalfScale &&
                                            mLiftHold < 400 && (mIsGoal(i) || nav.FindPath(i, mIsGoal, bot.EdgeCostFn(), on, &cost)));
                    }
                    const auto faced = mLiftFaced.find(stopCam);
                    const bool zFaced = zFacedNow || (zSaves && faced != mLiftFaced.end() && stopCam != nav.CameraOf(abe.mX, abe.mY - 5) && static_cast<s32>(abe.mFrame) - faced->second < 300);
                    if (n.mLiftStop >= 0 && n.mX >= lift.mX1 && n.mX <= lift.mX2 && n.mHalf == abe.mHalfScale && !zFaced && (mIsGoal(i) || nav.FindPath(i, mIsGoal, bot.EdgeCostFn(), on, &cost)))
                    {
                        cost += std::abs(n.mY - lift.mY);
                        if (best < 0 || cost < bestCost)
                        {
                            best = i;
                            bestCost = cost;
                        }
                    }
                }
                if (holdUp)
                {
                    if (mLiftHold == 0)
                    {
                        bot.Log("the lift stands between its stops at " + std::to_string(lift.mY) + ": the Sligs of the stop above face it: waiting for their backs");
                    }
                    mLiftHold += 2;
                    return TaskStep::Do(Prim::Wait(2));
                }
                if (best >= 0 && ShaftSligHold(bot, lift.mY, nav.Nodes()[best].mY))
                {
                    mSteps--;
                    return TaskStep::Do(Prim::Wait(2));
                }
                if (best >= 0)
                {
                    mLiftStood = 0;
                    bot.Log("the lift stands between its stops at " + std::to_string(lift.mY) + ": on to " + std::to_string(nav.Nodes()[best].mY));
                    return TaskStep::Do(Prim::Lift(nav.Nodes()[best].mY));
                }
            }
            mLiftGlide++;
            return TaskStep::Do(Prim::Wait(2));
        }
    }
    mLiftGlide = 0;
    mLiftHold = 0;
    return std::nullopt;
}

} // namespace BotAe
