// SPDX-License-Identifier: GPL-3.0-only
// Cutscene (.thp / NMOV) upscaling: real-time shader sharpen or one-time local Lanczos cache.

#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace galaxy::render {
struct MovieFrame;
}

namespace galaxy::cutscene_upscale {

enum class Mode : std::uint8_t { Off = 0, Shader = 1, Local = 2 };

inline constexpr const char* kCutsceneUpscaleNames[] = {"off", "shader", "local"};

[[nodiscard]] Mode mode() noexcept;
void sync_from_runtime_settings() noexcept;
void set_game_pak(const std::filesystem::path& pak_path) noexcept;

[[nodiscard]] std::vector<std::filesystem::path> augment_movie_mod_folders(std::vector<std::filesystem::path> mod_folders);

[[nodiscard]] constexpr const char* mode_key(Mode mode) noexcept {
    switch (mode) {
    case Mode::Off: return "off";
    case Mode::Shader: return "shader";
    case Mode::Local: return "local";
    }
    return "off";
}

[[nodiscard]] inline Mode mode_from_key(std::string_view text) noexcept {
    if (text == "shader") return Mode::Shader;
    if (text == "local") return Mode::Local;
    return Mode::Off;
}

// Folder of locally upscaled .nmov replacements; empty until a local job finishes at least once.
[[nodiscard]] std::filesystem::path cache_folder(const std::filesystem::path& data_folder);

struct JobProgress {
    std::string movie;
    std::uint32_t done_frames = 0;
    std::uint32_t total_frames = 0;
};

struct JobCallbacks {
    std::function<void(JobProgress)> progress;
    std::function<void(std::string_view error)> error;
    std::function<void()> done;
    std::function<void()> cancelled;
};

// Stops the background job started by run_local_job_async (no-op when none is running).
void request_cancel_async_job() noexcept;
[[nodiscard]] bool async_job_running() noexcept;

// Background work: decode each cooked movie from `pak`, upscale 2x with the movie_upscale reference, write .nmov to cache.
// `cancel` is polled; returns when finished or cancelled.
void run_local_job(const std::filesystem::path& pak_path, const std::filesystem::path& cache_dir,
                   const std::atomic<bool>& cancel, const JobCallbacks& callbacks);

// Background local upscale from Settings (uses set_game_pak). Cancel with request_cancel_async_job().
void run_local_job_async(const JobCallbacks& callbacks);

[[nodiscard]] inline bool shader_upscale_active(Mode mode) noexcept { return mode == Mode::Shader; }
void set_mode(Mode mode) noexcept;
void clear_cache(const std::filesystem::path& cache_dir);

// Real-time sharpen on the movie planes before upload (Mode::Shader).
[[nodiscard]] const galaxy::render::MovieFrame* prepare_draw_frame(const galaxy::render::MovieFrame* frame,
                                                                    galaxy::render::MovieFrame& scratch) noexcept;

namespace test {
// Minimal cooked JPEG NMOV in memory; used by galaxy_nebula_cutscene_upscale_tests.
[[nodiscard]] std::vector<std::uint8_t> cooked_jpeg_nmov(std::uint32_t frames);
// Exposes upscale_movie_nmov for cancellation tests.
[[nodiscard]] bool upscale_cooked_nmov(const std::uint8_t* data, std::uint64_t size, std::vector<std::uint8_t>& out,
                                       const std::atomic<bool>& cancel);
}  // namespace test

}  // namespace galaxy::cutscene_upscale