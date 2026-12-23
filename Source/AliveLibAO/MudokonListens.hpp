#pragma once

#include "../relive_lib/Types.hpp"

namespace AO {

// What a Mudokon that listens to Abe (Mudokon::Brain_10_ListeningToAbe) hears and when it answers: the game's own numbers and decisions, called by its
// brain and by the bot on its own picture of the world.
class MudokonListens final
{
public:
    // The frames from hearing Abe's word to its answer: it waits its timer (set here) and answers on the frame after it (sGnFrame > timer)
    static constexpr s32 kFramesBeforeItAnswers = 20;
    // The same for a fart, and for the one that answers to a comfort (the least of a draw of it up to the most)
    static constexpr s32 kFramesBeforeItAnswersAFart = 30;
    static constexpr s32 kLeastFramesBeforeItAnswersAComfort = 22;
    static constexpr s32 kMostFramesBeforeItAnswersAComfort = 30;
    // The frames it waits, doing nothing, for a word before it gives up and goes back to its scrubbing or its chant (counted only while it stands idle)
    static constexpr s32 kIdleFramesBeforeItGivesUp = 150;
    // How near, in its cells, Abe must come for it to stop walking to him and listen
    static constexpr s32 kCellsNearEnoughToListen = 2;

    // It hears Abe's word: it looks his way, and he is near enough, or it can walk no nearer (a wall or the end of the floor)
    static bool Listens(bool facingHim, bool nearEnough, bool blockedByAWall, bool atTheEndOfTheFloor);
    // It is still waiting for a word: it has not stood idle too long, or it stands between two cameras (where it does not give up)
    static bool StillWaits(s32 idleFrames, bool betweenCameras);
};

} // namespace AO
