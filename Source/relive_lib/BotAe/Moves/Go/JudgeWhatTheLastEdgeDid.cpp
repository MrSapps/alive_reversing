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
#include "../../../MapWrapper.hpp"


namespace BotAe {

// What the last edge did: he waited in a door, went nowhere (the edge is banned), got meat, or where it led
// (learned).
std::optional<TaskStep> GoToTask::JudgeWhatTheLastEdgeDid(Going& going)
{
    Bot& bot = going.mBot;
    const std::string& lastFailed = going.mLastFailed;
    const AbeState& abe = bot.Abe();
    NavGraph& nav = bot.Nav();
    const s32& cur = going.mCur;

    // What the last edge really did (not after a reflex has moved him: where he is now is its doing)
    if (bot.Reflexes() != mReflexes)
    {
        mReflexes = bot.Reflexes();
        mLastEdge = -1;
    }
    if (mLastEdge >= 0)
    {
        const NavEdge& e = nav.Edges()[mLastEdge];
        // (a door he is still on his way through: it has gone nowhere yet, and is not judged until he stands.
        // Bonewerkz' path 2 in a run from its hub: the door at 1562,1400 was ruled out a frame before it let him
        // out at 1012,1240, and with it the only way back.)
        // (getting on or off the beast he rides the same: some 80 frames of it)
        // (and on it again where it was busy with something of its own as he got there: he only gets on it standing idle,
        // Abe::TryMountElum. Turned to it first, it was idling about, Scrabania's path 6 at 1614,1760.)
        const bool notReady = e.mKind == EdgeKind::eMount && !abe.mRiding && !bot.GetWorld().mMount.mReady;
        if (cur == mLastFrom && (e.mKind == EdgeKind::eDoor || e.mKind == EdgeKind::eMount || e.mKind == EdgeKind::eDismount) && (!abe.Settled() || notReady) && mDoorWaits < 120)
        {
            mDoorWaits++;
            mSteps--;
            return TaskStep::Do(Prim::Wait(1));
        }
        mDoorWaits = 0;
        // (a press to get on the beast that only turned him to it, Abe::TryMountElum: again, a few times)
        if (cur == mLastFrom && e.mKind == EdgeKind::eMount && !abe.mRiding && mMountPresses < 3)
        {
            mMountPresses++;
            mLastEdge = -1;
        }
        else if (cur == mLastFrom)
        {
            bot.Log("edge " + std::string(EdgeKindName(e.mKind)) + " from " + std::to_string(nav.Nodes()[cur].mX) + "," + std::to_string(nav.Nodes()[cur].mY) + " went nowhere" + (lastFailed.empty() ? "" : ": " + lastFailed));
            // (not one he was knocked down in the middle of: the Barracks' trophy room, where the orb's bolt at
            // the chant to go unseen knocks him back as he starts for the lock, and the way was banned for it)
            if (!bot.KnockedLately(80) && ++mSameSpot >= 2)
            {
                bot.BanEdge(mLastEdge);
                mSameSpot = 0;
            }
        }
        else
        {
            mSameSpot = 0;
            // (AO: let out by a bird portal onto the level of Paramites that team up there, with meat: some for them at once,
            // ArrivalFeedStep. The Paramonian Temple's path 2, Secret A, out at 7458 by the three of the tube: "This time when you
            // enter immediately throw the meat to your right and drop and roll, passing the Paramites as they charge towards the meat".)
            // (two of them about on his level of his screen at least, down from their webs: one alone keeps off him)
            const bool about = PackAwakeAt(bot.GetWorld(), nav, abe.mX, abe.mY, abe.mHalfScale);
            // (AO, saving them: and that bird portal is not come out of again this visit: they wait by its exit and have him as
            // he comes out, meat or not. The Paramonian Temple's path 2, Secret A: the second trip in, killed at 7469 89 times.)
            if (!bot.IsAe() && bot.SavesMudokons() && e.mKind == EdgeKind::ePortal && e.mFeature >= 0 && about)
            {
                bot.Log("Paramites that team up are about by the exit of the bird portal at " + std::to_string(abe.mX) + "," + std::to_string(abe.mY) + ": not come through again");
                for (s32 i = 0; i < static_cast<s32>(nav.Edges().size()); i++)
                {
                    if (nav.Edges()[i].mKind == EdgeKind::ePortal && nav.Edges()[i].mFeature == e.mFeature)
                    {
                        bot.BanEdge(i);
                    }
                }
            }
            if (!bot.IsAe() && bot.SavesMudokons() && e.mKind == EdgeKind::ePortal && bot.GetWorld().ThrowablesAreMeat() && bot.GetWorld().mRocks > 0 && (about || Domain::PackAwakeNear(nav, bot.GetWorld(), cur)) && Domain::PackLevel(nav, bot.GetWorld(), cur))
            {
                mArrivalFeed = 1;
                mArrivalFrames = 0;
                TaskStep fed;
                if (ArrivalFeedStep(bot, fed))
                {
                    return fed;
                }
            }
            if (mLeading && e.mKind == EdgeKind::eFall)
            {
                // On from the ledge, the way the drop went
                s32 at = cur;
                for (s32 k = 0; k < 4; k++)
                {
                    s32 next = -1;
                    const NavNode& n = nav.Nodes()[at];
                    for (s32 i = n.mFirstEdge; i < n.mFirstEdge + n.mEdgeCount; i++)
                    {
                        const NavEdge& w = nav.Edges()[i];
                        if (w.mKind == EdgeKind::eWalk && w.mLeft == e.mLeft && w.mFeature < 0 && !nav.Nodes()[w.mTo].mHazard)
                        {
                            next = w.mTo;
                        }
                    }
                    if (next < 0)
                    {
                        break;
                    }
                    at = next;
                }
                mAwayNode = at;
                mAwayTries = 0;
                mLeadWaits = 0;
            }
            if (cur != e.mTo)
            {
                bot.Log("edge " + std::string(EdgeKindName(e.mKind)) + " led to " + std::to_string(nav.Nodes()[cur].mX) + "," + std::to_string(nav.Nodes()[cur].mY) + ", not " + std::to_string(nav.Nodes()[e.mTo].mX) + "," + std::to_string(nav.Nodes()[e.mTo].mY));
                // (a lift ride that stopped at another floor was cut short: it goes where it goes)
                // (nor a hoist that left him on its own floor: not made, LearnsWhereLed)
                if (e.mKind != EdgeKind::eLift && LearnsWhereLed(nav, e, cur))
                {
                    // (a bird portal lets him out at its exit whichever cell it was hopped into from: the portal's
                    // other ways in learn it too. Learnt for the one cell only, the way went to a cell whose way in
                    // was still the old guess, and the step at the portal sent him back nearer, to and fro for good
                    // between 187 and 237 before the open portal of 287,980. Mudanchee vault's path 8, after a
                    // rewind.)
                    const s32 builtTo = e.mTo;
                    const EdgeKind kind = e.mKind;
                    const s32 feature = e.mFeature;
                    // (AE, saving them, the Brewery's Zulag 9 shaft: a drop onto a trap door gone on down through it, open,
                    // is learnt as a drop through it, NavGraph::LearnThroughTraps. "Bringing the two Mudokons down through the
                    // series of gaps in the floors": #1005's way off 612,880 after #2011 was led down it, z9/runs/r1s1)
                    if (bot.IsAe() && bot.SavesMudokons() && bot.GetWorld().mBrewery && bot.Abe().mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && nav.Input().mPath == 17)
                    {
                        nav.LearnThroughTraps();
                    }
                    nav.LearnEdge(mLastEdge, cur);
                    // (AO, saving them: let out by a bird portal on the floor of a pack up and about, a few cells from the cell the map has for its
                    // exit: that is out of it, not walked to that cell (back towards the pack, the way the meat went): the next step, from where he
                    // landed. The Paramonian Temple's path 2: landed at 7508, the map's exit cell is 7458, and the walk there took 50 frames.)
                    if (DoneOnLanding(nav, bot.GetWorld(), kind, cur, builtTo, bot.IsAe(), bot.SavesMudokons()))
                    {
                        mLastEdge = -1;
                        return TaskStep::Done();
                    }
                    if (kind == EdgeKind::ePortal && feature >= 0 && bot.IsAe() && bot.SavesMudokons())
                    {
                        for (s32 i = 0; i < static_cast<s32>(nav.Edges().size()); i++)
                        {
                            const NavEdge& other = nav.Edges()[i];
                            if (i != mLastEdge && other.mKind == EdgeKind::ePortal && other.mFeature == feature && other.mTo == builtTo)
                            {
                                nav.LearnEdge(i, cur);
                            }
                        }
                    }
                }
            }
        }
        mLastEdge = -1;
    }
    else if (!lastFailed.empty() && mLastFrom == cur)
    {
        // A walk that got nowhere: whatever is in the way isn't in the graph
        std::vector<s32> path;
        if (nav.FindPath(cur, mIsGoal, bot.EdgeCostFn(), path) && !path.empty())
        {
            bot.Log("walk from " + std::to_string(nav.Nodes()[cur].mX) + "," + std::to_string(nav.Nodes()[cur].mY) + " " + lastFailed);
            // (once can be anything: a rewind that left him mid-step. And not one he was knocked down in the
            // middle of.)
            // (AE, saving them: nor one from the cell of a door he has just come out of, which holds him a moment, after a rewind
            // as before it: banned the second time, Bonewerkz' Secret 22 was given up from the door of 187,360 after one death.)
            bool doorCell = false;
            for (s32 k = 0; bot.IsAe() && bot.SavesMudokons() && k < nav.Nodes()[cur].mEdgeCount; k++)
            {
                doorCell = doorCell || nav.Edges()[nav.Nodes()[cur].mFirstEdge + k].mKind == EdgeKind::eDoor;
            }
            if (!bot.KnockedLately(80) && !doorCell && bot.NoteBlocked(path[0]))
            {
                bot.BanEdge(path[0]);
            }
        }
    }
    return std::nullopt;
}

} // namespace BotAe
