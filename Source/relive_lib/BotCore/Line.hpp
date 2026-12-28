#pragma once

#include "../Bot/Ask/AskTypes.hpp"
#include "../Bot/Pilot.hpp"
#include "Facts.hpp"
#include "../Bot/NavGraph.hpp"
#include <functional>
#include <vector>

// One line of buttons, in the steps an action writes it in. A step is what one thing for the driven body is; the Runner turns a line
// into the Ask's LineStep list (Abe's Prim, or the Slig's own, SligPilot.hpp). The action says WHAT to press; whether and when is the game's.
// May know: Bot::Prim, Bot::LineStep. About 150 lines (Line.cpp: the conversion).
namespace BotCore {

static const s32 kUntilCap = 600; // search: a step that waits for a fact fails the try past this many turns

enum class Speak : u8
{
    eHello,
    eFollowMe,
    eWait,
    eWork,  // (the pad's fourth word and its sixth: only where the game has them is an action offered that says one)
    eAllYa,
    eSorry, // (Exoddus only)
};

// One fact to a function of the game as it is each turn
using LiveFact = std::function<std::function<bool()>(const Fact&)>;

struct Step final
{
    enum class Kind : u8
    {
        eMoveTo,  // end standing in that cell, by a gait (Abe) or the Slig's walk
        eFace,    // turn to the cell's side
        eSay,     // a speak key (Abe's GameSpeak)
        ePress,   // one key until the body starts something (the lever's pull, the shot, a chant)
        eHold,    // hold mBits (the chant key: a portal's opening, the possession's start; or a direction) for mFrames
        eUntil,   // wait with no key until the fact is true in the game (read each turn), at most mMaxFrames: else the try fails
        eHoldUntil, // hold mBits until the fact is true in the game (a chant until the Mudokon is through the portal), at most mMaxFrames: else the try fails
        eRunJump, // run to the cell's side and jump as he comes to it
        eByItsPilot, // what another body does in the middle of Abe's line (what he flies): its own pilot makes the step (mMade)
        eEdge,    // take one edge of the map as the map's kind says (a hop, a roll, a hoist, a lift: Bot::Prim by EdgeKind)
        eDriven,  // steered by mDrive, which looks at the game as the step begins
    };
    Kind mKind = Kind::eMoveTo;
    Cell mCell = -1;
    bool mLeft = false;
    Bot::Gait mGait = Bot::Gait::eWalk;
    u32 mBits = 0;       // ePress/eHold: the buttons (Bot::Btn)
    Speak mSpeak = Speak::eHello;
    bool mHasListener = false; // eSay: said to this Mudokon, which must wait for a word first (an Until before the key)
    u32 mListener = 0;
    Fact mFact;          // eUntil
    Facts mWhile;        // eHoldUntil of a Slig: the key is let go too as soon as one of these is no longer so
    s32 mMaxFrames = kUntilCap;
    s32 mEdge = -1;      // eEdge: the index into the map's edges; eHoldUntil: that of the drop he rolls off by
    s32 mFrames = 0;     // eHold: the frames the key is held
    bool mWalksOn = false; // eEdge: a walk on that floor comes next: he need not go to the edge's own cell first
    bool mHangs = false; // eEdge: he stays hanging from the ledge it ends on
    bool mRunsOn = false; // eEdge: he runs into it and out of it, with no stop on either side. eMoveTo by a roll: he comes up out of it at a run
    bool mWhereItEnds = false; // eMoveTo of a Slig: a run in towards the cell, over where it slides to a stand
    bool mEndsLow = false; // eMoveTo by a roll: he is crouched when it is done, also where he was there already
    std::shared_ptr<Bot::BodyStep> mDrive; // eDriven
    bool mKeen = false; // eMoveTo at a run: the keys are held while he lands or turns, and he comes out of that running
    bool mWalksIn = false; // eMoveTo by a roll: where it begins down climbs down a ledge, so he walks at the low ceiling before him, which ducks him
    Cell mRunUp = -1;     // eMoveTo by a roll: he runs up to this cell and goes down into the roll there with no stop (-1: from a stand)

    std::function<Bot::LineStep(const LiveFact&)> mMade; // eByItsPilot

    static Step MoveTo(Cell cell, Bot::Gait gait = Bot::Gait::eWalk);
    static Step Face(bool left);
    static Step RunJump(Cell takeOff, bool left);
    static Step Say(Speak what);
    // A word to a Mudokon that has to be waiting for one: the line waits for that first, so every word is said when it is heard
    static Step SayTo(Speak what, u32 mudId);
    static Step Press(u32 bits);
    static Step Hold(u32 bits, s32 frames);
    static Step Until(const Fact& fact, s32 maxFrames = kUntilCap);
    static Step HoldUntil(u32 bits, const Fact& fact, s32 maxFrames = kUntilCap);
    static Step HoldWhile(u32 bits, const Facts& facts, const Fact& until);
    static Step Edge(s32 edgeIndex, bool runsOn = false);
    static Step ByItsPilot(const std::function<Bot::LineStep(const LiveFact&)>& made)
    {
        Step step;
        step.mKind = Kind::eByItsPilot;
        step.mMade = made;
        return step;
    }
};

using Line = std::vector<Step>;
using Lines = std::vector<Line>; // the variants of one action, cheapest first

// Whether a line can hold an edge of this kind (the kinds with a Prim here; the others make Go not offered)
bool EdgeKindInLines(Bot::EdgeKind kind);
inline bool EdgeInLines(const Bot::NavEdge& edge) { return EdgeKindInLines(edge.mKind) || edge.mByAPlate; } // (a teleporter by its lever is an action of its own)

// The Ask's line for a line of steps of who: Abe's go through Bot::Prim, a held Slig's through SligPilot. An Until step reads the live game
// through `live`.
// The way along these edges of the map (the edges of one floor in a row are ONE move by the gait, the other kinds as the map says)
// isOpen: which of his own portals stand open now: by a run he goes on into those with no stop before them
Line WayLine(const Bot::NavGraph& map, const std::vector<s32>& edges, Bot::Gait gait, const std::function<bool(u32)>& isOpen = nullptr);
Bot::Prim RunJumpOf(const Bot::NavEdge& edge, bool ridden);
// The steps of one edge, each kind its own and all ending with Until (or HoldUntil) he stands in the edge's far cell
std::vector<Bot::LineStep> EdgeSteps(const Bot::NavEdge& edge, const Bot::NavNode& to, const LiveFact& live);
// Those of a held Slig; false: it can not do a step of it (SligLine.cpp)
bool SligSteps(const Line& line, const Bot::NavGraph& map, const LiveFact& live, std::vector<Bot::LineStep>& out);
std::vector<Bot::LineStep> ToAskLine(Who who, const Line& line, const Bot::NavGraph& map, const LiveFact& live);
std::function<bool()> SoOrNoLonger(const Fact& so, const Facts& others, const std::function<std::function<bool()>(const Fact&)>& live); // (LiveFacts.cpp)

// The walk is the step on to the cell where the other edge leaves the floor, from the side of it he stood on (WayLine.cpp)
bool CameAlong(const Bot::NavGraph& map, const Bot::NavEdge& walk, const Bot::NavEdge& off, Cell stood);

// How far to each side these lines take who does them along the floor of that cell (0: nowhere)
s32 ReachOf(const Bot::NavGraph& map, const Lines& lines, Cell from);

} // namespace BotCore
