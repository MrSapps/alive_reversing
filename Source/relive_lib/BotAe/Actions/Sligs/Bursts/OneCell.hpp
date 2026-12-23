#pragma once

#include "../../../Planner/DomainHelpers.hpp"
#include "../../../Domain.hpp"
#include "../../TaskBase.hpp"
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
#include "GuessCost.hpp"
#include "OneSlig.hpp"

namespace BotAe {

// What a part of OfferTheTakeOversFromTheCellsHeCanChantAtItFrom says: nothing (the next part looks), or the end of this edge, or of all of them
enum class OneCellVerdict
{
    eSkipThisCell,   // what is left of this edge is not looked at (a `continue`)
    eStopTheCells,   // no edge after this one is looked at (a `break`)
};

// One cell being looked at: what the parts of OfferTheTakeOversFromTheCellsHeCanChantAtItFrom find out about it, in turn.
struct Domain::Builder::OneCell final
{
    OneSlig* mOne;   // the Slig it is a cell for
    s32 mPass;   // which scale: 0 its own, 1 the other
    bool mDirty;   // the second go: with the Sligs level with the cell dead first
    std::set<s32>* mRegions;   // the regions a cell was taken in
    std::set<s32>* mHiddenRegions;   // the regions a cell was taken in on the Slig's own floor, hidden
    bool* mAny;   // a cell was taken
    const std::vector<std::size_t>* mCellOrder;   // the cells in the order they are looked at
    u32 mPairAll;   // the other Slig of the pair, before a cell leaves it out
    std::size_t mK;   // the place in that order

    std::size_t mN{};   // the cell (made by TakeTheCellAndLoseTheMateAHungRimWaitsFor)
    const NavNode* mNode{};   // the cell's node (made by TakeTheCellAndLoseTheMateAHungRimWaitsFor)
    bool mAtEdge{};   // it is at a screen's edge or in its void (made by NoteWhereTheCellIsOnItsScreenAndWhatIsBesideIt)
    s32 mNodeCam{};   // the screen the cell is on (made by NoteWhereTheCellIsOnItsScreenAndWhatIsBesideIt)
    bool mBeatCam{};   // it is on a screen of the Slig's beat (made by NoteWhereTheCellIsOnItsScreenAndWhatIsBesideIt)
    bool mNodeOrb{};   // the cell's screen has an orb or claw (made by NoteWhereTheCellIsOnItsScreenAndWhatIsBesideIt)
    bool mByWall{};   // an electric wall is by it (made by NoteWhereTheCellIsOnItsScreenAndWhatIsBesideIt)
    bool mOffPair{};   // it is off the floor of the FeeCo pair (made by KeepOffTheFloorOfTheMateOfAFeecoPair)
    s32 mPairTop{};   // the top Slig of the FeeCo pair on two floors (made by KeepOffTheFloorOfTheMateOfAFeecoPair)
    bool mInMateSight{};   // a mate would see him there (made by KeepOutOfSightOfTheMatesThatWouldShoot)
    bool mOwnFloorHidden{};   // it is hidden on the Slig's own floor (made by NoteTheCellOnTheSligsOwnFloorHiddenAndTheWayToItOverTheFloor)
    bool mOverItsFloor{};   // he gets there only over the Slig's floor (made by NoteTheCellOnTheSligsOwnFloorHiddenAndTheWayToItOverTheFloor)
    std::vector<u32> mLevelSligs{};   // the Sligs awake level with the cell (made by NoteTheOtherSligsLevelWithTheCellAndWaitAtAHungRimForThem)
    s32 mHopFrom{};   // the region a hop to the cell's rim is from (made by NoteTheOtherSligsLevelWithTheCellAndWaitAtAHungRimForThem)
    bool mWindowStand{};   // it is a rim hung at while the Sligs' beats leave the screen (made by NoteTheOtherSligsLevelWithTheCellAndWaitAtAHungRimForThem)
    bool mSwapStand{};   // it is the end of the ledge floors are swapped from (made by RefuseTheCellsHeCannotChantFromAndNoteTheRestOfTheirRegion)
    std::vector<Goap::Fact> mPre{};   // what the take-over needs (made by NeedTheMatesAndSlogsTheChantWakesOrBurstsOnGoneFirst)
    DomainStep mStep{};   // the step of the take-over (made by NeedTheMatesAndSlogsTheChantWakesOrBurstsOnGoneFirst)
    std::size_t mBurst{};   // the place of the plain burst in the actions (made by OfferToTakeOverAndBurstIt)
    s32 mZoneFrom{};   // the cell the Slig stands on (made by OfferToWalkIntoTheTriggerZoneOfSlogKennelsInAo)
    s32 mFrom{};   // the cell the Slig is walked on from (made by OfferToPullALeverItCanGetTo)
};

} // namespace BotAe
