#pragma once

#include "Bot/Ask/AskTypes.hpp"

namespace Bot {

// A line of the Oracle written as script text (automation's oracle_line and bot_ask files, tests). It lives out of Bot/: it only compares words.
class LineScript final
{
public:
    // The text of a script's lines: "bot_do <wait|move|face|runjump|walkoff|runroll|press> ...", "hold <buttons> <frames>" and
    // "wait_frames <n>"; # starts a comment. False with the error for anything else.
    static bool Parse(const std::string& text, std::vector<LineStep>& out, std::string& error);
};

} // namespace Bot
