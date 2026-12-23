#pragma once

#include "../../Bot.hpp"
#include <string>

namespace BotAe {

// What the pieces of Update hand on to each other within a frame: made by one piece, read by the pieces behind it
struct UpdateNotes final
{
    bool mGivenUpDied = false;   // made by FindWhetherAMudokonGivenUpOnDied
    bool mFated = false;   // made by FindWhetherAMudokonDiedThatDiesWhateverHeDoes
    bool mWrittenOff = false;   // made by FindWhetherTheWayOutWroteMudokonsOff
    std::string mSligs;   // made by NoteWhichSligsAndSlogsAreAbout
    s32 mAwake = 0;   // made by NoteWhichSligsAndSlogsAreAbout
};

} // namespace BotAe
