#include "Bring.hpp"

namespace BotCore {

Lines Bring::InputToPerform(const WorldView&) const
{
    return {{Step::Say(Speak::eHello), Step::Until(Answered(mMud)), Step::SayTo(Speak::eFollowMe, mMud), Step::Until(ComesBy(mMud, mLever)), Step::Say(Speak::eWait), Step::Until(WaitsBy(mMud, mLever))}};
}

void Bring::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Mudokon& mud : view.Mudokons())
    {
        for (const Lever& lever : view.Levers())
        {
            if (mud.mAlive && !mud.mRescuedNow && mud.mCell >= 0 && lever.mKind == Lever::Kind::eLever && !lever.mStands.empty() && view.ScreenOfCell(lever.mStands[0].mCell) == view.ScreenOfCell(mud.mCell))
            {
                offers.Add<Bring>(mud.mId, lever.mId);
            }
        }
    }
}

} // namespace BotCore
