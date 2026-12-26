// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/ui/first_boot_menu.h"

#include "galaxy/luma_system_platform.h"
#include "galaxy/mod_import.h"
#include "galaxy/mods.h"
#include "galaxy/platform_paths.h"
#include "galaxy/nebula_cutscene_upscale.h"
#include "galaxy/render/host_window.h"
#include "galaxy/virtual_keys.h"

#include <nebula_game_api.h>

#include <algorithm>
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace galaxy::ui::first_boot_menu {
namespace {

enum class HdPhase : unsigned { Ask, PickZip, Importing };
enum class CutscenePhase : unsigned { Ask, Upscaling };

std::atomic<first_boot::Stage> s_stage{first_boot::Stage::Complete};
std::atomic<HdPhase> s_hd_phase{HdPhase::Ask};
std::atomic<CutscenePhase> s_cutscene_phase{CutscenePhase::Ask};
std::atomic<bool> s_importing{false};
std::atomic<bool> s_upscaling{false};
std::atomic<std::uint32_t> s_progress{0};
LocalUpscaleFn s_local_upscale = nullptr;
CancelUpscaleFn s_cancel_upscale = nullptr;
std::string s_status;
std::mutex s_status_mutex;

void set_status(std::string text) {
    const std::lock_guard<std::mutex> lock(s_status_mutex);
    s_status = std::move(text);
}

std::string status_copy() {
    const std::lock_guard<std::mutex> lock(s_status_mutex);
    return s_status;
}

void publish_progress(const std::uint32_t progress_10000) noexcept {
    const std::uint32_t clamped = std::min(progress_10000, 10000u);
    std::uint32_t prior = s_progress.load(std::memory_order_relaxed);
    while (clamped > prior && !s_progress.compare_exchange_weak(prior, clamped, std::memory_order_relaxed)) {
    }
}

[[nodiscard]] int status_number_with_progress(const int phase) noexcept {
    return phase | (static_cast<int>(s_progress.load(std::memory_order_acquire)) << NEBULA_FIRST_BOOT_PROGRESS_SHIFT);
}

void reset_hd_phase() noexcept { s_hd_phase.store(HdPhase::Ask, std::memory_order_relaxed); }

void reset_cutscene_phase() noexcept { s_cutscene_phase.store(CutscenePhase::Ask, std::memory_order_relaxed); }

void after_hd_step() { s_stage.store(first_boot::Stage::Cutscenes, std::memory_order_release); }

void after_cutscene_step() { s_stage.store(first_boot::Stage::SettingPreviews, std::memory_order_release); }

void import_paths(std::vector<std::filesystem::path> paths) {
    s_hd_phase.store(HdPhase::Importing, std::memory_order_release);
    s_importing.store(true, std::memory_order_release);
    s_progress.store(0, std::memory_order_release);
    std::thread([paths = std::move(paths)] {
        const auto mods_root = mods::mods_folder();
        const std::size_t count = paths.size();
        for (std::size_t i = 0; i < count; ++i) {
            const std::filesystem::path& path = paths[i];
            const auto progress = [i, count](const mods::ImportProgress& p) {
                std::uint32_t file_progress = 0;
                if (p.total != 0u) {
                    file_progress = static_cast<std::uint32_t>(std::min<std::uint64_t>(10000u, p.done * 10000u / p.total));
                } else if (p.done != 0u) {
                    file_progress = std::min(s_progress.load(std::memory_order_relaxed) + 1u, 9999u);
                }
                const std::uint64_t overall =
                    count == 1u ? file_progress : (i * 10000u + file_progress) / count;
                publish_progress(static_cast<std::uint32_t>(overall));
            };
            const mods::ImportResult result = mods::import_mod(path, mods_root, progress);
            set_status(result.ok ? result.message : (result.message.empty() ? "Import failed" : result.message));
        }
        publish_progress(10000u);
        s_importing.store(false, std::memory_order_release);
        after_hd_step();
    }).detach();
}

void start_local_upscale() {
    s_cutscene_phase.store(CutscenePhase::Upscaling, std::memory_order_release);
    s_progress.store(0, std::memory_order_release);
    if (s_upscaling.exchange(true)) return;
    if (s_local_upscale != nullptr) {
        s_local_upscale();
    } else {
        s_upscaling.store(false, std::memory_order_release);
        after_cutscene_step();
    }
}

void hd_yes() {
    luma_system::open_link_fire_and_forget(kRecommendedHdTexturePackUrl);
    s_hd_phase.store(HdPhase::PickZip, std::memory_order_release);
}

void hd_pick_zip() {
    render::host_window::pick_files(render::host_window::FilePick::ModArchives,
                                    [](galaxy::PickedFiles picked) { import_paths(std::move(picked.files)); });
}

}  // namespace

void notify_local_progress(const std::string line) { set_status(line); }

void notify_local_done() noexcept {
    publish_progress(10000u);
    s_upscaling.store(false, std::memory_order_release);
    cutscene_upscale::set_mode(cutscene_upscale::Mode::Local);
    s_stage.store(first_boot::Stage::SettingPreviews, std::memory_order_release);
}

void notify_local_cancelled() noexcept {
    s_upscaling.store(false, std::memory_order_release);
    cutscene_upscale::set_mode(cutscene_upscale::Mode::Off);
    cutscene_upscale::clear_cache(cutscene_upscale::cache_folder(galaxy::nebula_data_directory()));
    after_cutscene_step();
}

std::uint32_t busy_progress_10000() noexcept { return s_progress.load(std::memory_order_acquire); }

void set_busy_progress(const std::uint32_t progress_10000) noexcept { publish_progress(progress_10000); }

void test_enter_hd_importing() noexcept {
    s_stage.store(first_boot::Stage::HdTextures, std::memory_order_release);
    s_hd_phase.store(HdPhase::Importing, std::memory_order_release);
    s_progress.store(0, std::memory_order_release);
}

void test_enter_cutscene_upscaling() noexcept {
    s_stage.store(first_boot::Stage::Cutscenes, std::memory_order_release);
    s_cutscene_phase.store(CutscenePhase::Upscaling, std::memory_order_release);
    s_progress.store(0, std::memory_order_release);
}

void test_publish_progress(const std::uint32_t progress_10000) noexcept { publish_progress(progress_10000); }
void set_local_upscale(const LocalUpscaleFn start) noexcept { s_local_upscale = start; }

void set_cancel_upscale(const CancelUpscaleFn cancel) noexcept { s_cancel_upscale = cancel; }

void set_stage(const first_boot::Stage stage) noexcept {
    const first_boot::Stage prior = s_stage.load(std::memory_order_relaxed);
    if (prior != stage) {
        if (stage == first_boot::Stage::HdTextures) {
            reset_hd_phase();
        }
        if (stage == first_boot::Stage::Cutscenes) {
            reset_cutscene_phase();
        }
    }
    s_stage.store(stage, std::memory_order_release);
}

first_boot::Stage stage() noexcept { return s_stage.load(std::memory_order_acquire); }

bool up() noexcept {
    const first_boot::Stage st = stage();
    return st == first_boot::Stage::HdTextures || st == first_boot::Stage::Cutscenes;
}

bool standalone() noexcept { return up(); }

int view_status_number() noexcept {
    const first_boot::Stage st = stage();
    if (st == first_boot::Stage::HdTextures) {
        switch (s_hd_phase.load(std::memory_order_acquire)) {
        case HdPhase::Ask:
            return NEBULA_FIRST_BOOT_HD_ASK;
        case HdPhase::PickZip:
            return NEBULA_FIRST_BOOT_HD_PICK;
        case HdPhase::Importing:
            return status_number_with_progress(NEBULA_FIRST_BOOT_HD_BUSY);
        }
    }
    if (st == first_boot::Stage::Cutscenes) {
        switch (s_cutscene_phase.load(std::memory_order_acquire)) {
        case CutscenePhase::Ask:
            return NEBULA_FIRST_BOOT_CUTSCENE_ASK;
        case CutscenePhase::Upscaling:
            return status_number_with_progress(NEBULA_FIRST_BOOT_CUTSCENE_BUSY);
        }
    }
    return 0;
}

unsigned popup_choice_count() noexcept {
    const first_boot::Stage st = stage();
    if (st == first_boot::Stage::HdTextures) {
        switch (s_hd_phase.load(std::memory_order_acquire)) {
        case HdPhase::Ask:
        case HdPhase::PickZip:
            return 2u;
        case HdPhase::Importing:
            return 0u;
        }
    }
    if (st == first_boot::Stage::Cutscenes) {
        switch (s_cutscene_phase.load(std::memory_order_acquire)) {
        case CutscenePhase::Ask:
            return 2u;
        case CutscenePhase::Upscaling:
            return 1u;
        }
    }
    return 0u;
}

void apply_popup_choice(const unsigned index) noexcept {
    const first_boot::Stage st = stage();
    if (st == first_boot::Stage::HdTextures) {
        switch (s_hd_phase.load(std::memory_order_acquire)) {
        case HdPhase::Ask:
            if (index == 0u) {
                hd_yes();
            } else {
                after_hd_step();
            }
            break;
        case HdPhase::PickZip:
            if (index == 0u) {
                hd_pick_zip();
            } else {
                after_hd_step();
            }
            break;
        case HdPhase::Importing:
            break;
        }
        return;
    }
    if (st == first_boot::Stage::Cutscenes) {
        switch (s_cutscene_phase.load(std::memory_order_acquire)) {
        case CutscenePhase::Ask:
            if (index == 0u) {
                start_local_upscale();
            } else {
                cutscene_upscale::set_mode(cutscene_upscale::Mode::Off);
                after_cutscene_step();
            }
            break;
        case CutscenePhase::Upscaling:
            if (index == 0u && s_cancel_upscale != nullptr) {
                s_cancel_upscale();
            }
            break;
        }
    }
}

void apply_game_choice(const bool apply_button) noexcept {
    const unsigned count = popup_choice_count();
    if (count == 0u) {
        if (!apply_button && s_cutscene_phase.load(std::memory_order_acquire) == CutscenePhase::Upscaling) {
            apply_popup_choice(0u);
        }
        return;
    }
    if (count == 1u) {
        apply_popup_choice(0u);
        return;
    }
    apply_popup_choice(apply_button ? 0u : 1u);
}

bool fill(render::NativeSettingsView& view) {
    const first_boot::Stage st = stage();
    if (st != first_boot::Stage::HdTextures && st != first_boot::Stage::Cutscenes) {
        return false;
    }
    view.open = true;
    view.locked = true;
    view.rows.clear();
    view.help.clear();
    view.status = render::NativeSettingsStatus::FirstBoot;
    view.status_number = view_status_number();
    view.footer = render::NativeSettingsFooter::None;
    view.footer_word.clear();
    const unsigned choices = popup_choice_count();
    const bool busy_with_progress =
        (st == first_boot::Stage::HdTextures &&
         s_hd_phase.load(std::memory_order_acquire) == HdPhase::Importing) ||
        (st == first_boot::Stage::Cutscenes &&
         s_cutscene_phase.load(std::memory_order_acquire) == CutscenePhase::Upscaling);
    if (busy_with_progress || choices == 0u) {
        view.progress = static_cast<int>(busy_progress_10000());
        view.status_text = status_copy();
    } else {
        view.status_text.clear();
        view.progress = 0;
    }
    return true;
}

bool settings_action(const render::NativeSettingsInput input) noexcept {
    if (!up()) {
        return false;
    }
    switch (input) {
    case render::NativeSettingsInput::Apply:
        apply_game_choice(true);
        return true;
    case render::NativeSettingsInput::Close:
        apply_game_choice(false);
        return true;
    default:
        return false;
    }
}

bool key(const unsigned key, const bool was_down, const bool /*accept*/) {
    if (!up()) {
        return false;
    }
    const unsigned choices = popup_choice_count();
    if (choices == 0u) {
        if (back_key(key, was_down)) {
            if (stage() == first_boot::Stage::Cutscenes &&
                s_cutscene_phase.load(std::memory_order_acquire) == CutscenePhase::Upscaling && s_cancel_upscale != nullptr) {
                s_cancel_upscale();
            }
        }
        return true;
    }
    // Keys while choices are shown: first_boot_popup_key (native_settings.cpp).
    (void)key;
    (void)was_down;
    return true;
}

}  // namespace galaxy::ui::first_boot_menu