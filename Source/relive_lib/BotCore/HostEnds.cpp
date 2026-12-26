#include "Host.hpp"
#include "GamePort.hpp"
#include "Owner.hpp"
#include "View.hpp"

// Where the run ends before its goal: a play that was not its try, a bot that is stuck for good; and where it only looks like the end: Abe is dead in play.
namespace BotCore {

// The run ends here, stuck: the reason is in the log and the report
void Host::End(const std::string& why)
{
    Log("[core] " + why);
    mWhy = "core: " + why;
    mState = State::eStuck;
    mOwner.reset();
}

// A play that was not its try: the run ends. He is dead: a trap like any other, the line that was his end was one too far. The world from before it is put back
// and the line is a never from there, until who ended him is another
bool Host::IsOver(BaseMap& map, const View& view)
{
    if (!RewindFault().empty())
    {
        End("FAULT: rewind: " + RewindFault());
        return true;
    }
    if (mAbe->mMove != Bot::Move::eDead)
    {
        return false;
    }
    std::string line;
    if (!mWayBack.GoBackFromHisEnd(map, view, WhoEndedHim(), line))
    {
        End("stuck: Abe is dead" + line);
        return true;
    }
    Log("[core] Abe is dead" + line);
    DropTheQueued();
    mOwner.reset();
    mCellBefore = -1;
    return true;
}

// He is stuck: back to before the last passage he took. Where none is left and what was tried there was the end of him (a swarm that is on his heels) he lives, but the
// line that took him there was one too far all the same: back to before that one
bool Host::IsPutBack(BaseMap& map, Bot::NavGraph& nav, const View& view)
{
    std::string what;
    if (mWayBack.GoBack(map, nav, mOwner->StoppedBy(view), what))
    {
        Log("[core] a trap: back to before he took the " + what);
        mOwner.reset();
        mCellBefore = -1;
        return true;
    }
    const Bot::Answer::Stop by = Owner::WhoEndsHim(mOwner->TheRunner().Nevers());
    if (by.mBy == ReliveTypes::eNone || !mWayBack.GoBackFromHisEnd(map, view, by, what))
    {
        return false;
    }
    Log("[core] all that is left is the end of him" + what);
    DropTheQueued();
    mOwner.reset();
    mCellBefore = -1;
    return true;
}

} // namespace BotCore
