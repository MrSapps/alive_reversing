#pragma once

#include "../Action.hpp"

// A creature on its round stopped every start of something: he waits until it is another (off his screen, or on it, or calm again), where he is or, when that is no
// place to wait, hanging from a ledge or in a shadow of the screen. What was stopped is asked again then, under the new key. The dearest of the actions.
// May know: the creatures the nevers name (View::Stoppers), the ledges and shadows.
namespace BotCore {

class WaitOut final : public Action
{
public:
    explicit WaitOut(u32 stopper) : mStopper(stopper) {}
    Who WhoDoes() const override { return Who::Abe(); }
    Facts Needs() const override { return {}; }
    Facts Changes() const override { return {Changed(mStopper)}; }
    Lines Do(const View& view) const override;
    s32 Cost(const Bot::NavGraph&) const override;
    std::string Text() const override { return "Wait out thing#" + std::to_string(mStopper); }
    Cell EndCell(const View&, std::size_t) const override { return -1; }
    static void Find(const View& view, Offers& offers); // each creature a never names

private:
    u32 mStopper;
};

} // namespace BotCore
