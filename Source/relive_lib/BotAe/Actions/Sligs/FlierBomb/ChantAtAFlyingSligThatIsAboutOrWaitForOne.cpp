#include <cmath>
#include "../../TaskBase.hpp"
#include "../FlierBomb.hpp"
#include "../SligLock.hpp"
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

#include "Flying.hpp"

namespace BotAe {

// One on his screen to chant at: chant at it; none: wait for one, and give up when the spawner is off or none comes.
std::optional<TaskStep> FlierBombTask::ChantAtAFlyingSligThatIsAboutOrWaitForOne(Flying& fly)
{
    Bot& bot = *fly.mBot;
    const World& world = *fly.mWorld;
    const NavGraph& nav = *fly.mNav;
    const Entity*& spawner = fly.mSpawner;

    // One on his screen to chant at (the spawner makes it as he stands here)
    const s32 cam = nav.CameraOf(bot.Abe().mX, bot.Abe().mY - 5);
    bool about = false;
    for (const FlierAt& f : world.mFliers)
    {
        about = about || nav.CameraOf(f.mX, f.mY - 20) == cam;
    }
    // (the chant is kept up a while when it flies off the screen: it comes round again, and a chant begun
    // anew each time is never done before it is gone)
    if (!about && (mPhase != 1 || ++mAway > 300))
    {
        mPhase = 0;
        // (one that was lost: the next is not waited for as long. And none to be had from this spawner is
        // kept: what it was wanted for is then done another way, or not)
        // (a spawner makes one a time, and is off again when that one is dead: with none about there is none
        // to wait for until its switch is on again, which is the plan's to see to. Terminal 5: lost on the
        // way to a lever three screens off, and its lever at 1187,460 has to be pulled anew.)
        // (and in the Brewery with none lost by this task: the one before burst or lost, the plan thought it on still. Zulag 11
        // in the full run c41: burst after 15000 frames held in cover, then 3000 frames waited, "no flying Slig came to be taken
        // over", and the spawner written off for good)
        // (AE, saving them, the Brewery: after one is lost, whatever other flying Slig is about off his screen: it is none of this
        // spawner's, which waits for its switch. Zulag 9's path 9: #1001's lost to the one of 1193,712, that one still about, and
        // he waited 900 frames for none instead of pulling Lever#1004 (sw55, a toggle) anew, nec/f_m8. After 400 frames: Zulag 2's
        // #7002 is made again 192 frames after it is lost, its switch set again by something else, and given up at 90 there was
        // no plan for the path, nec/f_m9)
        // (not Zulag 2's: no lever of his sets #2005's again, and the rewind after 900 frames is what got #13000 pulled, nec/f_m10)
        // (saving them, none about either: the same 400. Zulag 2's #7002 lost to the other flying Slig, which was gone too,
        // was given up 175 frames after, 17 short of the 192 the game takes to set its switch again, nec/f_m5)
        const bool othersOnly = bot.IsAe() && bot.SavesMudokons() && world.mBrewery && !bot.Nav().Input().mZulag2 && mLost > 0;
        const s32 spawnerOffWait = SpawnerOffWait(bot.SavesMudokons(), !world.mFliers.empty(), othersOnly);
        if (spawner && spawner->mSwitch > 1 && world.Switch(spawner->mSwitch) == 0 && (mLost > 0 || (bot.IsAe() && bot.SavesMudokons() && world.mBrewery)) && spawnerOffWait >= 0 && mWaits > spawnerOffWait)
        {
            // (the last one gone is a loss whoever had it: both of Zulag 2's were lost, the second to the first's grenade)
            const u32 lostAt = mLost > 0 ? mLostAt : bot.FliersGoneAt();
            if (bot.SavesMudokons() && lostAt != 0)
            {
                bot.NoteFlierLoss(lostAt);
            }
            return TaskStep::Failed("the flying Slig was lost and its spawner is off again", FailWhy::eOther, FailFlag::kSpawnerOff);
        }
        // (AE, saving them, the Barracks' path 14, Secret 20: the map's flying Slig, of no spawner, is not had again. Lost (the
        // moving mine lever 70 lets go meets it on its track at 604..700,377, some 50 frames after the pull,
        // s20/runs/n14s2), the secret is given up at once (Bot: its Mudokons), not rewound to and lost again 8 times)
        if (mLost > 0 && spawner && spawner->mKind == EntityKind::eFlier && bot.IsAe() && bot.SavesMudokons() && world.mBarracks && bot.Nav().Input().mPath == 14)
        {
            return TaskStep::Failed("the map's flying Slig was lost", FailWhy::eMapFlierLost);
        }
        if (++mWaits > (mLost > 0 ? 900 : 3000))
        {
            // (the one he had was lost and no other came: taken back to before that, as a Mudokon a task
            // can't do without is. The Barracks' Slig bunks: his flying Slig met the other one of that
            // room four frames otherwise than in the run before, was lost, and with the spawner written
            // off there was no plan left for the path.)
            if (mLost > 0 && mLostAt != 0)
            {
                bot.WantLossRewind(mLostAt);
                return TaskStep::Failed("the flying Slig was lost and no other came");
            }
            bot.NoFlier(mSpawner);
            return TaskStep::Failed("no flying Slig came to be taken over");
        }
        return TaskStep::Do(Prim::Wait(1));
    }
    if (about)
    {
        mAway = 0;
    }
    if (mPhase != 1)
    {
        mPhase = 1;
        bot.Log("a flying Slig is about: chanting to take it over");
    }
    return TaskStep::Do(Prim::Wait(1, Btn::eChant));
    return std::nullopt;
}

} // namespace BotAe
