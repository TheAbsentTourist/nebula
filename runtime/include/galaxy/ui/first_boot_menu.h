// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "galaxy/nebula_first_boot.h"

#include <cstdint>
#include "galaxy/native_settings_pad.h"
#include "galaxy/render_api.h"
#include "galaxy/virtual_keys.h"

namespace galaxy::ui::first_boot_menu {

// Matches preview_recorder_menu::key: Escape and Back only — not settings_pad::kBack (0x20 == VK_SPACE).
[[nodiscard]] inline constexpr bool back_key(unsigned key, bool was_down) noexcept {
    return !was_down && (key == VK_ESCAPE || key == VK_BACK);
}
[[nodiscard]] inline constexpr bool activate_key(unsigned key, bool was_down, bool accept) noexcept {
    return accept || (!was_down && (key == galaxy::input::settings_pad::kKeyAccept || key == VK_RETURN || key == VK_SPACE));
}

inline constexpr const char* kRecommendedHdTexturePackUrl =
    "https://emulationking.com/nintendo/wii/games/supermariogalaxy/texturepacks/cdamjcandrazius/";

using LocalUpscaleFn = void (*)();
using CancelUpscaleFn = void (*)() noexcept;
void set_local_upscale(LocalUpscaleFn start) noexcept;
void set_cancel_upscale(CancelUpscaleFn cancel) noexcept;

void set_stage(first_boot::Stage stage) noexcept;
[[nodiscard]] first_boot::Stage stage() noexcept;

[[nodiscard]] bool up() noexcept;
// True while the menu should show the standalone first-boot card (no settings tabs, Apply, or Back).
[[nodiscard]] bool standalone() noexcept;
[[nodiscard]] bool fill(render::NativeSettingsView& view);
[[nodiscard]] bool key(unsigned key, bool was_down, bool accept);
// Encodes the popup step for NEBULA_SETTINGS_STATUS_FIRST_BOOT (`status_number` low bits).
[[nodiscard]] int view_status_number() noexcept;
[[nodiscard]] unsigned popup_choice_count() noexcept;
void apply_popup_choice(unsigned index) noexcept;
// Game question buttons: Apply = primary, Close = secondary (yes/no, select zip/skip).
void apply_game_choice(bool apply_button) noexcept;
[[nodiscard]] bool settings_action(render::NativeSettingsInput input) noexcept;

void notify_local_progress(std::string line);
void notify_local_done() noexcept;
void notify_local_cancelled() noexcept;

[[nodiscard]] std::uint32_t busy_progress_10000() noexcept;
void set_busy_progress(std::uint32_t progress_10000) noexcept;

// Test-only entry points (galaxy_first_boot_settings_locked_tests); not called from production code.
void test_enter_hd_importing() noexcept;
void test_enter_cutscene_upscaling() noexcept;
void test_publish_progress(std::uint32_t progress_10000) noexcept;

}  // namespace galaxy::ui::first_boot_menu