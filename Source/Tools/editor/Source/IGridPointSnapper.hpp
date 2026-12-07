#pragma once

// Grid snapping, the one input rule the views still own (it depends on the game's grid and on the
// snapping settings). Keeping things inside the map and at a minimum size is the Model's job.
class IGridPointSnapper
{
public:
    virtual ~IGridPointSnapper() = default;
    virtual int SnapX(bool enabled, int x) = 0;
    virtual int SnapY(bool enabled, int y) = 0;
};
