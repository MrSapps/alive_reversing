#pragma once

#include "AskTypes.hpp"
#include <memory>
#include <unordered_map>
#include <vector>

namespace Bot {

// The tries the game has played already, for as long as no frame passes for good: a line that begins as one that was tried from the same world, at the same start, presses the
// same buttons as far as that one came to matter, so its try ends in the same way. Such a try is answered from here. It counts as if it had been played (Oracle::TakeKept)
class KeptTries final
{
public:
    struct Try final
    {
        // What it was asked with: the steps of the line that had a say in it, the facts kept, and the goal where the line came to its end
        std::vector<u64> mSteps;
        bool mWhole = false;
        std::vector<u64> mKeeps;
        u64 mGoal = 0;
        // What came of it
        bool mPass = false;
        Answer::Stop mStop;
        s32 mEnd = 0;       // frames from the ask's world
        bool mBegan = false; // it came to its start, and the world there could be kept
        std::shared_ptr<const std::vector<Answer::TraceRow>> mTrace; // (only of one whose trace was shown to who asked)
    };
    // The world the outermost ask is made in: another one than before, and nothing that was kept is asked for again
    void Begin(u64 world);
    // The try of this ask from that start, gone on with from where another had stood to; null: it is not known. world: that of the ask itself (of a chain: another than the outermost's)
    const Try* Find(u64 world, const Ask& ask, s32 start, s32 from) const;
    // One that was played. stop: null when it passed. at: the step of the line it ended in (-1: before it)
    void Note(u64 world, const Ask& ask, s32 start, s32 from, Try&& played, bool lineOver);
    // The fact of this ask that broke in it, by its number there
    static s32 KeepOf(const Ask& ask, const Try& kept);

private:
    static u64 KeyOf(u64 world, const Ask& ask, s32 start, s32 from);
    static u64 GoalOf(const Ask& ask);
    std::unordered_map<u64, std::vector<Try>> mTries;
    u64 mWorld = 0;
    std::size_t mRows = 0; // of all the traces
};

} // namespace Bot
