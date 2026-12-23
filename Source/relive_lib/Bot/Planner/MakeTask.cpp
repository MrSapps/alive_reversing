#include "../Bot.hpp"
#include "../Actions/Bridge.hpp"
#include "../Actions/Bridge.hpp"
#include "../OpenPiece.hpp"
#include "../BeatWay.hpp"
#include <array>
#include <cctype>
#include "../ThrowArc.hpp"
#include "../../BaseMap.hpp"
#include "../../GameType.hpp"
#include "../../logger.hpp"
#include "../../../AliveLibAE/Input.hpp"
#include <cstdio>
#include "../Actions/Use/AlarmHang.hpp"
#include "../Actions/Use/Anyway.hpp"
#include "../Actions/Use/BackPull.hpp"
#include "../Actions/Slogs/BaitSlog.hpp"
#include "../Actions/Use/Bells.hpp"
#include "../Actions/Mudokons/BlindEscort.hpp"
#include "../Actions/Mudokons/BlindLedge.hpp"
#include "../Actions/Items/BlowMine.hpp"
#include "../Actions/Sligs/ClearSlig.hpp"
#include "../Actions/Items/ClearTheDrop.hpp"
#include "../Actions/Use/CrawlerButton.hpp"
#include "../Actions/Items/Disarm.hpp"
#include "../Actions/Use/DoorDraw.hpp"
#include "../Actions/Slogs/DrawSlogs.hpp"
#include "../Actions/Slogs/DrillSlogs.hpp"
#include "../Actions/Items/Drink.hpp"
#include "../Actions/Use/Exit.hpp"
#include "../Actions/Sligs/FartBomb.hpp"
#include "../Actions/Slogs/FeedAway.hpp"
#include "../Actions/Slogs/FeedSlogs.hpp"
#include "../Actions/Fleeches/FleechDrop.hpp"
#include "../Actions/Fleeches/FleechLead.hpp"
#include "../Actions/Fleeches/FleechLure.hpp"
#include "../Actions/Fleeches/FleechPen.hpp"
#include "../Actions/Sligs/FlierBomb.hpp"
#include "../Actions/Items/GetRocks.hpp"
#include "../Moves/GoTo.hpp"
#include "../Actions/Mudokons/GreetOff.hpp"
#include "../Actions/Sligs/GreeterLure.hpp"
#include "../Actions/Items/GrenadeOrb.hpp"
#include "../Actions/Sligs/GrenadeSlig.hpp"
#include "../Actions/Sligs/HangDrillSlig.hpp"
#include "../Actions/Mudokons/HealRing.hpp"
#include "../Actions/Use/InvisAgain.hpp"
#include "../Actions/Mudokons/Kill.hpp"
#include "../Actions/Items/KnockSack.hpp"
#include "../Actions/Mudokons/LeadBees.hpp"
#include "../Actions/Mudokons/LeadBelow.hpp"
#include "../Actions/Use/LiftCall.hpp"
#include "../Actions/Slogs/LureKennel.hpp"
#include "../Actions/Sligs/LureSlig.hpp"
#include "../Actions/Paramites/MeatCorner.hpp"
#include "../Actions/Paramites/MeatDash.hpp"
#include "../Actions/Paramites/MeatFeed.hpp"
#include "../Actions/Paramites/MeatLure.hpp"
#include "../Actions/Mudokons/MudAside.hpp"
#include "../Actions/Mudokons/MudLever.hpp"
#include "../Actions/Sligs/PantsSlig.hpp"
#include "../Actions/Paramites/ParamiteAside.hpp"
#include "../Actions/Paramites/ParamitePull.hpp"
#include "../Actions/Paramites/ParamiteTour.hpp"
#include "../Actions/Use/Password.hpp"
#include "../Actions/Items/PickUp.hpp"
#include "../Actions/Mudokons/Recruit.hpp"
#include "../Actions/Mudokons/Rescue.hpp"
#include "../Actions/Use/RideCar.hpp"
#include "../Actions/Mudokons/RingMud.hpp"
#include "../Actions/Items/RockBombs.hpp"
#include "../Actions/Items/RollBall.hpp"
#include "../Moves/RunJumpUpAndRunOff.hpp"
#include "../Actions/Items/SackHop.hpp"
#include "../Actions/Scrabs/ScrabFight.hpp"
#include "../Actions/Scrabs/ScrabHunt.hpp"
#include "../Actions/Scrabs/ScrabKill.hpp"
#include "../Actions/Scrabs/ScrabLift.hpp"
#include "../Actions/Scrabs/ScrabLure.hpp"
#include "../Actions/Scrabs/ScrabPen.hpp"
#include "../Actions/Scrabs/ScrabPortal.hpp"
#include "../Actions/Scrabs/ScrabRampage.hpp"
#include "../Actions/Scrabs/ScrabWary.hpp"
#include "../Actions/Scrabs/ScrabWellLure.hpp"
#include "../Actions/Mudokons/SendToWheel.hpp"
#include "../Actions/Use/Sequence.hpp"
#include "../Actions/Mudokons/Shrykull.hpp"
#include "../Actions/Mudokons/SickGather.hpp"
#include "../Actions/Mudokons/SickGroup.hpp"
#include "../Actions/Sligs/SligCall.hpp"
#include "../Actions/Sligs/SligDrop.hpp"
#include "../Actions/Sligs/SligLever.hpp"
#include "../Actions/Sligs/SligLock.hpp"
#include "../Actions/Sligs/SligRollPast.hpp"
#include "../Actions/Slogs/SlogMine.hpp"
#include "../Actions/Slogs/SlogPen.hpp"
#include "../Actions/Slogs/SlogPortalDash.hpp"
#include "../Actions/Slogs/SlogRing.hpp"
#include "../Actions/Paramites/SmashParamite.hpp"
#include "../Actions/Use/StepOn.hpp"
#include "../Actions/Use/SwapFloors.hpp"
#include "../Actions/Use/SwitchZone.hpp"
#include "../Actions/Use/TimedDoor.hpp"
#include "../Actions/Mudokons/TrapGather.hpp"
#include "../Actions/Items/TrapGrenade.hpp"
#include "../Actions/Use/Use.hpp"
#include "../Actions/Sligs/VoiceLock.hpp"
#include "../Actions/Fleeches/WallFry.hpp"
#include "../Actions/Mudokons/WorkTogether.hpp"
#include "../Actions/Use/Zap.hpp"
#include "../Actions/Slogs/ZoneSlog.hpp"
#include "../Run/BotHelpers.hpp"

