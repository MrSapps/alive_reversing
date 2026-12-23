#include <cmath>
#include "../../TaskBase.hpp"
#include "../../../Moves/GoTo.hpp"
#include "../Kill.hpp"
#include "../Recruit.hpp"
#include "../Rescue.hpp"
#include "../../Scrabs/ScrabWary.hpp"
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

#include "Leading.hpp"

namespace Bot {

// The cell on the portal's floor he is to be at: none, and the rescue fails.
std::optional<TaskStep> RescueTask::FindTheCellByThePortal(Rescuing& r, Leading& leading)
{
    Bot& bot = r.mBot;
    const Entity*& portal = r.mPortal;

    leading.mNode = Domain::UseNode(bot.Nav(), *portal, nullptr);
    const s32& node = leading.mNode;
    if (node < 0)
    {
        return TaskStep::Failed("can't stand by the portal");
    }
    return std::nullopt;
}

// From now on it is let to catch up.
std::optional<TaskStep> RescueTask::NoteThatItIsLedNow(Rescuing& r, Leading& leading)
{
    mPhase = RescuePhase::eLetItCatchUp;
    mWaits = 0;
    return std::nullopt;
}

// AE: one on the portal's floor, in reach of the portal, with a teleporter's plate between: chanted for from where he
// is.
std::optional<TaskStep> RescueTask::ChantFromWhereHeIsOverATeleportersPlate(Rescuing& r, Leading& leading)
{

    // (AE, saving them: one already on the portal's floor and in the reach it runs to an open portal from
    // (Mudokon::FindBirdPortal: under 368 off, within 10 of its floor, no wall on the way), with a teleporter's
    // plate between it and the portal, is chanted for from where he is on the portal's screen: led on, his way is
    // over the plate, which sends him off. Bonewerkz' Secret 22: led off the top floor's end down to the plate of
    // 862,460, 225 from the portal of 1087; to and fro by the plate and the teleporter of 808,328 for 6,000 frames.)
    
    return std::nullopt;
}

// A blind one is chanted for from anywhere on the portal's screen that isn't close enough to scare its birds.
std::optional<TaskStep> RescueTask::ChantForABlindOneFromItsScreen(Rescuing& r, Leading& leading)
{
    Bot& bot = r.mBot;
    const Entity*& mud = r.mMud;
    const Entity*& portal = r.mPortal;

    if (mud->mBlind)
    {
        // It is where it has to be: chanted for from anywhere on the portal's screen that isn't close
        // enough to scare its birds
        const NavGraph* g = &bot.Nav();
        const s32 cam = g->CameraOf(portal->CentreX(), portal->mY2 - 5);
        const s32 px = portal->CentreX();
        const s32 py = portal->mY2;
        mGo = std::make_unique<GoToTask>("to chant from", [g, cam, px, py](s32 n)
                                         {
                                             const NavNode& at = g->Nodes()[n];
                                             return g->CameraOf(at.mX, at.mY - 5) == cam && !at.mHazard && at.mTrapDoor < 0 && (std::abs(at.mX - px) > 110 || std::abs(at.mY - py) > 40);
                                         });
        return Next(bot, "");
    }
    return std::nullopt;
}

// AE, the Brewery: its way to the portal shut by a switch whose lever is on that way before the shut place: led to
// the lever, and it flipped there with them in.
std::optional<TaskStep> RescueTask::LeadItToTheLeverOfASwitchThatShutsTheWayToTheirPortal(Rescuing& r, Leading& leading)
{

    // (AE, saving them, the Brewery: its way to the portal shut by a switch whose lever is on that way before the shut
    // place: led to the lever, and it flipped there with them in, see Domain's rescue. Zulag 5: the Slog pen's gates of
    // switch 140 open by turns, at 1062 and 762, lever #4002 at 912 between them.)
    
    return std::nullopt;
}

// AE: one on a floor over the portal's with trap doors along it that a zone opens by turns: led over them and chanted
// for from there.
std::optional<TaskStep> RescueTask::LeadItOverTheTrapDoorsToAChantFromPastThem(Rescuing& r, Leading& leading)
{

    // (AE, saving them: one on a floor over the portal's with trap doors along it that a zone opens by turns: led
    // over them, to a cell past two of them, so that it stands on one behind him and goes down when it opens, and
    // chanted for from there. Necrum's path 5, secret 12: "get them to Follow me onto the trapdoor ... chant to free
    // the pair".)
    
    return std::nullopt;
}

// Either side of the portal will do: the one that doesn't mean walking through it.
std::optional<TaskStep> RescueTask::FindTheCellsOnEitherSideOfThePortal(Rescuing& r, Leading& leading)
{
    Bot& bot = r.mBot;
    const Entity*& portal = r.mPortal;
    const s32& cell = r.mCell;
    const s32& node = leading.mNode;

    // Either side of it will do: the one that doesn't mean walking through it (see Bot::EdgeCostFn)
    const s32 side = 3;
    const s32 px = bot.Nav().Nodes()[node].mX < portal->CentreX() ? bot.Nav().Nodes()[node].mX + 2 * side * cell : bot.Nav().Nodes()[node].mX - 2 * side * cell;
    leading.mOther = bot.Nav().NodeAt(px, bot.Nav().Nodes()[node].mY, portal->mHalf, 10);
    return std::nullopt;
}

// AE: not to a side under a drill's stroke: up to three cells on toward the portal instead, the first where neither
// he nor the one behind him is under one.
std::optional<TaskStep> RescueTask::LeadItToACellNotUnderADrill(Rescuing& r, Leading& leading)
{

    // (AE, saving them: not to a side under a drill's stroke: he would stand there, and the one behind him a cell
    // back, as it comes down. Up to three cells on toward the portal instead, the first where neither he nor the
    // one behind him is under one. Bonewerkz' Secret 24, portal 1012,980: led at a run to 937, under the drill of
    // 926..949, both drilled three times; its other side, 1087, is past the wall of 1025.)
    
    return std::nullopt;
}

// AE, the Brewery: the five into the Shrykull's portal at one chant, all of them following before any is led off.
std::optional<TaskStep> RescueTask::LeadTheFiveOfAShrykullGroupAtOnce(Rescuing& r, Leading& leading)
{

    // (AE, saving them, the Brewery's path 20, Zulag 13: the five into the Shrykull's portal at one chant, all of them following
    // before any is led off. Its mud_count_for_shrykull is 5, counted for one opening of it only (BirdPortal: a new one reads
    // the TLV again): led up the lift with four following and #1017 left sad by the others' slaps at 2537,1260, the four went
    // in, #1017 alone after, and no Shrykull, so no way through the mines of 775..1074,440 to Secret 27's door, c48)
    // (On again for Secret 27, whose way in needs the Shrykull. Off in full runs c54/c55 it cost Zulag 13 its five, stuck in
    // path 20, c55: to be watched in the full run.)
    
    return std::nullopt;
}

// A saw over its way to the portal that never rests as its switch is: turned the way that rests first.
std::optional<TaskStep> RescueTask::TurnASawThatNeverRestsFirst(Rescuing& r, Leading& leading)
{
    Bot& bot = r.mBot;
    const World& world = *r.mWorld;
    const Entity*& mud = r.mMud;
    s32& leadNode = leading.mLeadNode;

    // (a saw over its way to the portal that never rests as its switch is: turned the way that rests first, as on the
    // way to a floor's end. RuptureFarms' path 15, Secret Area B: the lever that slowed saw 11002 above speeds up the one
    // of 5574..5598 on the floor of 1275, between where they land and the portal; "flip the lever again".)
    if (const SweepAt* gapless = mud->mFollowing && mSawFlips < 2 && bot.SavesMudokons() ?
                                     GaplessSaw(world.mSweeps, mud->mLiveX, bot.Nav().Nodes()[leadNode].mX, mud->mLiveY, mud->mHalf) : nullptr;
        gapless && SawFlipLever(bot, *gapless))
    {
        return Next(bot, "");
    }
    return std::nullopt;
}

// AE: not while a flying Slig is about over the stretch it is led along: it shoots the Mudokons.
std::optional<TaskStep> RescueTask::WaitWhileAFlyingSligIsAbout(Rescuing& r, Leading& leading)
{
    Bot& bot = r.mBot;
    const Entity*& mud = r.mMud;
    const AbeState& abe = *r.mAbe;
    s32& leadNode = leading.mLeadNode;

    // (AE, saving them: not while a flying Slig is about over the stretch it is led along: it shoots the Mudokons, which are in its
    // sight all the way. The Barracks' path 14, #4005 and #4009 led 1587 -> 1287 under the loose one of 1390,1463, shot 11 times
    // and given up as "it killed Abe 3 times".)
    if (mud->mLive && WaitForFliers(bot, std::min(mud->mLiveX, abe.mX), bot.Nav().Nodes()[leadNode].mX, mud->mLiveY, "the Mudokon led"))
    {
        return TaskStep::Do(Prim::Wait(10));
    }
    return std::nullopt;
}

// Leads it to the portal's cell.
std::optional<TaskStep> RescueTask::LeadItToTheCell(Rescuing& r, Leading& leading)
{
    Bot& bot = r.mBot;
    s32& other = leading.mOther;
    s32& leadNode = leading.mLeadNode;

    bot.Log("leading Mudokon#" + std::to_string(mMud) + " to its portal at " + std::to_string(bot.Nav().Nodes()[leadNode].mX) + "," + std::to_string(bot.Nav().Nodes()[leadNode].mY) + (other >= 0 ? " or " + std::to_string(bot.Nav().Nodes()[other].mX) : std::string()));
    mGo = std::make_unique<GoToTask>("lead to portal", [leadNode, other](s32 n)
                                     { return n == leadNode || n == other; });
    mGo->SetLeading(true);
    return Next(bot, "");
    return std::nullopt;
    return std::nullopt;
}

} // namespace Bot
