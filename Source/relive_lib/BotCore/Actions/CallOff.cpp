#include "CallOff.hpp"

namespace BotCore {

Facts CallOff::Needs() const
{
    return {In(Who::Abe(), {PlaceKind::eBeyond, mNumber}), StandsOn(mMud, mDrop.mFrom), mHello ? NobodyListens() : Following(mMud)};
}

Lines CallOff::Do(const View&) const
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

void CallOff::Find(const View& view, Offers& offers)
{
    for (const Mudokon& mud : view.Mudokons())
    {
        for (std::size_t i = 0; mud.mAlive && !mud.mRescuedNow && i < view.DropsOfPath().size(); i++)
        {
            const Drop& drop = view.DropsOfPath()[i];
            if (drop.mEdge >= 0)
            {
                if (mud.mCell < 0 || view.StretchOf(mud.mCell) != drop.mFrom || view.ScreenOfCell(mud.mCell) == view.ScreenOfCell(drop.mEdge)) // (it hears him on its own screen only; from another it is led on first: LeadOn)
                {
                    offers.Add<CallOff>(mud.mId, static_cast<u32>(i), drop, true);
                }
                offers.Add<CallOff>(mud.mId, static_cast<u32>(i), drop, false);
            }
        }
    }
}

} // namespace BotCore
