#pragma once

#include "../Types.hpp"
#include <vector>

namespace BotAe {

// Trap doors that open and shut by themselves, over and over: two or more on one switch that shut themselves (AO holds
// every one open 20 frames), some starting open and some shut. Each, as it is shut again, puts the switch to the value
// that keeps it shut (TrapDoor::VUpdate), and that value is the one that opens the others: they take turns for good.
// An invisible switch that sets that switch while he is in it (InvisibleSwitch::VUpdate, a few frames after he is in it
// and again and again while he stays) cuts the turn of those that it shuts short.
// The Rupture Farms' path 20, the tunnel to the secret area of #6001, #6002 and #6010: the door of 1353 starts shut and
// those of 1453 and 1503 open on switch 15, which the zone of 1270..1662 sets 5 frames after he is in it. "When the next
// grinder is up AND the 2 trap doors are closed you need to roll right and keep rolling to the next screen."
// This is the game's own state machine run on ahead, a frame at a time, in the order the game updates the doors.
class TrapCycle final
{
public:
    enum class State : s32
    {
        eShut,
        eOpening,
        eOpen,
        eShutting,
    };
    struct Door final
    {
        // It is open while the switch is 0 (else while it is 1)
        bool mStartOpen = false;
        bool mSelfClosing = true;
        State mState = State::eShut;
        // Opening or shutting: the frames left of that animation. Open: the frames it is held open still
        s32 mLeft = 0;
    };
    struct Zone final
    {
        // The frames after he is in it that it sets the switch on
        s32 mDelay = 0;
        // Frames left till it does (-1: waiting for him)
        s32 mWait = -1;
    };

    // AO: every trap door is held open 20 frames (TrapDoor's constructor)
    static const s32 kOpenFrames = 20;
    // The frames of the opening and the shutting animation (Rupture Farms', 5 frames of 2): from the frame it starts to the one
    // it is open, and from the one it starts to shut to the one it is a floor again. Measured in the Rupture Farms' path 20
    static const s32 kOpeningFrames = 9;
    static const s32 kShuttingFrames = 9;
    // How far on it is run ahead
    static const s32 kAhead = 600;

    s32 mSwitchValue = 0;
    std::vector<Door> mDoors;
    std::vector<Zone> mZones;

    // Whether doors with these start states, all on one switch and all shutting themselves, take turns for good
    static bool Cycles(const std::vector<bool>& startOpen, const std::vector<bool>& selfClosing)
    {
        bool open = false;
        bool shut = false;
        for (std::size_t i = 0; i < startOpen.size(); i++)
        {
            if (!selfClosing[i])
            {
                return false;
            }
            open = open || startOpen[i];
            shut = shut || !startOpen[i];
        }
        return open && shut;
    }

    // One frame of the game: the zones first (in = he is in them), then the doors in order
    void Step(bool in)
    {
        for (Zone& z : mZones)
        {
            if (z.mWait < 0)
            {
                if (in)
                {
                    z.mWait = z.mDelay;
                }
            }
            else if (--z.mWait <= 0)
            {
                mSwitchValue = 1;
                z.mWait = -1;
            }
        }
        for (Door& d : mDoors)
        {
            const s32 opensAt = d.mStartOpen ? 0 : 1;
            switch (d.mState)
            {
                case State::eShut:
                    if (mSwitchValue == opensAt)
                    {
                        d.mState = State::eOpening;
                        d.mLeft = kOpeningFrames;
                    }
                    break;
                case State::eOpening:
                    if (--d.mLeft <= 0)
                    {
                        d.mState = State::eOpen;
                        d.mLeft = kOpenFrames;
                    }
                    break;
                case State::eOpen:
                    d.mLeft--;
                    if ((d.mSelfClosing && d.mLeft <= 0) || mSwitchValue != opensAt)
                    {
                        d.mState = State::eShutting;
                        d.mLeft = kShuttingFrames;
                    }
                    break;
                case State::eShutting:
                    if (--d.mLeft <= 0)
                    {
                        d.mState = State::eShut;
                        mSwitchValue = d.mStartOpen ? 1 : 0;
                    }
                    break;
            }
        }
    }

    // For each door, whether it is a floor at each of the next `frames` frames (0: as it is now). in: he is in the zones
    // the whole time
    std::vector<std::vector<u8>> ShutAhead(s32 frames, bool in) const
    {
        TrapCycle sim = *this;
        std::vector<std::vector<u8>> out(mDoors.size(), std::vector<u8>(static_cast<std::size_t>(frames > 0 ? frames : 0), 0));
        for (s32 t = 0; t < frames; t++)
        {
            for (std::size_t i = 0; i < sim.mDoors.size(); i++)
            {
                out[i][static_cast<std::size_t>(t)] = sim.mDoors[i].mState == State::eShut ? 1 : 0;
            }
            sim.Step(in);
        }
        return out;
    }
};

} // namespace BotAe
