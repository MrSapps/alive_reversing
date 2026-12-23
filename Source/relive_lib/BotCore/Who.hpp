#pragma once

#include "../Types.hpp"

// Who the pad drives. An action has a WHO: the same Walk, PullLever and Shoot are Abe's or those of the Slig he holds.
// May know: nothing of the game; two values.
namespace BotCore {

struct Who final
{
    enum class Kind : u8
    {
        eAbe,
        eSlig, // a Slig Abe has taken over (a possession), by the id of its TLV
    };
    Kind mKind = Kind::eAbe;
    u32 mId = 0; // eSlig: the Slig's id (camera x 1000 + TLV index, as Bot::Entity::mId)

    static Who Abe()
    {
        return {};
    }
    static Who Slig(u32 id)
    {
        return {Kind::eSlig, id};
    }
    bool operator==(const Who& rhs) const
    {
        return mKind == rhs.mKind && mId == rhs.mId;
    }
};

} // namespace BotCore
