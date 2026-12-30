#include "Fly.hpp"
#include "../../World/AirWays.hpp"
#include "../../Moves/FlyerPilot.hpp"
#include "../Use/PullLever.hpp"
#include "../../../GameObjects/BaseAliveGameObject.hpp"
#include <algorithm>

namespace BotCore {

static const s32 kFartOver = 32;  // search: about where a fart begins, over his feet
static const s32 kTakes = 300;    // search: turns a take-over may take (a chant of some 70, and half as many until it takes a key)
static const s32 kBegins = 80;     // search: turns until a flying Slig the chant has reached takes a key (35 of them, then it greets: the word it says before it can say another)
static const s32 kEnds = 120;     // search: turns the chant key is held for its end
static const s32 kThrows = 400;   // search: turns it throws at a thing: some ten grenades
static const s32 kPulls = 200;    // search: turns for a lever: it goes up to it by itself
static const s32 kAnswers = 120;  // search: turns a lock may take with its own words

// Where the game has the thing now, else its place in the path's data
static AirPoint PlaceNow(const Guid& tlv, const AirPoint& place)
{
    for (s32 i = 0; gBaseGameObjects && i < gBaseGameObjects->Size(); i++)
    {
        const BaseGameObject* pObj = gBaseGameObjects->ItemAt(i);
        if (pObj && !pObj->GetDead() && pObj->GetIsBaseAnimatedWithPhysicsObj() && pObj->VTlvId() == tlv)
        {
            const auto& thing = static_cast<const BaseAnimatedWithPhysicsGameObject&>(*pObj);
            return {FP_GetExponent(thing.mXPos), FP_GetExponent(thing.mYPos)};
        }
    }
    return place;
}

// (of a lever: a cell and a half before it, a throw: as far as a grenade goes in one arc or two; from which of them it is hit is asked)
std::vector<Fly::Stand> Fly::StandsFor(Job job)
{
    static const s32 kGrid = Bot::NavGraph::GridStep(false);
    std::vector<Stand> stands;
    const auto both = [&stands](s32 across, s32 over) {
        stands.push_back({-across, -over, false});
        stands.push_back({across, -over, true});
    };
    switch (job)
    {
        case Job::eBlast:
            stands = {{0, -kOver, false}};
            both(kGrid, kOver);
            stands.push_back({0, -2 * kGrid, false});
            both(2 * kGrid, kOver);
            break;
        case Job::eBomb:
            for (const s32 over : {2 * kGrid, kGrid, 4 * kGrid}) // search: heights over it
            {
                both(5 * kGrid, over); // search: cells to its side
                both(8 * kGrid, over); // search: cells to its side
            }
            break;
        case Job::ePull:
            both(kGrid + kGrid / 2, kOver);
            both(kGrid + kGrid / 2, kGrid + kGrid / 2);
            break;
        case Job::eSay:
            stands = {{0, 0, false}};
            break;
        case Job::eLetGo:
            break;
    }
    return stands;
}

AirPoint Fly::BeginsAt(const WorldView& view, const Flier& flier, bool fart, u32 machine)
{
    if (!fart)
    {
        return {flier.mX, flier.mY};
    }
    const std::vector<Cell> stands = machine == 0 ? std::vector<Cell>() : view.Air().StandsAt(machine);
    const Cell cell = stands.empty() ? view.CellOf(Who::Abe()) : stands[0];
    const Bot::NavNode node = cell < 0 ? Bot::NavNode() : view.Map().Nodes()[static_cast<std::size_t>(cell)];
    return {node.mX, node.mY - (node.mHalf ? kFartOver / 2 : kFartOver)};
}

Facts Fly::Preconditions() const
{
    Facts needs = mGates;
    if (IsFart())
    {
        needs.push_back(HasBrew());
        needs.insert(needs.end(), mErrand.mMachine != 0 ? 1 : 0, In(Who::Abe(), {PlaceKind::eGiver, mErrand.mMachine}));
        return needs;
    }
    needs.insert(needs.end(), mFlier.mMadeBy != 0 ? 1 : 0, SwitchIs(mFlier.mMadeBy, 1));
    needs.push_back(In(Who::Abe(), {PlaceKind::eSligScreen, mFlier.mId}));
    std::transform(mFlier.mOrbs.begin(), mFlier.mOrbs.end(), std::back_inserter(needs), [](u32 orb) { return Dead(orb); }); // (no cell of that screen is better than another)
    return needs;
}

Facts Fly::ExpectedResult() const
{
    Facts changes = IsOfALever() ? PullLever(Who::Abe(), mErrand.mLever).ExpectedResult() : mErrand.mJob == Job::eLetGo ? Facts() : Facts{Dead(mErrand.mTarget.mId), Changed(NumberOfGuid(mErrand.mTarget.mGuid))};
    if (IsFart())
    {
        changes.push_back(HasBrew(false));
        return changes;
    }
    changes.push_back(Changed(NumberOfGuid(mFlier.mGuid)));
    changes.insert(changes.end(), mFlier.mSpawned ? 0 : 1, Dead(mFlier.mId)); // (a spawner's switch may make the next one at once)
    return changes;
}

Facts Fly::ComesLater() const
{
    return mErrand.mJob == Job::ePull ? PullLever(Who::Abe(), mErrand.mLever).ComesLater() : Facts();
}

static Step Drives(const std::shared_ptr<Bot::BodyStep>& drive)
{
    return Step::ByItsPilot([drive](const LiveFact&) {
        Bot::LineStep step;
        step.mDrive = drive;
        return step;
    });
}

static Step Taps(u32 key, const Fact& until, s32 frames)
{
    return Step::ByItsPilot([key, until, frames](const LiveFact& live) {
        Bot::LineStep step;
        step.mDrive = FlyerPilot::Tap(key, live(until), frames);
        return step;
    });
}

// What it does where it has come to
Line Fly::WhatItDoesThere(const Stand& stand) const
{
    switch (mErrand.mJob)
    {
        case Job::eBomb:
            return {Drives(FlyerPilot::Face(stand.mLeft)), Taps(Bot::Btn::eThrow, Dead(mErrand.mTarget.mId), kThrows)};
        case Job::ePull:
            return {Drives(FlyerPilot::Face(stand.mLeft)), Taps(Bot::Btn::eAction, SwitchIs(mErrand.mLever.mSwitch, mErrand.mLever.mValueAfterPull), kPulls)};
        case Job::eSay:
        {
            Line line = {Step::Until(Talk(mErrand.mLever.mId, Talking::eWantsHello), kAnswers), Drives(FlyerPilot::Say(Bot::Btn::eSpeak1)), Step::Until(Talk(mErrand.mLever.mId, Talking::eWantsCode), kAnswers)};
            for (const u32 word : mErrand.mLever.mNotes)
            {
                line.push_back(Drives(FlyerPilot::Say(word)));
            }
            line.push_back(Step::Until(SwitchIs(mErrand.mLever.mSwitch, mErrand.mLever.mValueAfterPull), kAnswers));
            return line;
        }
        case Job::eBlast:
        case Job::eLetGo:
            break;
    }
    return {};
}

// (the chant key ends both: a fart goes off when it hangs still, EvilFart::VUpdate, a flying Slig blows up, FlyingSlig::Brain_14_DePossession; the pad is his again
// some time after that, and the camera back where he is: the chant is over then)
Lines Fly::InputToPerform(const WorldView& view) const
{
    Line taken = IsFart() ? Line{Step::Press(Bot::Btn::eFartOrRoll), Step::HoldUntil(Bot::Btn::eChant, Flies(kHisFart), kTakes)} : Line{Step::HoldUntil(Bot::Btn::eChant, Reached(mFlier.mId), kTakes), Step::Until(Flies(mFlier.mId), kBegins)};
    Line ends = {Step::HoldUntil(Bot::Btn::eChant, FliesNothing(), kEnds)};
    if (IsFart())
    {
        ends.push_back(Step::Until(Dead(mErrand.mTarget.mId), kEnds));
    }
    if (mErrand.mJob == Job::eLetGo)
    {
        taken.insert(taken.end(), ends.begin(), ends.end());
        return {taken};
    }
    const AirWays air(view, IsFart(), IsFart() ? mErrand.mTarget.mHalf : mFlier.mHalf, BeginsAt(view, mFlier, IsFart(), mErrand.mMachine), mErrand.mTarget.mId);
    const AirPoint place = {mErrand.mTarget.mX, mErrand.mTarget.mY};
    const Guid thing = mErrand.mTarget.mGuid; // (of a lever none)
    Lines lines;
    for (const Stand& stand : StandsFor(mErrand.mJob))
    {
        const AirMap* way = air.MapTo({place.mX + stand.mX, place.mY + stand.mY});
        if (!way)
        {
            continue;
        }
        const auto where = [thing, place, stand]() {
            const AirPoint now = thing == Guid() ? place : PlaceNow(thing, place);
            return AirPoint{now.mX + stand.mX, now.mY + stand.mY};
        };
        Line line = taken;
        line.push_back(Drives(FlyerPilot::To(*way, where, air.Notes())));
        const Line there = WhatItDoesThere(stand);
        line.insert(line.end(), there.begin(), there.end());
        line.insert(line.end(), ends.begin(), ends.end());
        lines.push_back(line);
    }
    return lines;
}

std::string Fly::WhyNoLine(const WorldView& view) const
{
    const AirPoint from = BeginsAt(view, mFlier, IsFart(), mErrand.mMachine);
    const AirTarget& to = mErrand.mTarget;
    return "no way through the air from " + std::to_string(from.mX) + "," + std::to_string(from.mY) + " to " + std::to_string(to.mX) + "," + std::to_string(to.mY) + "; held up before at " + std::to_string(view.Map().AirBars().size()) + " places";
}

std::string Fly::Text() const
{
    static const char* const kDoes[] = {" blows up #", " bombs #", " pulls lever#", " says the code to #", " is let go"}; // (as Job)
    const u32 about = IsOfALever() ? mErrand.mLever.mId : mErrand.mTarget.mId;
    return (IsFart() ? std::string("His fart") : "Flier#" + std::to_string(mFlier.mId)) + kDoes[static_cast<std::size_t>(mErrand.mJob)] + (mErrand.mJob == Job::eLetGo ? "" : std::to_string(about));
}

} // namespace BotCore
