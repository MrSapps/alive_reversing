#pragma once

#include <QImage>
#include <QString>
#include <QStringList>
#include <map>
#include <vector>
#include <memory>
#include "../../relive_lib/GameType.hpp"
#include "../../relive_lib/Themes.hpp"

// One frame of one converted animation: what the editor draws for a map object.
//
// Converted game data keeps every animation as <root>/animations/<group>/<name>.json (the
// attributes and the frames' offsets and sizes) and <name>.png (a sheet with the frames), the files
// the engine's ResourceManager reads. The editor reads the first frame only, with Qt, so it needs
// nothing of the engine's loader (which also keeps it out of the editor's dynamic CRT build).
struct SpriteFrame final
{
    bool mOk = false;
    // The first frame cropped out of its sheet (empty if it could not be loaded).
    QImage mImage;
    // The sheet's mask cropped the same way (name_mask.png, SpriteMask.hpp: red palette rank, green glow, blue keep visible); null if the sheet has none
    QImage mMask;
    // Where the frame's top left is from the object's position, in the units of the animation's
    // json (what the game adds to the object's position when it draws; see SpritePlacement).
    int mXOffset = 0;
    int mYOffset = 0;
    // The frame's bounding box from the json (bound_min, bound_max): what the game's default VGetBoundingRect scales and adds to the object's place (the shadow zones look at its middle)
    int mBoundMinX = 0;
    int mBoundMinY = 0;
    int mBoundMaxX = 0;
    int mBoundMaxY = 0;
    // The picture size in pixels of the json (the frame's width and height).
    int mWidth = 0;
    int mHeight = 0;
    // How many frames the animation has (the first is what is loaded; the animation toggle shows the others in turn)
    int mFrameCount = 1;
    // The animation's attributes the game steps it by (Animation::DecodeCommon): game frames per frame ("frame_rate"; 0: it stays on its first frame), whether it loops and the frame it loops back to
    int mFrameDelay = 1;
    bool mLoop = true;
    int mLoopStartFrame = 0;
    // The frame the game shows `gameFrames` game frames after it starts the animation at frame 0 (forwards, as Animation::DecodeCommon steps it)
    int FrameAfter(int gameFrames) const;
    // What went wrong (if mOk is false), for the item's tooltip and the log.
    QString mError;
};

// Finds animations in a list of data roots (a mod's directory first, then the base game's
// relive_data/<game> directory, then the other game's: the order the engine's ResourceManager
// searches) and keeps what it loaded, so the same animation is read from disk once however many
// objects show it. A failure is cached too and logged once.
class SpriteLoader final
{
public:
    explicit SpriteLoader(QStringList roots);

    // Loads on the first call for a (group, name), cached after. The reference stays valid until the loader is destroyed.
    // frameIndex: which frame (the first by default; the drawing audit draws the frame the game shows). Out of range is the last.
    const SpriteFrame& Get(const QString& group, const QString& animName, int frameIndex = 0);

    // A picture of the data root that is not an animation (the LCD font's coloured sheets, "ledfont_1" ...): <root>/<name>.png, the first root that has it; null if none does.
    // Cached (a failure too), the reference stays valid until the loader is destroyed.
    const QImage& Sheet(const QString& name);

    // A colour effect file of the data (<name>.pal, the file a level's "palettes" names): the 3 by 4 matrix of 32 bit floats the renderers apply to every pixel first (SpriteFx::ApplyMatrix). The first root
    // that has it; false if none does or the file is not exactly 48 bytes (what ResourceManager::LoadPal insists on)
    bool ColourEffect(const QString& file, float (&matrix)[3][4]);
    // The effect files of the roots (what a level's recolour drop-down offers)
    QStringList ColourEffectFiles() const;

    const QStringList& Roots() const
    {
        return mRoots;
    }

    // The pixels the loader holds (frames and sheets), for measurements
    qint64 MemoryBytes() const;
    // How many animations the loader has read from disk (loaded or failed), for tests and measurements.
    int LoadAttempts() const
    {
        return mLoadAttempts;
    }

private:
    SpriteFrame Load(const QString& group, const QString& animName, int frameIndex) const;

    QStringList mRoots;
    std::map<QString, QImage> mAnimSheetCache; // the sheet of an animation, read once however many of its frames are asked for
    std::map<QString, QImage> mAnimMaskCache;
    std::map<QString, std::vector<float>> mEffects; // a failure is an empty vector
    std::map<QString, SpriteFrame> mCache;
    std::map<QString, QImage> mSheets;
    int mLoadAttempts = 0;
};

// Where an editor finds the converted data its sprites come from.
class SpriteDataLocator final
{
public:
    // The data roots for a game, in search order. modDir is the open mod (or empty); dataDir is the
    // directory that has relive_data in it (the game's working directory) or empty to look for it:
    //   - a mod inside <dir>/relive_data/mods/<name> finds <dir>/relive_data/ above itself,
    //   - otherwise the editor's working directory.
    // The mod's own directory comes first (a mod may have animations of its own), then
    // <dataDir>/relive_data/<game>, then the other game's. Roots that do not exist are left out.
    static QStringList FindRoots(bool isAe, const QString& modDir, const QString& dataDir);
};

// What the sprites of one editor share: whether they are shown, where the converted data is and one
// loader per game (so every tab, and every object in it, reads an animation once).
class FileSystem;

