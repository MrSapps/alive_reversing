#include <cmath>
#include "../../TaskBase.hpp"
#include "../ClearSlig.hpp"
#include "../../../Moves/GoTo.hpp"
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

namespace BotAe {

// The nearest Slog on the Slig's level and screen (and for a while after one was last seen: one at a kennel door
// drops out of sight a frame at a time).
std::optional<TaskStep> ClearSligTask::FindTheNearestSlogOnTheSligsLevel(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const SligAt*& me = clearing.mMe;

    clearing.mNear = nullptr;
    const SlogAt*& near = clearing.mNear;
    for (const SlogAt& slog : world.mSlogs)
    {
        const s32 scale = me->mHalf ? 2 : 1;
        // (the Slog set on another and called back: from further, as it comes back from there)
        const s32 reach = mSetSlog != 0 ? 1200 : 600;
        if (std::abs(slog.mY - me->mY) * scale <= 45 && std::abs(slog.mX - me->mX) * scale < reach && (!near || std::abs(slog.mX - me->mX) < std::abs(near->mX - me->mX)))
        {
            near = &slog;
        }
    }
    return std::nullopt;
}

// Notes where the nearest Slog was and at which frame, for the moment after it drops out of sight.
std::optional<TaskStep> ClearSligTask::NoteWhereTheNearestSlogWas(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const AbeState& abe = bot.Abe();
    const SlogAt*& near = clearing.mNear;

    // (and for a while after one was last seen: one at the kennel's door drops out of sight a frame at a time, and
    // turned away then for the Slig it was to shoot, the Slig was the next one's)
    if (near)
    {
        mSlogLastX = near->mX;
        mSlogLastFrame = static_cast<s32>(abe.mFrame);
    }
    return std::nullopt;
}

// AO: the kennels of the zone all face one way: the Slig stands facing that way and shoots what they let out.
std::optional<TaskStep> ClearSligTask::StandFacingTheWayTheKennelsFace(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const SligAt*& me = clearing.mMe;
    const SlogAt*& near = clearing.mNear;

    // (AO: stood where it faces one way for every kennel's Slog, Domain::AoKennelFixedFacing: it never turns, and shoots at what it is
    // shown with single shots, from whichever side. The Scrabanian Temple's path 1: at the mouth of the right kennel, 7 px in front of
    // where its Slogs come out, facing the left one, the Slog behind runs past and needs 23 frames to bite, the left one's 45, and a shot
    // takes 12.)
    bool fixedLeft = false;
    const bool fixed = !nav.Input().mIsAe && !mZoneKennels.empty() && Domain::AoKennelFixedFacing(world, mZoneKennels, me->mX, &fixedLeft);
    if (fixed && (near || (mSlogLastFrame >= 0 && static_cast<s32>(abe.mFrame) - mSlogLastFrame < 60)))
    {
        if (mFixedTold != me->mX)
        {
            mFixedTold = me->mX;
            bot.Log("the Slig stands at " + std::to_string(me->mX) + " facing " + (fixedLeft ? "left" : "right") + ": every kennel's Slog needs more frames to bite than a shot takes, no turning");
        }
        mFireFrames = 0;
        if (me->mFacingLeft != fixedLeft)
        {
            return TaskStep::Do(TurnPress(*me, fixedLeft));
        }
        return TaskStep::Do(near ? TapShot(*me) : Prim::Wait(2));
    }
    return std::nullopt;
}

// AO: the Slog set on another and called back, the Slig under a claw whose alarm lets Sligs out: led off that screen
// first, away from the Slog that follows it, and shot there.
std::optional<TaskStep> ClearSligTask::LeadTheSlogOffTheScreenOfAClawsAlarmFirst(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const SligAt*& me = clearing.mMe;
    const SlogAt*& near = clearing.mNear;

    // (AO: the Slog set on another and called back, the Slig under a claw whose alarm lets Sligs out: led off that
    // screen first, away from the Slog that follows it, and shot there. Zulag 3's path 9: "Lead the Slog back to
    // the right and kill him. Do NOT fire in the Commando room!")
    if (mSetSlog != 0 && mAlarmLeads < 600 && Domain::OnAlarmCam(nav, world, me->mX, me->mY))
    {
        if (mAlarmLeads++ % 150 == 0)
        {
            bot.Log("the Slig leads the Slog off the claw's screen before it shoots");
        }
        const bool away = near ? near->mX < me->mX : mSlogLastX < me->mX;
        return TaskStep::Do(Prim::Wait(2, away ? Btn::eRight : Btn::eLeft));
    }
    return std::nullopt;
}

// The first time, says in the log that the Slogs on the Slig's level are shot first.
std::optional<TaskStep> ClearSligTask::SayTheSlogsAreShotFirst(Clearing& clearing)
{
    Bot& bot = clearing.mBot;

    if (mSlogShots == 0)
    {
        bot.Log("Slogs on the Slig's level: shot first");
    }
    return std::nullopt;
}

// AO: none in sight now: not fired at nothing, stood ready (turned to a kennel still letting them out on the other
// side), so that it can turn at once for the next.
std::optional<TaskStep> ClearSligTask::StandReadyForTheNextSlogWhenNoneIsInSight(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const SligAt*& me = clearing.mMe;
    const SlogAt*& near = clearing.mNear;

    // (AO: none in sight now: not fired at nothing, stood ready, so that it can turn at once for the next. Two
    // kennels either side: "shoot the Slog coming in from the left with a SINGLE shot. Turn and shoot the Slog now
    // coming from behind you", the Rupture Farms return's path 11, the lever of 113. Still firing left at the one
    // it had shot, it turned for the one from the right too late and that one got it.)
    if (!near && !nav.Input().mIsAe)
    {
        mFireFrames = 0;
        // (and turned already to a kennel still letting them out on the other side from the one it shot: they
        // come out one at a time, the game's count of Slogs being for them all, and the next from the other. The
        // same lever: from the kennel of 1683, 190 off, the Slog was on it before it had turned.)
        s32 otherX = 0;
        const bool lastLeft = mSlogLastX < me->mX;
        // (or one there not set going yet: the second kennel by the lever of 113 has a timer of its own, 30
        // frames, and its first Slog came out as the Slig was still turning for it, rf/exp/br_s3.txt)
        const s32 otherSide = lastLeft ? 1 : -1;
        if ((KennelGoing(world, *me, &otherX, otherSide) || KennelOnSide(world, *me, otherSide)) && me->mFacingLeft != (otherSide < 0))
        {
            return TaskStep::Do(TurnPress(*me, otherSide < 0));
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

// AO: a Slog that is not coming at it, a kennel set going close on its other side: first away from the kennel,
// towards the one that waits.
std::optional<TaskStep> ClearSligTask::TurnAwayFromAKennelTowardsTheSlogThatWaits(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const SligAt*& me = clearing.mMe;
    const SlogAt*& near = clearing.mNear;

    clearing.mSlogIsOnTheLeft = mSlogLastX < me->mX;
    const bool& left = clearing.mSlogIsOnTheLeft;
    // (AO: one that is not coming at it, a kennel set going close on its other side: first away from the kennel,
    // towards the one that waits, so that what the kennel lets out has as far to run once that one is shot,
    // as the one shot is what lets the next out. The Rupture Farms return's path 11, camera 3: taken over at
    // 3612, 100 from the kennel of 3709, with the Slog waiting under the ledge at 3369; walked to 3362 first
    // by hand (rf/exp/br_k10.txt), it shot all 33.)
    s32 kennelX = 0;
    if (!nav.Input().mIsAe && near && near->mMotion != 2 && near->mMotion != 7 && std::abs(near->mX - me->mX) > 120 &&
        KennelGoing(world, *me, &kennelX, left ? 1 : -1) && std::abs(kennelX - me->mX) < 250)
    {
        mFireFrames = 0;
        if (me->mFacingLeft != left)
        {
            return TaskStep::Do(TurnPress(*me, left));
        }
        return TaskStep::Do(Prim::Wait(2, left ? Btn::eLeft : Btn::eRight));
    }
    return std::nullopt;
}

// Turned the way the Slog is, and then fires (AO: the turn is pressed only while it stands).
std::optional<TaskStep> ClearSligTask::TurnToTheSlogAndFire(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const SligAt*& me = clearing.mMe;
    const bool& left = clearing.mSlogIsOnTheLeft;

    if (me->mFacingLeft != left)
    {
        // (AO: pressed only while it stands, and let go while it turns or ends what it was at: held on to the turn's
        // end, the press is a step that way. The Rupture Farms return's path 11: turned from the lever of 114 to
        // the Slogs with right held through the pull and the turn, it stepped towards them instead of shooting and
        // the first got it.)
        // (and held through a lever's pull, to turn the moment it is done: TurnPress)
        if (!nav.Input().mIsAe)
        {
            return TaskStep::Do(TurnPress(*me, left));
        }
        return TaskStep::Do(Prim::Wait(2, left ? Btn::eLeft : Btn::eRight));
    }
    return TaskStep::Do(nav.Input().mIsAe ? Prim::Wait(2, Btn::eThrow) : Fire(world, *me));
}

// A Slog is near (or was a moment ago): the Slig turns to it and fires; AO, it waits ready for the next when none is
// in sight.
std::optional<TaskStep> ClearSligTask::ShootTheSlogThatComes(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const AbeState& abe = bot.Abe();
    const SlogAt*& near = clearing.mNear;

    if (near || (mSlogLastFrame >= 0 && static_cast<s32>(abe.mFrame) - mSlogLastFrame < 60))
    {
        if (const std::optional<TaskStep> outcome = LeadTheSlogOffTheScreenOfAClawsAlarmFirst(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = SayTheSlogsAreShotFirst(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = StandReadyForTheNextSlogWhenNoneIsInSight(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = TurnAwayFromAKennelTowardsTheSlogThatWaits(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = TurnToTheSlogAndFire(clearing))
        {
            return *outcome;
        }
    }
    return std::nullopt;
}

// AO: a kennel by it that its lever set going still has Slogs to let out: the Slig is held there facing it, not on to
// the next lever.
std::optional<TaskStep> ClearSligTask::HoldFacingAKennelThatStillLetsSlogsOut(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const SligAt*& me = clearing.mMe;

    // (AO: and while a kennel by it that its lever set going still has Slogs to let out: held there facing it, not on
    // to the next lever nor burst, in the gaps between them. The Rupture Farms return's path 11: on to the lever of 113
    // with the kennel of 99 at 2660 still letting them out, the Slig was got from behind there by those that came on.)
    s32 kennelX = 0;
    // (the one on the other side from the Slog it shot last first, as above)
    const s32 otherSide = mSlogLastFrame < 0 ? 0 : mSlogLastX < me->mX ? 1 : -1;
    if (!nav.Input().mIsAe && (KennelGoing(world, *me, &kennelX, otherSide) || KennelGoing(world, *me, &kennelX)))
    {
        if (mLeverShotAt != -2 - kennelX)
        {
            mLeverShotAt = -2 - kennelX;
            bot.Log("the Slig holds facing the Slog kennel at " + std::to_string(kennelX) + " till it has let them all out");
        }
        mSlogShots += 1;
        const bool left = kennelX < me->mX;
        // (not turned for a kennel of a stand that faces one way for all of them)
        bool stoodLeft = false;
        if (!mZoneKennels.empty() && Domain::AoKennelFixedFacing(world, mZoneKennels, me->mX, &stoodLeft))
        {
            return TaskStep::Do(me->mFacingLeft == stoodLeft ? Prim::Wait(2) : TurnPress(*me, stoodLeft));
        }
        return TaskStep::Do(me->mFacingLeft == left ? Prim::Wait(2) : TurnOrShoot(world, *me, left));
    }
    return std::nullopt;
}

// AO, walked into the kennels' zone: held there, whichever way it faces, while a kennel of it is not spent.
std::optional<TaskStep> ClearSligTask::HoldInTheKennelsZoneWhileOneIsNotSpent(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const SligAt*& me = clearing.mMe;

    // (AO, walked into the kennels' zone: held there, whichever the way it faces, while a kennel of it is not spent: their switch is on a few
    // frames after the Slig is in, and till then none is going. The Scrabanian Temple's path 1: stepped over the screen's edge onto the zone's
    // last cell it was at once in the burst below, "chant", and out of the Slig before a Slog came.)
    bool unspent = false;
    for (const s32 k : mZoneKennels)
    {
        const std::size_t i = static_cast<std::size_t>(k);
        unspent = unspent || !(i < world.mSlogSpawnersSpent.size() && world.mSlogSpawnersSpent[i]);
    }
    if (!nav.Input().mIsAe && unspent && mZoneCell == 0)
    {
        bool stoodLeft = false;
        if (Domain::AoKennelFixedFacing(world, mZoneKennels, me->mX, &stoodLeft) && me->mFacingLeft != stoodLeft)
        {
            return TaskStep::Do(TurnPress(*me, stoodLeft));
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

// AO: the Slog set on the other Slig, called back and not here yet: waited for, to be shot as it comes.
std::optional<TaskStep> ClearSligTask::WaitForTheSlogCalledBackToComeToBeShot(Clearing& clearing)
{
    // (AO: the Slog set on the other Slig, called back and not here yet: waited for, to be shot as it comes, not left
    // loose after him. Zulag 2's path 10: burst at once, the Slog came after him from 3337 and drove him up onto the
    // ledge over and over.)
    if (mSetSlog != 0 && mSetPhase == SetPhase::eCalledBack && mLever == 0 && mShootSlig == 0 && mSetFrames < 900)
    {
        mSetFrames += 2;
        if (mSetFrames % 300 == 0)
        {
            return TaskStep::Do(Prim::Wait(12, Btn::eSpeak2));
        }
        return TaskStep::Do(Prim::Wait(2));
    }
    return std::nullopt;
}

// AO: a Slog awake off along its level, out of its shot, is called with "Here boy" to come to the Slig and be shot.
std::optional<TaskStep> ClearSligTask::CallASlogThatIsAwakeFarOffAlongTheLevel(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const SligAt*& me = clearing.mMe;

    // (AO: one awake off along its level, out of its shot: "Here boy" from where it stands, and it comes to the Slig
    // (AO Slog::Brain_1_Idle: it listens to whoever says it), to be shot as it comes. The Paramonian Temple's path 1:
    // the Slog of 2526 ran after him onto the screen before, and left loose there it met him at the foot of the well
    // at 1389 over and over.)
    if (!nav.Input().mIsAe && mSetSlog == 0 && mFarCalls < 600)
    {
        // (and only one it could walk to along its floors: not one in a pen or on a floor of its own)
        bool far = false;
        const s32 meAt = nav.NodeAt(me->mX, me->mY, me->mHalf, 30);
        for (const SlogAt& slog : world.mSlogs)
        {
            // (the nearest cell of its level: one off a screen's edge stands in the gap between the cells of two
            // screens, as the one at 640 between 615 and 1264)
            s32 slogAt = -1;
            for (std::size_t c = 0; c < nav.Nodes().size(); c++)
            {
                const NavNode& n = nav.Nodes()[c];
                if (n.mHalf == me->mHalf && std::abs(n.mY - slog.mY) <= 30 && std::abs(n.mX - slog.mX) <= 100 &&
                    (slogAt < 0 || std::abs(n.mX - slog.mX) < std::abs(nav.Nodes()[slogAt].mX - slog.mX)))
                {
                    slogAt = static_cast<s32>(c);
                }
            }
            std::vector<s32> way;
            far = far || (!slog.mAsleep && meAt >= 0 && slogAt >= 0 && std::abs(slog.mY - me->mY) * (me->mHalf ? 2 : 1) <= 45 &&
                          nav.FindPath(meAt, slogAt, Domain::SligWays(nav, world, false), way));
        }
        if (far)
        {
            if (mFarCalls == 0)
            {
                bot.Log("a Slog awake off along the Slig's level: \"Here boy\", to be shot as it comes");
            }
            mFarCalls += 2;
            if (mFarCalls % 120 == 2)
            {
                return TaskStep::Do(Prim::Wait(3, Btn::eSpeak2));
            }
            return TaskStep::Do(Prim::Wait(2));
        }
    }
    return std::nullopt;
}

// The Slogs on the Slig's level near it, while it is up there with them, are shot first: AO, kennels let them out in
// dozens, and the Slig holds facing them.
std::optional<TaskStep> ClearSligTask::ShootTheSlogsOnTheSligsLevelFirst(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const NavGraph& nav = bot.Nav();

    // (and before the lever or the Slig it is to shoot too, at either scale: the Scrabanian Temple's path 3, the lever of
    // 4009 lets the Slogs out of the kennel at the half-scale Slig, "Pull the lever to light the torch then start firing
    // like crazy to take out the rampaging hordes of Slogs coming at you")
    // (the Slogs on its level near it first, while it is up there with them: Zulag 12's woke on the ledge at
    // 862,880, by the platforms at 859 the two that kept the well out were on, and down by the lock it was
    // under them)
    // (AO: a kennel lets out up to 33, the Rupture Farms return's path 18: longer at it; and up to 99 and then 24 more,
    // the Rupture Farms return's path 11's two kennel levers: longer still)
    if (mAmbush && !mMine && !mLockTried && mSlogShots < (nav.Input().mIsAe ? 1500 : 30000) && !(mSetSlog != 0 && mSetPhase < SetPhase::eCalledBack))
    {
        if (const std::optional<TaskStep> outcome = FindTheNearestSlogOnTheSligsLevel(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = NoteWhereTheNearestSlogWas(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = StandFacingTheWayTheKennelsFace(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = ShootTheSlogThatComes(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = HoldFacingAKennelThatStillLetsSlogsOut(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = HoldInTheKennelsZoneWhileOneIsNotSpent(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = WaitForTheSlogCalledBackToComeToBeShot(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = CallASlogThatIsAwakeFarOffAlongTheLevel(clearing))
        {
            return *outcome;
        }
    }
    return std::nullopt;
}

} // namespace BotAe
