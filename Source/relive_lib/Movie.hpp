#pragma once

#include "GameObjects/BaseGameObject.hpp"
#include <memory>
#include <string>

bool AreMovieSkippingInputsHeld();

class MoviePlayback;
class FileSystem;

// Plays a movie once it's updated, taking over the main loop (see BaseGameObject::StartModal)
// until it has finished. Anything waiting on it watches gMovieRefCount go back to 0.
class Movie final : public BaseGameObject
{
public:
    virtual void VUpdate() override;
    virtual ModalState VModalUpdate() override;
    virtual void VScreenChanged() override;

    explicit Movie(const char_type* pName, ResourceManager& resMan, BaseMap& map);
    ~Movie();

    static s32 gMovieRefCount;
private:
    void Init();
    void Finish();

public:
    // A load: what plays or is about to belongs to the world that is left
    static void EndAll();

private:

    std::string mName;
    FileSystem& mFs;
    std::unique_ptr<MoviePlayback> mPlayback;
};
