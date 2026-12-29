#pragma once

#include "../Ask/Checkpoint.hpp"
#include "../Ask/AskTypes.hpp"
#include "../Planner/Plan.hpp"
#include <functional>
#include <string>
#include <vector>

class BaseMap;

namespace Bot
{
class NavGraph;
}

// The way back out of a place that turned out to be a trap. A line that took him where the map has no way back from (a portal, a drop), or through a well (it throws him:
// what is where he comes down he can not look at first), is only as good as what he can do there. The world from before each such line is kept; when nothing goes on
// any more he is put back before the last of them. Creatures ended him beyond it: they are owed, the action that took him there needs them changed first (fed, drawn
// off, shot), and he goes again. Nobody did: that passage is shut. And when nothing is left that way either, it was not the passage but what he did: the passages are open
// again, and that action is a never from where he was before it. Where what is owed leaves him nothing at all to do before that passage, it is shut after all, and he is there once
// more. A try the size of a room, in the real game.
// May know: the map's ways (WorldView), the world before the line (Checkpoint), what a never is (Plan).
namespace BotCore {

class WorldView;
class AskPort;

class WayBack final
{
public:
    // After a line: where he was before it and is now, the action it was of, and the world from before it (asked for only when it is kept)
    void Note(const WorldView& view, Cell before, Cell now, const std::string& action, const std::function<Bot::Checkpoint()>& world);
    // He comes into a path (or is put back in it): the door is a passage too, one with a way back. What ends him beyond it the first action after it owes
    void Begin(Bot::Checkpoint world) { mPassages.push_back({-1, true, {}, std::move(world), mShut, mOwed.size()}); }
    // The same with the world as it is now, and what is owed there
    std::vector<Never> Begin(BaseMap& map, const WorldView& view, AskPort& game);
    // A line was played: the world from before it, what it was of and where he stood, kept until the next one is
    void Keep(Bot::Checkpoint world, const std::string& action, Cell from) { mLine = {std::move(world), action, from, true, mLine.mNumber + 1}; mOwing = {}; }
    bool KeepsALine() const { return mLine.mHere; }
    Bot::Checkpoint TakeLine();
    // He is dead: the world from before the last line that was played is loaded, and that line is a never from there under who ended him. False when there is none
    bool GoBackFromHisEnd(BaseMap& map, const WorldView& view, const Bot::Answer::Stop& by, std::string& what) { return Load(map, ChooseAfterHisEnd(view, by, what)); }
    // The choice of it alone, with nothing loaded (public for the unit tests)
    bool ChooseAfterHisEnd(const WorldView& view, const Bot::Answer::Stop& by, std::string& what);
    // Nothing goes on: the world from before the last passage is loaded; who stopped him beyond it is owed, or the passage shut in the map, or what took him through it
    // is a never. With no passage to blame and things that hurt all around him since the last line (hurtBy: creatures or not), that line is taken back. False when there is none
    bool GoBack(BaseMap& map, Bot::NavGraph& nav, const std::vector<Never::Stopper>& stoppedBy, const std::vector<Never::Stopper>& hurtBy, std::string& what) { return Load(map, Choose(nav, stoppedBy, what, hurtBy)); }
    // The choice of it alone, with nothing loaded (public for the unit tests)
    bool Choose(Bot::NavGraph& nav, const std::vector<Never::Stopper>& stoppedBy, std::string& what, const std::vector<Never::Stopper>& hurtBy = {});
    // What is owed on this path: a never each, with the screen each creature is on in the world he was put back to
    std::vector<Never> Owed(const WorldView& view);
    // Who is owed and is on no screen (a thing, not a creature) is known by its state from here on (public for the unit tests)
    void KeyTheThings(AskPort& game);
    // That load takes some turns
    bool Loading(BaseMap& map, bool betweenFrames);
    // Another path: nothing of this one is left but the count
    void Clear() { *this = WayBack(mTaken); }
    explicit WayBack(s32 taken = 0) : mTaken(taken) {}
    s32 Taken() const { return mTaken; }
    // The world he was last put back to: its frame, and whether it is still being put back
    u32 BackTo() const { return mLoaded.mFrame; }
    bool IsLoading() const { return mLoaded.IsLoading(); }
    // The last edge of the way from one cell to the other that no way leads back over (-1: none, or he can go back; public for the unit tests). With blind: else the last well or drop of it, and which of the two it is
    // Played: he has gone that way, and the world may have changed behind him (the lift he rode is away): the way he came by is looked for through such things too
    static s32 PassageOf(const WorldView& view, Cell before, Cell now, bool* blind = nullptr, bool played = false);

private:
    struct Passage final
    {
        s32 mEdge = -1;
        bool mBlind = false; // it has a way back: never shut, only owed
        Never mTook; // what took him through it, and where he was before it
        Bot::Checkpoint mWorld;
        s32 mShutThen = 0; // (a door) how many passages were shut when its world was kept
        std::size_t mOwedThen = 0; // and how many debts there were
        s32 mOfLine = 0; // its world is the one from before that line (Line::mNumber; 0: another moment's)
    };
    bool Load(BaseMap& map, bool chosen);
    bool ChooseAnotherAction(Bot::NavGraph& nav, std::string& what);
    bool ChooseWalledIn(const std::vector<Never::Stopper>& hurtBy, std::string& what);
    bool TakeBackTheLine(const std::vector<Never::Stopper>& under);
    bool ShutsWhatOwes(Bot::NavGraph& nav, std::string& what);
    std::string DropTheDebtsSince(const Passage& door);
    // The last line that was played
    struct Line final
    {
        Bot::Checkpoint mWorld;
        std::string mAction;
        Cell mFrom = -1;
        bool mHere = false; // (else its world is a passage's: it took him through one)
        s32 mNumber = 0;
    };
    Line mLine;
    // The passage that has the world from before the last line (end: the line has it itself, or it is kept no more)
    std::vector<Passage>::iterator PassageOfTheLine();
    // The passage he was put back before for the creatures owed beyond it, while he has done nothing since
    struct Owing final
    {
        s32 mEdge = -1; // (-1: none, or a door, or one with a way back: those are never shut)
        std::size_t mOwedThen = 0;
        std::size_t mPassagesThen = 0;
    };
    Owing mOwing;
    s32 mDeaths = 0; // on this path
    std::vector<Never> mOwed;
    s32 mTimesOwed = 0; // on this path
    s32 mShut = 0; // on this path: the passages that are shut
    s32 mOthers = 0; // on this path: how often what he did was the trap, not the passage
    s32 mWalledIn = 0; // on this path: how often a line was taken back for what walled him in
    std::vector<Passage> mPassages;
    Bot::Checkpoint mLoaded;
    Never mTookFrom; // what he did first in the world that is in mLoaded, before it was
    s32 mTaken = 0;
};

} // namespace BotCore
