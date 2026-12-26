#include "galaxy/file_select_number_layout.h"
#include "galaxy/file_select_ring.h"

#include <cmath>
#include <iostream>
#include <stdexcept>

using galaxy::file_select_number_layout::badge_screen_offset_above_icon_top_px;
using galaxy::file_select_number_layout::far_ring_item_y_dir;
using galaxy::file_select_number_layout::icon_top_lift_world;
using galaxy::file_select_number_layout::kBadgeAuthoredHalfHeightLayout;
using galaxy::file_select_number_layout::kBadgeClearanceAboveIconTopScreenPx;
using galaxy::file_select_number_layout::kCenterStarWorldX;
using galaxy::file_select_number_layout::kCenterStarWorldY;
using galaxy::file_select_number_layout::kCenterStarWorldZ;
using galaxy::file_select_number_layout::kIdleIconScale;
using galaxy::file_select_number_layout::kSelectedIconScale;
using galaxy::file_select_ring::kFarCameraEyeX;
using galaxy::file_select_ring::kFarCameraEyeY;
using galaxy::file_select_ring::kFarCameraEyeZ;
using galaxy::file_select_ring::kFarCameraTargetX;
using galaxy::file_select_ring::kFarCameraTargetY;
using galaxy::file_select_ring::kFarCameraTargetZ;
using galaxy::file_select_ring::kRingPlaneRadius;
using galaxy::file_select_ring::ring_plane_position;
using galaxy::file_select_ring::slot_azimuth_rad;

void expect(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

bool project_far_screen(float world_x, float world_y, float world_z, float& out_screen_x, float& out_screen_y) {
    const float ex = kFarCameraEyeX;
    const float ey = kFarCameraEyeY;
    const float ez = kFarCameraEyeZ;
    float fx = kFarCameraTargetX - ex;
    float fy = kFarCameraTargetY - ey;
    float fz = kFarCameraTargetZ - ez;
    const float flen = std::sqrt(fx * fx + fy * fy + fz * fz);
    if (flen <= 0.0f) {
        return false;
    }
    fx /= flen;
    fy /= flen;
    fz /= flen;

    float rx = fy * 0.0f - fz * 1.0f;
    float ry = fz * 0.0f - fx * 0.0f;
    float rz = fx * 1.0f - fy * 0.0f;
    const float rlen = std::sqrt(rx * rx + ry * ry + rz * rz);
    if (rlen <= 0.0f) {
        return false;
    }
    rx /= rlen;
    ry /= rlen;
    rz /= rlen;

    const float ux = ry * fz - rz * fy;
    const float uy = rz * fx - rx * fz;
    const float uz = rx * fy - ry * fx;

    const float vx = world_x - ex;
    const float vy = world_y - ey;
    const float vz = world_z - ez;
    const float depth = vx * fx + vy * fy + vz * fz;
    if (depth <= 0.0f) {
        return false;
    }

    const float vx_r = vx * rx + vy * ry + vz * rz;
    const float vy_u = vx * ux + vy * uy + vz * uz;

    constexpr float kHeight = 456.0f;
    const float focal = kHeight * 0.5f / std::tan(45.0f * 3.14159265f / 360.0f);
    const float width = kHeight * 16.0f / 9.0f;
    out_screen_x = width * 0.5f + vx_r * focal / depth;
    out_screen_y = kHeight * 0.5f - vy_u * focal / depth;
    return true;
}

void screen_y_for_slot(int slot, float icon_scale, float& icon_top_y, float& badge_center_y, float& badge_bottom_y) {
    const float az = slot_azimuth_rad(slot, 0.0f, 6);
    float px = 0.0f;
    float pz = 0.0f;
    ring_plane_position(kRingPlaneRadius, az, px, pz);

    float yx = 0.0f;
    float yy = 0.0f;
    float yz = 0.0f;
    far_ring_item_y_dir(px, 0.0f, pz, yx, yy, yz);

    const float top_lift = icon_top_lift_world(icon_scale);
    const float top_x = px + yx * top_lift;
    const float top_y = yy * top_lift;
    const float top_z = pz + yz * top_lift;

    float top_screen_x = 0.0f;
    float top_screen_y = 0.0f;
    expect(project_far_screen(top_x, top_y, top_z, top_screen_x, top_screen_y), "icon top projects");

    const float badge_center = top_screen_y - badge_screen_offset_above_icon_top_px();
    icon_top_y = top_screen_y;
    badge_center_y = badge_center;
    badge_bottom_y = badge_center + kBadgeAuthoredHalfHeightLayout;
}

void test_icon_top_lift_scales_with_selection() {
    expect(icon_top_lift_world(kSelectedIconScale) > icon_top_lift_world(kIdleIconScale), "icon top follows icon scale");
}

void test_badge_clears_icon_on_far_ring() {
    for (int slot = 0; slot < 6; ++slot) {
        for (float icon_scale : {kIdleIconScale, kSelectedIconScale}) {
            float icon_top_y = 0.0f;
            float badge_center_y = 0.0f;
            float badge_bottom_y = 0.0f;
            screen_y_for_slot(slot, icon_scale, icon_top_y, badge_center_y, badge_bottom_y);
            expect(badge_bottom_y + kBadgeClearanceAboveIconTopScreenPx <= icon_top_y + 1e-3f,
                   "badge clears the icon top on screen");
        }
    }
}

void test_badge_one_stays_below_center_star() {
    float star_screen_x = 0.0f;
    float star_screen_y = 0.0f;
    expect(project_far_screen(kCenterStarWorldX, kCenterStarWorldY, kCenterStarWorldZ, star_screen_x, star_screen_y),
           "center star projects");

  const int bottom_slot = 0;
    float icon_top_y = 0.0f;
    float badge_center_y = 0.0f;
    float badge_bottom_y = 0.0f;
    screen_y_for_slot(bottom_slot, kSelectedIconScale, icon_top_y, badge_center_y, badge_bottom_y);
    expect(badge_center_y > star_screen_y + 8.0f, "badge 1 stays well below the center star on screen");
    expect(badge_bottom_y > star_screen_y + 2.0f, "badge 1 does not cover the center star");
}

void test_clearance_is_tight_not_overshoot() {
    float icon_top_y = 0.0f;
    float badge_center_y = 0.0f;
    float badge_bottom_y = 0.0f;
    screen_y_for_slot(0, kIdleIconScale, icon_top_y, badge_center_y, badge_bottom_y);
    const float gap = icon_top_y - badge_bottom_y;
    expect(gap >= kBadgeClearanceAboveIconTopScreenPx - 0.5f, "clearance meets the minimum");
    expect(gap <= kBadgeClearanceAboveIconTopScreenPx + kBadgeAuthoredHalfHeightLayout + 4.0f,
           "clearance is not a large overshoot gap");
}

int main() {
    try {
        test_icon_top_lift_scales_with_selection();
        test_badge_clears_icon_on_far_ring();
        test_badge_one_stays_below_center_star();
        test_clearance_is_tight_not_overshoot();
        std::cout << "galaxy_file_select_number_layout_tests: passed\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "galaxy_file_select_number_layout_tests: " << ex.what() << '\n';
        return 1;
    }
}