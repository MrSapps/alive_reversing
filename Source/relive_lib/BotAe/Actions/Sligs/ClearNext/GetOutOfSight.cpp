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

// No Slig watches the thing: the task it wraps goes on.
std::optional<TaskStep> ClearSligTask::GoOnWithTheTaskWhenNoSligWatches(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const std::string& lastFailed = clearing.mLastFailed;
    const SligAt*& slig = clearing.mSlig;

    if (!slig)
    {
        return mInner->Next(bot, lastFailed);
    }
    return std::nullopt;
}

// Whether a security orb or a Glukkon is on the screen (the chant would take the Glukkon, or the orb would see it),
// and which other Sligs awake would see a chant.
std::optional<TaskStep> ClearSligTask::LookForWhatStopsAChantFromThere(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const s32& cam = clearing.mCam;
    const SligAt*& slig = clearing.mSlig;

    // No chanting with a security orb on the screen
    clearing.mOrb = false;
    bool& orb = clearing.mOrb;
    for (const Entity& e : world.mEntities)
    {
        orb = orb || (e.mKind == EntityKind::eSecurityOrb && !e.mGone && nav.CameraOf(e.mX1, e.mY1) == cam);
    }
    // (nor with a Glukkon on it: the chant takes the Glukkon before any Slig, Abe::FindObjectToPossess. Zulag 9's
    // third executive office: he chanted at the Slig under 1637,879 for 2400 frames in the Glukkon.)
    for (const GlukkonAt& g : world.mGlukkons)
    {
        orb = orb || (!g.mPossessed && nav.CameraOf(g.mX, g.mY - 5) == cam);
    }
    clearing.mSligY = slig->mY;
    clearing.mHalf = slig->mHalf;
    clearing.mGraph = &nav;
    // (AO, saving them: nor on the level of another Slig awake on that screen, ChantSeenBy: it shoots him as he chants. The
    // Stock Yards' path 1, Secret B: down off the Mudokons' floor to 5722,1276 to chant at the Slig of 1174, shot there by the
    // one of the floor of 1276 across the pit, every try.)
    std::vector<SligAt>& others = clearing.mOthers;
    for (const SligAt& o : !bot.IsAe() && bot.SavesMudokons() ? world.mSligs : NoneOf<SligAt>())
    {
        if (&o != slig)
        {
            others.push_back(o);
        }
    }
    return std::nullopt;
}

// No spot to chant from and no other Slig to take over: a Slig that never leaves its screen fails the task; otherwise
// a sortie to a place beside the thing that the Slig does not see, or, with none, by stealth alone.
std::optional<TaskStep> ClearSligTask::WhenNoSpotIsCloseMakeASortieOrGiveUp(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const std::string& lastFailed = clearing.mLastFailed;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const AbeState& abe = bot.Abe();
    const Entity*& entity = clearing.mEntity;
    const s32& x = clearing.mX;
    const s32& y = clearing.mY;
    const SligAt*& slig = clearing.mSlig;

    // A shadow on its own floor is no good. Measured: IsInInvisibleZone is false for anyone while Abe
    // chants, so a Slig that faces him on his screen and floor shoots, panicking or not. It panics at
    // the chant, runs off the screen and shoots on its way back, about 2 frames before the 90 + 30
    // frames of chanting with it on screen are up.
    // Not taken over, then: out to the thing while the Slig is off the screen, from right by it. Not where
    // its beat is all on that screen: it is never off it. (Zulag 9's first screen, the lever of 174 on the
    // floor a Slig walks between 512 and 576 for good: waited for 6000 frames, then pulled, and shot.)
    const s32 thingCam = nav.CameraOf(x, y - 5);
    // (AE, saving them: one of the other scale, a floor behind, while he is not yet on the thing's floor: on to it,
    // the timing behind its back is for when he is there. Bonewerkz' Secret 22: the half-scale Slig of 442..595,430
    // behind the two of 562 and 687,360, refused from the raid's cell of 756,328: "when the remaining rear Slig goes
    // left, walk to the left Mudokon, say Sorry".)
    if (bot.IsAe() && bot.SavesMudokons() && slig->mHalf != entity->mHalf && (std::abs(abe.mY - y) > 45 || abe.mHalfScale != entity->mHalf))
    {
        return mInner->Next(bot, lastFailed);
    }
    if (mSortie == 0 && slig->mBeatMax > slig->mBeatMin && nav.CameraOf(slig->mBeatMin, slig->mY - 5) == thingCam && nav.CameraOf(slig->mBeatMax, slig->mY - 5) == thingCam)
    {
        return TaskStep::Failed("a Slig that can't be taken over watches " + mInner->Name() + " and never leaves its screen", FailWhy::eOther, FailFlag::kNeverLeavesItsScreen);
    }
    const s32 use = bot.IsAe() && mSortie == 0 ? Domain::UseNode(nav, *entity, nullptr) : -1;
    // (by the map, with the gates as they will be once the thing is used: what else makes a move dear
    // or barred is for when it is made)
    const s32 own = entity->mSwitch;
    mSortieNode = use >= 0 ? Haven(nav, [&nav, &world, own](const NavEdge& e) -> s32
                                   {
                                       s32 gate = 0;
                                       s32 open = 0;
                                       if (nav.Condition(e, &gate, &open) && (gate == own ? world.Switch(gate) == open : world.Switch(gate) != open))
                                       {
                                           return -1;
                                       }
                                       return e.mCost + 1;
                                   }, use)
                           : -1;
    if (mSortieNode >= 0)
    {
        mSortie = 1;
        bot.Log("a Slig at " + std::to_string(slig->mX) + "," + std::to_string(slig->mY) + " watches " + mInner->Name() + " and can't be taken over: from " + std::to_string(nav.Nodes()[mSortieNode].mX) + "," + std::to_string(nav.Nodes()[mSortieNode].mY) + " while it is off the screen");
        return Sortie(bot, lastFailed, x, y, entity->mHalf);
    }
    bot.Log("a Slig at " + std::to_string(slig->mX) + "," + std::to_string(slig->mY) + " watches " + mInner->Name() + ", and there is nowhere near to chant from");
    mGaveUp = true;
    return mInner->Next(bot, lastFailed);
}

