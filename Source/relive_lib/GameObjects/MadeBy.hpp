#pragma once

#include "BaseGameObject.hpp"

// What made something that hurts (the mine of an explosion, the electric wall of an electrocution), by its ids: that is what hurt (BaseAliveGameObject::HurtBy) and
// what can be done away with. Read by nothing in the game and not saved
struct MadeBy final
{
    ReliveTypes mType = ReliveTypes::eNone;
    Guid mId;
    Guid mTlvId;
};
