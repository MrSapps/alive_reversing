// Making the tasks that take a Slig over or lure it.

#include "../../Bot.hpp"
#include "../../Actions/Moves/Table.hpp"
#include "../../Actions/ActionTask.hpp"
#include "../../BeatWay.hpp"
#include "../../../logger.hpp"
#include "../../../../AliveLibAE/Input.hpp"
#include "../../Actions/Use/Anyway.hpp"
#include "../../Actions/Sligs/ClearSlig.hpp"
#include "../../Actions/Items/ClearTheDrop.hpp"
#include "../../Actions/Items/Disarm.hpp"
#include "../../Moves/GoTo.hpp"
#include "../../Actions/Slogs/LureKennel.hpp"
#include "../../Actions/Sligs/LureSlig.hpp"
#include "../../Actions/Use/Sequence.hpp"
#include "../../Run/BotHelpers.hpp"

#include <algorithm>
#include <cstdlib>

namespace Bot {

// Walk to the cell, then chant to take the Slig over and burst it.
std::unique_ptr<Task> Bot::TakeOverASligAndBurstIt(const Domain& domain, const Goap::Action& action, const DomainStep& step)
{
    const s32 at = step.mEdge;
    std::unique_ptr<ClearSligTask> take = AmbushToTakeOver(step);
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
    if (std::unique_ptr<Task> woken = WakeTheSligWithARunFirst(action, step, at))
    {
        go = std::move(woken);
    }
    if (step.mPair != 0)
    {
        return ThenTheOtherOfAPair(action, step, go, take);
    }
    // (AO: a Slig a kennel's trigger zone makes: the zone walked into first and back up to the cell to chant from,
    // Domain's KennelLure)
    if (step.mLure > 0)
    {
        go = std::make_unique<SequenceTask>(action.mName, std::move(go), std::make_unique<LureKennelTask>(step.mLure - 1, at));
    }
    return std::make_unique<SequenceTask>(action.mName, std::move(go), std::move(take));
}

// The chant at a Slig on its beat, set up from the step: who to shoot, what to pull, where to walk.
std::unique_ptr<ClearSligTask> Bot::AmbushToTakeOver(const DomainStep& step)
{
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
    return take;
}

// AO: a Slig asleep on another screen is woken first, by a run that gets it after him.
std::unique_ptr<Task> Bot::WakeTheSligWithARunFirst(const Goap::Action& action, const DomainStep& step, s32 at)
{
    // (AO: one asleep on another screen, taken over from a screen its beat comes onto: woken first, from the
    // nearest cell of its own screen and floor, walked to and back. Zulag 3's first path: "when you see the
    // sleeping Slig in the next room, turn and run to the right and jump to the ledge. Everyone is awake")
    const Entity* slig = mWorld.Find(step.mEntity);
    const NavGraph& nav = mKnow->mNav;
    std::unique_ptr<Task> go;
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
    return go;
}

// AO: a pair: the first taken over is shot by the other, however that goes, and the other taken over next.
std::unique_ptr<Task> Bot::ThenTheOtherOfAPair(const Goap::Action& action, const DomainStep& step, std::unique_ptr<Task>& go, std::unique_ptr<ClearSligTask>& take)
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

// AO: a Slig on a screen it can't be taken over on: led off that screen at a run, and taken over where it follows.
std::unique_ptr<Task> Bot::LureASligOffItsScreenToTakeItOver(const Goap::Action& action, const DomainStep& step)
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

// AO: at a run over the screen's edge past a Slig, off the end of the floor and on; or to a door and in.
std::unique_ptr<Task> Bot::RunPastASligOverAScreensEdge(const Goap::Action& action, const DomainStep& step)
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
                                              std::make_unique<SequenceTask>(action.mName, MakeRunThroughTask(toLeft, at.mX, at.mY, true),
                                                                             std::make_unique<GoToTask>(action.mName, [out](s32 n)
                                                                                                        { return n == out; })));
    }
    return std::make_unique<SequenceTask>(action.mName, std::make_unique<GoToTask>(action.mName, [start](s32 n)
                                                                                   { return n == start; }),
                                          MakeRunThroughTask(left, target.mX, target.mY, false));
}

} // namespace Bot
