#pragma once
#include "../Pilot.hpp"
#include "../Domain.hpp"
#include "../FollowBelow.hpp"
#include "../OpenPiece.hpp"
#include "../World.hpp"
#include "../ZCrossing.hpp"
#include <algorithm>
#include <array>
#include <functional>
#include <map>
#include <memory>
#include <string>

namespace BotAe {

class Bot;

struct TaskStep final
{
    enum class Kind : u8
    {
        ePrim,
        eDone,
        eFailed,
    };
    Kind mKind = Kind::eDone;
    Prim mPrim;
    std::string mWhy;
    // What mWhy is, by its beginning (kept when a step is passed on as it is), and what it says anywhere in it (FailFlag: kept
    // by a failure that wraps another's)
    FailWhy mFail = FailWhy::eOther;
    u32 mFlags = 0;

    static TaskStep Do(const Prim& prim)
    {
        TaskStep s;
        s.mKind = Kind::ePrim;
        s.mPrim = prim;
        return s;
    }
    static TaskStep Done()
    {
        return {};
    }
    static TaskStep Failed(const std::string& why, FailWhy fail = FailWhy::eOther, u32 flags = 0)
    {
        TaskStep s;
        s.mKind = Kind::eFailed;
        s.mWhy = why;
        s.mFail = fail;
        s.mFlags = flags;
        return s;
    }
    // A failure whose text has another's in it: it says what that one did
    static TaskStep Failed(const std::string& why, const TaskStep& inner)
    {
        return Failed(why, FailWhy::eOther, inner.mFlags);
    }
    // The same failure, as it is
    static TaskStep Failed(const TaskStep& inner)
    {
        TaskStep s = inner;
        s.mKind = Kind::eFailed;
        return s;
    }
};

// What a way not found says when a lift away from a stop on the frontier is in the way (Bot: held until the lifts move)
static const char kLiftAway[] = " (a lift is away)";

// One action of a plan, carried out a Prim at a time. Next is asked whenever Abe has finished the last Prim: it
// looks at the world as it is then, so a task can be started again from anywhere after a rewind.
class Task
{
public:
    virtual ~Task() = default;
    virtual std::string Name() const = 0;
    // lastFailed: why the Prim it gave last failed, or empty
    virtual TaskStep Next(Bot& bot, const std::string& lastFailed) = 0;
    // Asked every frame while a Prim of its is under way: true stops that Prim there and then, so that Next is asked
    // again at once (something that won't wait for the walk to end)
    virtual bool CutsIn(Bot& /*bot*/)
    {
        return false;
    }

    // True while the task is using up a power he has (the Shrykull's, the ring's) by chanting: the zap reflex does not start another
    // chant then. `abeCell` is the cell he stands on.
    virtual bool IsUsingUpAPower(s32 /*abeCell*/) const
    {
        return false;
    }

    // The frame it was first asked for a step (Bot::kTaskFrames), once it has been
    bool mTimed = false;
    u32 mBegan = 0;
};

} // namespace BotAe
