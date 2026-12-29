#include "TakeGlukkon.hpp"
#include <iterator>

namespace BotCore {

static const s32 kFilm = 3000; // search: turns a boss's film may take until he is dead

Facts TakeGlukkon::Keeps(const WorldView&) const
{
    Facts keeps;
    std::transform(mOthers.begin(), mOthers.end(), std::back_inserter(keeps), [](u32 other) { return Fact{Holds(other).mKey, 0}; });
    return keeps;
}

// (called, it is there only a while after its switch: a chant begun before that would take a Slig)
Lines TakeGlukkon::InputToPerform(const WorldView&) const
{
    const Step chant = Step::HoldUntil(Bot::Btn::eChant, Holds(mGlukkon.mId));
    return mGlukkon.mSeen ? Lines{{chant}} : Lines{{Step::Until(SligOnFloorOf(mGlukkon.mId, mGlukkon.mCell)), chant}};
}

void TakeGlukkon::Find(const WorldView& view, PossibleActions& offers)
{
    const std::vector<Glukkon>& all = view.Glukkons().mAll;
    for (const Glukkon& glukkon : all)
    {
        std::vector<u32> others;
        for (const Glukkon& other : all)
        {
            others.insert(others.end(), other.mId != glukkon.mId ? 1 : 0, other.mId);
        }
        if (!glukkon.mHeld && glukkon.mCell >= 0)
        {
            offers.Add<TakeGlukkon>(glukkon, others);
        }
    }
}

Facts LeaveGlukkon::Preconditions() const
{
    Facts needs = GlukkonErrand::Preconditions();
    needs.insert(needs.end(), mGlukkon.mFilm > 1 ? 1 : 0, SwitchIs(mGlukkon.mFilm, 1));
    return needs;
}

// (it is dead some 40 frames before the pad is Abe's)
Lines LeaveGlukkon::InputToPerform(const WorldView&) const
{
    if (mGlukkon.mFilm > 1)
    {
        return {{Step::Until(HoldsNobody(), kFilm)}};
    }
    return {{Step::HoldUntil(Bot::Btn::eChant, Fact{Holds(mGlukkon.mId).mKey, 0}), Step::Until(HoldsNobody())}};
}

void LeaveGlukkon::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Glukkon& glukkon : view.Glukkons().mAll)
    {
        offers.Add<LeaveGlukkon>(glukkon);
    }
}

} // namespace BotCore
