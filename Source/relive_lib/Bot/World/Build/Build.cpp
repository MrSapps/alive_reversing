#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <queue>
#include "../NavGraphHelpers.hpp"

namespace Bot {

// Makes the cells of a path's floors and the ways between them, from its lines and features.  The order of the pieces is the behaviour:
// a later one takes what an earlier one made.  What each piece makes: World/Build/<Piece>.cpp or <Group>.cpp, over the piece.
void NavGraph::Build(const NavInput& input)
{
    mOnce.clear();
    mInput = input;
    Making making;
    GiveAMoversSwitchToItsSecondStop(making);
    ForgetWhatWasBuiltBefore(making);
    MakeFloorsOfTheLiftStopsAndTrapDoors(making);
    MakeTheCellsOfEveryFloor(making);
    MakeTheWaysFromEveryCell(making);
    TakeTheMovesTheGameMade(making);
    MakeTheLevelLoadersWaysOut(making);
    MakeTheFallThroughATrapDoorAWayOfItsOwn(making);
    MakeWaysOntoATrapDoorWaitForItToBeShut(making);
    MakeTheFallThroughEachTrapDoorFromItself(making);
    DropTheWaysIntoTheCellPastAGapBetweenScreens(making);
    JoinRunningJumpsAlongOneFloorIntoOne(making);
    DropWalksOntoATrapDoorThatItsZoneOpens(making);
    MakeWaysWaitForMinesAndFlyingSligs(making);
    MakeWaysThrownAtALedgeHang(making);
    MakeEveryFallBetweenTwoCellsHangIfOneDoes(making);
    MakePullUpsWaitForAnElectricWallToBeOff(making);
    MakeWaysPastAnElectricWallWaitForItToBeOff(making);
    EndAStepIntoAPassageOnTheScreenItNames(making);
    KeepAwayFromWhereBatsFly(making);
    AddTheRidingLayer(making);
    DropTheExitsThatAreOnlyPassagesOnThisPath(making);
    SortTheWaysByTheirCell(making);
    NumberTheWaysOfEachCell(making);
}

} // namespace Bot
