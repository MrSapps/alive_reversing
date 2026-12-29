#pragma once

#include "../Action.hpp"

// Turn a blinking bomb (UXB) off by hand: crouched beside it he presses the action key while its light is green. Which moment that is no one reckons here: on red it
// blows him up, and the ask's starts find one that does not (Dead(id): it can hurt nobody any more).
// May know: the bomb's place (WorldView).
namespace BotCore {

class Defuse final : public Action
{
public:
    explicit Defuse(const Bomb& bomb) : mBomb(bomb) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Preconditions() const override { return {In(Who::Abe(), {PlaceKind::eBesideBomb, mBomb.mId})}; }
    Facts ExpectedResult() const override { return {Dead(mBomb.mId), Changed(mBomb.mStopKey)}; }
    Lines InputToPerform(const WorldView& view) const override;
    s32 Cost(const Bot::NavGraph&) const override { return kRoughCost; }
    std::string Text() const override { return "Defuse bomb#" + std::to_string(mBomb.mId); }
    How DoneBy() const override { return How::eDefuse; }
    bool IsAMatterOfWhen() const override { return true; }
    static void Find(const WorldView& view, PossibleActions& offers); // every one that is on
    // Crouched beside it he presses the action key until the fact is true, and stands up
    static Line Press(const WorldView& view, const Bomb& bomb, Cell beside, const Fact& until);

private:
    Bomb mBomb;
};

} // namespace BotCore