// The way out of the Slig's sight: to a spot close by that it cannot see from, or round by another Slig that can be
// taken over, or by a sortie, or the power to go unseen is used where he stands.
std::optional<TaskStep> ClearSligTask::GetOutOfTheSligsSight(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const World& world = bot.GetWorld();
    const NavGraph& nav = bot.Nav();
    const s32& x = clearing.mX;
    const s32& cam = clearing.mCam;
    const SligAt*& slig = clearing.mSlig;
    bool& orb = clearing.mOrb;
    const s32& sligY = clearing.mSligY;
    const bool& half = clearing.mHalf;
    const NavGraph*& graph = clearing.mGraph;
    std::vector<SligAt>& others = clearing.mOthers;

    const auto spot = [graph, cam, sligY, half, others](s32 n)
    {
        const NavNode& node = graph->Nodes()[n];
        return node.mHalf == half && std::abs(node.mY - sligY) > 45 && graph->CameraOf(node.mX, node.mY - 5) == cam && !GoToTask::ChantSeenBy(*graph, others, node);
    };
    // Only a spot close by: a long way round leads past whatever else is about
    // (and not with the power to go unseen in hand: the chant would spend that and take no Slig)
    std::vector<s32> way;
    bool close = !orb && !world.mInvisCharge && !world.mInvisComing && !world.mInvisible && bot.AbeNode() >= 0 && nav.FindPath(bot.AbeNode(), spot, bot.EdgeCostFn(), way);
    for (s32 edge : way)
    {
        close = close && std::abs(nav.Nodes()[nav.Edges()[edge].mTo].mX - x) < 600;
    }
    std::function<bool(s32)> raidSpot;
    // With the power to go unseen in hand, and on the Slig's own level (no place off it to keep it for):
    // unseen from where he stands, and the thing done so. The Barracks' path 9: the ring of its first
    // ghost lock is what the other two are slapped under.
    if ((world.mInvisCharge || world.mInvisComing) && !world.mInvisible && mPerch != 4)
    {
        bot.Log("a Slig at " + std::to_string(slig->mX) + "," + std::to_string(slig->mY) + " watches " + mInner->Name() + ", and the power to go unseen is in hand: unseen from here");
        mPerch = 4;
        mPerchWaits = 0;
        return Next(bot, "");
    }
    if (close)
    {
        mGo = std::make_unique<GoToTask>("out of the Slig's sight", spot);
    }
    else if (FindRaid(bot, raidSpot))
    {
        // Another Slig, one that can be got at, and teleporters from its floor
        mRaid = true;
        mRaidLines.clear();
        mRaidLine = -1;
        mGo = std::make_unique<GoToTask>("to where another Slig can be taken over", raidSpot);
    }
    else
    {
        if (const std::optional<TaskStep> outcome = WhenNoSpotIsCloseMakeASortieOrGiveUp(clearing))
        {
            return *outcome;
        }
    }
    return std::nullopt;
}

// Sets off: the phase is the walk to the spot, and the log says a Slig watches and is taken over first.
std::optional<TaskStep> ClearSligTask::SetOffForTheSpotToChantFrom(Clearing& clearing)
{
    Bot& bot = clearing.mBot;
    const SligAt*& slig = clearing.mSlig;

    mPhase = Phase::eToTheSpot;
    mFrames = 0;
    bot.Log("a Slig at " + std::to_string(slig->mX) + "," + std::to_string(slig->mY) + " watches " + mInner->Name() + ": taking it over first");
    return std::nullopt;
}

// No Slig watches: the task itself goes on. One watches: to a place out of its sight, or round by another Slig, or by
// a sortie, to take it over first.
std::optional<TaskStep> ClearSligTask::TakeASligOverFromWhereItCannotSeeHim(Clearing& clearing)
{
    if (mPhase == Phase::eTheTaskItself)
    {
        if (const std::optional<TaskStep> outcome = GoOnWithTheTaskWhenNoSligWatches(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = LookForWhatStopsAChantFromThere(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = GetOutOfTheSligsSight(clearing))
        {
            return *outcome;
        }
        if (const std::optional<TaskStep> outcome = SetOffForTheSpotToChantFrom(clearing))
        {
            return *outcome;
        }
    }
    return std::nullopt;
}

} // namespace BotAe
