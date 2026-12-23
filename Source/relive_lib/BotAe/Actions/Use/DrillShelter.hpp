#pragma once
#include "../TaskBase.hpp"
#include "../../Moves/GoTo.hpp"

namespace BotAe {

// AE, saving them all: Fleeches after him, and a corner at the end of a floor that a drill sweeps at the height of a
// standing Abe and over a crouched one: there he crouches. They come down to him through the drill's sweep and are
// drilled as they fall (on the floor, under it, they are not), the walkthrough's Secret 17 in the Mudomo vault's path
// 15: "Crouch in the left corner and wait for the Fleeches to come. They should all get chewed up as they try to come
// down to you." Whether they are is the drill's stroke as they fall: see TimedDoorTask's way out. Until none is after him.
class DrillShelterTask final : public Task
{
public:
    explicit DrillShelterTask(s32 node)
        : mNode(node)
    {
    }
    ~DrillShelterTask() override;
    std::string Name() const override
    {
        return "Crouch under the drill at node " + std::to_string(mNode) + " for the Fleeches";
    }
    TaskStep Next(Bot& bot, const std::string& lastFailed) override;
    // The cell to crouch in (-1: none): in his reach, at an end of its floor, under a running drill that clears him
    // crouched, with Fleeches after him within range
    static s32 Find(Bot& bot);

private:
    s32 mNode;
    std::unique_ptr<GoToTask> mGo;
    bool mThere = false;
    s32 mWaits = 0;
};

} // namespace BotAe
