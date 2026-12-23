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

#include "OneSlig.hpp"
#include "OneCell.hpp"

namespace BotAe {

// Each cell he can chant at it from, a region once, in two goes for each scale: what the take-over needs, what it is
// made to do after, and what each costs.
std::optional<OneSligVerdict> Domain::Builder::OfferTheTakeOversFromTheCellsHeCanChantAtItFrom(OneSlig& one)
{
    const NavGraph& nav = mNav;
    const Entity& slig = *one.mSlig;
    const bool& made = one.mMade;
    u32& pair = one.mPair;
    bool& otherScale = one.mOtherScale;

    std::set<s32> regions;
    std::set<s32> hiddenRegions;
    bool any = false;
    // (AO, saving them: each scale's cells in two goes, first those level with no other awake Slig of their screen, then, for
    // the regions with none such, those with that Slig dead first: Domain::ChantLevelSligs)
    // (the cells in the graph's order, the first of a region taken; AO, saving them, for a spawner's Slig that is out after
    // him: the nearest by his way first, so that he chants from where he comes into the region, not from a cell the way
    // to which is past it. The Rupture Farms return's path 15, Slig#3009 on its platform of 4336..4411,213: taken over
    // "from 4411,316" under it, the way there from 4636,315 on that floor went up by 4561,212 beside it, and he was run
    // back and shot three times.)
    std::vector<std::size_t> cellOrder(nav.Nodes().size());
    for (std::size_t k = 0; k < cellOrder.size(); k++)
    {
        cellOrder[k] = k;
    }
    if (!nav.Input().mIsAe && mSaves && made && slig.mInputs[0] == 1 && mAbeNode >= 0 && AbeReaches(mAbeNode))
    {
        std::stable_sort(cellOrder.begin(), cellOrder.end(), [this](std::size_t a, std::size_t b)
                         { const s32 ca = mAbeReach[a] < 0 ? 1 << 30 : mAbeReach[a];
                           const s32 cb = mAbeReach[b] < 0 ? 1 << 30 : mAbeReach[b];
                           return ca < cb; });
    }
    const u32 pairAll = pair;
    for (s32 pp = 0; pp < (otherScale ? 4 : 2) && !(any && pp % 2 == 0); pp++)
    {
        const s32 pass = pp / 2;
        const bool dirty = pp % 2 == 1;
        for (std::size_t k = 0; k < cellOrder.size(); k++)
        {
            // The parts of this, in the order they run (what each is for: over each part):
            struct Part final
            {
                const char* mName;
                std::optional<OneCellVerdict> (Domain::Builder::*mAsk)(OneCell&);
            };
            static const Part kParts[] = {
                // The cell; the other of the pair is no pair from a hung rim whose beat leaves the screen (HangRimWindow).
                {"TakeTheCellAndLoseTheMateAHungRimWaitsFor", &Domain::Builder::TakeTheCellAndLoseTheMateAHungRimWaitsFor},
                // Whether it is at a screen's edge or in its void, on a screen of the Slig's beat, with an orb or claw of its
                // own, or by an electric wall.
                {"NoteWhereTheCellIsOnItsScreenAndWhatIsBesideIt", &Domain::Builder::NoteWhereTheCellIsOnItsScreenAndWhatIsBesideIt},
                // FeeCo's pair: off the floor of each; from the top one's once it is let down its trap door.
                {"KeepOffTheFloorOfTheMateOfAFeecoPair", &Domain::Builder::KeepOffTheFloorOfTheMateOfAFeecoPair},
                // AO: not a cell level with the other of the pair, or with one that spares a Slig taken over, on that one's
                // screen with no wall between: it shoots him before the chant takes.
                {"KeepOutOfSightOfTheMatesThatWouldShoot", &Domain::Builder::KeepOutOfSightOfTheMatesThatWouldShoot},
                // AO: a hidden cell on the Slig's own floor behind an enemy stopper is fine; a cell he only gets to over its
                // floor, through its beat, is not.
                {"NoteTheCellOnTheSligsOwnFloorHiddenAndTheWayToItOverTheFloor", &Domain::Builder::NoteTheCellOnTheSligsOwnFloorHiddenAndTheWayToItOverTheFloor},
                // AO: the other Slig awake level with the cell on its screen (taken from in the end, it wants that one dead
                // first); a rim hung from is waited at while their beats leave the screen.
                {"NoteTheOtherSligsLevelWithTheCellAndWaitAtAHungRimForThem", &Domain::Builder::NoteTheOtherSligsLevelWithTheCellAndWaitAtAHungRimForThem},
                // The cells he cannot chant from (a swap's floor, the wrong scale, a ride, a hazard, the edge, off the screen, a
                // Slig's own floor...) are skipped; a chain's cells need a cover; the others are noted.
                {"RefuseTheCellsHeCannotChantFromAndNoteTheRestOfTheirRegion", &Domain::Builder::RefuseTheCellsHeCannotChantFromAndNoteTheRestOfTheirRegion},
                // What the take-over needs: his region, the Slig not yet taken over, the orbs, the Sligs level with the cell,
                // those of a chain nearer than this one, the Slogs asleep on the screen dead; the begun step.
                {"NeedTheMatesAndSlogsTheChantWakesOrBurstsOnGoneFirst", &Domain::Builder::NeedTheMatesAndSlogsTheChantWakesOrBurstsOnGoneFirst},
                // With a pair: taken over for the other to shoot it, then that one; the second sets a Slog on another Slig; and
                // the pair's shot on.
                {"OfferTheTakeOverAsOneOfAPair", &Domain::Builder::OfferTheTakeOverAsOneOfAPair},
                // Taken over and burst from the cell.
                {"OfferToTakeOverAndBurstIt", &Domain::Builder::OfferToTakeOverAndBurstIt},
                // AO, saving them: or walked first into the trigger zone of Slog kennels on a floor it can get to, past a hazard
                // Abe can clear first, to shoot what they let out.
                {"OfferToWalkIntoTheTriggerZoneOfSlogKennelsInAo", &Domain::Builder::OfferToWalkIntoTheTriggerZoneOfSlogKennelsInAo},
                // AO, saving them: or walked into the zone of an invisible switch that lets out spawners' Sligs which walk no
                // chase: they drop and shoot it.
                {"OfferToWalkIntoTheZoneThatLetsOutSpawnersSligsInAo", &Domain::Builder::OfferToWalkIntoTheZoneThatLetsOutSpawnersSligsInAo},
                // AE, saving them: or walked onto a mine on a floor it can get to, which blows up with it, where nothing else
                // clears that mine.
                {"OfferToWalkOntoAMineThatNothingElseClearsInAe", &Domain::Builder::OfferToWalkOntoAMineThatNothingElseClearsInAe},
                // A Slog set on another Slig it cannot shoot; AO: on a floor a Slog is loose on, it shoots that first, and on to
                // another Slig after.
                {"OfferToSetSlogsAndToShootTheSlogLooseOnItsFloor", &Domain::Builder::OfferToSetSlogsAndToShootTheSlogLooseOnItsFloor},
                // Walked first to a lever it can get to, by its floors, lifts and drops, and made to pull it there: what he can't
                // get to himself; and on to a second one, or to a Slig level with it.
                {"OfferToPullALeverItCanGetTo", &Domain::Builder::OfferToPullALeverItCanGetTo},
                // Or walked to where another Slig is level with it on its screen, within the 200 of a shot, and made to shoot it,
                // across a gap too.
                {"OfferToShootAnotherSligItCanGetToLevelWithIt", &Domain::Builder::OfferToShootAnotherSligItCanGetToLevelWithIt},
            };
            OneCell cell{&one, pass, dirty, &regions, &hiddenRegions, &any, &cellOrder, pairAll, k};
            bool stop = false;
            for (const Part& part : kParts)
            {
                const std::optional<OneCellVerdict> verdict = (this->*part.mAsk)(cell);
                if (verdict)
                {
                    stop = *verdict == OneCellVerdict::eStopTheCells;
                    break;
                }
            }
            if (stop)
            {
                break;
            }
        }
    }
    pair = pairAll;
    return std::nullopt;
}

} // namespace BotAe

