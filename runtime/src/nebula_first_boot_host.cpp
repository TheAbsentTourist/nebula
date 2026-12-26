// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/nebula_first_boot_host.h"

#include "galaxy/launch_args.h"
#include "galaxy/mods.h"
#include "galaxy/nebula_first_boot.h"
#include "galaxy/nebula_cutscene_upscale.h"
#include "galaxy/render/host_window.h"
#include "galaxy/render_api.h"
#include "galaxy/ui/first_boot_menu.h"
#include "galaxy/ui/preview_recorder_menu.h"

#include <atomic>
#include <thread>

namespace galaxy::first_boot_host {
namespace {

std::filesystem::path s_data;
std::filesystem::path s_pak;
first_boot::Persisted s_persisted{};
std::atomic<first_boot::Stage> s_stage{first_boot::Stage::Complete};
std::atomic<bool> s_cancel_upscale{false};
bool s_preview_started = false;

bool eligible(const bool deterministic, const bool started_hidden, const bool timed) noexcept {
    return !deterministic && !started_hidden && !timed && launch_args().start_check == 0u && launch_args().extensions.empty();
}

first_boot::Inputs make_inputs(const bool shader_prep_active, const bool previews_needed, const bool ok) {
    first_boot::Inputs in{};
    in.eligible = ok;
    in.shader_prep_active = shader_prep_active;
    in.previews_needed = previews_needed;
    in.persisted = s_persisted;
    return in;
}

void run_local_upscale() {
    s_cancel_upscale.store(false, std::memory_order_release);
    std::thread([] {
        cutscene_upscale::JobCallbacks callbacks{};
        callbacks.progress = [](const cutscene_upscale::JobProgress progress) {
            if (progress.total_frames != 0u) {
                const std::uint32_t scaled =
                    static_cast<std::uint32_t>(std::min<std::uint64_t>(10000u, static_cast<std::uint64_t>(progress.done_frames) * 10000u /
                                                                                      progress.total_frames));
                ui::first_boot_menu::set_busy_progress(scaled);
            }
        };
        callbacks.error = [](std::string_view error) { ui::first_boot_menu::notify_local_progress(std::string(error)); };
        callbacks.done = [] { ui::first_boot_menu::notify_local_done(); };
        callbacks.cancelled = [] { ui::first_boot_menu::notify_local_cancelled(); };
        cutscene_upscale::run_local_job(s_pak, cutscene_upscale::cache_folder(s_data), s_cancel_upscale, callbacks);
    }).detach();
}

void finish_flow() {
    s_persisted.flow_complete = true;
    s_persisted.hd_textures_done = true;
    s_persisted.cutscenes_done = true;
    s_persisted.previews_done = true;
    first_boot::save_persisted(s_data, s_persisted);
    s_stage.store(first_boot::Stage::Complete, std::memory_order_release);
    ui::first_boot_menu::set_stage(first_boot::Stage::Complete);
    galaxy::render::request_native_settings_close();
}

}  // namespace

void configure(const std::filesystem::path& data_folder, const std::filesystem::path& game_pak) noexcept {
    s_data = data_folder;
    s_pak = game_pak;
    cutscene_upscale::set_game_pak(game_pak);
    first_boot::cleanup_stale_first_boot_artifacts(data_folder, galaxy::mods::mods_folder());
    s_persisted = first_boot::load_persisted(s_data);
    ui::first_boot_menu::set_local_upscale(run_local_upscale);
    ui::first_boot_menu::set_cancel_upscale([]() noexcept { s_cancel_upscale.store(true, std::memory_order_release); });
    // Shader preparation has not been observed yet; do not open HD textures before tick() sees prep complete.
    const first_boot::Stage start = first_boot::initial_stage(make_inputs(true, false, true));
    s_stage.store(start, std::memory_order_release);
    ui::first_boot_menu::set_stage(start);
}

void tick(const bool shader_prep_active, const bool previews_needed, const bool deterministic, const bool started_hidden,
          const bool timed) noexcept {
    const bool ok = eligible(deterministic, started_hidden, timed);
    if (!ok) {
        s_stage.store(first_boot::Stage::Complete, std::memory_order_release);
        return;
    }
    first_boot::Stage stage = first_boot::initial_stage(make_inputs(shader_prep_active, previews_needed, ok));
    if (stage == first_boot::Stage::WaitShaderPrep) {
        s_stage.store(stage, std::memory_order_release);
        ui::first_boot_menu::set_stage(stage);
        return;
    }
    const first_boot::Stage menu_stage = ui::first_boot_menu::stage();
    if (stage == first_boot::Stage::HdTextures && menu_stage == first_boot::Stage::Cutscenes) {
        s_persisted.hd_textures_done = true;
        first_boot::save_persisted(s_data, s_persisted);
        stage = first_boot::Stage::Cutscenes;
    }
    if (stage == first_boot::Stage::Cutscenes && menu_stage == first_boot::Stage::SettingPreviews) {
        s_persisted.cutscenes_done = true;
        first_boot::save_persisted(s_data, s_persisted);
        stage = previews_needed ? first_boot::Stage::SettingPreviews : first_boot::Stage::Done;
    }
    if (stage == first_boot::Stage::SettingPreviews) {
        if (!previews_needed) {
            stage = first_boot::Stage::Done;
        } else {
            if (!galaxy::render::native_settings_overlay_visible()) {
                galaxy::render::host_window::open_native_settings(0u);
            }
            if (!s_preview_started) {
                s_preview_started = ui::preview_recorder_menu::request_start();
            } else if (!ui::preview_recorder_menu::up()) {
                s_persisted.previews_done = true;
                first_boot::save_persisted(s_data, s_persisted);
                stage = first_boot::Stage::Done;
            }
        }
    }
    if (stage == first_boot::Stage::Done) {
        finish_flow();
        return;
    }
    if (stage == first_boot::Stage::HdTextures || stage == first_boot::Stage::Cutscenes) {
        if (!galaxy::render::native_settings_overlay_visible()) {
            galaxy::render::host_window::open_native_settings(0u);
        }
    }
    s_stage.store(stage, std::memory_order_release);
    ui::first_boot_menu::set_stage(stage);
}

bool blocks_boot() noexcept { return first_boot::blocks_boot(s_stage.load(std::memory_order_acquire)); }

bool blocks_title_previews() noexcept { return first_boot::blocks_title_previews(s_stage.load(std::memory_order_acquire)); }

}  // namespace galaxy::first_boot_host