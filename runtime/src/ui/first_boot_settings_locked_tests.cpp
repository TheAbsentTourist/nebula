// First-boot prompts stay locked through fill_screen_view so the boot scene does not CloseUnseen them away.
#include "galaxy/nebula_first_boot.h"
#include "galaxy/render_api.h"
#include "galaxy/ui/first_boot_menu.h"
#include "galaxy/ui/settings_threads.h"

#include <nebula_game_api.h>

#include <cstdio>
#include <string>

namespace {

bool expect(const bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "first_boot_settings_locked_tests: %s\n", what);
    }
    return ok;
}

bool g_cancel_upscale_called = false;

void test_cancel_upscale_hook() noexcept { g_cancel_upscale_called = true; }

}  // namespace

int main() {
    using galaxy::first_boot::Stage;
    using galaxy::render::NativeSettingsInput;

    bool ok = true;

    galaxy::ui::first_boot_menu::set_stage(Stage::HdTextures);
    galaxy::render::native_settings_input(NativeSettingsInput::Open, 0);
    galaxy::render::NativeSettingsView view = galaxy::render::native_settings_view();
    ok &= expect(view.open, "overlay open for HD textures prompt");
    ok &= expect(view.locked != 0, "view locked after fill_screen_view");
    ok &= expect(galaxy::ui::first_boot_menu::up(), "first-boot menu counts as asking");

    ok &= expect(view.rows.empty(), "popup mode uses no settings rows");
    ok &= expect(view.status_number == NEBULA_FIRST_BOOT_HD_ASK, "HD ask phase encoded in status_number");
    ok &= expect(galaxy::ui::first_boot_menu::popup_choice_count() == 2u, "HD ask has yes/no");
    ok &= expect(view.pages.empty(), "settings tabs hidden during first boot");
    ok &= expect(view.footer == galaxy::render::NativeSettingsFooter::None, "Apply/Back footer hidden during first boot");
    ok &= expect(view.status == galaxy::render::NativeSettingsStatus::FirstBoot, "first-boot standalone status");
    ok &= expect(galaxy::ui::first_boot_menu::standalone(), "standalone chrome while first-boot menu is up");

    galaxy::ui::first_boot_menu::apply_popup_choice(0u);
    view = galaxy::render::native_settings_view();
    ok &= expect(view.status_number == NEBULA_FIRST_BOOT_HD_PICK, "Yes advances to zip pick phase");
    ok &= expect(galaxy::ui::first_boot_menu::popup_choice_count() == 2u, "zip pick has two choices");

    galaxy::ui::first_boot_menu::apply_popup_choice(1u);
    ok &= expect(galaxy::ui::first_boot_menu::stage() == Stage::Cutscenes, "skip HD advances to cutscenes");
    view = galaxy::render::native_settings_view();
    ok &= expect(view.status_number == NEBULA_FIRST_BOOT_CUTSCENE_ASK, "cutscene ask phase");

    const bool visible_before = galaxy::render::native_settings_overlay_visible();
    galaxy::render::native_settings_input(NativeSettingsInput::CloseUnseen, 0);
    ok &= expect(galaxy::render::native_settings_overlay_visible() == visible_before,
                 "CloseUnseen does not hide first-boot prompt");
    view = galaxy::render::native_settings_view();
    ok &= expect(view.locked != 0, "still locked after CloseUnseen");
    ok &= expect(view.open, "still open after CloseUnseen");

    galaxy::ui::first_boot_menu::test_enter_hd_importing();
    galaxy::ui::first_boot_menu::test_publish_progress(2500u);
    view = galaxy::render::native_settings_view();
    ok &= expect(view.status_number == (NEBULA_FIRST_BOOT_HD_BUSY | (2500 << NEBULA_FIRST_BOOT_PROGRESS_SHIFT)),
                 "HD importing encodes live progress in status_number");
    ok &= expect(view.progress == 2500, "HD importing publishes progress into native_settings_view");

    galaxy::ui::first_boot_menu::test_publish_progress(1000u);
    view = galaxy::render::native_settings_view();
    ok &= expect(view.progress == 2500, "HD importing progress never moves backwards");

    galaxy::ui::first_boot_menu::test_enter_cutscene_upscaling();
    galaxy::ui::first_boot_menu::test_publish_progress(4000u);
    view = galaxy::render::native_settings_view();
    ok &= expect(view.status_number == (NEBULA_FIRST_BOOT_CUTSCENE_BUSY | (4000 << NEBULA_FIRST_BOOT_PROGRESS_SHIFT)),
                 "cutscene upscale encodes live progress in status_number");
    ok &= expect(view.progress == 4000, "cutscene upscale publishes progress into native_settings_view");

    g_cancel_upscale_called = false;
    galaxy::ui::first_boot_menu::set_cancel_upscale(test_cancel_upscale_hook);
    galaxy::ui::first_boot_menu::set_local_upscale([] {});
    galaxy::ui::first_boot_menu::set_stage(Stage::Cutscenes);
    galaxy::ui::first_boot_menu::apply_popup_choice(0u);
    ok &= expect(galaxy::ui::first_boot_menu::popup_choice_count() == 1u, "upscaling busy shows cancel");
    g_cancel_upscale_called = false;
    galaxy::ui::first_boot_menu::apply_game_choice(true);
    ok &= expect(g_cancel_upscale_called, "Apply on single-choice cancel triggers cancel");
    g_cancel_upscale_called = false;
    galaxy::ui::first_boot_menu::apply_game_choice(false);
    ok &= expect(g_cancel_upscale_called, "Close on single-choice cancel triggers cancel");
    galaxy::ui::first_boot_menu::notify_local_cancelled();
    galaxy::ui::first_boot_menu::set_cancel_upscale(nullptr);
    galaxy::ui::first_boot_menu::set_local_upscale(nullptr);

    galaxy::ui::first_boot_menu::set_stage(Stage::Complete);
    galaxy::render::native_settings_input(NativeSettingsInput::Close, 0);
    galaxy::ui::finish_settings_threads(5000);

    std::fprintf(stderr, "first_boot_settings_locked_tests: %s\n", ok ? "ok" : "FAILED");
    return ok ? 0 : 1;
}