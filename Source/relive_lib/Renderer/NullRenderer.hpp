#pragma once

#include "IRenderer.hpp"

// A renderer that draws nothing: for runs nobody watches (bot runs, path tests, -renderer=null). The game still builds each
// frame as it always does, so it plays exactly as with a real renderer; only the backend's work (clearing, drawing,
// presenting) is skipped. A capture is a black frame.
class NullRenderer final : public IRenderer
{
public:
    NullRenderer(Window& window, bool /*checks*/)
        : IRenderer(window)
    {
    }

    Renderers GetType() const override
    {
        return Renderers::Null;
    }

    void Clear(u8, u8, u8) override { }
    void EndFrame() override
    {
        CaptureIfRequested();
    }
    void SetClip(const Prim_ScissorRect&) override { }
    void Draw(const Prim_GasEffect&) override { }
    void Draw(const Line_G2&) override { }
    void Draw(const Line_G4&) override { }
    void Draw(const Poly_G3&) override { }
    void Draw(const Poly_FT4&) override { }
    void Draw(const Prim_ScreenWave&) override { }
    void Draw(const Poly_G4&) override { }

protected:
    void ReadPsxFramebuffer(std::vector<u8>& rgbaPixels, s32& width, s32& height) override
    {
        width = kTargetFramebufferWidth;
        height = kTargetFramebufferHeight;
        rgbaPixels.assign(static_cast<std::size_t>(width * height * 4), 0);
    }
};
