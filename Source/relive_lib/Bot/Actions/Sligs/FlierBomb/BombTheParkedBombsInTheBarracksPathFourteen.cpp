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

// The Barracks' path 14 (AE, saving them): the lever 70's moving bomb parked at the end of its track: a grenade at it
// from the corridor under the block.
std::optional<TaskStep> FlierBombTask::BombTheParkedBombsInTheBarracksPathFourteen(Flying& fly)
{

    // (AE, saving them, the Barracks' path 14, Secret 20: lever 70 lets the moving bomb of 424,369 out of its pocket by the slam
    // door of 500..524,340 (sw70: no grenade gets in before), and it goes at 6 a frame up to 313, along to 607, down to 377, on
    // through the gap of 625..675,340..400 to 700, down and along the floor to the Mudokons. Up the column of 606 after the
    // pull the flying Slig met it there 79 frames on, s20/runs/m14_s2. So first, at its top speed, through that gap ahead of
    // it to 742,357 at the right of its screen, and a grenade at it head on as it comes along 377 (a grenade goes off on what
    // it touches that can blow up, Grenade::OnCollision_InstantExplode, and its blast takes a moving bomb, MovingBomb::
    // VTakeDamage). Kept on its screen: off the screen shown, a grenade does not go off.)
    // (then the moving bomb of sw76, parked at the end of its track at 1673,459 over the floor the Mudokons are led along to
    // the bird portal of 1713: left alive it is made again at 974,314 when Abe's screen takes it in, and with 76 on it comes
    // straight down the column of 975 and blew up by him at 962,480, i15_s2. A grenade at it from the corridor under the
    // block of 1625..1675,380..400 (from over that block it comes down on the block): thrown from 1565,416 (from 1571,397 it hit the side of that block at 389) it comes down by
    // it at 1652..1678 or meets it, 90 and more off the flying Slig, and over 100 off the Mudokons of 1775..1824.)
    
    return std::nullopt;
}

} // namespace Bot