namespace Bot {

std::unique_ptr<Task> Bot::ZoneTask(const Goap::Action& action, const DomainStep& step)
{
    // (AO: the Slig the zone lets out, onto a floor under him, taken over as it comes and walked to the Sligs to shoot:
    // Domain's SpawnedSligTakeOvers)
    // (or, mEntity, the chaser it lets out onto his floor, taken over as it comes and burst: Domain's ChaserBurst)
    for (const Entity& spawner : !mIsAe && (step.mTarget != 0 || step.mEntity != 0) ? mWorld.mEntities : NoneOf<Entity>())
    {
        if (spawner.mKind == EntityKind::eSlig && spawner.mSwitch == static_cast<s32>(step.mOther) && !spawner.mLive && !spawner.mGone &&
            (step.mEntity == 0 || spawner.mId == step.mEntity))
        {
            Log("the zone of switch " + std::to_string(step.mOther) + " makes Slig#" + std::to_string(spawner.mId) + ": chanting at it as soon as it is out");
            std::unique_ptr<ClearSligTask> take = ClearSligTask::Ambush();
            take->Taking(spawner.mId);
            if (step.mTarget != 0)
            {
                take->ShootFirst(step.mTarget);
            }
            for (const u32 next : step.mTargetsAfter)
            {
                take->ShootNext(next);
            }
            // (a chaser: chanted at from the cell of its screen it can't come back to, gone to at once, Domain's ChaserBurst)
            if (step.mLure > 0 && mKnow)
            {
                const s32 chant = step.mLure - 1;
                Log("it comes onto his floor: chanted at from " + std::to_string(mKnow->mNav.Nodes()[chant].mX) + "," + std::to_string(mKnow->mNav.Nodes()[chant].mY) +
                    ", where it can't come back to");
                auto go = std::make_unique<GoToTask>(action.mName, [chant](s32 n) { return n == chant; });
                go->SetChased(true);
                auto then = std::make_unique<SequenceTask>(action.mName, std::move(go), std::move(take));
                return std::make_unique<SequenceTask>(action.mName, std::make_unique<SwitchZoneTask>(static_cast<s32>(step.mOther), step.mEdge), std::move(then));
            }
            return std::make_unique<SequenceTask>(action.mName, std::make_unique<SwitchZoneTask>(static_cast<s32>(step.mOther), step.mEdge), std::move(take));
        }
    }
    return std::make_unique<SwitchZoneTask>(static_cast<s32>(step.mOther), step.mEdge);
}

std::unique_ptr<Task> Bot::MakeTask(const Domain& domain, const Goap::Action& action)
{
    std::unique_ptr<Task> task = MakeStepTask(domain, action);
    // (AO, saving them: a take-over with floors swapped with the Slig first, Domain::SwapSpotOf)
    const DomainStep& step = domain.mSteps[action.mTag];
    if (task && step.mKind == StepKind::eBurstSlig && step.mSwap != 0)
    {
        // (its way to the run's start past Sligs whose beats go from screen to screen, as the take-over's own way to its
        // cell, below: BeatWayTask)
        const s32 start = SwapFloorsTask::StartOf(mKnow->mNav, step.mSwap - 1);
        std::unique_ptr<Task> way;
        if (!mIsAe && BeatWayTask::Wanted(*this, start))
        {
            way = std::make_unique<BeatWayTask>(action.mName, start);
        }
        return std::make_unique<SequenceTask>(action.mName, std::make_unique<SwapFloorsTask>(step.mEntity, step.mSwap - 1, std::move(way)), std::move(task));
    }
    return task;
}

std::unique_ptr<Task> Bot::MakeStepTask(const Domain& domain, const Goap::Action& action)
{
    const DomainStep& step = domain.mSteps[action.mTag];
    switch (step.mKind)
    {
        case StepKind::eCross:
        {
            // (or the cell past the Scrab's reach that a crossing onto its floor makes for)
            s32 to = step.mOther != 0 ? static_cast<s32>(step.mOther) - 1 : mKnow->mNav.Edges()[step.mEdge].mTo;
            // AE, saving them, in the Brewery: a fall down onto a floor an awake Slig walks on that screen, from where there is
            // a hoist down onto that floor too, is gone by the hoist: hung, the drop is timed to its back and he steps into the
            // shadow beside (GoToTask::HoistDownStep). Zulag 9's sixth level, "lower yourself over the edge when the Slig is
            // facing right, drop and immediately sneak one step forward to the shadow": walked off at 512,1660 to 487 by the
            // fall, the walk's first step was heard (Abe's Motion_6_WalkBegin) and it turned and shot him as he landed,
            // s22/brew/z9u.
            if (step.mOther == 0 && mIsAe && SavesMudokons() && mWorld.mBrewery && mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::eFall)
            {
                const NavGraph& nav = mKnow->mNav;
                const NavNode& from = nav.Nodes()[nav.Edges()[step.mEdge].mFrom];
                const NavNode& onto = nav.Nodes()[to];
                bool walked = false;
                for (const SligAt& s : mWorld.mSligs)
                {
                    walked = walked || (!s.mAsleep && !s.mPossessed && s.mHalf == onto.mHalf && std::abs(s.mY - onto.mY) <= 30 && nav.CameraOf(s.mX, s.mY - 5) == nav.CameraOf(onto.mX, onto.mY - 5));
                }
                for (s32 k = 0; walked && k < from.mEdgeCount; k++)
                {
                    const NavEdge& h = nav.Edges()[from.mFirstEdge + k];
                    if (h.mKind == EdgeKind::eHoistDown && nav.Nodes()[h.mTo].mLine == onto.mLine && std::abs(nav.Nodes()[h.mTo].mX - onto.mX) <= 2 * NavGraph::GridStep(onto.mHalf))
                    {
                        Log("a Slig walks the floor under " + std::to_string(from.mX) + "," + std::to_string(from.mY) + ": down by the hoist to " + std::to_string(nav.Nodes()[h.mTo].mX) + ", not the fall");
                        // (and done there, or in the shadow beside it that he steps into: not back out of it to where the fall
                        // lands)
                        std::vector<bool> goal(nav.Nodes().size(), false);
                        const NavNode& land = nav.Nodes()[h.mTo];
                        for (std::size_t n = 0; n < nav.Nodes().size(); n++)
                        {
                            const NavNode& c = nav.Nodes()[n];
                            goal[n] = static_cast<s32>(n) == h.mTo || ((c.mHidden || c.mHiddenStill) && c.mLine == land.mLine && std::abs(c.mX - land.mX) <= 2 * NavGraph::GridStep(land.mHalf));
                        }
                        // (timed by HoistDownStep, to its back at the near end of its beat: not also held up until it no longer
                        // faces the landing, which is that same moment gone by. Waited for so, he went down 4,000 frames on at
                        // whatever moment the waits ran out, z9_54.)
                        auto go = std::make_unique<GoToTask>(action.mName, [goal](s32 n)
                                                             { return n >= 0 && n < static_cast<s32>(goal.size()) && goal[n]; });
                        go->SetDropTimed();
                        return go;
                    }
                }
            }
            // AE, a run that saves Mudokons: into a bird portal on the floors of a Scrab that strikes at once, by the wells
            // that loop there (ScrabPortalTask, the Mudanchee vault's path 2, Secret 15), or on a loose Scrab's floor, from a
            // ledge over it: down behind the Scrab as it walks off and a running jump in (ScrabPortalDashTask, the Mudanchee
            // hub's Secret 13). Either way a secret: no saves in it, given up after a few deaths (mSecretPortal).
            if (step.mOther == 0 && mIsAe && SavesMudokons() && mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::ePortal)
            {
                ScrabPortalTask::Dash wells;
                std::string why;
                if (!ScrabPortalTask::Find(*this, step.mEdge, wells, why))
                {
                    Log("not by the wells into the bird portal: " + why);
                }
                else
                {
                    Log("the bird portal at " + std::to_string(mKnow->mNav.Nodes()[mKnow->mNav.Edges()[step.mEdge].mFrom].mX) + " is on the floors of Scrab #" + std::to_string(wells.mScrab) + ": by the wells");
                    // (the Mudokons only had through it: the ones on its far screen's column, from its screen down, but
                    // not on his: the Mudanchee vault's path 2, cameras 6 and 7. By the nav they were got to neither
                    // way: their gates are shut.)
                    if (mSecretPortal < 0 && IntoSecret(step.mEdge, true))
                    {
                        mSecretByWells = true;
                        mSecretDoorSave = mCheckpoints.empty() || mCheckpoints.back().mPathKey != mSecretPath;
                        mSecretDoorX = mAbe.mX;
                        mSecretDoorY = mAbe.mY;
                        mSecretDoorFrame = mAbe.mFrame;
                    }
                    return std::make_unique<ScrabPortalTask>(wells);
                }
                ScrabPortalDashTask::Dash dash;
                if (ScrabPortalDashTask::Find(*this, step.mEdge, dash))
                {
                    if (mSecretPortal < 0)
                    {
                        IntoSecret(step.mEdge, true);
                    }
                    return std::make_unique<ScrabPortalDashTask>(action.mName, dash);
                }
            }
            // AO: up into the zone that drops web Paramites onto the ledge: hung from it until they have run off past him
            if (step.mOther == 0 && Domain::ParamiteWebHoist(mKnow->mNav, mWorld, mKnow->mNav.Edges()[step.mEdge]))
            {
                return std::make_unique<SequenceTask>(action.mName, std::make_unique<ScrabLureTask>(to, true), std::make_unique<GoToTask>(action.mName, [to](s32 node)
                                                                                                                                         { return node == to; }));
            }
            // In a hurry (a bone's worth of time among Slogs, a door that shuts): the crossings that follow this one
            // in the plan are gone through in one, to the far end of the last. Stopped at each he walks: a run
            // wants a few cells to get going. (Terminal 4's cage: the gate by the lever is two crossings a cell
            // apart, then the hoist; walked, the Slogs had him under it.)
            // (at a run from Slogs the same)
            // (and so are the ones that follow a crossing that ends where there is no stopping: on a trap door an
            // angry Mudokon's lever opens again and again, or by an electric wall it turns on. Zulag 6's top floor:
            // through the wall at 900, over the doors of 925..1026 and down through them, stopped at 912 between
            // wall and doors, he was got as the wall came on.)
            // (running jumps the same way one after another, with a mine the way sets going after him: in one go, at a run
            // through all of them with no stop, GoToTask::ChainJumps. Scrabania's path 7 on the beast: "keep running and
            // jump the gap and jump again over the second gap with the mines".)
            if (step.mOther == 0 && mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::eRunJump && (!mBombCycle.Sleepers().empty() || mBombCycle.Chasing()) && !mKeptPlan.empty() && mKeptPlan[0] == action.mName)
            {
                const NavGraph& nav = mKnow->mNav;
                const NavEdge& jump = nav.Edges()[step.mEdge];
                s32 last = jump.mTo;
                for (std::size_t i = 1; i < mKeptPlan.size(); i++)
                {
                    const DomainStep* next = nullptr;
                    for (const Goap::Action& other : domain.mActions)
                    {
                        if (other.mName == mKeptPlan[i])
                        {
                            next = &domain.mSteps[other.mTag];
                            break;
                        }
                    }
                    if (!next || next->mKind != StepKind::eCross || next->mOther != 0 || next->mEdge < 0 || nav.Edges()[next->mEdge].mKind != EdgeKind::eRunJump ||
                        nav.Edges()[next->mEdge].mLeft != jump.mLeft)
                    {
                        break;
                    }
                    last = nav.Edges()[next->mEdge].mTo;
                }
                if (last != jump.mTo)
                {
                    Log("running jumps one after another with a mine about to come after him: in one go, to " + std::to_string(nav.Nodes()[last].mX) + "," + std::to_string(nav.Nodes()[last].mY));
                    // (AO: or come down further on that way, at its height, within a screen: the run held over the last landing takes
                    // him on, and back to the end cell was back into the mine after him. Scrabania's path 7 on the beast: on past
                    // 3687 over the screen's edge to 4436, he turned back for 3687 and the mine of 98 had him at 4430.)
                    const bool on = !mIsAe;
                    const s32 lastX = nav.Nodes()[last].mX;
                    const s32 lastY = nav.Nodes()[last].mY;
                    const bool left = jump.mLeft;
                    const NavGraph* graph = &nav;
                    return std::make_unique<GoToTask>(action.mName, [last, on, lastX, lastY, left, graph](s32 node)
                                                      {
                                                          const NavNode& n = graph->Nodes()[node];
                                                          return node == last || (on && n.mRide == graph->Nodes()[last].mRide && std::abs(n.mY - lastY) <= 10 &&
                                                                                  (left ? lastX - n.mX : n.mX - lastX) > 0 && std::abs(n.mX - lastX) <= 1024);
                                                      });
                }
            }
            // (hops the same way along a floor one after another: in one go, held on through them, HopStep)
            if (step.mOther == 0 && mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::eHop && !mKeptPlan.empty() && mKeptPlan[0] == action.mName)
            {
                const NavGraph& nav = mKnow->mNav;
                const NavEdge& hop = nav.Edges()[step.mEdge];
                s32 last = hop.mTo;
                for (std::size_t i = 1; i < mKeptPlan.size(); i++)
                {
                    const DomainStep* next = nullptr;
                    for (const Goap::Action& other : domain.mActions)
                    {
                        if (other.mName == mKeptPlan[i])
                        {
                            next = &domain.mSteps[other.mTag];
                            break;
                        }
                    }
                    if (!next || next->mKind != StepKind::eCross || next->mOther != 0 || next->mEdge < 0)
                    {
                        break;
                    }
                    const NavEdge& e = nav.Edges()[next->mEdge];
                    if (e.mKind != EdgeKind::eHop || e.mLeft != hop.mLeft || e.mFrom != last || nav.Nodes()[e.mTo].mLine != nav.Nodes()[hop.mFrom].mLine)
                    {
                        break;
                    }
                    last = e.mTo;
                }
                if (last != hop.mTo)
                {
                    Log("hop after hop along the floor: in one go, to " + std::to_string(nav.Nodes()[last].mX) + "," + std::to_string(nav.Nodes()[last].mY));
                    return std::make_unique<GoToTask>(action.mName, [last](s32 node)
                                                      { return node == last; });
                }
            }
            const bool noStop = NoStopAt(to);
            // (and once chased in this path by what hunts him on its floor, a pack of Paramites: in one run, a stop at
            // each is where they get him. The second Mudomo vault: from the well at 1687,480 to the plate by the lock
            // at 1312, walked a cell at a time past the two Paramites there, twelve deaths.)
            const bool hunted = RecentlyChased();
            if ((TimedRunOn() || mWorld.mFleeing || noStop || hunted) && step.mOther == 0 && !mKeptPlan.empty() && mKeptPlan[0] == action.mName && (mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::eWalk || mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::eRoll))
            {
                std::size_t i = 1;
                for (; i < mKeptPlan.size() && mKeptPlan[i].rfind("Cross ", 0) == 0 && (TimedRunOn() || mWorld.mFleeing || hunted || NoStopAt(to)); i++)
                {
                    const DomainStep* next = nullptr;
                    for (const Goap::Action& other : domain.mActions)
                    {
                        if (other.mName == mKeptPlan[i])
                        {
                            next = &domain.mSteps[other.mTag];
                            break;
                        }
                    }
                    if (!next || next->mKind != StepKind::eCross || next->mOther != 0)
                    {
                        break;
                    }
                    to = mKnow->mNav.Edges()[next->mEdge].mTo;
                }
                // (and on to the cell a lever or ring is used from, where that is next and on along the same floor
                // the same way: one run, not two short walks. Zulag 7's first pen: from where the second bone was
                // thrown out through the gate to its ring, four cells and four, walked, and the Slog had eaten.)
                const s32 dir = mKnow->mNav.Edges()[step.mEdge].mLeft ? -1 : 1;
                // (hunted, on onto the plate that is stepped on next, where that is along the same floor the same way:
                // "stop on the first pressure plate beside the Ghost Lock to trap them outside")
                if (hunted && i < mKeptPlan.size() && mKeptPlan[i].rfind("Step on ", 0) == 0)
                {
                    for (const Goap::Action& other : domain.mActions)
                    {
                        const DomainStep& onIt = domain.mSteps[other.mTag];
                        if (other.mName != mKeptPlan[i] || onIt.mKind != StepKind::eStepOn || onIt.mEdge < 0)
                        {
                            continue;
                        }
                        const NavNode& end = mKnow->mNav.Nodes()[to];
                        const NavNode& plateAt = mKnow->mNav.Nodes()[onIt.mEdge];
                        std::vector<s32> way;
                        bool flat = plateAt.mHalf == end.mHalf && std::abs(plateAt.mY - end.mY) <= 10 && (plateAt.mX - end.mX) * dir > 0 && mKnow->mNav.FindPath(to, onIt.mEdge, EdgeCostFn(), way);
                        for (const s32 e : way)
                        {
                            flat = flat && mKnow->mNav.Edges()[e].mKind == EdgeKind::eWalk && mKnow->mNav.Edges()[e].mLeft == (dir < 0);
                        }
                        if (flat)
                        {
                            to = onIt.mEdge;
                        }
                        break;
                    }
                }
                if (BoneRunOn() && i < mKeptPlan.size() && mKeptPlan[i].rfind("Use ", 0) == 0)
                {
                    for (const Goap::Action& other : domain.mActions)
                    {
                        const DomainStep& use = domain.mSteps[other.mTag];
                        const Entity* thing = other.mName == mKeptPlan[i] && use.mKind == StepKind::eUse ? mWorld.Find(use.mEntity) : nullptr;
                        const s32 at = thing ? Domain::UseNode(mKnow->mNav, *thing, nullptr) : -1;
                        if (at < 0)
                        {
                            continue;
                        }
                        const NavNode& end = mKnow->mNav.Nodes()[to];
                        const NavNode& lever = mKnow->mNav.Nodes()[at];
                        std::vector<s32> way;
                        bool flat = lever.mHalf == end.mHalf && std::abs(lever.mY - end.mY) <= 10 && (lever.mX - end.mX) * dir > 0 && mKnow->mNav.FindPath(to, at, EdgeCostFn(), way);
                        for (const s32 e : way)
                        {
                            flat = flat && mKnow->mNav.Edges()[e].mKind == EdgeKind::eWalk && mKnow->mNav.Edges()[e].mLeft == (dir < 0);
                        }
                        if (flat)
                        {
                            to = at;
                        }
                        break;
                    }
                }
            }
            // (AO: past a cell in the gap at a screen's edge, PastScreenGap. Not through ScrabWaryTask and the rest, which go
            // for the cell itself.)
            if (step.mOther == 0)
            {
                to = PastScreenGap(to, true);
            }
            // (AE, saving them: one that ends under a drill at work: on past the drills, PastRunningDrills)
            if (step.mOther == 0 && to >= 0)
            {
                to = PastRunningDrills(to, mKnow->mNav.Nodes()[mKnow->mNav.Edges()[step.mEdge].mFrom].mX);
            }
            // (AO: more than one Scrab on the floor the way leads over: the one on his screen set on the next first,
            // ScrabFightTask)
            if (!mIsAe)
            {
                ScrabFightTask::Fight fight;
                s32& fights = mScrabFights[{mAbe.mLevel, mAbe.mPath}];
                if (fights < kScrabFights && ScrabFightTask::Find(*this, to, fight))
                {
                    fights++;
                    return std::make_unique<ScrabFightTask>(fight);
                }
            }
            std::string note;
            bool wary = ScrabWaryTask::Wanted(*this, to, 0, &note, step.mOther != 0);
            // (with Fleeches awake a Scrab's floor is not waited at, unless there is no other way at all)
            if (!wary && step.mOther == 0 && AbeNode() >= 0)
            {
                std::vector<s32> plain;
                if (!mKnow->mNav.FindPath(AbeNode(), to, EdgeCostFn(), plain))
                {
                    wary = ScrabWaryTask::Wanted(*this, to, 0, &note, true);
                }
            }
            if (!note.empty())
            {
                Log(note + (wary ? "" : ": not enough, so by the old way"));
            }
            // (AO: a Scrab on a ledge over the way that comes down after him: no waiting for a moment it is far off, a
            // run without a stop to where it can't get at him. The Scrabs' nest: "Run to the right. Keep running and jump
            // the gap in this room and the gap in the middle of the next and jump to the ledge on the right and climb up.")
            // (not where a stretch of a Scrab's floor on the way is timed: path 5's, after its Scrabs are lured down)
            ScrabWellLureTask::Lure lure;
            if (!mIsAe && ScrabWellLureTask::FindDash(*this, to, lure) && (!wary || lure.mJumper))
            {
                return std::make_unique<ScrabWellLureTask>(lure);
            }
            if (wary)
            {
                return std::make_unique<ScrabWaryTask>(action.mName, to, 0, 0);
            }
            // (AO: past a Scrab that sees him on the way, with a well behind him that throws him back past it: it is led
            // away to the well first, ScrabWellLureTask)
            // (AO: no way but over a Scrab's floor and none of the above for it: over it at a run. The Scrabs' nest, up
            // from its safe zone at 3612: "jump up to the elevator and ride it to the top. Run to the right as a Scrab moves
            // in from the shadows on the left".)
            if (!mIsAe && !wary && AbeNode() >= 0)
            {
                std::vector<s32> plain;
                std::vector<s32> past;
                if (!mKnow->mNav.FindPath(AbeNode(), to, EdgeCostFn(), plain) && mKnow->mNav.FindPath(AbeNode(), to, EdgeCostFn(true), past) && !ScrabWellLureTask::Find(*this, to, lure))
                {
                    Log("no way but over a Scrab's floor: at a run");
                    auto go = std::make_unique<GoToTask>(action.mName, GoToTask::CellGoal(mKnow->mNav, to, &domain.mRegions));
                    go->SetHurry(true);
                    go->SetPastScrabs(true);
                    return go;
                }
            }
            if (!mIsAe && ScrabWellLureTask::Find(*this, to, lure))
            {
                Log("a Scrab on the way at " + std::to_string(mKnow->mNav.Nodes()[lure.mEntry].mX) + ", a well behind at " + std::to_string(mKnow->mNav.Nodes()[mKnow->mNav.Edges()[lure.mWell].mFrom].mX) + " that throws him back past it: it is led away to that first");
                return std::make_unique<ScrabWellLureTask>(lure);
            }
            // (AO: a cell by a screen's edge gone to over that edge from the screen before: only a cell of its region on its own
            // screen will do. CellGoal takes the cell across the edge as good, which is the one he stands in then, so the
            // crossing was made at once, over and over, 8 times a frame. The Paramonian Temple's path 1, 1639 -> 2288.)
            if (!mIsAe && step.mOther == 0 && AbeNode() >= 0 && to >= 0 && to < static_cast<s32>(domain.mRegions.size()) && mKnow->mNav.AtScreenEdge(to))
            {
                const NavGraph& nav = mKnow->mNav;
                const s32 at = AbeNode();
                const s32 toCam = nav.CameraOf(nav.Nodes()[to].mX, nav.Nodes()[to].mY - 5);
                bool over = false;
                for (s32 k = nav.Nodes()[at].mFirstEdge; k < nav.Nodes()[at].mFirstEdge + nav.Nodes()[at].mEdgeCount; k++)
                {
                    over = over || (nav.Edges()[k].mKind == EdgeKind::eWalk && nav.Edges()[k].mTo == to);
                }
                if (over && nav.CameraOf(nav.Nodes()[at].mX, nav.Nodes()[at].mY - 5) != toCam)
                {
                    std::vector<bool> goal(nav.Nodes().size(), false);
                    for (std::size_t n = 0; n < nav.Nodes().size() && n < domain.mRegions.size(); n++)
                    {
                        goal[n] = domain.mRegions[n] == domain.mRegions[to] && nav.CameraOf(nav.Nodes()[n].mX, nav.Nodes()[n].mY - 5) == toCam;
                    }
                    return std::make_unique<GoToTask>(action.mName, [goal](s32 n)
                                                      { return n >= 0 && n < static_cast<s32>(goal.size()) && goal[n]; });
                }
            }
            // (AO: past Sligs whose beats go from screen to screen, once one of them has been run from: from shadow to shadow,
            // timed by their beats. The Rupture Farms return's hub, the walk 1264,316 -> 615,319 past the Slig of 1364.)
            // (AO: not where the cell he stands in already meets the goal though it is of another region than where the
            // crossing ends: done at once, and planned again, over and over in the same frame for good. The Stock Yards'
            // path 4, camera 6: "Cross hop 1314,215->615,218", stood at 1314 by the screen's edge, 33,000 frames. Any cell of
            // that region then.)
            std::function<bool(s32)> goal = GoToTask::CellGoal(mKnow->mNav, to, &domain.mRegions, AbeNode());
            const s32 here = AbeNode();
            if (!mIsAe && step.mOther == 0 && here >= 0 && to >= 0 && goal(here) && here < static_cast<s32>(domain.mRegions.size()) && to < static_cast<s32>(domain.mRegions.size()) &&
                domain.mRegions[here] != domain.mRegions[to])
            {
                Log("the cell he stands in is taken for the end of " + action.mName + ", but is of another region: to that region's cells");
                const std::vector<s32> regions = domain.mRegions;
                const s32 region = regions[to];
                goal = [regions, region](s32 n)
                {
                    return n >= 0 && n < static_cast<s32>(regions.size()) && regions[n] == region;
                };
            }
            // (AO: through a bird portal, any cell within two of where it is built to let him out on that floor: it lets him out 25 off the cell
            // the graph has, and the walk on to that cell was a walk toward whatever he came in beside. The Stock Yards' path 4, in at 340,1276
            // by the portal of 315 with the Slog of 279 about to wake: sneaked back to 315, bitten as he ran from there.)
            // (only with a danger at the landing, an awake or waking Slog on its floor within reach (DangerAtLanding): that is what the walk back
            // to the graph cell was bitten in. Otherwise the walk is made, and the next step starts from the cell the graph has: a doves round trip
            // planned from a cell 76 off a bird portal killed him on the Scrabanian Temple's path 1.)
            if (!mIsAe && step.mOther == 0 && step.mEdge >= 0 && mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::ePortal && to >= 0 && DangerAtLanding(mKnow->mNav, mWorld.mSlogs, to))
            {
                const NavGraph* graph = &mKnow->mNav;
                const s32 destNode = to;
                const std::function<bool(s32)> inner = goal;
                goal = [inner, destNode, graph](s32 n) { return inner(n) || Bot::NearPortalLanding(*graph, destNode, n); };
            }
            bool landing = false;
            // (AO, saving them: through a bird portal, done where it lets him out where that is where the next crossing of the plan
            // starts, or with an awake Slig on the landing's screen: PortalLandingGoal)
            if (!mIsAe && SavesMudokons() && step.mOther == 0 && step.mEdge >= 0 && mKnow->mNav.Edges()[step.mEdge].mKind == EdgeKind::ePortal && !mKeptPlan.empty() &&
                mKeptPlan[0] == action.mName)
            {
                s32 nextEdge = -1;
                for (const Goap::Action& other : domain.mActions)
                {
                    const DomainStep& st = domain.mSteps[other.mTag];
                    if (mKeptPlan.size() >= 2 && other.mName == mKeptPlan[1] && st.mKind == StepKind::eCross && st.mOther == 0 && st.mEdge >= 0)
                    {
                        nextEdge = st.mEdge;
                        break;
                    }
                    // (or a take-over from a rim he is hung under, waited for there: the hop that hangs him there starts the crossing)
                    if (mKeptPlan.size() >= 2 && other.mName == mKeptPlan[1] && st.mKind == StepKind::eBurstSlig && st.mWindow && st.mEdge >= 0)
                    {
                        const NavGraph& nav = mKnow->mNav;
                        for (s32 i = 0; i < static_cast<s32>(nav.Edges().size()) && nextEdge < 0; i++)
                        {
                            const NavEdge& e = nav.Edges()[i];
                            nextEdge = e.mTo == st.mEdge && e.mKind == EdgeKind::eHop && GoToTask::CatchesLedge(nav, e) ? i : -1;
                        }
                        break;
                    }
                }
                const NavGraph& pnav = mKnow->mNav;
                const NavNode& land = pnav.Nodes()[pnav.Edges()[step.mEdge].mTo];
                const s32 landCam = pnav.CameraOf(land.mX, land.mY - 5);
                bool watched = false;
                // (a Slig on his screen that looks at the landing: on the landing's own floor, or one of the background that shoots into the foreground,
                // which looks at any floor. One on a floor far under the ledge does not: the Scrabanian Temple's path 1, Slig#7000 on 318 under the
                // portal's landing on 213, the walk on from 1539 to the cell of 1589 was cut short by it, and with it the doves' round trip)
                for (const SligAt& s : mWorld.mSligs)
                {
                    watched = watched || (!s.mAsleep && !s.mPossessed && pnav.CameraOf(s.mX, s.mY - 5) == landCam && GoToTask::SligWatchesLanding(s.mZShoot, s.mY, land.mY, land.mHalf));
                }
                // (and one of the map's not seen yet, its screen not loaded: asleep or not by its TLV; not a spawner's, none there yet)
                for (const Entity& ent : mWorld.mEntities)
                {
                    watched = watched || (ent.mKind == EntityKind::eSlig && !ent.mGone && ent.mSwitch <= 1 && ent.mState != 1 && pnav.CameraOf(ent.CentreX(), ent.mY2 - 5) == landCam &&
                                          GoToTask::SligWatchesLanding(ent.mHalf && ent.mInputs[7] == 1, ent.mY2, land.mY, land.mHalf));
                }
                goal = GoToTask::PortalLandingGoal(pnav, step.mEdge, nextEdge, goal, watched);
                landing = true;
            }
            // (the way past the Sligs' beats ends where the crossing does: where the portal lets him out and the next crossing starts as well,
            // not back at the cell the portal is drawn to. The Stock Yards' path 1: out at 4436 and walked back to 4386, in line of Slig#8007,
            // shot six times, then left for the path's end.)
            // (AO, saving them: a hoist up that a greeting from its end follows: made as any crossing, and once he hangs at its start the greeting
            // takes over from there, GreetOffTask: it times the climb and the way down by the Sligs' beats, which no crossing's hold does)
            s32 errandHang = -1;
            std::unique_ptr<Task> greeting;
            mErrandHangNode = -1;
            mErrandAction.clear();
            mErrandHandedOver = false;
            if (!mIsAe && SavesMudokons() && step.mOther == 0 && step.mEdge >= 0 && mKeptPlan.size() >= 2 && mKeptPlan[0] == action.mName)
            {
                for (const Goap::Action& other : domain.mActions)
                {
                    if (other.mName == mKeptPlan[1])
                    {
                        const DomainStep& next = domain.mSteps[other.mTag];
                        errandHang = ErrandHangOf(mKnow->mNav, step.mEdge, &next);
                        if (errandHang >= 0)
                        {
                            greeting = std::make_unique<GreetOffTask>(next.mEntity, next.mEdge, next.mOther != 0 ? 1 : -1);
                            mErrandHangNode = errandHang;
                            mErrandAction = other.mName;
                        }
                        break;
                    }
                }
            }
            if (!mIsAe && step.mOther == 0 && BeatWayTask::Wanted(*this, to))
            {
                auto way = std::make_unique<BeatWayTask>(action.mName, to, std::move(greeting));
                if (landing)
                {
                    way->AlsoDoneWhere(goal);
                }
                way->ErrandHang(errandHang);
                return way;
            }
            auto go = std::make_unique<GoToTask>(action.mName, goal);
            if (errandHang >= 0)
            {
                go->ErrandHang(errandHang);
                return std::make_unique<SequenceTask>(action.mName, std::move(go), std::move(greeting));
            }
            return go;
        }
        case StepKind::eUse:
        {
            const u32 entity = step.mEntity;
            const s32 value = action.mEffects[0].mValue;
            std::string note;
            const bool wary = ScrabWaryTask::Wanted(*this, -1, entity, &note);
            if (!note.empty())
            {
                Log(note + (wary ? "" : ": not enough, so by the old way"));
            }
            // (AO: more than one Scrab on the floor the way to it leads over: ScrabFightTask, as for a crossing)
            if (!mIsAe && mKnow)
            {
                const Entity* thing = mWorld.Find(entity);
                const s32 at = thing ? Domain::UseNode(mKnow->mNav, *thing, nullptr) : -1;
                ScrabFightTask::Fight fight;
                s32& fights = mScrabFights[{mAbe.mLevel, mAbe.mPath}];
                if (at >= 0 && fights < kScrabFights && ScrabFightTask::Find(*this, at, fight))
                {
                    fights++;
                    return std::make_unique<ScrabFightTask>(fight);
                }
            }
            // (AO: on the way to it past a Scrab that strikes at once, or one on a ledge over the way: a dash first,
            // ScrabWellLureTask, to where it can't get at him, and thought again from there. The nest's lever of 121.)
            {
                const Entity* thing = mWorld.Find(entity);
                const s32 at = thing && mKnow ? Domain::UseNode(mKnow->mNav, *thing, nullptr) : -1;
                ScrabWellLureTask::Lure lure;
                // (only from one that jumps gaps after him or strikes at once: one that waits is timed or lured off its
                // ledge, the Scrabanian Temple's path 7)
                if (!mIsAe && at >= 0 && ScrabWellLureTask::FindDash(*this, at, lure) && (lure.mJumper || (lure.mFast && !wary)))
                {
                    return std::make_unique<ScrabWellLureTask>(lure);
                }
            }
            if (wary)
            {
                return std::make_unique<ScrabWaryTask>(action.mName, -1, entity, value);
            }
            // (a lever used from the trap door on its right: Domain)
            const bool right = step.mOther == 1;
            // (AO: a lever that has a spawner on its screen make a Slig: pulled, and the Slig chanted at straight away, as it
            // comes. Zulag 3's path 7, the lever of 74 and the Slig the lift brings down to it: "OOPS! A Slig is on that
            // elevator! ... chant and possess the Slig". Left to come, it shot him by the lever.)
            const Entity* thing = mWorld.Find(entity);
            for (const Entity& spawner : !mIsAe && mKnow && thing && thing->mKind == EntityKind::eLever && value == 1 && thing->mSwitch > 1 ? mWorld.mEntities : NoneOf<Entity>())
            {
                if (spawner.mKind == EntityKind::eSlig && spawner.mSwitch == thing->mSwitch && !spawner.mLive && !spawner.mGone && spawner.mHalf == thing->mHalf &&
                    mKnow->mNav.CameraOf(spawner.CentreX(), spawner.mY2 - 5) == mKnow->mNav.CameraOf(thing->CentreX(), thing->mY2 - 5))
                {
                    Log("Lever#" + std::to_string(entity) + " makes Slig#" + std::to_string(spawner.mId) + " on its screen: chanting at it as soon as it is pulled");
                    std::unique_ptr<ClearSligTask> take = ClearSligTask::Ambush();
                    take->Taking(spawner.mId);
                    take->ShootFirst(step.mTarget);
                    for (const u32 next : step.mTargetsAfter)
                    {
                        take->ShootNext(next);
                    }
                    auto use = std::make_unique<UseTask>(entity, value);
                    use->NoLiftWait();
                    // (one that comes down onto a floor and walks it off the screen: from the lever's side towards a ledge of the screen
                    // it walks onto, run to at once, and chanted at from there as it comes by under him (Domain::SpawnWalkOffCell).
                    // The Rupture Farms return's path 7, "Run back to the right and jump to the ledge where you can chant".)
                    s32 offSide = 0;
                    const s32 ledge = Domain::SpawnWalkOffCell(mKnow->mNav, mWorld, *thing, spawner, &offSide);
                    if (ledge >= 0)
                    {
                        Log("it walks off its screen: pulled from the side towards the ledge of " + std::to_string(mKnow->mNav.Nodes()[ledge].mX) + "," +
                            std::to_string(mKnow->mNav.Nodes()[ledge].mY) + ", and chanted at from there as it comes");
                        use->FixSide(offSide);
                        take->ComesTo(true);
                        mWalkOffAction = action.mName;
                        auto go = std::make_unique<GoToTask>(action.mName, [ledge](s32 n) { return n == ledge; });
                        // (at once and at a run, as chased: over the gap of the lift it comes down on, not onto it. Waited for and
                        // walked onto, the lift brought it down facing him and he was shot at 365, a1.)
                        go->SetChased(true);
                        const NavGraph* nav = &mKnow->mNav;
                        go->SetRefuse([nav](s32 n) { return nav->Nodes()[n].mLiftStop >= 0; });
                        auto then = std::make_unique<SequenceTask>(action.mName, std::move(go), std::move(take));
                        return std::make_unique<SequenceTask>(action.mName, std::move(use), std::move(then));
                    }
                    // (one that comes down onto him shooting the way it faces, a chasing one's start: from behind it, a cell
                    // along, Domain's SpawnedSligTakeOvers)
                    s32 side = 0;
                    s32 aside = -1;
                    if (Domain::SpawnLandsOn(mKnow->mNav, *thing, spawner, &side, &aside) >= 0)
                    {
                        Log("it comes down onto him: pulled from the side it lands on, then a cell along to " + std::to_string(mKnow->mNav.Nodes()[aside].mX) + " from under it");
                        use->FixSide(side);
                        auto then = std::make_unique<SequenceTask>(action.mName, std::make_unique<StepAsideTask>(mKnow->mNav.Nodes()[aside].mX), std::move(take));
                        return std::make_unique<SequenceTask>(action.mName, std::move(use), std::move(then));
                    }
                    return std::make_unique<SequenceTask>(action.mName, std::move(use), std::move(take));
                }
            }
            return std::make_unique<ClearSligTask>(entity, [this, entity, value, right]() -> std::unique_ptr<Task>
                                                   {
                                                       if (std::unique_ptr<Task> action = Bridge::ForUse(*this, entity, value, right ? 1 : 0))
                                                       {
                                                           return action;
                                                       }
                                                       auto use = std::make_unique<UseTask>(entity, value);
                                                       if (right)
                                                       {
                                                           use->FixSide(1);
                                                       }
                                                       return use;
                                                   });
        }
        case StepKind::eRescue:
        {
            const u32 entity = step.mEntity;
            const u32 other = step.mOther;
            // (AE: chanted for from a cell of the portal's screen, on a floor he can't get to: Domain's MudokonThing)
            if (step.mEdge >= 0)
            {
                auto rescue = std::make_unique<RescueTask>(entity, other);
                rescue->ChantFrom(step.mEdge);
                return rescue;
            }
            // (AE, saving them: one of a secret's, on the portal's floor with nothing between it and the portal: chanted for
            // from the cell the portal is used from, and it goes by itself (Mudokon::FindBirdPortal: one on the portal's
            // floor within 368, waiting, following or scrubbing). The Mudanchee hub's Secret 13: led to 812,1240 to wait while the drills
            // ran, and the drills stopped by Lever#9005: "roll down to the floor and chant to save your friends".)
            if (const s32 from = SecretChantFrom(entity, other); from >= 0)
            {
                Log("Mudokon#" + std::to_string(entity) + " waits on the portal's floor with a clear way to it: chanted for from " + std::to_string(mKnow->mNav.Nodes()[from].mX) + "," +
                    std::to_string(mKnow->mNav.Nodes()[from].mY));
                auto rescue = std::make_unique<RescueTask>(entity, other);
                rescue->ChantFrom(from);
                return rescue;
            }
            return std::make_unique<ClearSligTask>(entity, [entity, other]() -> std::unique_ptr<Task>
                                                   { return std::make_unique<RescueTask>(entity, other); });
        }
        case StepKind::eSend:
            return std::make_unique<SendToWheelTask>(step.mEntity, step.mOther);
        case StepKind::eMudLever:
            return std::make_unique<MudLeverTask>(step.mEntity, step.mOther, step.mEdge);
        case StepKind::eBells:
        {
            // (to where they are rung from over a Scrab's floor timed against the Scrab, as a crossing is: the
            // Scrabanian Temple's door 8, the bells of 4001 past the floor at 797 the Scrab the lift took down is on)
            const s32 at = step.mEdge;
            std::string note;
            const bool wary = at >= 0 && ScrabWaryTask::Wanted(*this, at, 0, &note);
            if (!note.empty())
            {
                Log(note + (wary ? "" : ": not enough, so by the old way"));
            }
            if (wary)
            {
                return std::make_unique<SequenceTask>(action.mName, std::make_unique<ScrabWaryTask>(action.mName, at, 0, 0), std::make_unique<BellsTask>(step.mEntity, step.mEdge));
            }
            return std::make_unique<BellsTask>(step.mEntity, step.mEdge);
        }
        case StepKind::ePassword:
            return std::make_unique<PasswordTask>(step.mEntity, step.mEdge);
        case StepKind::eGreetOff:
            return std::make_unique<GreetOffTask>(step.mEntity, step.mEdge, step.mOther != 0 ? 1 : -1);
        case StepKind::eSlogMine:
            return std::make_unique<SlogMineTask>(step.mEntity, step.mOther, step.mEdge);
        case StepKind::eSlogPortalDash:
            return std::make_unique<SlogPortalDashTask>(action.mName, step.mEntity, step.mEdge, static_cast<s32>(step.mOther), static_cast<s32>(step.mTarget) - 1, step.mRunIn - 1, step.mRunFrom - 1);
        case StepKind::eTrapGrenade:
        {
            const s32 at = step.mEdge;
            const NavFeature& trap = mKnow->mNav.Input().mFeatures[static_cast<std::size_t>(step.mTarget / 16)];
            return std::make_unique<SequenceTask>(action.mName, std::make_unique<GoToTask>(action.mName, [at](s32 n)
                                                                                           { return n == at; }),
                                                  std::make_unique<TrapGrenadeTask>(step.mEntity, step.mOther, static_cast<s32>(step.mTarget % 16), trap.mX1, trap.mX2));
        }
        case StepKind::eLureSlig:
        {
            const s32 at = step.mEdge;
            auto lureTask = std::make_unique<LureSligTask>(step.mEntity, step.mOther == 1, static_cast<s32>(step.mTarget) - 1);
            lureTask->SetSmashLever(step.mLever2 > 0 ? step.mLever2 - 1 : 0);
            // (AO, saving them: where that cell is the end of a walk joining two screens, a cell beside it does:
            // LureSligTask::BesideAJoinsEnd)
            const NavGraph& lureNav = mKnow->mNav;
            s32 joinFromX = -1;
            if (!mIsAe && SavesMudokons() && at >= 0 && at < static_cast<s32>(lureNav.Nodes().size()))
            {
                const NavNode& seen = lureNav.Nodes()[at];
                for (s32 k = 0; k < seen.mEdgeCount && joinFromX < 0; k++)
                {
                    const NavEdge& out = lureNav.Edges()[seen.mFirstEdge + k];
                    if (out.mKind == EdgeKind::eWalk && std::abs(lureNav.Nodes()[out.mTo].mX - seen.mX) > 100)
                    {
                        joinFromX = lureNav.Nodes()[out.mTo].mX;
                    }
                }
            }
            // (AO, saving them: first the Mudokons under the thing and the ones in tow, to the lever's cell: ClearTheDropTask)
            std::unique_ptr<Task> clearDrop = step.mLever2 > 0 ? std::make_unique<ClearTheDropTask>(step.mLever2 - 1, static_cast<s32>(step.mTarget) - 1) : nullptr;
            if (clearDrop)
            {
                std::unique_ptr<Task> go = std::make_unique<GoToTask>(action.mName, [at, &lureNav, joinFromX](s32 n)
                                                                      {
                                                                          const NavNode& node = lureNav.Nodes()[n];
                                                                          const NavNode& seen = lureNav.Nodes()[at];
                                                                          return n == at || (joinFromX >= 0 && !node.mHazard && lureNav.CameraOf(node.mX, node.mY - 5) == lureNav.CameraOf(seen.mX, seen.mY - 5) &&
                                                                                             LureSligTask::BesideAJoinsEnd(seen.mX, seen.mY, joinFromX, node.mX, node.mY));
                                                                      });
                return std::make_unique<SequenceTask>(action.mName, std::move(clearDrop), std::make_unique<SequenceTask>(action.mName, std::move(go), std::move(lureTask)));
            }
            if (joinFromX >= 0)
            {
                const s32 atX = lureNav.Nodes()[at].mX;
                const s32 atY = lureNav.Nodes()[at].mY;
                const s32 atCam = lureNav.CameraOf(atX, atY - 5);
                return std::make_unique<SequenceTask>(action.mName, std::make_unique<GoToTask>(action.mName, [at, atX, atY, atCam, joinFromX, &lureNav](s32 n)
                                                                                               {
                                                                                                   const NavNode& node = lureNav.Nodes()[n];
                                                                                                   return n == at || (!node.mHazard && lureNav.CameraOf(node.mX, node.mY - 5) == atCam && LureSligTask::BesideAJoinsEnd(atX, atY, joinFromX, node.mX, node.mY));
                                                                                               }),
                                                      std::move(lureTask));
            }
            return std::make_unique<SequenceTask>(action.mName, std::make_unique<GoToTask>(action.mName, [at](s32 n)
                                                                                           { return n == at; }),
                                                  std::move(lureTask));
        }
        case StepKind::eBurstSlig:
        {
            // (to the cell, then the chant there: ClearSligTask's ambush takes over the Slig of the screen,
            // shoots what else is on its floor and bursts it)
            const s32 at = step.mEdge;
            std::unique_ptr<ClearSligTask> take = ClearSligTask::Ambush();
            // (with a lever for it to pull first: Domain's take-over with a lever)
            take->PullFirst(step.mOther);
            take->PullNext(step.mLever2);
            take->ShootFirst(step.mTarget);
            // (and on to the ones after it, of other floors of its screen: whichever of a pair the chant takes is his, Domain's PairShootsOn)
            for (const u32 next : step.mTargetsAfter)
            {
                take->ShootNext(next);
            }
            Log("burst step: shoot first " + std::to_string(step.mTarget) + ", then " + std::to_string(step.mTargetsAfter.size()) + " more, pair " + std::to_string(step.mPair));
            take->SetSlog(step.mSetSlog);
            take->LockFirst(step.mLockFirst);
            take->WalkOnto(step.mOnto);
            take->Taking(step.mEntity);
            take->OwnFloor(step.mOwnFloor);
            take->AllOfFloor(step.mAllOfFloor);
            take->DropSligs(step.mDropSligs, step.mDropSligs ? step.mGroup : std::vector<u32>{});
            take->WalkInto(step.mZone, step.mKennels);
            std::unique_ptr<Task> go = std::make_unique<GoToTask>(action.mName, [at](s32 n)
                                                                  { return n == at; });
            // (AO: past Sligs whose beats go from screen to screen on the way to the cell, once one of them has been run from:
            // timed by their beats as a crossing's way is, BeatWayTask, given up on when they never leave a way. The Stock Yards'
            // path 2, Slig#8009 taken over from 5635,694 past Slig#9003's beat on the floor of 213: he stood at 5410 for 1700
            // frames and was shot, 39 deaths; the crossing there gives up after a beat cycle and takes over Slig#9003 instead.)
            if (!mIsAe && BeatWayTask::Wanted(*this, at))
            {
                go = std::make_unique<BeatWayTask>(action.mName, at);
            }
            // (AO, from a rim he hangs under: hung there for the window, GoToTask::SetWindow)
            if (!mIsAe && step.mWindow && at >= 0)
            {
                auto hung = std::make_unique<GoToTask>(action.mName, [at](s32 n)
                                                       { return n == at; });
                hung->SetWindow(step.mEntity, Domain::ChantLevelSligs(mKnow->mNav, mWorld, domain, at, step.mEntity, 0));
                go = std::move(hung);
            }
            // (AO: one asleep on another screen, taken over from a screen its beat comes onto: woken first, from the
            // nearest cell of its own screen and floor, walked to and back. Zulag 3's first path: "when you see the
            // sleeping Slig in the next room, turn and run to the right and jump to the ledge. Everyone is awake")
            const Entity* slig = mWorld.Find(step.mEntity);
            const NavGraph& nav = mKnow->mNav;
            std::unique_ptr<Task> hello;
            if (!nav.Input().mIsAe && slig && slig->mState == 1 && at >= 0 && SligAsleepNow(mWorld, step.mEntity))
            {
                const s32 sx = slig->mLive ? slig->mLiveX : slig->CentreX();
                const s32 sy = slig->mLive ? slig->mLiveY : slig->mY2;
                const s32 cam = nav.CameraOf(sx, sy - 5);
                const NavNode& from = nav.Nodes()[at];
                // (from as far off it on the take-over's side as still wakes it, then at a run to the cell: the run's noise
                // wakes it, and he is off its screen and up on the ledge before it gets a shot. A word from the nearest cell
                // of its screen, 217 off, did nothing; walked back for it again, he came onto its screen as it woke there and
                // was shot at 653, twelve times over. Measured by hand (rfr/h13c.txt): sneaked to 515 by the Slig of 378 (wake
                // range 6 cells, 150), then at a run to the ledge of 1514,694: it woke, came after him and was his from there.)
                s32 range = 6 * NavGraph::GridStep(slig->mHalf);
                for (const SligAt& seen : mWorld.mSligs)
                {
                    range = seen.mAsleep && seen.mWake > 0 && std::abs(seen.mX - sx) <= 30 && std::abs(seen.mY - sy) <= 30 ? seen.mWake : range;
                }
                const s32 side = from.mX < sx ? -1 : 1;
                s32 wake = -1;
                for (std::size_t n = 0; cam != nav.CameraOf(from.mX, from.mY - 5) && n < nav.Nodes().size(); n++)
                {
                    const NavNode& c = nav.Nodes()[n];
                    const s32 off = (c.mX - sx) * side;
                    if (!c.mRide && !c.mHazard && c.mHalf == slig->mHalf && std::abs(c.mY - sy) <= 30 && nav.CameraOf(c.mX, c.mY - 5) == cam && off > 0 && off <= range - 10 &&
                        (wake < 0 || off > (nav.Nodes()[wake].mX - sx) * side))
                    {
                        wake = static_cast<s32>(n);
                    }
                }
                if (wake >= 0)
                {
                    Log("waking the Slig asleep at " + std::to_string(sx) + " with a run from " + std::to_string(nav.Nodes()[wake].mX) + "," + std::to_string(nav.Nodes()[wake].mY) + " first");
                    std::unique_ptr<GoToTask> run = std::make_unique<GoToTask>(action.mName, [at](s32 n)
                                                                               { return n == at; });
                    run->SetChased(true);
                    // (and in a hurry: a run all the way, whatever sleeps on the way. Chased alone, he sneaked it for the
                    // Slog asleep at 1555 by the ledge, the Slig slept on, and he stood on the ledge and went back for ever.)
                    run->SetHurry(true);
                    go = std::make_unique<SequenceTask>(action.mName, std::make_unique<GoToTask>(action.mName, [wake](s32 n)
                                                                                                 { return n == wake; }),
                                                        std::move(run));
                }
            }
            // (AO, a pair: the first taken over is shot by the other, however that goes, and the other taken over next)
            if (step.mPair != 0)
            {
                std::unique_ptr<ClearSligTask> second = ClearSligTask::Ambush();
                second->Taking(step.mPair - 1);
                // (the Slog set on another, Domain's take-over with a Slog to set: by whichever of them is his and lives. Measured
                // on Zulag 3's path 9, the Sligs of 365 and 415: one shot the other as the chant began, and the one left was the
                // first task's, burst at once with the lock still shut. The second has nothing left to take then.)
                if (step.mSetSlog != 0)
                {
                    second->ShootFirst(step.mTarget);
                    second->SetSlog(step.mSetSlog);
                    second->LockFirst(step.mLockFirst);
                    return std::make_unique<SequenceTask>(action.mName, std::move(go),
                                                          std::make_unique<SequenceTask>(action.mName, std::make_unique<AnywayTask>(std::move(take)), std::make_unique<AnywayTask>(std::move(second))));
                }
                // (AO, saving them: walked on to shoot a Slig of another screen, Domain's PairShootsOn: by whichever of them is his
                // and lives, as with the Slog. Measured on the Rupture Farms return's path 16, the Sligs of 2414 and 2438: the
                // chant took #2001, which shot #2000 where it stood; the second had nothing left to take.)
                if (step.mTarget != 0)
                {
                    second->ShootFirst(step.mTarget);
                    for (const u32 next : step.mTargetsAfter)
                    {
                        second->ShootNext(next);
                    }
                    second->AllOfFloor(step.mAllOfFloor);
                    return std::make_unique<SequenceTask>(action.mName, std::move(go),
                                                          std::make_unique<SequenceTask>(action.mName, std::make_unique<AnywayTask>(std::move(take)), std::make_unique<AnywayTask>(std::move(second))));
                }
                return std::make_unique<SequenceTask>(action.mName, std::move(go),
                                                      std::make_unique<SequenceTask>(action.mName, std::make_unique<AnywayTask>(std::move(take)), std::move(second)));
            }
            // (AO: a Slig a kennel's trigger zone makes: the zone walked into first and back up to the cell to chant from,
            // Domain's KennelLure)
            if (step.mLure > 0)
            {
                go = std::make_unique<SequenceTask>(action.mName, std::move(go), std::make_unique<LureKennelTask>(step.mLure - 1, at));
            }
            return std::make_unique<SequenceTask>(action.mName, std::move(go), std::move(take));
        }
        case StepKind::eRingFetch:
            // (AO: out to the next path for its ring, and back: the errand is Bot's, PlanRingErrand)
            if (mRingErrand.mBack != mAbe.mPath || mRingErrand.mLevel != mAbe.mLevel)
            {
                mRingErrand = RingErrand{mAbe.mLevel, mAbe.mPath, static_cast<s32>(step.mOther), static_cast<s32>(mAbe.mFrame), false, WorldStateKey()};
                Log("out to path " + std::to_string(step.mOther) + " for the ring, and back to path " + std::to_string(mAbe.mPath));
            }
            [[fallthrough]];
        case StepKind::eGrenadeFetch:
            // (AO: out through the level to a boom machine, and back with grenades: the errand is Bot's, PlanGrenadeErrand)
            if (step.mKind == StepKind::eGrenadeFetch && (mGrenadeErrand.mBack != mAbe.mPath || mGrenadeErrand.mLevel != mAbe.mLevel))
            {
                mGrenadeErrand = GrenadeErrand{mAbe.mLevel, mAbe.mPath, static_cast<s32>(step.mOther), static_cast<s32>(mAbe.mFrame), false, WorldStateKey(), {}};
                Log("out by path " + std::to_string(step.mOther) + " for grenades, and back to path " + std::to_string(mAbe.mPath));
            }
            [[fallthrough]];
        case StepKind::eExit:
        {
            // To the exit over a Scrab's floor: timed against the Scrab as a crossing is, then out from there. (AO's
            // Stock Yards path 6: the way to the exit at 240 is down into the pit of 2367..2563 a Scrab walks and a
            // running jump out of it, which the way to the exit alone keeps off.)
            const s32 exitAt = step.mEdge >= 0 && step.mEdge < static_cast<s32>(mKnow->mNav.Exits().size()) ? mKnow->mNav.Exits()[step.mEdge].mNode : -1;
            if (exitAt >= 0 && AbeNode() != exitAt)
            {
                std::string note;
                const bool wary = ScrabWaryTask::Wanted(*this, exitAt, 0, &note);
                if (!note.empty())
                {
                    Log(note + (wary ? "" : ": not enough, so by the old way"));
                }
                if (wary)
                {
                    return std::make_unique<ScrabWaryTask>(action.mName, exitAt, 0, 0);
                }
                // (AO: past Sligs whose beats go from screen to screen, once one of them has been run from: BeatWayTask, then out)
                if (BeatWayTask::Wanted(*this, exitAt))
                {
                    return std::make_unique<BeatWayTask>(action.mName, exitAt, std::make_unique<ExitTask>(step.mEdge));
                }
            }
            return std::make_unique<ExitTask>(step.mEdge);
        }
        case StepKind::eTogether:
            return std::make_unique<WorkTogetherTask>(step.mEntity);
        case StepKind::eKill:
        {
            const u32 entity = step.mEntity;
            return std::make_unique<ClearSligTask>(entity, [entity]() -> std::unique_ptr<Task>
                                                   { return std::make_unique<KillTask>(entity); }, true);
        }
        case StepKind::eRocks:
            if (step.mOther == 1)
            {
                return std::make_unique<SackHopTask>(step.mEdge);
            }
            if (step.mOther == 2)
            {
                return std::make_unique<SackHopTask>(step.mEdge, true);
            }
            return std::make_unique<GetRocksTask>(step.mEntity);
        case StepKind::eBlow:
            return std::make_unique<BlowMineTask>(step.mEntity, step.mEdge, step.mOther > 0 ? static_cast<s32>(step.mOther) - 1 : -1, step.mAlso);
        case StepKind::eSmashSlig:
        {
            const u32 lever = step.mEntity;
            const u32 slig = step.mOther;
            // (got to as any lever is, past the Sligs that watch it: ClearSligTask. Scrabania's path 1: "Wait in the
            // shadows until he leaves the area before climbing the left ledge.")
            return std::make_unique<ClearSligTask>(lever, [lever, slig]() -> std::unique_ptr<Task>
                                                   {
                                                       auto use = std::make_unique<UseTask>(lever, 1);
                                                       use->SetWhen([lever, slig](const Bot& bot)
                                                                    { return UseTask::DropLandsOn(bot, lever, slig); });
                                                       use->SetWhenAhead([lever, slig](const Bot& bot, s32 ahead)
                                                                         { return UseTask::DropLandsOn(bot, lever, slig, ahead); });
                                                       return use;
                                                   });
        }
        case StepKind::eDisarm:
        {
            const Entity* uxb = mWorld.Find(step.mEntity);
            const NavNode& stand = mKnow->mNav.Nodes()[step.mEdge];
            auto task = std::make_unique<DisarmTask>(uxb ? uxb->CentreX() : stand.mX, stand.mY, stand.mHalf, step.mEdge);
            if (step.mOther == 1)
            {
                task->Arm();
            }
            else if (step.mOther == 2)
            {
                task->ArmStay();
            }
            return task;
        }
        case StepKind::eGreeterLure:
        {
            const Entity* uxb = mWorld.Find(step.mEntity);
            return std::make_unique<GreeterLureTask>(step.mOther, step.mEdge, uxb ? uxb->CentreX() : 0);
        }
        case StepKind::eFartBomb:
            return std::make_unique<FartBombTask>(step.mEntity, step.mOther, step.mEdge);
        case StepKind::eDrink:
            return std::make_unique<DrinkTask>(step.mEntity);
        case StepKind::eGrenade:
            return std::make_unique<GrenadeSligTask>(step.mEntity, step.mEdge);
        case StepKind::eZoneSlog:
            return std::make_unique<ZoneSlogTask>(step.mEntity, step.mEdge, static_cast<s32>(step.mOther));
        case StepKind::eCrawlerButton:
            return std::make_unique<CrawlerButtonTask>(step.mEntity, step.mEdge);
        case StepKind::eVoiceLock:
            return std::make_unique<VoiceLockTask>(step.mEntity, step.mEdge);
        case StepKind::eSligLever:
            return std::make_unique<SligLeverTask>(step.mEntity, step.mEdge, step.mOther != 0 ? static_cast<s32>(step.mOther) - 1 : -1);
        case StepKind::eSligCall:
            return std::make_unique<SligCallTask>(step.mEntity, step.mOther, static_cast<u32>(step.mEdge), step.mKill, step.mTarget != 0);
        case StepKind::ePlateAmbush:
            return std::make_unique<PlateAmbushTask>(step.mEdge, static_cast<s32>(step.mOther & 0xFFFF), static_cast<s32>(step.mEntity), static_cast<s32>(step.mOther >> 16));
        case StepKind::ePlateLure:
            return std::make_unique<PlateLureTask>(step.mEntity, step.mEdge, static_cast<s32>(step.mOther));
        case StepKind::eArmMine:
            return std::make_unique<ArmMineTask>(step.mEntity, step.mEdge, static_cast<s32>(step.mOther), step.mTarget != 0 ? step.mTarget - 1 : 0, step.mSetSlog != 0);
        case StepKind::eRunPast:
        {
            // (from a cell back, for the run to be under way at the edge: measured from 1614 for the edge at 1639)
            const NavGraph& nav = mKnow->mNav;
            const NavNode& edge = nav.Nodes()[step.mEdge];
            const NavNode& target = nav.Nodes()[step.mOther];
            const bool left = target.mX < edge.mX;
            const s32 back = nav.NodeAt(edge.mX + (left ? 1 : -1) * NavGraph::GridStep(edge.mHalf), edge.mY, edge.mHalf, 10);
            const s32 start = back >= 0 && nav.Nodes()[back].mLine == edge.mLine ? back : step.mEdge;
            if (step.mTarget != 0)
            {
                // (Domain's RunPastDoor: at a run to the door's cell, then in through it)
                const NavEdge& door = nav.Edges()[step.mTarget - 1];
                const NavNode& at = nav.Nodes()[door.mFrom];
                const s32 out = door.mTo;
                const bool toLeft = at.mX < edge.mX;
                return std::make_unique<SequenceTask>(action.mName, std::make_unique<GoToTask>(action.mName, [start](s32 n)
                                                                                               { return n == start; }),
                                                      std::make_unique<SequenceTask>(action.mName, std::make_unique<RunThroughTask>(toLeft, at.mX, at.mY, true),
                                                                                     std::make_unique<GoToTask>(action.mName, [out](s32 n)
                                                                                                                { return n == out; })));
            }
            return std::make_unique<SequenceTask>(action.mName, std::make_unique<GoToTask>(action.mName, [start](s32 n)
                                                                                           { return n == start; }),
                                                  std::make_unique<RunThroughTask>(left, target.mX, target.mY));
        }
        case StepKind::eDropPast:
        case StepKind::eRollPast:
        {
            // (to the top of the drop, or to the cell off the Slig's screen to roll in from, then past it: SligRollPastTask)
            const NavGraph& nav = mKnow->mNav;
            const bool out = step.mKind == StepKind::eRollPast;
            const s32 start = out ? static_cast<s32>(step.mOther) : nav.Edges()[step.mEdge].mFrom;
            const s32 to = out ? nav.Edges()[step.mEdge].mTo : static_cast<s32>(step.mOther);
            const s32 wait = out ? static_cast<s32>(step.mTarget) - 1 : -1;
            return std::make_unique<SequenceTask>(action.mName, std::make_unique<GoToTask>(action.mName, [start](s32 n)
                                                                                           { return n == start; }),
                                                  std::make_unique<SligRollPastTask>(action.mName, out, step.mEntity, step.mEdge, start, wait, to));
        }
        case StepKind::eDoorDraw:
        {
            // (to the door's near end, then DoorDrawTask)
            const s32 start = mKnow->mNav.Edges()[static_cast<std::size_t>(step.mEdge)].mFrom;
            std::vector<u32> sligs{step.mEntity};
            if (step.mOther != 0)
            {
                sligs.push_back(step.mOther - 1);
            }
            return std::make_unique<SequenceTask>(action.mName, std::make_unique<GoToTask>(action.mName, [start](s32 n)
                                                                                           { return n == start; }),
                                                  std::make_unique<DoorDrawTask>(action.mName, step.mEdge, sligs));
        }
        case StepKind::eLeadOff:
        {
            auto lead = std::make_unique<RescueTask>(step.mEntity, step.mOther);
            // (mEdge 0: no drill, down to the portal's floor only, Domain's BlindWheelCrews)
            // (mEdge below 0: to the cell -(mEdge + 1) only, Domain's BlindSlogEscorts)
            if (step.mEdge == 0)
            {
                lead->LeadDownOnly();
            }
            else if (step.mEdge < 0)
            {
                lead->LeadTo(-(step.mEdge + 1));
            }
            else
            {
                lead->LeadOffDrill(static_cast<u32>(step.mEdge));
            }
            return lead;
        }
        case StepKind::eBlindEscort:
            return std::make_unique<BlindEscortTask>(step.mEntity, step.mEdge, step.mGroup);
        case StepKind::eSickGather:
            return std::make_unique<SickGatherTask>(step.mGroup, step.mEdge, static_cast<s32>(step.mOther));
        case StepKind::eSickGroup:
            return std::make_unique<SickGroupTask>(step.mGroup, step.mEntity, step.mOther);
        case StepKind::eTrapGather:
            return std::make_unique<TrapGatherTask>(step.mGroup, step.mEdge, static_cast<s32>(step.mOther));
        case StepKind::eMudAside:
            return std::make_unique<MudAsideTask>(step.mEntity, step.mEdge);
        case StepKind::eZapPulse:
            return std::make_unique<ZapPulseTask>(step.mEntity, step.mOther, step.mEdge);
        case StepKind::eBlindLedge:
            return std::make_unique<BlindLedgeTask>(step.mGroup, step.mEdge, static_cast<s32>(step.mOther));
        case StepKind::eSorry:
        {
            auto sorry = std::make_unique<RecruitTask>(step.mEntity);
            sorry->SetSorryOnly(true);
            return sorry;
        }
        case StepKind::ePantsSlig:
            return std::make_unique<PantsSligTask>(step.mEntity, step.mOther, step.mEdge);
        case StepKind::eDrillSlogs:
            return std::make_unique<DrillSlogsTask>(step.mEntity);
        case StepKind::eHangDrillSlig:
            return std::make_unique<HangDrillSligTask>(step.mEntity, step.mOther, step.mEdge, static_cast<s32>(step.mTarget));
        case StepKind::eTimedDoor:
            return std::make_unique<TimedDoorTask>(step.mEntity, static_cast<s32>(step.mOther), step.mEdge);
        case StepKind::eFeedSlogs:
            return std::make_unique<FeedSlogsTask>(step.mEntity, step.mEdge, step.mOther);
        case StepKind::eZapWait:
            return std::make_unique<ZapWaitTask>(step.mEntity);
        case StepKind::eWallFry:
            return std::make_unique<WallFryTask>(step.mEntity);
        case StepKind::eFleechDrop:
            return std::make_unique<FleechDropTask>(step.mEntity);
        case StepKind::eBaitSlog:
        {
            // (the Slogs' floor: the one under the falling thing)
            const s32 fx = static_cast<s32>(step.mOther >> 8);
            s32 floorY = mKnow->mNav.Nodes()[step.mEdge].mY + 100;
            for (const SlogAt& slog : mWorld.mSlogs)
            {
                if (slog.mChasing && !slog.mAsleep)
                {
                    floorY = slog.mY;
                }
            }
            return std::make_unique<BaitSlogTask>(step.mEdge, step.mOther & 255, fx, floorY);
        }
        case StepKind::eDrawSlogs:
            return std::make_unique<DrawSlogsTask>(step.mEntity, step.mEdge);
        case StepKind::eFeedAway:
        {
            // (anywhere on the floor of his screen: where it comes down was worked out when the throw was chosen)
            const Entity* slog = mWorld.Find(step.mEntity);
            const NavNode& at = mKnow->mNav.Nodes()[step.mEdge];
            const s32 camW = mKnow->mNav.Input().mCamW;
            const s32 left = camW > 0 ? (at.mX / camW) * camW : at.mX - 300;
            const s32 waitAt = static_cast<s32>(step.mOther >> 8);
            // (the Slogs' floor: the one he waits on, or the nearest one of theirs under where he waits)
            const auto FloorUnder = [&](s32 node)
            {
                const NavNode& n = mKnow->mNav.Nodes()[node];
                s32 y = n.mY;
                for (const World::SlogFloor& floor : mWorld.mSlogFloors)
                {
                    if (floor.mHalf == n.mHalf && n.mX >= floor.mX1 && n.mX <= floor.mX2 && floor.mFloorY >= n.mY - 10 && floor.mFloorY <= n.mY + 200)
                    {
                        y = floor.mFloorY;
                    }
                }
                return y;
            };
            return std::make_unique<FeedAwayTask>(left, left + (camW > 0 ? camW - 1 : 600), slog ? slog->mInputs[4] : FloorUnder(waitAt), step.mEdge, step.mOther & 255, waitAt);
        }
        case StepKind::eGrenadeOrb:
            return std::make_unique<GrenadeOrbTask>(step.mEntity, step.mEdge);
        case StepKind::eFlierBomb:
            return std::make_unique<FlierBombTask>(step.mEntity, step.mEdge);
        case StepKind::eFlierPull:
        {
            // (or a security orb, to be burst by: Domain::Builder::Fliers)
            const Entity* other = mWorld.Find(step.mOther);
            if (other && other->mKind == EntityKind::eSecurityOrb)
            {
                return std::make_unique<FlierBombTask>(step.mEntity, step.mEdge, 0, 0, step.mOther);
            }
            // (or the Slogs of a stretch of floor to burst it over: Domain::Builder::Fliers, the Brewery's path 3)
            if (step.mOther == 0 && step.mGroup.size() == 2)
            {
                auto burst = std::make_unique<FlierBombTask>(step.mEntity, step.mEdge);
                burst->SetSlogBurst(static_cast<s32>(step.mGroup[0]), static_cast<s32>(step.mGroup[1]));
                return burst;
            }
            return std::make_unique<FlierBombTask>(step.mEntity, step.mEdge, step.mOther);
        }
        case StepKind::eFlierLock:
            return std::make_unique<FlierBombTask>(step.mEntity, step.mEdge, 0, step.mOther);
        case StepKind::eSligLock:
        {
            auto task = step.mEdge < 0 ? std::make_unique<SligLockTask>(step.mEntity, step.mOther, 0u, -1 - step.mEdge) : std::make_unique<SligLockTask>(step.mEntity, step.mOther, static_cast<u32>(step.mEdge));
            task->Kill(step.mKill);
            return task;
        }
        case StepKind::eRide:
            return std::make_unique<RideCarTask>(step.mEntity, step.mEdge);
        case StepKind::eScrabRampage:
            return std::make_unique<ScrabRampageTask>(step.mEntity, step.mEdge);
        case StepKind::eScrabKill:
            return std::make_unique<ScrabKillTask>(step.mEntity, step.mOther, static_cast<u32>(step.mEdge));
        case StepKind::eScrabHunt:
            return std::make_unique<ScrabHuntTask>(step.mEntity, step.mEdge);
        case StepKind::eScrabLure:
            return std::make_unique<ScrabLureTask>(step.mEdge);
        case StepKind::eMeatUse:
            return std::make_unique<MeatLureTask>(step.mEntity, step.mOther, action.mEffects[0].mKey == Key::kInvis ? 1 : action.mEffects[0].mValue);
        case StepKind::eParamitePull:
            return std::make_unique<ParamitePullTask>(step.mEntity, step.mOther, step.mEdge);
        case StepKind::eFleechLure:
            return std::make_unique<FleechLureTask>(step.mEntity, 1);
        case StepKind::eParamiteTour:
            return std::make_unique<ParamiteTourTask>(step.mOther, step.mEdge);
        case StepKind::eParamiteOrders:
            return std::make_unique<ParamiteTourTask>(step.mOther, step.mEdge, false, true);
        case StepKind::eSligDrop:
            return std::make_unique<SligDropTask>(step.mEntity, step.mOther, step.mEdge);
        case StepKind::eSlogPen:
            return std::make_unique<SlogPenTask>(step.mEntity, step.mOther);
        case StepKind::eSlogRing:
            return std::make_unique<SlogRingTask>(step.mEntity, step.mEdge, step.mOther == 1);
        case StepKind::eStepOn:
        {
            auto stepOn = std::make_unique<StepOnTask>(step.mEntity, step.mEdge, step.mOther != 0 ? static_cast<s32>(step.mOther) - 1 : -1);
            // Out over a plate that opens gates with Paramites waiting outside them, two or more, one on the way
            // on: that one taken off to the far end of its floor first (ParamiteAsideTask), from in here where they
            // can't get at him, with the chant free for it
            const Entity* plate = mWorld.Find(step.mEntity);
            s32 dir = 0;
            for (std::size_t i = 1; plate && dir == 0 && i < mKeptPlan.size(); i++)
            {
                for (const Goap::Action& other : domain.mActions)
                {
                    const DomainStep& st = domain.mSteps[other.mTag];
                    if (other.mName == mKeptPlan[i] && st.mKind == StepKind::eCross && st.mEdge >= 0)
                    {
                        dir = mKnow->mNav.Edges()[st.mEdge].mLeft ? -1 : 1;
                        break;
                    }
                }
            }
            if (plate && dir != 0 && mIsAe && !mWorld.mInvisCharge && !mWorld.mInvisible && !mWorld.mShrykull && step.mEdge >= 0)
            {
                const NavGraph& nav = mKnow->mNav;
                const NavNode& on = nav.Nodes()[step.mEdge];
                s32 out = 0;
                bool ahead = false;
                // (only a step that opens them: the one in, that shuts them, is no matter)
                bool opens = false;
                for (const ParamiteAt& p : mWorld.mParamites)
                {
                    const s32 at = p.mPossessed || p.Hidden() || p.mHalf != on.mHalf ? -1 : nav.NodeAt(p.mX, p.mY, p.mHalf, 30);
                    if (at < 0 || nav.Nodes()[at].mLine != on.mLine || std::abs(p.mX - on.mX) > 10 * NavGraph::GridStep(on.mHalf))
                    {
                        continue;
                    }
                    bool gated = false;
                    for (const NavFeature& g : nav.Input().mFeatures)
                    {
                        const s32 gx = (g.mX1 + g.mX2) / 2;
                        gated = gated || (g.mKind == FeatureKind::eBarrier && g.mSolid && g.mSwitch == plate->mSwitch && gx > std::min(p.mX, on.mX) && gx < std::max(p.mX, on.mX));
                    }
                    if (gated)
                    {
                        out++;
                        ahead = ahead || (p.mX - on.mX) * dir > 0;
                    }
                }
                for (const NavFeature& g : nav.Input().mFeatures)
                {
                    opens = opens || (g.mKind == FeatureKind::eBarrier && g.mSolid && g.mSwitch == plate->mSwitch && step.mOther != 0 && static_cast<s32>(step.mOther) - 1 == (g.mStartClosed ? 1 : 0));
                }
                if (out >= 2 && ahead && opens)
                {
                    Log("Paramites wait at the gates the plate opens, one on the way on: that one off to the end of its floor first");
                    return std::make_unique<SequenceTask>(action.mName, std::make_unique<ParamiteAsideTask>(dir), std::move(stepOn));
                }
            }
            return stepOn;
        }
        case StepKind::eZone:
        {
            // (AO: first at a run through a Slog's zone to the ledge of this one and up, Domain's ZoneSlogRunIns)
            // (a refuge run, with no take-over after it: Domain's ZoneSlogRunIns, mEntity 0 and no mTarget)
            if (step.mRunIn > 0 && step.mTarget == 0)
            {
                mRunInTaken = {mAbe.mLevel * 1000 + mAbe.mPath, step.mRunIn};
                const s32 from = step.mRunFrom - 1;
                // (any cell of that floor from there on to the take-off will do to set off from: in by a portal onto the zone he is on it already,
                // and a walk back to where it begins is a walk toward the Slog. The Stock Yards' path 4, in at 340,1276 by portal 2006: sneaked
                // back to 315 and bitten as he ran.)
                const NavGraph* graph = &mKnow->mNav;
                const s32 jump = step.mRunIn - 1;
                auto go = std::make_unique<GoToTask>(action.mName, [from, jump, graph](s32 n) { return Bot::ZoneRunStartCell(*graph, from, jump, n); });
                return std::make_unique<SequenceTask>(action.mName, std::move(go), std::make_unique<RunJumpUpTask>(step.mRunIn - 1));
            }
            if (step.mRunIn > 0)
            {
                mRunInTaken = {mAbe.mLevel * 1000 + mAbe.mPath, step.mRunIn};
                DomainStep inner = step;
                inner.mRunIn = 0;
                const s32 from = step.mRunFrom - 1;
                auto go = std::make_unique<GoToTask>(action.mName, [from](s32 n) { return n == from; });
                auto run = std::make_unique<SequenceTask>(action.mName, std::make_unique<RunJumpUpTask>(step.mRunIn - 1), ZoneTask(action, inner));
                return std::make_unique<SequenceTask>(action.mName, std::move(go), std::move(run));
            }
            return ZoneTask(action, step);
        }
        case StepKind::eParamiteClear:
            return std::make_unique<ParamiteTourTask>(step.mOther, step.mEdge, true);
        case StepKind::eMeatFeed:
            return std::make_unique<MeatFeedTask>(step.mEdge);
        case StepKind::eFleechPen:
            return std::make_unique<FleechPenTask>(step.mEntity);
        case StepKind::eFleechLead:
            return std::make_unique<FleechLeadTask>(step.mEntity);
        case StepKind::eLeadBelow:
            return std::make_unique<LeadBelowTask>(step.mEntity, static_cast<s32>(step.mOther));
        case StepKind::eLiftCall:
            return std::make_unique<LiftCallTask>(step.mEntity, step.mEdge);
        case StepKind::eShrykull:
            return std::make_unique<ShrykullTask>(step.mEdge);
        case StepKind::eRingBlast:
            return std::make_unique<ShrykullTask>(step.mEdge, true);
        case StepKind::eAlarmHang:
            return std::make_unique<AlarmHangTask>(step.mEdge, step.mEntity, static_cast<s32>(step.mOther));
        case StepKind::eRockBombs:
        {
            std::vector<u32> bombs;
            for (const Goap::Fact& f : action.mEffects)
            {
                for (const Entity& e : mWorld.mEntities)
                {
                    if (e.mKind == EntityKind::eMovingBomb && f.mKey == Key::Switch(e.mSwitch))
                    {
                        bombs.push_back(e.mId);
                    }
                }
            }
            return std::make_unique<RockBombsTask>(step.mEdge, bombs);
        }
        case StepKind::eRingMud:
            return std::make_unique<RingMudTask>(step.mEntity, step.mEdge);
        case StepKind::eHealRing:
            return std::make_unique<HealRingTask>(step.mEntity, step.mEdge);
        case StepKind::eLeadBees:
            return std::make_unique<LeadBeesTask>(step.mEntity, step.mEdge);
        case StepKind::eKnockSack:
            return std::make_unique<KnockSackTask>(step.mEntity, step.mEdge, static_cast<s32>(step.mOther));
        case StepKind::eMeatCorner:
            return std::make_unique<MeatCornerTask>(step.mEntity, step.mEdge, step.mOther);
        case StepKind::eSmashParamite:
            return std::make_unique<SmashParamiteTask>(step.mEntity, step.mOther >> 8, step.mEdge, step.mOther & 0xFF);
        case StepKind::eMeatDash:
            return std::make_unique<MeatDashTask>(static_cast<s32>(step.mOther >> 8), step.mEdge, step.mOther & 0xFF);
        case StepKind::eRollBall:
            return std::make_unique<RollBallTask>(step.mEntity, step.mEdge, static_cast<s32>(step.mOther));
        case StepKind::ePickUp:
            if (std::unique_ptr<Task> action = Bridge::ForPickUp(*this, step.mEdge))
            {
                return action;
            }
            return std::make_unique<PickUpTask>(step.mEdge);
        case StepKind::eBackPull:
            return std::make_unique<BackPullTask>(step.mEntity, action.mEffects[0].mValue, step.mOther, step.mEdge);
        case StepKind::eInvisAgain:
            return std::make_unique<InvisAgainTask>(step.mEdge);
        case StepKind::eScrabPen:
            return std::make_unique<ScrabPenTask>(step.mEntity, static_cast<s32>(step.mOther), step.mEdge != 0);
        case StepKind::eScrabLift:
            return std::make_unique<ScrabLiftTask>(step.mEntity, step.mEdge, step.mOther != 0);
        case StepKind::eLogic:
            break;
    }
    return nullptr;
}

} // namespace Bot
