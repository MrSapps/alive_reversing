#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace Bot {

// AO's ring Mudokon (EntityKind::eRingMud): from the cell at beside it, hello, and its code said back as it sings it (or
// as it wants it): it gives him the ring, or pulls its lever (Domain: eRingMud)
// AE, the Brewery: to the cell mAt on the screen of ring giver Mudokon mMud, hello, and wait for the healing ring
// (Mudokon.cpp's Brain_0_GiveRings: on its screen, Abe with no ring, a hello: "Say "Hi" to get a chant ring")
class HealRingTask final : public Task
{
public:
    HealRingTask(u32 mud, s32 at)
        : mMud(mud)
        , mAt(at)
    {
    }
    ~HealRingTask() override;
    std::string Name() const override
    {
        return "Get the healing ring from Mudokon#" + std::to_string(mMud);
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;

private:
    u32 mMud;
    s32 mAt;
    std::unique_ptr<GoToTask> mGo;
    s32 mHellos = 0;
    s32 mWaits = 0;
};

} // namespace Bot
