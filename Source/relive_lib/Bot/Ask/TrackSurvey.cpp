#include "TrackSurvey.hpp"
#include "../World/GameSide.hpp"
#include "../../Collisions.hpp"
#include <algorithm>

namespace BotCore {

static const u32 kKeys[] = {Bot::Btn::eRight, Bot::Btn::eLeft, Bot::Btn::eUp, Bot::Btn::eDown};
static const s32 kGoesOn = 3;        // search: the frames a key is held on where it stands: at a corner it stands one turn and goes on (MineCar::Stop, then State_1's continued move)
static const s32 kCorners = 12;      // search: the corners of one ride
static const s32 kRideCap = 2000;    // search: as RideTo's
static const s32 kKeyFrames = 2;     // search: as RideTo's
static const std::size_t kSpots = 24; // search: a bound on the spots of one track

void TrackSurvey::Begin(s32 x, s32 y)
{
    mOpen = {{{}, x, y}};
    mAt = 0;
    mKey = 0;
    mFound.clear();
}

bool TrackSurvey::Took(const Spot& spot)
{
    const Reach from = mOpen[mAt];
    if (spot.mCame && (spot.mX != from.mX || spot.mY != from.mY))
    {
        const Bot::NavRide ride = {from.mX, from.mY, kKeys[mKey], spot.mX, spot.mY};
        mFound.push_back(ride);
        const bool seen = std::any_of(mOpen.begin(), mOpen.end(), [&spot](const Reach& r) { return r.mX == spot.mX && r.mY == spot.mY; });
        if (!seen && mOpen.size() < kSpots)
        {
            Reach next = from;
            next.mRides.push_back(ride);
            next.mX = spot.mX;
            next.mY = spot.mY;
            mOpen.push_back(next);
        }
    }
    if (++mKey == sizeof(kKeys) / sizeof(kKeys[0]))
    {
        mKey = 0;
        mAt++;
    }
    return mAt < mOpen.size();
}

// A gate is across the rails where the mark of a track on the floor (a line of its own type) goes through it
static bool AcrossTheRails(const Bot::NavInput& map, const Bot::NavFeature& gate)
{
    const eLineTypes rail = gate.mHalf ? eLineTypes::eBackgroundMineCarFloor_14 : eLineTypes::eMineCarFloor_11;
    return std::any_of(map.mLines.begin(), map.mLines.end(), [&](const Bot::NavLine& line) {
        return line.mType == static_cast<s32>(rail) && line.mY1 >= gate.mY1 && line.mY1 <= gate.mY2 && std::max(line.mX1, line.mX2) >= gate.mX1 && std::min(line.mX1, line.mX2) <= gate.mX2;
    });
}

// He can go on foot from a lever of the one switch to a lever of the other
static bool LeadsOn(const WorldView& view, s32 from, s32 to)
{
    for (const Lever& one : view.Levers())
    {
        for (const Lever& other : view.Levers())
        {
            const bool asked = one.mSwitch == from && other.mSwitch == to && !one.mStands.empty();
            if (asked && std::any_of(other.mStands.begin(), other.mStands.end(), [&](const Lever::Stand& stand) { return view.WalkFrames(one.mStands[0].mCell, stand.mCell) >= 0; }))
            {
                return true;
            }
        }
    }
    return false;
}

Facts TrackSurvey::FirstShutGate(const WorldView& view)
{
    const Facts gates = ShutGates(view);
    const auto switchOf = [](const Fact& fact) { return static_cast<s32>(IdOf(fact)); };
    const auto first = std::find_if(gates.begin(), gates.end(), [&](const Fact& gate) {
        return std::all_of(gates.begin(), gates.end(), [&](const Fact& other) { return other == gate || LeadsOn(view, switchOf(gate), switchOf(other)); });
    });
    return gates.empty() ? Facts() : Facts{first == gates.end() ? gates.front() : *first};
}

Facts TrackSurvey::ShutGates(const WorldView& view)
{
    Facts open;
    std::vector<s32> shut;
    for (const Bot::NavFeature& gate : view.Map().Input().mFeatures)
    {
        const Fact opens = SwitchIs(gate.mSwitch, gate.mStartClosed ? 1 : 0);
        if (gate.mKind != Bot::FeatureKind::eBarrier || !gate.mSolid || gate.mSwitch <= 1 || view.IsTrue(opens) || !AcrossTheRails(view.Map().Input(), gate))
        {
            continue;
        }
        shut.push_back(gate.mSwitch);
        if (std::any_of(view.Levers().begin(), view.Levers().end(), [&gate](const Lever& lever) { return lever.mSwitch == gate.mSwitch; }))
        {
            open.push_back(opens);
        }
    }
    view.Map().RidesHoldWhileShut(shut);
    return open;
}

// In, the rides that bring it to the spot, and the key that is asked about: its end is written into mSpot
Bot::Ask TrackSurvey::AskOf(AskPort& port) const
{
    Bot::Ask ask;
    Bot::LineStep in;
    in.mPrim = Bot::Prim::Wait(kKeyFrames, Bot::Btn::eUp);
    ask.mLine.push_back(in);
    ask.mLine.push_back(Bot::LineStep::Until(port.Live(RidesStill()), kUntilCap, FactText(RidesStill())));
    for (const Bot::NavRide& ride : mOpen[mAt].mRides)
    {
        const Fact there = RidesStillAt(ride.mToX, ride.mToY);
        ask.mLine.push_back(Bot::LineStep::HoldUntil(ride.mKeys, port.Live(there), kRideCap, FactText(there)));
    }
    // (no turns are counted here: the key is held on where it stands, each time; at the ride's end that changes nothing, and a key that does nothing
    // leaves it on its spot, which is no ride)
    const std::shared_ptr<Spot> spot = mSpot;
    const std::function<bool()> stands = [spot]() {
        spot->mCame = Bot::GameSide::Now().MountStands(spot->mX, spot->mY);
        return spot->mCame;
    };
    for (s32 corner = 0; corner < kCorners; corner++)
    {
        Bot::LineStep on;
        on.mPrim = Bot::Prim::Wait(kGoesOn, kKeys[mKey]);
        on.mHold = true; // (the key is never let go between the steps: let go, it rolls out and stops by itself)
        ask.mLine.push_back(on);
        ask.mLine.push_back(Bot::LineStep::HoldUntil(kKeys[mKey], stands, kRideCap, "it stands"));
    }
    ask.mStarts = {0, 0, 1, 1};
    ask.mMaxTries = 1;
    ask.mHorizon = kRideCap * static_cast<s32>(ask.mLine.size());
    ask.mSafeAfter = 0;
    ask.mWatchMudokons = false; // (the world is put back: whom a ride runs over is the played line's to answer for)
    ask.mGoNow = true;
    return ask;
}

bool TrackSurvey::Step(const WorldView& view, AskPort& port, bool mayBegin)
{
    const Beast& beast = view.TheBeast();
    if (mTicket == 0 && beast.mOnRails)
    {
        ShutGates(view); // (the rides of other gates are forgotten)
    }
    if (mTicket != 0)
    {
        const Bot::Answer* answer = port.Get(mTicket);
        if (!answer)
        {
            return true;
        }
        mTicket = 0;
        const Bot::Answer::Stop* stop = answer->mStops.empty() ? nullptr : &answer->mStops.back();
        port.Log("[core] rails: keys " + std::to_string(kKeys[mKey]) + " after " + std::to_string(mOpen[mAt].mRides.size()) + " rides: " + (mSpot->mCame ? "stands at " + std::to_string(mSpot->mX) + "," + std::to_string(mSpot->mY) : "does not go") +
                 (answer->mVerdict == Bot::Verdict::ePass ? "" : " | no pass: stop kind " + std::to_string(stop ? static_cast<s32>(stop->mKind) : -1) + " " + (stop ? stop->mFact : std::string()) + " frame " + std::to_string(stop ? stop->mFrame : 0)));
        if (!Took(answer->mVerdict == Bot::Verdict::ePass ? *mSpot : Spot()))
        {
            for (const Reach& reach : mOpen)
            {
                view.Map().NoteRides(reach.mX, reach.mY, reach.mX == mOpen[0].mX && reach.mY == mOpen[0].mY ? mFound : std::vector<Bot::NavRide>());
            }
            port.Log("[core] the rails, asked of the game from " + std::to_string(mOpen[0].mX) + "," + std::to_string(mOpen[0].mY) + ": " + std::to_string(mOpen.size()) + " spots, " + std::to_string(mFound.size()) + " rides");
            for (const Bot::NavRide& ride : mFound)
            {
                port.Log("[core] ride " + std::to_string(ride.mFromX) + "," + std::to_string(ride.mFromY) + " keys " + std::to_string(ride.mKeys) + " > " + std::to_string(ride.mToX) + "," + std::to_string(ride.mToY));
            }
            return false;
        }
    }
    else if (!mayBegin || !beast.mOnRails || beast.mCell < 0 || view.Map().RidesKnownFrom(beast.mX, beast.mY) || !port.CanAsk() || !port.Live(BeastIn(beast.mCell))())
    {
        return false;
    }
    else
    {
        Begin(beast.mX, beast.mY);
    }
    mSpot = std::make_shared<Spot>();
    mTicket = port.Put(AskOf(port));
    return true;
}

} // namespace BotCore
