#pragma once

#include "../Actions/Action.hpp"
#include <map>

// The lines of an action, made once for a view and handed on while a turn of the Runner lasts. The Runner asks an action for its lines many times
// in a turn (to count its ways, to take one, to see how one that failed began), and a Go reckons every way of the map for them each time.
// Only for an action whose lines are of the view and the map alone (Action::LinesAreOfTheViewAlone), only for the view of the turn, and only while
// what the Runner has taught that view (bars, dear edges, places apart or nearer) is as it was; the Runner forgets them when the map learns a way
// or the actions are offered anew. Speed only: what comes out is what Do gives.
// May know: Action, WorldView.
namespace BotCore {

class LinesOnce final
{
public:
    // While it lives the lines made for this view are kept
    class Turn final
    {
    public:
        Turn(LinesOnce& once, const WorldView& view);
        ~Turn();
        Turn(const Turn&) = delete;
        Turn& operator=(const Turn&) = delete;

    private:
        LinesOnce& mOnce;
        const WorldView* mBefore;
    };
    Lines Of(const Action& action, const WorldView& view);
    void Forget() { mMade.clear(); }

private:
    const WorldView* mView = nullptr; // the view of the turn under way (none: nothing is kept)
    u32 mLearned = 0;            // WorldView::LearnedTimes when they were made
    std::map<const Action*, Lines> mMade;
};

} // namespace BotCore
