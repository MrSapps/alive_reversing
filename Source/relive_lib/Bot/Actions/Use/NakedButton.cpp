#include "NakedButton.hpp"
#include "PullLever.hpp"
#include "../../Moves/NakedPilot.hpp"
#include <algorithm>
#include <cstdlib>
#include <iterator>

namespace BotCore {

static const s32 kItsFloor = 40; // search: the button is no higher over the floor it crawls on

Facts NakedButton::Preconditions() const
{
    Facts needs = {In(Who::Abe(), {PlaceKind::eSligScreen, mNaked.mId})};
    std::transform(mNaked.mOrbs.begin(), mNaked.mOrbs.end(), std::back_inserter(needs), [](u32 orb) { return Dead(orb); });
    return needs;
}

Facts NakedButton::ExpectedResult() const
{
    return PullLever(Who::Abe(), mButton).ExpectedResult();
}

Lines NakedButton::InputToPerform(const WorldView&) const
{
    Step step;
    step.mKind = Step::Kind::eDriven;
    step.mDrive = NakedPilot::PressIt(mButton.mX, mButton.mSwitch, mButton.mValueAfterPull);
    return {{step, Step::Until(ChantOver())}};
}

void NakedButton::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Lever& button : view.Naked().mButtons)
    {
        const NakedHere::One* nearest = nullptr;
        for (const NakedHere::One& naked : view.Naked().mAll)
        {
            const bool level = std::abs(naked.mY - button.mY) <= kItsFloor && naked.mScreen == view.Map().CameraOf(button.mX, naked.mY);
            nearest = level && (!nearest || std::abs(naked.mX - button.mX) < std::abs(nearest->mX - button.mX)) ? &naked : nearest;
        }
        if (nearest)
        {
            offers.Add<NakedButton>(*nearest, button);
        }
    }
}

} // namespace BotCore
