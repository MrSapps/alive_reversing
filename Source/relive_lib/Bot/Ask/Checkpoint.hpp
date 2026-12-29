#pragma once

#include "../../Types.hpp"
#include <memory>

class BaseMap;

namespace Bot {

// The whole world at one moment, kept in memory: a quicksave the bot owns. Loading it puts the world back exactly
// (see StateHash and the restore_check automation command), which is how the bot tries something and takes it back.
// The game's own quicksave, the one dying goes back to, is left as it was.
class Checkpoint final
{
public:
    Checkpoint();
    ~Checkpoint();
    Checkpoint(Checkpoint&&) noexcept;
    Checkpoint& operator=(Checkpoint&&) noexcept;

    // Whether the world can be saved right now: between frames, Abe alive, no camera change under way
    static bool CanSave(BaseMap& map);
    // Why not, 0 when it can: 1 electrocution, 2 slap lock ghost, 3 AO grenade, 4 no live controlled character, 5 camera swapper,
    // 6 camera change, 7 a restore pending, 8 a modal, 9 AO's ender of the game
    static s32 CantSaveReason(BaseMap& map);
    // Nothing dead waits for the end of the frame to go. Save takes it out at once, and what is made before the frame ends then gets another place in the game's
    // list than without the save. So the world he plays in is saved only when this is true (in a try's world it does not matter)
    static bool TheDeadAreGone();
    void Save(BaseMap& map);
    // Starts putting the world back: it takes a few main loop iterations, until Loading() is false
    void Load(BaseMap& map);
    // True while a Load is under way. Once it is over the game's own quicksave is put back.
    bool Loading(BaseMap& map, bool betweenFrames);
    // The same, only asked
    bool IsLoading() const { return mLoading; }

    u32 mFrame = 0;

private:
    struct Data;
    std::unique_ptr<Data> mData;
    bool mLoading = false;
};

} // namespace Bot
