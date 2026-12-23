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
    // The brain a Mudokon listens to Abe by (its index in the table of brains, Mudokon::Brain_10_ListeningToAbe)
    static constexpr s16 kBrain = 10;
    // The brain it runs into an opened bird portal by (Mudokon::Brain_12_Escape; FindBirdPortal changes to it)
    static constexpr s16 kEscapeBrain = 12;
    // The sub-states of that brain, named by what the Mudokon does in them
    enum Sub : s16
    {
        eStart = 0,           // sets itself up, then turns to him
        eTurnsAndGreets = 1,  // turns to him and says its own hello
        eWalksToHim = 2,      // walks to where he stands (after "follow me" from the next state), then stands by him
        eStandsByHim = 3,     // stands by him and waits for a word; walks after him once he is more than two cells off
        eWalksAfterHim = 4,
        eRunsAfterHim = 5,
        eWaitsForAWord = 6,   // idle and facing him, waits for a word (150 idle frames, on the screen, with at most one Mudokon alerted)
        eTurnsRunning = 7,
        eStopsForAWait = 8,
        eRefuses = 9,
        eAnswersOkay = 10,    // its answer to "follow me" or "wait": goes on to the state it came from or was told to (field_1B0)
        eAnswersHello = 11,
        eLaughs = 12,
        eAnswersComfort = 13,
        eSaysDunno = 14,
        eSaysAngry = 15,
        eFarts = 16,
        eWhistlesHigh = 17,
        eWhistlesLow = 18,
        eGivesUp = 19         // crouches and goes back to its work
    };

    // It waits for a word: standing idle, facing him, in the state that takes one. Only then is a word he says heard (a word said while it greets, answers
    // or walks is lost).
    static bool WaitsForAWord(s16 brain, s16 sub, bool idle, bool facingHim);
    // It is with him: stands by him, walks or runs after him, or has just said okay to "follow me" and goes on to stand by him; or runs into the portal
    // his chant opened (it was with him, and goes on). Not when it gives up.
    static bool ComesWithHim(s16 brain, s16 sub, s16 goesOnTo);
    // How near, in its cells, Abe must come for it to stop walking to him and listen
    static constexpr s32 kCellsNearEnoughToListen = 2;

    // It hears Abe's word: it looks his way, and he is near enough, or it can walk no nearer (a wall or the end of the floor)
    static bool Listens(bool facingHim, bool nearEnough, bool blockedByAWall, bool atTheEndOfTheFloor);
    // Speech reaches it: it is in the camera Abe is in and not deaf (Mudokon::LastGameSpeak)
    static bool HearsSpeech(bool inCurrentCamera, bool deaf);
    // It answers a hello it hears: no Mudokon is alerted already and it is the one nearest Abe (Brain_10_ListeningToAbe)
    static bool AnswersAHello(s32 alertedMudokons, bool nearestToAbe);
    // It is still waiting for a word: it has not stood idle too long, or it stands between two cameras (where it does not give up)
    static bool StillWaits(s32 idleFrames, bool betweenCameras);
};

} // namespace AO
