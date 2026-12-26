#include "galaxy/nebula_cutscene_upscale.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <string_view>
#include <thread>
#include <vector>

namespace {

bool expect(const bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "galaxy_nebula_cutscene_upscale_tests: %s\n", what);
    }
    return ok;
}

}  // namespace

int main() {
    bool ok = true;
    ok &= expect(galaxy::cutscene_upscale::mode_from_key("shader") == galaxy::cutscene_upscale::Mode::Shader,
                 "parse shader");
    ok &= expect(galaxy::cutscene_upscale::mode_from_key("local") == galaxy::cutscene_upscale::Mode::Local, "parse local");
    ok &= expect(galaxy::cutscene_upscale::mode_from_key("off") == galaxy::cutscene_upscale::Mode::Off, "parse off");
    ok &= expect(galaxy::cutscene_upscale::shader_upscale_active(galaxy::cutscene_upscale::Mode::Shader),
                 "shader sharpen on");
    ok &= !galaxy::cutscene_upscale::shader_upscale_active(galaxy::cutscene_upscale::Mode::Off);
    ok &= expect(galaxy::cutscene_upscale::mode_key(galaxy::cutscene_upscale::Mode::Local) == std::string_view{"local"},
                 "mode key");

    const std::vector<std::uint8_t> movie = galaxy::cutscene_upscale::test::cooked_jpeg_nmov(96u);
    std::atomic<bool> cancel{false};
    std::vector<std::uint8_t> upscaled;
    std::thread worker([&] {
        (void)galaxy::cutscene_upscale::test::upscale_cooked_nmov(movie.data(), movie.size(), upscaled, cancel);
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    cancel.store(true, std::memory_order_release);
    worker.join();
    ok &= expect(upscaled.empty(), "cancelled upscale writes no output buffer");

    cancel.store(false, std::memory_order_release);
    ok &= expect(galaxy::cutscene_upscale::test::upscale_cooked_nmov(movie.data(), movie.size(), upscaled, cancel),
                 "short movie upscales without cancel");
    ok &= expect(!upscaled.empty(), "upscaled bytes produced");

    std::fprintf(stderr, ok ? "galaxy_nebula_cutscene_upscale_tests: ok\n" : "galaxy_nebula_cutscene_upscale_tests: failed\n");
    return ok ? 0 : 1;
}