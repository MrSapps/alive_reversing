#pragma once

#include "../Ask/AskTypes.hpp"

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
    static s32 TriesOf(const Bot::Starts& starts);
    // The frames he must stay unhurt after the goal: the same in every stage
    static s32 Tail();
    // The frames he must stay unhurt where he stops on a way to wait: what he waits for may take as long
    static s32 Stay();
    // Tries one ask of a stage may make
    static s32 TriesOf(s32 stage);
    // Every start tried stopped alike before the line began (he was hurt standing), by a kept fact in the first frame, or in the same step the same number of
    // turns after its start whatever the start (then it is no matter of timing): a wider span of starts can not
    // help, the action itself is wrong
    static bool TheGameStoppedIt(const Bot::Answer::Stop& stop);
    static bool TheGameSaidNo(Bot::StopKind kind);
    static bool IsFault(const Bot::Answer& answer);
    // Where the wait of the steps [begins, ends) of the line ran out with nothing the matter with him, for every start that got as far as those steps and at
    // least two of them, when they all say the same place: that stop (else null). A start that ended before those steps says nothing of them
    static const Bot::Answer::Stop* WhereTheWaitRanOut(const Bot::Answer& answer, s32 begins, s32 ends);
    // A kept fact broke while he still stood, in the same frame whatever the start: it ends by itself and nothing he does has a part in it. That frame, else -1
    static s32 EndsByItself(const Bot::Answer& answer);
};

} // namespace BotCore
