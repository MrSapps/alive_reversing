#include "CallOff.hpp"
#include "LeadOn.hpp"

namespace BotCore {

Facts CallOff::Preconditions() const
{
    Facts needs = {In(Who::Abe(), {PlaceKind::eBeyond, mNumber}), StandsOn(mMud, mDrop.mFrom), mHello ? NobodyListens() : Following(mMud)};
    needs.insert(needs.end(), mHello ? 1 : 0, AtEase(mMud)); // (one that is sad or angry follows nobody)
    if (mLedTo >= 0)
    {
        needs.push_back(BidesOn(mMud, mLedTo));
    }
    return needs;
}

Lines CallOff::InputToPerform(const WorldView&) const
{
    Line line;
    if (mHello)
    {
        line = {Step::Say(Speak::eHello), Step::Until(Answered(mMud)), Step::SayTo(Speak::eFollowMe, mMud)};
    }
    line.push_back(Step::Until(WaitsAt(mMud, mDrop.mEdge)));
    line.push_back(Step::Say(Speak::eFollowMe));
    line.push_back(Step::Until(StandsOn(mMud, mDrop.mTo)));
    return {line};
}

std::string CallOff::Text() const
{
    return "Call Mudokon#" + std::to_string(mMud) + " off edge#" + std::to_string(mNumber) + (mHello ? "" : " (following)");
}

void CallOff::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Mudokon& mud : view.Mudokons())
    {
        for (std::size_t i = 0; mud.mAlive && !mud.mRescuedNow && i < view.DropsOfPath().size(); i++)
        {
            const Drop& drop = view.DropsOfPath()[i];
            if (drop.mEdge >= 0)
            {
                const bool elsewhere = mud.mCell >= 0 && view.StretchOf(mud.mCell) == drop.mFrom && view.ScreenOfCell(mud.mCell) != view.ScreenOfCell(drop.mEdge);
                offers.Add<CallOff>(mud.mId, static_cast<u32>(i), drop, true, elsewhere ? view.ScreenOfCell(drop.mEdge) : -1);
                // (one that follows walks after him while he goes round over another screen: it is told to wait first, Halt)
                const bool walksAfterHim = mud.mCell >= 0 && view.StretchOf(mud.mCell) == drop.mFrom && !view.IsTrue(In(Who::Abe(), {PlaceKind::eBeyond, static_cast<u32>(i)})) && Halt::HasTo(view, static_cast<u32>(i));
                if (!walksAfterHim)
                {
                    offers.Add<CallOff>(mud.mId, static_cast<u32>(i), drop, false);
                }
            }
        }
    }
}

} // namespace BotCore
