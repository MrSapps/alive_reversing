#include <cmath>
#include "../../../TaskBase.hpp"
#include "../../../../Moves/GoTo.hpp"
#include "../../Recruit.hpp"
#include "../../Rescue.hpp"
#include "../../../Use/Use.hpp"
#include "../../../../BeatWay.hpp"
#include "../../../../ZWindow.hpp"
#include "../../../../Bot.hpp"
#include "../../../../Domain.hpp"
#include "../../../../ThrowArc.hpp"
#include "../../../../FartFlight.hpp"
#include "../../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../../TaskHelpers.hpp"

namespace BotAe {

// The hello, again, until it listens (at most six times).
std::optional<bool> RescueTask::SayHelloUntilItListens(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    const Entity& mud = leadingBlind.mMud;
    const Entity& portal = leadingBlind.mPortal;
    const std::string& lastFailed = leadingBlind.mLastFailed;
    TaskStep& step = leadingBlind.mStep;
    const SweepAt*& sweep = leadingBlind.mSweep;
    const bool& listening = leadingBlind.mListening;

    // (listening first, from here, untimed: then the follow me alone is timed. Timed with the hello in it, the
    // stretch had to be clear for 110 frames, longer than the drill of 550 stays up: "no time found", s22/brew/z7b3)
    if (sweep && !listening && mBlindDrillHellos < 6)
    {
        mBlindDrillHellos++;
        mRecruit = std::make_unique<RecruitTask>(mMud);
        mRecruit->SetSide(mBlindDir);
        mRecruit->SetRemote(true);
        mRecruit->SetHelloOnly(true);
        mBlindHelloing = true;
        mBlindPhase = eBlindBeingTold;
        mBlindAhead = false;
        return LeadBlind(bot, mud, portal, lastFailed, step);
    }
    return std::nullopt;
}

// The follow me said at the moment its walk past the drill is clear of every rise and fall of it; with the drill
// staying up over its way, a wait.
std::optional<bool> RescueTask::SayFollowMeAsTheDrillRises(LeadingBlind& leadingBlind)
{
    Bot& bot = leadingBlind.mBot;
    TaskStep& step = leadingBlind.mStep;
    const Entity& mud = leadingBlind.mMud;
    const NavGraph& nav = bot.Nav();
    const World& world = bot.GetWorld();
    const s32& mudX = leadingBlind.mMudX;
    const SweepAt*& sweep = leadingBlind.mSweep;
    const bool& listening = leadingBlind.mListening;

    if (sweep)
    {
        const s32 mudY = mud.mLive ? mud.mLiveY : mud.mY2;
        const s32 stopX = nav.Nodes()[mBlindStop].mX;
        const s32 dir = stopX > mudX ? 1 : -1;
        const s32 dist = std::abs(stopX - mudX);
        // (and down to where it stops, off a ledge on the way: as it falls and lands it is as low as that. Zulag 7's
        // #11000 off 837,660 to 862,720 under Drill#11002: timed for the ledge's height only, the drill low over the
        // floor of 720 was taken as clear, and it came down on it at 855,665, p6/runs/r6)
        const s32 lowY = nav.Input().mZulag7 ? std::max(mudY, nav.Nodes()[mBlindStop].mY) : mudY;
        // (where it may be t frames after the follow me: off 8 to 30 frames after it, at 2 to 3 a frame)
        const s32 first = 8;
        const s32 last = listening ? 30 + dist / 2 + 4 : 70 + dist * 10 / 20 + 12;
        bool safe = true;
        // (AE, saving them, the Brewery's Zulag 7, along a floor: timed as it walks, BlindWalkClearOfSweep. #11000
        // from 887,720 under Drill#11003 to the lift's stop of 962: the drill clear of its head for some 46 frames
        // a stroke, the whole stretch with 14 to spare from 8 to 54 frames on wanted 47: "no time found", p6/r10.)
        const bool walked = bot.IsAe() && bot.SavesMudokons() && world.mBrewery && bot.Abe().mLevel == static_cast<s32>(EReliveLevelIds::eBrewery) && nav.Input().mPath == 6 && listening && std::abs(lowY - mudY) <= 5;
        if (walked)
        {
            safe = BlindWalkClearOfSweep(*sweep, mudX, mudY, stopX);
        }
        for (s32 t = first; t <= last && safe && !walked; t++)
        {
            s32 lo = std::min(mudX, stopX) - 14;
            s32 hi = std::max(mudX, stopX) + 14;
            if (listening)
            {
                const s32 slow = std::min(dist, std::max(0, (t - 30) * 2));
                const s32 fast = std::min(dist, std::max(0, (t - 8) * 3));
                lo = std::min(mudX + dir * slow, mudX + dir * fast) - 14;
                hi = std::max(mudX + dir * slow, mudX + dir * fast) + 14;
            }
            s32 x1 = 0;
            s32 y1 = 0;
            s32 x2 = 0;
            s32 y2 = 0;
            if (sweep->At(t, x1, y1, x2, y2) && x2 >= lo && x1 <= hi && y2 >= mudY - 60 && y1 <= lowY + 5)
            {
                safe = false;
            }
        }
        if (!safe && ++mBlindDrillWaits < 3000)
        {
            step = TaskStep::Do(Prim::Wait(1));
            return false;
        }
        if (!safe)
        {
            mBlindDrill = 0;
            step = TaskStep::Failed("no time found for the blind Mudokon to walk under Drill#" + std::to_string(sweep->mId));
            return false;
        }
        bot.Log("Drill#" + std::to_string(mBlindDrill) + " stays up over the blind Mudokon's way: follow me (" + std::to_string(mBlindDrillWaits) + " frames waited" + (listening ? ", it listens" : "") + ")");
    }
    return std::nullopt;
}

// The Brewery: a drill that runs on its way: hello until it listens, then the follow me timed so that it passes the
// drill as it rises.
std::optional<bool> RescueTask::WaitForTheDrillBeforeTheFollowMe(LeadingBlind& leadingBlind)
{
    const Entity& mud = leadingBlind.mMud;
    Bot& bot = leadingBlind.mBot;
    const World& world = bot.GetWorld();

    // (the Brewery: under a drill that runs for good, the follow me only once the drill stays up over the whole stretch
    // for as long as the walk may take: from the earliest it may set off to the latest it may be through, as it is
    // listening already or not)
    if (mBlindDrill && world.mBrewery && mBlindStop >= 0)
    {
        leadingBlind.mSweep = world.SweepOf(mBlindDrill);
        leadingBlind.mListening = mud.mState / 100 == 4;
        if (const std::optional<bool> outcome = SayHelloUntilItListens(leadingBlind))
        {
            return *outcome;
        }
        if (const std::optional<bool> outcome = SayFollowMeAsTheDrillRises(leadingBlind))
        {
            return *outcome;
        }
        mBlindDrill = 0;
    }
    return std::nullopt;
}

} // namespace BotAe
