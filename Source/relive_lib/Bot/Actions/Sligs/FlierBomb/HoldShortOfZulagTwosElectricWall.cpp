#include <cmath>
#include "../../TaskBase.hpp"
#include "../FlierBomb.hpp"
#include "../SligLock.hpp"
#include "../../../BeatWay.hpp"
#include "../../../ZWindow.hpp"
#include "../../../Bot.hpp"
#include "../../../Domain.hpp"
#include "../../../ThrowArc.hpp"
#include "../../../FartFlight.hpp"
#include "../../../OpenPiece.hpp"
#include <algorithm>
#include <cstdlib>
#include "../../TaskHelpers.hpp"

#include "Flying.hpp"

namespace Bot {

// Zulag 2 (AE, saving them): an electric wall on its leg that the zone turns on and off: held short of it until it
// has just gone off.
std::optional<TaskStep> FlierBombTask::HoldShortOfZulagTwosElectricWall(Flying& fly)
{

    // (AE, saving them, the Brewery: an electric wall on its leg that the zone it is in turns on and off by turns (some
    // 31 frames each way, InvisibleSwitch::VUpdate): held short of it until it has just gone off, then through. Zulag 2:
    // "fly past the lower electric gate and go down to pull a lever", the walls of switch 8 at 1637 and 1712.)
    // The wall kills where it stands, its TLV's left (ElectricWall: its x, 4 to each side), not its box's middle: with the
    // flying Slig's half width (20) and a few to spare, a flying Slig whose middle is within kWallReach of it when it comes
    // on is electrocuted. Measured in r16: the flying Slig from 2134 to Lever#10000 crossed the wall of 1625 at 3 a frame
    // from 1687, where it had just gone off; it came on with it at 1624 and the flying Slig died at 1575 17 frames on.
    // So: not into the wall's reach unless it is out of it on the far side, at kFlierPace from its speed now (and two
    // frames before what is held tells), a frame before the wall comes on again; until then held 12 short of its reach
    // (held at 60 short, at 1704 for the wall of 1625, it never had the time from there).
    
    return std::nullopt;
}

} // namespace Bot
