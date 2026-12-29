#pragma once

#include "GlukkonErrand.hpp"

// A Glukkon he holds calls for help: its switch goes on, and a spawner that waits for it lets a Slig out (while the spawner's screen is the one shown). Taking the
// Glukkon over has turned that switch off again (Glukkon::VPossessed), so it is there to be set.
// May know: the Glukkons and the Sligs that are not out yet (WorldView). About 40 lines (CallHelp.cpp).
namespace BotCore {

class CallHelp final : public GlukkonErrand
{
public:
    // slig: the one that comes; way: to its screen
    CallHelp(const Glukkon& glukkon, const Sligger& slig, const GlukkonWays::Way& way) : GlukkonErrand(glukkon, way), mSlig(slig) {}
    Facts ExpectedResult() const override;
    Lines InputToPerform(const WorldView& view) const override;
    std::string Text() const override { return Name() + " calls Slig#" + std::to_string(mSlig.mId); }
    static void Find(const WorldView& view, PossibleActions& offers);

private:
    static std::vector<Cell> ScreenOf(const WorldView& view, const Sligger& slig);
    Sligger mSlig;
};

} // namespace BotCore
