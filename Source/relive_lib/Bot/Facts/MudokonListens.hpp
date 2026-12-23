#pragma once

#include "../../Types.hpp"

// What a Mudokon that listens to Abe hears, and when it answers, asked of the bot's own picture of the world. The answers are the game's: each is a
// call of the function in AliveLibAO/MudokonListens that the Mudokon's brain calls too.
namespace Bot {

enum class MudokonWord : u8
{
    eHello,
    eFollowMe,
    eWait,
    eFart,
    eComfort, // a Mudokon of the same floor comforts it
    eOther,
};

class MudokonListens final
{
public:
    // It hears him: it looks his way, and he is within two of its cells (`distanceAcross` from it, its cell `gridCell` wide), or it can walk no
    // nearer to him
    static bool Listens(bool facingHim, s32 distanceAcross, s32 gridCell, bool blockedByAWall, bool atTheEndOfTheFloor);
    // The frames from his word to the Mudokon's answer, the least and the most it can be (a comfort draws between them; the frame after the
    // timer is the answer, so one more than the timer)
    static s32 LeastFramesBeforeItAnswers(MudokonWord word);
    static s32 MostFramesBeforeItAnswers(MudokonWord word);
    // It still waits for a word: it has stood idle for no more than a hundred and fifty frames, or it stands between two cameras (where it does not give up)
    static bool StillWaits(s32 idleFrames, bool betweenCameras);
};

} // namespace Bot
