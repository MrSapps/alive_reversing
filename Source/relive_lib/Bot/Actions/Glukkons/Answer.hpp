#pragma once

#include "GlukkonErrand.hpp"

// A Glukkon he holds answers a voice lock: into its box, "hey" when the lock has said its own, "do it" when it has asked back, until its switch has turned
// (GlukkonSwitch::VUpdate; said a second time it turns it back, so it is offered for the other value only). A teleporter on that switch takes it along, and with a
// trap door that shuts again it walks on to the door while the lock still laughs.
// May know: the voice locks (View), the Glukkon's ways and words. About 60 lines (Answer.cpp).
namespace BotCore {

class Answer final : public GlukkonErrand
{
public:
    // (put: the floor a teleporter puts it on)
    Answer(const Glukkon& glukkon, const VoiceLock& lock, const GlukkonWays::Way& way, const Fall& fall, const Fact& put) : GlukkonErrand(glukkon, way), mLock(lock), mFall(fall), mPut(put) {}
    Facts Changes() const override;
    Lines Do(const View& view) const override;
    // (the lock that has a boss's film shown is the end of him)
    bool MayBeItsEnd() const override { return mGlukkon.mFilm > 1 && mGlukkon.mFilm == mLock.mSets.mSwitch; }
    std::string Text() const override { return Name() + " answers lock#" + std::to_string(mLock.mSets.mId) + (mFall.mOn >= 0 ? " and falls" : ""); }
    static void Find(const View& view, Offers& offers);

private:
    VoiceLock mLock;
    Fall mFall;
    Fact mPut;
};

} // namespace BotCore
