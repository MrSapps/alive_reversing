#include "ZWindow.hpp"

#include <algorithm>
#include <cstdlib>
#include <functional>

namespace Bot {

// How near an end of its beat a stand counts as the stand of its pause (a stand elsewhere is a walk not yet begun)
static const s32 kEndNear = 40;

// What a scan asks at each frame it looks: its x (hundredths), the way it faces, the frame t of its fastest schedule and how late the real
// frame can be (0 for the plain window). True stops the scan: the answer is that frame
typedef std::function<bool(s32 x100, bool left, s32 t, s32 span)> LookTest;

} // namespace Bot
