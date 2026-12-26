#pragma once

#include "../../Types.hpp"
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

namespace Bot {

// What a row of a trace says of the game: put down as numbers in every frame of every try, made into a text only for the few that are shown
class GameNote final
{
public:
    // text: a literal, with a # for each number, and a @ for one that is an id's (Guid::FirstPart)
    void Add(const char* text, std::initializer_list<s32> numbers = {})
    {
        mParts.push_back(reinterpret_cast<std::intptr_t>(text));
        mParts.insert(mParts.end(), numbers.begin(), numbers.end());
    }
    void AddIf(bool is, const char* text)
    {
        if (is)
        {
            Add(text);
        }
    }
    bool Empty() const { return mParts.empty(); }
    void Clear() { mParts.clear(); }
    bool operator==(const GameNote& other) const { return mParts == other.mParts; }
    std::string Text() const;

private:
    std::vector<std::intptr_t> mParts; // of each Add the literal, then its numbers
};

} // namespace Bot
