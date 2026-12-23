#include "../GameViewHelpers.hpp"

namespace BotAe {

// One read of the game, once a frame, into the bot's World.  The order of the pieces is the behaviour: a later one may take what an earlier one made.
// What each piece reads: World/Read/<Piece>.cpp or <Phase>.cpp, over the piece.
void GameView::ReadWorld(BaseMap& map, World& world)
{
    BinaryPath* pPath = map.GetPathResourceBlockPtr(static_cast<u32>(map.mCurrentPath));
    if (!pPath)
    {
        return;
    }
    Reading reading{map, world, pPath, GetGameType() == GameType::eAe, {}};
    // TheMapAndTheStory: the path the game is in, and the things the story has changed in it
    MakeTheEntitiesOfANewPath(reading);
    ReadTheSwitches(reading);
    ReadWhoThePadDrivesAndWhatWasSaid(reading);
    ReadWhatTheStoryHasDoneToTheDoorsAndWalls(reading);
    ReadHowManyAreSavedAndKilled(reading);
    ReadWhichSlogsAreGoneForGood(reading);
    ReadWhichPlacesOfThePathAreGone(reading);
    // Lifts: the lifts
    ReadTheLiftsThatAreAbout(reading);
    ReadTheLiftsThatAreNotAboutNow(reading);
    // Sligs: the Sligs
    ReadTheSligs(reading);
    ReadAoSligsWhoseMarkSaysTheyAreGone(reading);
    // AbeAndHisPowers: the powers and gifts Abe has now
    ReadAeEvilFart(reading);
    ReadAbesPowers(reading);
    // AoBatsAndBalls: AO: the bats and the balls that fly or roll
    ReadAoBats(reading);
    ReadTheRoundEachAoBatFlies(reading);
    ReadAoZBalls(reading);
    // AeCreaturesAndMachines: AE: the Glukkons, brew machines, security orbs and crawling Sligs
    ForgetWhatTheLastReadHadOfTheCreatures(reading);
    ReadAeGlukkons(reading);
    ReadAeBrewMachines(reading);
    ForgetTheCrawlingSligsOfTheLastRead(reading);
    ReadAoSecurityClaws(reading);
    ReadAeSecurityOrbsAndCrawlingSligs(reading);
    ReadAeSlapLocksScrabsParamitesSlurgsAndFleeches(reading);
    // AoCreatures: AO: the Scrabs and Paramites
    ReadAoScrabs(reading);
    ReadAoParamites(reading);
    // PortalsAndFlyingSligs: the bird portals, and AE's flying Sligs, mine cars and Greeters
    ReadTheBirdPortals(reading);
    ReadTheFlyingSligAbeFlies(reading);
    ReadTheFlyingSligsThatHuntHim(reading);
    ReadAeMineCars(reading);
    ReadAeGreeters(reading);
    // ThingsThatCanBeThrownOrFall: the rocks, bones and grenades, and the things that fall
    ReadWhereAbeIsAndWhatHeCanThrow(reading);
    ReadAoLooseRocks(reading);
    ReadFallingItemsAndThrownThings(reading);
    // MinesAndLasers: the mines, locks, lasers, flying mines and drills
    ReadTheUxbs(reading);
    ForgetWhatTheSligLocksWereDoing(reading);
    ReadAeSligLocks(reading);
    ReadAoSligLocks(reading);
    ReadTheMotionDetectorBeams(reading);
    ReadTheFlyingMinesThatGo(reading);
    ReadAeDrills(reading);
    ReadAoMeatSaws(reading);
    ReadAoTrapDoorsThatTakeTurns(reading);
    // SlogsSentriesAndTheAoBeasts: the Slogs, AO's sentries and honey sacks, bees and Elum
    ReadTheSlogsAndWhatWakesThem(reading);
    ReadAoSentries(reading);
    ReadAoHoneySacks(reading);
    ReadAoBeesAfterAbe(reading);
    ReadAoElum(reading);
    ReadTheBellThatBringsElum(reading);
    // MovingBombsRingsAndBells: the moving bombs, the ring and the bells
    ReadAoMovingBombs(reading);
    ReadAeMovingBombs(reading);
    ReadAoRingMudokonsAndTheRingsPower(reading);
    ReadAoChimeLocks(reading);
    // TheMudokons: the Mudokons that are about
    ReadTheMudokons(reading);
}

} // namespace BotAe