class SpriteContext final
{
public:
    // The editor's one FileSystem (owned by the main window, shared so that tabs outliving it keep it valid)
    explicit SpriteContext(std::shared_ptr<FileSystem> fs)
        : mFs(std::move(fs))
    {
    }

    bool Enabled() const
    {
        return mEnabled;
    }
    void SetEnabled(bool enabled)
    {
        mEnabled = enabled;
        ++mGeneration;
    }

    // Whether the rectangles, outlines, lines and camera names are drawn. Off, the view shows the camera pictures and the sprites only (what the game would show), which is what the drawing audit
    // compares with the game's screenshots.
    bool OverlaysShown() const
    {
        return mOverlays;
    }
    void SetOverlaysShown(bool shown)
    {
        mOverlays = shown;
        ++mGeneration;
    }

    // Whether the sprites inside a shadow zone are drawn with the colour the game gives them there (ShadowZoneColour)
    bool ShadowZonesShown() const
    {
        return mShadowZones;
    }
    void SetShadowZonesShown(bool shown)
    {
        mShadowZones = shown;
        ++mGeneration;
    }

    // Whether the cameras' foreground and background layers (the game's FG1 layers) are drawn over the sprites, as the game draws them
    bool LayersShown() const
    {
        return mLayers;
    }
    void SetLayersShown(bool shown)
    {
        mLayers = shown;
        ++mGeneration;
    }

    // "Animate objects": the pictures that have more than one frame go through them, one step a tick of one shared timer. No effect on the model, undo or dirty state. Off in the automation unless asked.
    bool Animating() const
    {
        return mAnimating;
    }
    void SetAnimating(bool on)
    {
        mAnimating = on;
        mTick = 0;
        ++mGeneration;
    }
    // The game frames the animation has run for
    int AnimationTick() const
    {
        return mTick;
    }
    // One tick of the "Animate objects" timer: kAnimateGameFrames game frames (the game runs 30 a second)
    static constexpr int kAnimateIntervalMs = 100;
    static constexpr int kAnimateGameFrames = 3;
    void AdvanceAnimation()
    {
        mTick += kAnimateGameFrames;
    }

    // The frame every sprite is drawn from (0: the first). Set by the drawing audit, to draw the frame the game shows when it takes its picture.
    int ForcedFrame() const
    {
        return mForcedFrame;
    }
    void SetForcedFrame(int frame)
    {
        mForcedFrame = frame;
        ++mGeneration;
    }

    // Only the object with this id draws its sprite (empty: all do). Set by the drawing audit, so a picture has the one object the game picture has.
    const QString& OnlyObject() const
    {
        return mOnlyObject;
    }
    void SetOnlyObject(const QString& guid)
    {
        mOnlyObject = guid;
        ++mGeneration;
    }

    // Changes every time what the sprites show changes, so an item that was not in a scene at the time
    // (the scene parks removed items) notices when it comes back.
    unsigned Generation() const
    {
        return mGeneration;
    }

    // The open mod's directory (or empty) and the directory with relive_data in it (or empty: see
    // SpriteDataLocator::FindRoots). Forgets what was loaded.
    void SetLocation(const QString& modDir, const QString& dataDir)
    {
        mModDir = modDir;
        mDataDir = dataDir;
        mAe.reset();
        mAo.reset();
        ++mGeneration;
    }

    // What the data roots have for a theme (relive_lib/Themes.hpp): where its animations are, its yAdjust and the bound of its first frame
    ThemeFacts ThemeFactsFor(GameType game, ThemedType type, const std::string& theme);
    // The themes the data roots have for a type, for a drop-down (Themes::List)
    std::vector<std::string> ThemeNames(GameType game, ThemedType type);

    SpriteLoader& LoaderFor(GameType game)
    {
        auto& loader = game == GameType::eAe ? mAe : mAo;
        if (!loader)
        {
            loader = std::make_unique<SpriteLoader>(SpriteDataLocator::FindRoots(game == GameType::eAe, mModDir, mDataDir));
        }
        return *loader;
    }

private:
    std::shared_ptr<FileSystem> mFs;
    bool mEnabled = true;
    bool mOverlays = true;
    bool mLayers = true;
    bool mShadowZones = true;
    int mForcedFrame = 0;
    bool mAnimating = false;
    int mTick = 0;
    QString mOnlyObject;
    unsigned mGeneration = 0;
    QString mModDir;
    QString mDataDir;
    std::unique_ptr<SpriteLoader> mAe;
    std::unique_ptr<SpriteLoader> mAo;
};

// Where a picture has pixels (alpha above 24), for the ends of link lines: a mostly empty frame (an open trap door) is aimed at by its nearest opaque pixel
namespace SpriteOpaque
{
    // Less than a third of the pixels are opaque (and the picture is not tiny)
    bool Sparse(const QImage& image);
    // The centre of the opaque pixel nearest to a point, in the scene, for a picture drawn in rect (mirrored if flipX); the rect's centre if there is none
    QPointF NearestPoint(const QImage& image, const QRectF& rect, bool flipX, const QPointF& from);
}

namespace SpriteShading
{
    // What the renderers do to a sprite's pixels (Sdl3Texture::ConvertTexel): the colour change matrix first (SpriteFx::ApplyMatrix, if one is given), then the shading by tint / 127.5, less where the
    // sheet's mask (RGBA8888, green is the glow) says the pixel glows. The result is premultiplied. mask may be null.
    QImage Apply(const QImage& image, const QImage& mask, const float (*matrix)[4], int tintR, int tintG, int tintB);
}
