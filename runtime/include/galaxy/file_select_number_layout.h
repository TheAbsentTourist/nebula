#pragma once

#include "galaxy/file_select_ring.h"

#include <cmath>

namespace galaxy::file_select_number_layout {

// World draw scale for file-select planets and fellow heads (FileSelectItem::control).
inline constexpr float kIconDrawScale = 30.0f;
// Planet / icon anchor lift along the item +Y axis (30 * 30 in game code).
inline constexpr float kIconBaseLift = kIconDrawScale * kIconDrawScale;

// Half-height of the tallest file-select icon mesh in model units at draw scale 1 (planet and fellow heads).
inline constexpr float kIconHalfHeightModel = 35.0f;

inline constexpr float kIdleIconScale = 1.0f;
inline constexpr float kSelectedIconScale = 1.2f;

// Clearance from the icon's projected top to the badge layout anchor, in game screen Y units (positive = move up).
inline constexpr float kBadgeClearanceAboveIconTopScreenPx = 18.0f;
// Authored badge disc radius in layout units at scale 1, times NebulaFileSelectNumberScale.
inline constexpr float kBadgeAuthoredHalfHeightLayout = 0.65f * 42.0f;
inline float icon_top_lift_world(float icon_scale) noexcept {
    return kIconBaseLift + kIconHalfHeightModel * kIconDrawScale * icon_scale;
}

inline float badge_screen_offset_above_icon_top_px() noexcept {
    return kBadgeClearanceAboveIconTopScreenPx + kBadgeAuthoredHalfHeightLayout;
}

// +Y axis for a far-ring file item that faces the elevated file-select camera (makeMtxFrontUpPos in game code).
inline void far_ring_item_y_dir(float pos_x, float pos_y, float pos_z, float& out_yx, float& out_yy, float& out_yz) noexcept {
    using namespace file_select_ring;
    float fx = kFarCameraEyeX - pos_x;
    float fy = kFarCameraEyeY - pos_y;
    float fz = kFarCameraEyeZ - pos_z;
    const float flen = std::sqrt(fx * fx + fy * fy + fz * fz);
    if (flen > 0.0f) {
        fx /= flen;
        fy /= flen;
        fz /= flen;
    }

    const float world_up_x = 0.0f;
    const float world_up_y = 1.0f;
    const float world_up_z = 0.0f;

    float axis_x_x = world_up_y * fz - world_up_z * fy;
    float axis_x_y = world_up_z * fx - world_up_x * fz;
    float axis_x_z = world_up_x * fy - world_up_y * fx;
    const float axis_x_len = std::sqrt(axis_x_x * axis_x_x + axis_x_y * axis_x_y + axis_x_z * axis_x_z);
    if (axis_x_len > 0.0f) {
        axis_x_x /= axis_x_len;
        axis_x_y /= axis_x_len;
        axis_x_z /= axis_x_len;
    }

    out_yx = fz * axis_x_y - fy * axis_x_z;
    out_yy = fx * axis_x_z - fz * axis_x_x;
    out_yz = fy * axis_x_x - fx * axis_x_y;
    const float axis_y_len = std::sqrt(out_yx * out_yx + out_yy * out_yy + out_yz * out_yz);
    if (axis_y_len > 0.0f) {
        out_yx /= axis_y_len;
        out_yy /= axis_y_len;
        out_yz /= axis_y_len;
    }
}

}  // namespace galaxy::file_select_number_layout