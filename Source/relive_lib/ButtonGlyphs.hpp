#pragma once

// The codes a message string uses for a button: the game's string formatter (String_FormatString) replaces each with the name of the button the player has bound, and the
// LCD font has a glyph for the codes from 7 to 31. Shared by the engine's input code and the LCD message tables.
#define kUp "\x01"
#define kDown "\x02"
#define kLeft "\x03"
#define kRight "\x04"
#define kRun "\x05"
#define kAction "\x06"
#define kSneak "\x07"
#define kThrow "\x08"
#define kJump "\x09"
#define kAllYa "\x10"
#define kSorry "\x11"
#define kStopIt "\x12"
#define kChant "\x13"
#define kConfirm "\x15"
#define kBack "\x16"

#define kFart "\x0a"
#define kHello "\x0b"
#define kFollowMe "\x0c"
#define kWait "\x0d"
#define kWork "\x0e"
#define kAnger "\x0f"

#define kSpeak1 "\x18"
#define kSpeak2 "\x19"

#define kHoistZTurn "\x1b"
#define kDPad "\x1a"

// AO has its own codes
#define kAO_Esc "\x06"

#define kAO_Speak1 "\x08"

#define kAO_Speak2 "\x09"

#define kAO_Up "\x10"
#define kAO_Down "\x11"
#define kAO_Left "\x12"
#define kAO_Right "\x13"
#define kAO_Or "\x14"
#define kAO_DirectionalButtons "\x15"
#define kAO_ConfirmContinue "\x16"

#define kAO_Run "\x0a"
#define kAO_Sneak "\x0b"
#define kAO_Jump_Or_Hello "\x0c"
#define kAO_Action "\x0d"
#define kAO_Throw "\x0e"
#define kAO_Crouch "\x0f"
