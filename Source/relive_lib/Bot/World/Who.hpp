#pragma once

#include "../../Types.hpp"

// Who the pad drives. An action has a WHO: the same Walk, PullLever and Shoot are Abe's or those of the Slig he holds.
// May know: nothing of the game; two values.
namespace BotCore {

struct Who final
{
    // (of the bodies a chant takes over only one is driven at a time: whose it is, is the id of its TLV)
    enum class Kind : u8
    {
        eAbe,
        eSlig,    // on foot, with its trousers
        eFlier,   // a flying Slig
        eFart,    // what a brew lets him steer
        eGlukkon,
        eNaked,   // a Slig without its trousers
    };
    Kind mKind = Kind::eAbe;
    u32 mId = 0; // whose it is (camera x 1000 + TLV index, as Bot::Entity::mId; Abe and his fart: 0)

    static Who Abe()
    {
        return {};
    }
    static Who Slig(u32 id)
    {
        return {Kind::eSlig, id};
    }
    static Who Glukkon(u32 id)
    {
        return {Kind::eGlukkon, id};
    }
    bool operator==(const Who& rhs) const
    {
        return mKind == rhs.mKind && mId == rhs.mId;
    }
};

} // namespace BotCore
