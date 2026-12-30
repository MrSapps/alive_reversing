#include "Soothe.hpp"

namespace BotCore {

Facts Soothe::ExpectedResult() const
{
    Facts changes = {AtEase(mMud), Fact{NobodyListens().mKey, 0}};
    changes.insert(changes.end(), mCalls ? 1 : 0, Following(mMud));
    return changes;
}

Lines Soothe::InputToPerform(const WorldView&) const
{
    Line line = {Step::Say(Speak::eHello), Step::Until(Answered(mMud)), Step::SayTo(Speak::eSorry, mMud), Step::Until(AtEase(mMud))};
    if (mCalls)
    {
        line.insert(line.end(), {Step::SayTo(Speak::eFollowMe, mMud), Step::Until(Following(mMud))});
    }
    return {line};
}

void Soothe::Find(const WorldView& view, PossibleActions& offers)
{
    for (const Mudokon& mud : view.Mudokons())
    {
        for (const bool calls : mud.mAlive && mud.mUpset ? std::vector<bool>{false, true} : std::vector<bool>())
        {
            offers.Add<Soothe>(mud.mId, calls);
        }
    }
}

} // namespace BotCore
