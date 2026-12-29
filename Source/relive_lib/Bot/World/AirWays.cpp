#include "AirWays.hpp"
#include "../Actions/Paramites/BeastErrand.hpp"
#include "GameSide.hpp"
#include <algorithm>

namespace BotCore {

static const s32 kElbow = 10;   // search: the room a way is looked for with first: it drifts, and what it brushes stops it
static const s32 kThick = 12;   // search: how thick a door is taken to be
static const s32 kByAMine = 14; // search: how far about its middle a mine is kept clear of

// The gates that are shut, those that burn too: a slam door is a wall, an electric wall ends what flies into it (EvilFart::VTakeDamage, FlyingSlig::VTakeDamage), a
// trap door is a floor
std::vector<AirWays::Gate> AirWays::ShutGates(const WorldView& view, bool half)
{
    std::vector<Gate> gates;
    const std::vector<Bot::NavFeature>& things = view.Map().Input().mFeatures;
    for (std::size_t i = 0; i < things.size(); i++)
    {
        const Bot::NavFeature& f = things[i];
        const bool door = f.mKind == Bot::FeatureKind::eBarrier && (f.mSolid || f.mBeam);
        const Fact opens = SwitchIs(f.mSwitch, f.mStartClosed ? 1 : 0);
        const bool shut = f.mSwitch > 1 ? !view.IsTrue(opens) : f.mStartClosed;
        if ((!door && f.mKind != Bot::FeatureKind::eTrapDoor) || f.mHalf != half || !shut || view.IsGone(static_cast<s32>(i)))
        {
            continue;
        }
        const s32 middle = (f.mX1 + f.mX2) / 2;
        gates.push_back({door ? AirBox{middle - kThick / 2, f.mY1, middle + kThick / 2, f.mY2} : AirBox{f.mX1, f.mY1, f.mX2, f.mY1 + kThick}, opens});
    }
    return gates;
}

// (a fart sets off no mine by touching it: only a body the game lets set off explosives does)
static std::vector<AirBox> KeptClearOf(const WorldView& view, bool fart, bool half, u32 kept)
{
    std::vector<AirBox> clear;
    for (const AirTarget& mine : view.Air().mTargets)
    {
        if (!fart && mine.mLies && mine.mHalf == half && mine.mId != kept)
        {
            clear.push_back({mine.mX - kByAMine, mine.mY - kByAMine, mine.mX + kByAMine, mine.mY});
        }
    }
    return clear;
}

AirWays::AirWays(const WorldView& view, bool fart, bool half, const AirPoint& from, u32 kept)
    : mView(view), mFart(fart), mHalf(half), mFrom(from), mMines(KeptClearOf(view, fart, half, kept)), mGates(ShutGates(view, half)), mShut(With(0, true, false)), mOpen(With(0, false, false))
{
}

AirWays::Air AirWays::With(s32 elbow, bool gates, bool heldUp) const
{
    Air air = {AirMap(mView.Map().Input(), Bot::GameSide::Now().AirRoomOf(mFart), elbow, mHalf), {}};
    for (const AirBox& mine : mMines)
    {
        air.mMap.Bar(mine);
    }
    for (std::size_t i = 0; gates && i < mGates.size(); i++)
    {
        air.mMap.Bar(mGates[i].mBox);
    }
    const u64 switches = BeastErrand::SwitchesOf(mView);
    for (const Bot::NavAirBar& bar : mView.Map().AirBars())
    {
        if (heldUp && bar.mFart == mFart && bar.mSwitches == switches)
        {
            air.mMap.Bar({bar.mX1, bar.mY1, bar.mX2, bar.mY2});
        }
    }
    air.mSteps = air.mMap.StepsFrom(mFrom);
    return air;
}

bool AirWays::Leads(const AirPoint& to, Facts& gates) const
{
    gates.clear();
    if (!mShut.mMap.Way(mShut.mSteps, to).empty())
    {
        return true;
    }
    const std::vector<AirPoint> way = mOpen.mMap.Way(mOpen.mSteps, to);
    AirPoint at = mFrom;
    for (const AirPoint& next : way)
    {
        for (const Gate& gate : mGates)
        {
            if (mOpen.mMap.Meets(at, next, gate.mBox) && std::find(gates.begin(), gates.end(), gate.mOpens) == gates.end())
            {
                gates.push_back(gate.mOpens);
            }
        }
        at = next;
    }
    return !way.empty();
}

const AirMap* AirWays::MapTo(const AirPoint& to) const
{
    if (mForPilots.empty())
    {
        mForPilots = {With(kElbow, true, true), With(0, true, true), mShut};
    }
    const auto leads = [&to](const Air& air) { return !air.mMap.Way(air.mSteps, to).empty(); };
    const auto first = std::find_if(mForPilots.begin(), mForPilots.end(), leads);
    return first == mForPilots.end() ? nullptr : &first->mMap;
}

FlyerPilot::HeldUp AirWays::Notes() const
{
    return [map = &mView.Map(), fart = mFart, switches = BeastErrand::SwitchesOf(mView)](const AirBox& box) { map->NoteAirBar({fart, switches, box.mX1, box.mY1, box.mX2, box.mY2}); };
}

} // namespace BotCore
