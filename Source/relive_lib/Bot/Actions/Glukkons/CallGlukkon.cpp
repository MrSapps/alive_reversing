#include "CallGlukkon.hpp"
#include "../Use/PullLever.hpp"
#include <iterator>

namespace BotCore {

Facts CallGlukkon::Preconditions() const
{
    Facts needs = mLever.mNeeds;
    needs.insert(needs.end(), {In(Who::Abe(), {PlaceKind::eLeverStand, mLever.mId}), ItIsThere(mGlukkon.mId, false)});
    return needs;
}

Facts CallGlukkon::ExpectedResult() const
{
    Facts changes = {ItIsThere(mGlukkon.mId)};
    if (mLever.mKind != Lever::Kind::eWheel)
    {
        changes.push_back(SwitchIs(mLever.mSwitch, mLever.mValueAfterPull));
    }
    std::transform(mLever.mHangs.begin(), mLever.mHangs.end(), std::back_inserter(changes), [](u32 thing) { return Changed(thing); });
    return changes;
}

Lines CallGlukkon::InputToPerform(const WorldView& view) const
{
    const Step called = Step::Until(ItIsThere(mGlukkon.mId));
    if (mLever.mKind == Lever::Kind::eWheel)
    {
        return {{Step::HoldUntil(Bot::Btn::eUp, called.mFact)}};
    }
    Lines lines = PullLever(Who::Abe(), mLever).InputToPerform(view);
    std::for_each(lines.begin(), lines.end(), [&called](Line& line) { line.push_back(called); });
    return lines;
}

void CallGlukkon::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Glukkon& glukkon : view.Glukkons().mAll)
    {
        for (const Lever& lever : glukkon.mCalledBy != 0 ? view.Levers() : std::vector<Lever>())
        {
            const bool turned = lever.mKind == Lever::Kind::eLever || lever.mKind == Lever::Kind::eWheel;
            const bool sets = lever.mSwitch == glukkon.mCalledBy || std::find(lever.mFollow.begin(), lever.mFollow.end(), SwitchIs(glukkon.mCalledBy, 1)) != lever.mFollow.end();
            // (its switch on, whoever turned it, it is there or it comes: what turns it off calls nobody)
            if (turned && sets && !view.IsTrue(SwitchIs(glukkon.mCalledBy, 1)))
            {
                offers.Add<CallGlukkon>(glukkon, lever);
            }
        }
    }
}

} // namespace BotCore
