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
static const s32 kHoldCap = 150;  // search: a held key (a chant, a walk on through an exit) ends with the line at the latest here; the game's own end is the Until after it

enum class Speak : u8
{
    eHello,
    eFollowMe,
    eWait,
};

struct Step final
{
    enum class Kind : u8
    {
        eMoveTo,  // end standing in that cell, by a gait (Abe) or the Slig's walk
        eFace,    // turn to the cell's side
        eSay,     // a speak key (Abe's GameSpeak)
        ePress,   // one key until the body starts something (the lever's pull, the shot, a chant)
        eChant,   // hold mBits (the chant key: a portal's opening, the possession's start; or a direction) for mFrames
        eUntil,   // wait with no key until the fact is true in the game (read each turn), at most mMaxFrames: else the try fails
        eHoldUntil, // hold mBits until the fact is true in the game (a chant until the Mudokon is through the portal), at most mMaxFrames: else the try fails
        eEdge,    // take one edge of the map as the map's kind says (a hop, a roll, a hoist, a lift: Bot::Prim by EdgeKind)
    };
    Kind mKind = Kind::eMoveTo;
    Cell mCell = -1;
    bool mLeft = false;
    Bot::Gait mGait = Bot::Gait::eWalk;
    u32 mBits = 0;       // ePress/eChant: the buttons (Bot::Btn)
    Speak mSpeak = Speak::eHello;
    bool mHasListener = false; // eSay: said to this Mudokon, which must wait for a word first (an Until before the key)
    u32 mListener = 0;
    Fact mFact;          // eUntil
    s32 mMaxFrames = kUntilCap;
    s32 mEdge = -1;      // eEdge: the index into the map's edges
    s32 mFrames = 0;     // eChant: the frames the key is held

    static Step MoveTo(Cell cell, Bot::Gait gait = Bot::Gait::eWalk);
    static Step Face(bool left);
    static Step Say(Speak what);
    // A word to a Mudokon that has to be waiting for one: the line waits for that first, so every word is said when it is heard
    static Step SayTo(Speak what, u32 mudId);
    static Step Press(u32 bits);
    static Step Chant(s32 frames = kHoldCap);
    static Step Hold(u32 bits, s32 frames);
    static Step Until(const Fact& fact, s32 maxFrames = kUntilCap);
    static Step HoldUntil(u32 bits, const Fact& fact, s32 maxFrames = kUntilCap);
    static Step Edge(s32 edgeIndex);
};

using Line = std::vector<Step>;
using Lines = std::vector<Line>; // the variants of one action, cheapest first

// Whether a line can hold an edge of this kind (the kinds with a Prim here; the others make Go not offered)
bool EdgeKindInLines(Bot::EdgeKind kind);

// The Ask's line for a line of steps of who: Abe's go through Bot::Prim, a held Slig's through SligPilot. An Until step reads the live game
// through `live` (one fact to a function of the game as it is each turn).
using LiveFact = std::function<std::function<bool()>(const Fact&)>;
// The way along these edges of the map (the edges of one floor in a row are ONE move by the gait, the other kinds as the map says)
Line WayLine(const Bot::NavGraph& map, const std::vector<s32>& edges, Bot::Gait gait);
// The steps of one edge, each kind its own and all ending with Until (or HoldUntil) he stands in the edge's far cell
std::vector<Bot::LineStep> EdgeSteps(const Bot::NavEdge& edge, const Bot::NavNode& to, const LiveFact& live);
std::vector<Bot::LineStep> ToAskLine(Who who, const Line& line, const Bot::NavGraph& map, const LiveFact& live);

} // namespace BotCore
