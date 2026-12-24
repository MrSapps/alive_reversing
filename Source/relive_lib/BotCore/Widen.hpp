#pragma once

#include "../Bot/Ask/AskTypes.hpp"

// How one action's line is asked about when nothing passes: the same line at starts 0..W, then the starts widen (W, 2W, 4W ... each stage goes on
// where the last ended); the last two once more at a finer step (a gap may be shorter than the coarse step) and every variant of the line is tried again at the new starts. The tail W after the goal stays the same. A never is
// kept only after the last stage. A start he cannot stand until is not offered: the try fails as hurt while he stands (Stop::mPrim -1).
// May know: the Ask types. About 80 lines (Widen.cpp).
namespace BotCore {

struct Widen final
{
    static s32 Stages();
    // The starts of a stage: the first stage 0..W, a later one from where the one before ended
    static Bot::Starts StartsOf(s32 stage);
    // The frames he must stay unhurt after the goal: the same in every stage
    static s32 Tail();
    // The frames he must stay unhurt where he stops on a way to wait: what he waits for may take as long
    static s32 Stay();
    // Tries one ask of a stage may make
    static s32 TriesOf(s32 stage);
    // The steps of a line that decided a failed ask: every start tried stopped in them (the first mPrim + 1 steps of the line, the longest over the
    // stops); empty when one did not (he was hurt standing, the line was over): nothing may be skipped after it. The same steps (same gait, same
    // buttons) play the same way from the same start, so a line that begins with them fails the same.
    static std::vector<std::string> FailedPrefix(const std::vector<Bot::LineStep>& line, const Bot::Answer& answer);
    // Every start tried stopped alike before the line began (he was hurt standing), by a kept fact in the first frame, or in the same step the same number of
    // turns after its start whatever the start (then it is no matter of timing): a wider span of starts can not
    // help, the action itself is wrong
    static bool TheGameStoppedIt(Bot::StopKind kind);
    static bool TheGameSaidNo(Bot::StopKind kind);
    static bool IsFault(const Bot::Answer& answer);
};

} // namespace BotCore
