#include "Bring.hpp"

namespace BotCore {

Lines Bring::Do(const View&) const
{
    return {{Step::Say(Speak::eHello), Step::Until(Answered(mMud)), Step::SayTo(Speak::eFollowMe, mMud), Step::Until(ComesBy(mMud, mLever)), Step::Say(Speak::eWait), Step::Until(WaitsBy(mMud, mLever))}};
}

void Bring::Find(const View& view, Offers& offers)
{
    const auto screenOf = [&view](Cell cell) {
        const Bot::NavNode& node = view.Map().Nodes()[static_cast<std::size_t>(cell)];
        return view.Map().CameraOf(node.mX, node.mY);
    };
    for (const Mudokon& mud : view.Mudokons())
    {
        for (const Lever& lever : view.Levers())
        {
            if (mud.mAlive && !mud.mRescuedNow && mud.mCell >= 0 && lever.mKind == Lever::Kind::eLever && !lever.mStands.empty() && screenOf(lever.mStands[0].mCell) == screenOf(mud.mCell))
            {
                offers.Add<Bring>(mud.mId, lever.mId);
            }
        }
    }
}

} // namespace BotCore
