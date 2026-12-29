#include "GlukkonErrand.hpp"
#include <iterator>

namespace BotCore {

Facts GlukkonErrand::Preconditions() const
{
    Facts needs = {Holds(mGlukkon.mId)};
    needs.insert(needs.end(), mWay.begin(), mWay.end());
    return needs;
}

GlukkonErrand::Fall GlukkonErrand::FallBy(const WorldView& view, const Glukkon& glukkon, const GlukkonWays& ways, s32 switchId)
{
    const GlukkonWays::Door door = GlukkonWays::DoorOf(view, switchId);
    const bool stands = door.mBelow >= 0 && ways.To({door.mOn}).mEnd >= 0;
    return stands ? Fall{door.mOn, GlukkonOn(glukkon.mId, view.Glukkons().FloorOf(door.mBelow))} : Fall();
}

Facts GlukkonErrand::ChangesOf(const Lever& lever, const Fall& fall)
{
    Facts changes = {fall.mOn < 0 ? SwitchIs(lever.mSwitch, lever.mValueAfterPull) : fall.mLands};
    if (fall.mOn < 0)
    {
        changes.insert(changes.end(), lever.mFollow.begin(), lever.mFollow.end());
    }
    std::transform(lever.mHangs.begin(), lever.mHangs.end(), std::back_inserter(changes), [](u32 thing) { return Changed(thing); });
    return changes;
}

void GlukkonErrand::WaitFor(const WorldView& view, const Lever& lever, const Fall& fall, Line& line)
{
    if (fall.mOn >= 0)
    {
        line.push_back(Step::Until(fall.mLands));
        return;
    }
    line.push_back(Step::Until(SwitchIs(lever.mSwitch, lever.mValueAfterPull)));
    std::transform(lever.mFollow.begin(), lever.mFollow.end(), std::back_inserter(line), [](const Fact& other) { return Step::Until(other); });
    if (view.SetsALiftGoing(lever))
    {
        line.insert(line.end(), {Step::Until(LiftsRest(false)), Step::Until(LiftsRest())});
    }
}

void GlukkonErrand::StepOnTo(const WorldView& view, const Glukkon& glukkon, Cell from, const Fall& fall, Line& line)
{
    const Line on = fall.mOn < 0 ? Line() : GlukkonWays::LineOf(GlukkonWays(view, glukkon.mId, from).To({fall.mOn}));
    line.insert(line.end(), on.begin(), on.end());
}

Facts GlukkonErrand::Spent() const
{
    Facts changes = {Fact{Holds(mGlukkon.mId).mKey, 0}, HoldsNobody(), Changed(mGlukkon.StopperKey())};
    if (!mGlukkon.mComesBack)
    {
        changes.push_back(ItIsThere(mGlukkon.mId, false));
    }
    if (mGlukkon.mCalledBy != 0)
    {
        changes.push_back(SwitchIs(mGlukkon.mCalledBy, 0)); // (Glukkon::ToDead: the next pull calls it again)
    }
    return changes;
}

} // namespace BotCore
