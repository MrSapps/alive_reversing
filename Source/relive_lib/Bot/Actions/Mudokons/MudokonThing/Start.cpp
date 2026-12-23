#include "../../../Domain.hpp"
#include "../../TaskBase.hpp"
#include "../Recruit.hpp"
#include "../../../BeatWay.hpp"
#include "../../../FollowBelow.hpp"
#include "../../../FartFlight.hpp"
#include "../../../ZCrossing.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../../GameType.hpp"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <tuple>
#include "../../../Planner/DomainHelpers.hpp"

namespace Bot {

// Where it is now, once it has been led off from where the map put it; AO, saving them: one in the air, falling, is
// where it lands.
void Domain::Builder::FindWhereItIsNow(Rescuing& rescuing)
{
    const Entity& entity = rescuing.mEntity;
    const NavGraph& nav = mNav;

    // (where it is now, once it has been led off from where the map put it)
    rescuing.mHome = UseNode(nav, entity, nullptr);
    rescuing.mLed = entity.mLive && (std::abs(entity.mLiveX - entity.CentreX()) > 40 || std::abs(entity.mLiveY - entity.mY2) > 20) ? nav.NodeAt(entity.mLiveX, entity.mLiveY, entity.mHalf, 20) : -1;
    s32& led = rescuing.mLed;
    // (AO, saving them: one in the air, falling, as where it lands: the floor under it. The Rupture Farms return's path 12,
    // #1003 dropped through the trap door of 123 had no rescue as the plan was made again, and he left the path)
    if (led < 0 && mSaves && !nav.Input().mIsAe && entity.mLive && std::abs(entity.mLiveY - entity.mY2) > 20)
    {
        s32 floorY = 0;
        s32 fall = 0;
        if (nav.FloorBelow(entity.mLiveX, entity.mLiveY, entity.mHalf, &floorY, &fall) >= 0 && AoMudLivesDrop(std::max(floorY - entity.mLiveY, fall), entity.mHalf))
        {
            led = nav.NodeAt(entity.mLiveX, floorY, entity.mHalf, 20);
        }
    }
}

// One that works a lever in anger: sorry stops it; one whose lever is off is calm already.
void Domain::Builder::OfferToSaySorryToAnAngryWorker(Rescuing& rescuing)
{
    const Entity& entity = rescuing.mEntity;
    const std::string& name = rescuing.mName;
    Domain& d = mD;
    const s32& node = rescuing.mNode;

    // One that works a lever in anger: sorry stops it (and what its lever runs: see Work together)
    if (AngryWorker(entity))
    {
        DomainStep sorry;
        sorry.mKind = StepKind::eSorry;
        sorry.mEntity = entity.mId;
        add("Say sorry to " + name, {regionFact(node), {Key::Calm(entity.mId), 0}}, {{Key::Calm(entity.mId), 1}}, 300, sorry);
    }
    else if (entity.mInputs[3] == 1)
    {
        d.mStart.Set(Key::Calm(entity.mId), 1);
    }
}

// Slaps do it, wherever Abe can stand next to it (a sick one does not feel them).
void Domain::Builder::OfferToKillIt(Rescuing& rescuing)
{
    const Entity& entity = rescuing.mEntity;
    const std::string& name = rescuing.mName;
    bool& kills = mKills;
    const s32& node = rescuing.mNode;

    if (kills && entity.mMood != MudMood::eSick)
    {
        // Slaps do it, wherever Abe can stand next to it (a sick one doesn't feel them)
        DomainStep kill;
        kill.mKind = StepKind::eKill;
        kill.mEntity = entity.mId;
        add("Kill " + name, {regionFact(node), {Key::Mud(entity.mId), 0}}, {{Key::Mud(entity.mId), 2}}, 500, kill);
    }
}

// The nearest portal it can walk to with Abe: it walks, drops off ends and rides lifts, and climbs nothing.
void Domain::Builder::StartFromTheCellItWalksFrom(Rescuing& rescuing)
{
    const NavGraph& nav = mNav;
    const s32& node = rescuing.mNode;

    // The nearest portal it can walk to with Abe: it walks, drops off ends and rides lifts, and climbs nothing
    rescuing.mWalks = std::vector<bool>(nav.Nodes().size(), false);
    std::vector<bool>& walks = rescuing.mWalks;
    walks[node] = true;
    rescuing.mAoSaves = mSaves && !nav.Input().mIsAe;
}

// A hoist down onto another screen: the rescue calls it off from his screen first.
bool Domain::Builder::IsAHoistDownOntoAnotherScreenItIsCalledOff(Rescuing& rescuing, const NavEdge& e)
{
// (a hoist down onto another screen: the rescue calls it off from his screen first, RescueTask and AoScreenDropEdge)
    const NavGraph& nav = mNav;
    const bool& aoSaves = rescuing.mAoSaves;

    const NavNode& a = nav.Nodes()[static_cast<std::size_t>(e.mFrom)];
    const NavNode& b = nav.Nodes()[static_cast<std::size_t>(e.mTo)];
    return aoSaves && e.mKind == EdgeKind::eHoistDown && AoFollowerStepsOff(nav, e) && nav.CameraOf(a.mX, a.mY - 5) != nav.CameraOf(b.mX, b.mY - 5);
}

// Every cell it can walk to from where it is: walks, falls, lifts, and hoists down called off.
void Domain::Builder::MarkEveryCellItCanWalkTo(Rescuing& rescuing)
{
    const NavGraph& nav = mNav;
    std::vector<bool>& walks = rescuing.mWalks;

    for (bool more = true; more;)
    {
        more = false;
        for (const NavEdge& edge : nav.Edges())
        {
            // (a hop along one floor is over something lying on it, which can be dealt with: not a gap)
            const bool sameFloor = nav.Nodes()[edge.mFrom].mLine == nav.Nodes()[edge.mTo].mLine;
            // (AO, saving them: and down off the end of its floor where he hoists down, called off it ("Follow me" at the end, AO
            // Mudokon's Brain_10): AoFollowerStepsOff. RuptureFarms' path 15, Secret Area A: no rescue for #15005/#15016.)
            const bool stepsOff = IsAHoistDownOntoAnotherScreenItIsCalledOff(rescuing, edge);
            const bool can = edge.mKind == EdgeKind::eWalk || edge.mKind == EdgeKind::eFall || edge.mKind == EdgeKind::eLift || edge.mKind == EdgeKind::eRoll || ((edge.mKind == EdgeKind::eHop || edge.mKind == EdgeKind::eRunJump) && sameFloor) || stepsOff;
            if (can && walks[edge.mFrom] && !walks[edge.mTo])
            {
                walks[edge.mTo] = true;
                more = true;
            }
        }
    }
}

} // namespace Bot
