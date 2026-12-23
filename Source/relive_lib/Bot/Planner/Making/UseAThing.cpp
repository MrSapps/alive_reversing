// Making the task for using a lever or stone, for a rescue and for the way out.

#include "../../Bot.hpp"
#include "../../Actions/Use/Table.hpp"
#include "../../Actions/ActionTask.hpp"
#include "../../Actions/Bridge.hpp"
#include "../../BeatWay.hpp"
#include "../../../logger.hpp"
#include "../../Actions/Sligs/ClearSlig.hpp"
#include "../../Actions/Items/Disarm.hpp"
#include "../../Actions/Use/Exit.hpp"
#include "../../Moves/GoTo.hpp"
#include "../../Actions/Mudokons/Rescue.hpp"
#include "../../Actions/Scrabs/ScrabFight.hpp"
#include "../../Actions/Scrabs/ScrabWary.hpp"
#include "../../Actions/Scrabs/ScrabWellLure.hpp"
#include "../../Actions/Use/Sequence.hpp"
#include "../../Actions/Use/Use.hpp"
#include "../../Run/BotHelpers.hpp"

namespace Bot {

// Pull a lever or read a stone, past the Scrabs and Sligs that watch it.
std::unique_ptr<Task> Bot::PullALeverOrReadAStone(const Goap::Action& action, const DomainStep& step)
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
    if (std::unique_ptr<Task> made = UseALeverThatMakesASlig(action, step, entity, value))
    {
        return made;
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

// AO: a lever with a spawner on its screen that makes a Slig: the Slig is chanted at as soon as it comes.
std::unique_ptr<Task> Bot::UseALeverThatMakesASlig(const Goap::Action& action, const DomainStep& step, u32 entity, s32 value)
{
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
                auto then = std::make_unique<SequenceTask>(action.mName, std::make_unique<ActionTask>(MakeStepAside(aside)), std::move(take));
                return std::make_unique<SequenceTask>(action.mName, std::move(use), std::move(then));
            }
            return std::make_unique<SequenceTask>(action.mName, std::move(use), std::move(take));
        }
    }
    return nullptr;
}

// A Mudokon led or chanted for to its portal.
std::unique_ptr<Task> Bot::RescueAMudokon(const DomainStep& step)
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

// To the exit, timed past a Scrab or the Sligs' beats on the way, then out.
std::unique_ptr<Task> Bot::WalkToTheExit(const Goap::Action& action, const DomainStep& step)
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

} // namespace Bot
