#include "Arm.hpp"
#include "Defuse.hpp"

namespace BotCore {

Lines Arm::Do(const View& view) const
{
    return Defuse::Press(view, mBomb, Armed(mBomb.mId));
}

void Arm::Find(const View& view, Offers& offers)
{
    for (const Bomb& bomb : view.Bombs())
    {
        if (!bomb.mOn)
        {
            offers.Add<Arm>(bomb);
        }
    }
}

} // namespace BotCore
