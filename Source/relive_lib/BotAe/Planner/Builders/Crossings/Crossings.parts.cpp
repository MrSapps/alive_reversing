#include "../../../Domain.hpp"
#include "../../../Actions/TaskBase.hpp"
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
#include "../../DomainHelpers.hpp"

#include "Ways.hpp"

namespace BotAe {

// A lever an angry Mudokon stands by turns over by itself: its switch is cycled by that Mudokon (mCycledBy).
void Domain::Builder::NoteTheLeversAnAngryWorkerKeepsTurningOver(Ways& ways)
{
    const World& world = mWorld;

    // From region to region
    // (one way for each pair of regions and each thing that shuts it: the first there is, but one that does not
    // come onto a floor a Slig walks before one that does. The Barracks' path 7: of the ways up from 862,200 the
    // first in the list was a running jump onto the ledge the Slig walks, and the hoist beside it onto the
    // other ledge was never looked at.)
    // Electric walls that are off, across a floor a Slig of the map walks: on, they get it as it walks its beat
    // (ElectricWall.cpp: what is within four pixels of the beam). Nothing is crossed onto that floor until they
    // have: the path has put the way to be rid of those Sligs there. (Bonewerkz' first annex: "say Work and pull
    // your own lever at the same time. When both Sligs are vaporized ...".)
    // The floors (their lines) a Slog that is after him is on with no bone to keep it there: not come down onto.
    // And where a thing falls over and over on to such a floor, a bone thrown under it puts the Slog there for
    // as long as it eats. (Bonewerkz' first annex: "Hit the bone sack, pick up the bone and throw it so that the
    // Slog gets crushed by the falling boxes".)
    for (const Entity& lever : world.mEntities)
    {
        if (lever.mKind != EntityKind::eLever || lever.mSwitch <= 1)
        {
            continue;
        }
        for (const Entity& mud : world.mEntities)
        {
            if (AngryWorker(mud) && std::abs((mud.mLive ? mud.mLiveX : mud.CentreX()) - lever.CentreX()) < 60 && std::abs((mud.mLive ? mud.mLiveY : mud.mY2) - lever.mY2) < 40)
            {
                mCycledBy[lever.mSwitch] = mud.mId;
            }
        }
    }
}

// The floors a Slog that is after him is on with no bone to keep it there: not come down onto. AO: one awake by the
// map whose screen is not loaded yet counts as well.
void Domain::Builder::NoteTheFloorsASlogThatIsAfterHimIsLooseOn(Ways& ways)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    Domain& d = mD;
    std::set<s32>& looseLines = mLooseLines;

    for (const SlogAt& slog : world.mSlogs)
    {
        // (in AO one awake that isn't after him yet is as good as: it is angered by him coming within 100 of it, and then
        // it is (AO Slog::Brain_1_Idle). Not on a floor with a way out between it and where he comes onto it, which he
        // takes before he is by it: Scrabania's path 9, the bird portal at 4561 with the Slog at 4650. On the floor of
        // the two at 2438 and 2544 there is none: "head right and jump in the well before the Slogs can react".)
        const bool idleAo = !nav.Input().mIsAe && !slog.mChasing && !slog.mAsleep;
        const s32 at = (slog.mChasing || idleAo) && !slog.mAsleep && !world.SlogFed(slog) ? nav.NodeAt(slog.mX, slog.mY, false, 30) : -1;
        // (not on a floor with a stretch of Slogs' own: that is shut and opened by its bones. FeeCo's path 9, where
        // the last bone is thrown down and run from.)
        bool penned = false;
        for (const Entity& pen : world.mEntities)
        {
            penned = penned || (pen.mKind == EntityKind::eSlog && !pen.mGone && pen.mInputs[3] > pen.mInputs[2] && std::abs(pen.mInputs[4] - slog.mY) <= 30);
        }
        if (at >= 0 && !penned)
        {
            looseLines.insert(nav.Nodes()[at].mLine);
            mLooseAt.insert({nav.Nodes()[at].mLine, {slog.mX, nav.Nodes()[at].mHalf}});
            if (idleAo)
            {
                mIdleAoSlogs.insert({slog.mX, slog.mY});
            }
        }
    }
    // (and in AO one awake by the map whose screen isn't loaded yet: it is there when he comes onto it, and he is near it
    // by then. Scrabania's path 9: the two at 2438 and 2544, seen only as he came onto their screen at 2313.)
    for (const Entity& en : world.mEntities)
    {
        if (nav.Input().mIsAe || en.mKind != EntityKind::eSlog || en.mGone || en.mLive)
        {
            continue;
        }
        const s32 at = nav.NodeAt(en.CentreX(), en.mY2, en.mHalf, 30);
        if (at >= 0)
        {
            looseLines.insert(nav.Nodes()[at].mLine);
            mLooseAt.insert({nav.Nodes()[at].mLine, {en.CentreX(), nav.Nodes()[at].mHalf}});
            mIdleAoSlogs.insert({en.CentreX(), en.mY2});
        }
    }
    d.mStart.Set(Key::kSlogLoose, looseLines.empty() ? 0 : 1);
}

// AO, saving them: a crossing that lands him by the doves of a Mudokons' bird portal from out of their reach is dear
// (LandsByDoves).
void Domain::Builder::PriceTheCrossingsThatLandByTheDovesOfABirdPortalInAo(Ways& ways)
{
    const NavGraph& nav = mNav;
    const World& world = mWorld;
    const std::vector<NavEdge>& edges = mEdges;
    Domain& d = mD;
    const std::size_t& crossFrom = ways.mCrossFrom;

    // (AO, saving them: a crossing that lands him by the doves of a Mudokons' bird portal from out of their reach, dear:
    // LandsByDoves)
    for (std::size_t k = crossFrom; mSaves && !nav.Input().mIsAe && k < d.mActions.size(); k++)
    {
        const s32 tag = d.mActions[k].mTag;
        if (tag >= 0 && tag < static_cast<s32>(d.mSteps.size()) && d.mSteps[static_cast<std::size_t>(tag)].mKind == StepKind::eCross)
        {
            const s32 edge = d.mSteps[static_cast<std::size_t>(tag)].mEdge;
            if (edge >= 0 && edge < static_cast<s32>(edges.size()) && LandsByDoves(nav, world, edges[static_cast<std::size_t>(edge)]))
            {
                d.mActions[k].mCost += kLandsByDovesCost;
            }
        }
    }
}

} // namespace BotAe
