#include "Host.hpp"
#include "../Ask/GamePort.hpp"
#include "Owner.hpp"
#include "../World/WorldView.hpp"
#include "../../BaseMap.hpp"
#include "../../GameObjects/BaseGameObject.hpp"

// Where the run ends before its goal: a play that was not its try, a bot that is stuck for good; and where it only looks like the end: Abe is dead in play.
namespace BotCore {

// One turn, and its pad into the film. A turn in a try's world, or in one that is being put back, is no turn of the game that is kept
void Host::Turn(BaseMap& map, bool betweenFrames)
{
    TakeTurn(map, betweenFrames);
    if (!Trying() && !mWayBack.IsLoading() && (betweenFrames || map.GetActiveModal()))
    {
        mFilm.Note(sGnFrame, PadNow(), !betweenFrames);
    }
}

// He goes on from a world of before: what was played since is in no film, and the owner begins anew
void Host::PutBack()
{
    mFilm.CutTo(mWayBack.BackTo());
    mOwner.reset();
    mCellBefore = -1;
}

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
bool Host::IsOver(BaseMap& map, const WorldView& view)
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
    PutBack();
    return true;
}

} // namespace BotCore
