#pragma once

#include "Types.hpp"
#include "GameType.hpp"
#include "Renderer/IRenderer.hpp"
#include <optional>
#include <string>

class CommandLineParser;

// relive's command line options, parsed once at startup. See Usage() and README.md's
// "Command Line Options".
struct CommandLineOptions final
{
    bool mShowHelp = false;
    // -convert: convert the game data if it's out of date, without a window, then exit
    bool mConvertOnly = false;
    // -encode_webm: the data conversion encodes the movies to AV1/Vorbis webm instead of copying the
    // game's own files
    bool mEncodeWebm = false;
    // -clean_legacy_conversion: after a conversion, remove the files an older conversion left that today's does not write (data_conversion/LegacyOutputs.hpp)
    bool mCleanLegacyConversion = false;
    // -sprite_page_size=<n>: the size of the sprite pages -convert makes (the game picks it from the GPU's biggest texture, which a headless conversion cannot know)
    u32 mSpritePageSize = 0;

    // AE/-AE or AO/-AO. nullopt if neither is given, or if both are (which is logged).
    std::optional<GameType> mGame;
    // -mod=<name>, empty if not given
    std::string mModName;

    bool mDdCheat = false;
    // -ddfps, -show_fps or -showfps
    bool mShowFps = false;
    bool mNoFrameSkip = false;
    // -ddslowload=<ms>: makes each resource loaded in the background take at least this long,
    // to test loading on slow storage. 0 if not given.
    u32 mSlowLoadMs = 0;
    // -max_fps=<n> or -maxfps=<n>: the most frames a second, 0 for no limit. nullopt if not given
    // (invalid values are logged and treated as not given): 30, like the original.
    std::optional<u32> mMaxFps;
    // -renderer_checks: the renderer checks for errors as it goes, which is slower. OpenGL checks
    // every call, SDL3 turns on its GPU, Vulkan and Direct3D 11 backends' validation.
    bool mRendererChecks = false;
    // -hash_raw: StateHash also hashes the memory of every game object (the members no save state carries show up in a restore sweep).
    // Objects are then listed with their size; slower. In an AddressSanitizer build the memory is always hashed.
    bool mHashRaw = false;
    // -sound_debug: always show the "Sound" window to play music, sound effects and SEQs by hand
    bool mSoundDebug = false;
    // -null_audio: make no sound (the sequencer still runs): for bot and test runs, which nobody listens to
    bool mNullAudio = false;
    // -ps1_data=<dir>: play the PS1's own sound data (VH, VB, SEQs), read from the LVL files below
    // dir, instead of the PC's. Empty = the PC's
    std::string mPs1DataDir;
    // -spu_filter=hq (default) or gaussian: how voices above 44100 Hz are
    // resampled. gaussian is the PS1's own, which aliases (buzzes) on bright samples at high notes.
    bool mSpuFilterGaussian = false;
    // -dump_audio=<file.wav>: save everything the sound system renders to this WAV file
    std::optional<std::string> mDumpAudio;
    // -dump_live_audio=<file.wav>: save what the sound system renders for the audio device, as
    // it plays (not frame-locked: for checking the live path against -dump_audio)
    std::optional<std::string> mDumpLiveAudio;

    // Recording and playback
    std::optional<std::string> mRecordFile;
    bool mFlushRecording = false;
    std::optional<std::string> mPlayFile;
    bool mIgnoreDesyncs = false;

    // -start=<level>,<path>,<camera>[,<x>,<y>]: begin the game there, with no menus or movies, and carry on as a normal play session (nothing of automation mode: the frame skip, the display
    // settings being saved and the player's input are as always). x and y: where Abe stands (the camera's usual place if left out). Empty if not given.
    std::string mStart;

    // -automation=<file>: run the commands in this script, see Automation.hpp
    std::optional<std::string> mAutomationScript;

    // Display settings, named after their relive.ini keys. nullopt if not given (invalid
    // values are logged and treated as not given). See DisplaySettings::ApplyCommandLine.
    std::optional<IRenderer::Renderers> mRenderer;
    std::optional<bool> mFullscreen;
    std::optional<bool> mKeepAspectRatio;
    std::optional<bool> mFilterScreen;
    std::optional<bool> mUseOriginalResolution;

    static CommandLineOptions Parse(const CommandLineParser& clp);

    // The -help text
    static const char* Usage();
};
