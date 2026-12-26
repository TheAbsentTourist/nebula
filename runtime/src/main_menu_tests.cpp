#include "galaxy/main_menu.h"

#include <cmath>
#include <cstring>
#include <iostream>
#include <stdexcept>

namespace {
using galaxy::main_menu::MenuButton;
using galaxy::main_menu::PlayLabel;
using galaxy::main_menu::kTitleChordL1;
using galaxy::main_menu::kTitleChordR1;
using galaxy::main_menu::kTitleChordSpace;
using galaxy::main_menu::menu_neighbor;
using galaxy::main_menu::play_label;
using galaxy::main_menu::kInputModeAuto;
using galaxy::main_menu::kInputModeController;
using galaxy::main_menu::kInputModeKeyboardMouse;
using galaxy::main_menu::menu_navigation_controller_led;
using galaxy::main_menu::title_prefers_keyboard_prompt;
using galaxy::main_menu::title_start_held;
using galaxy::main_menu::title_start_pressed;

void expect(const bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void test_play_label() {
    expect(play_label(false) == PlayLabel::NewGame, "no saves -> New Game");
    expect(play_label(true) == PlayLabel::Play, "any save -> Play");
}

void test_title_start() {
    expect(title_start_held(kTitleChordSpace, true), "keyboard: space held");
    expect(!title_start_held(kTitleChordL1 | kTitleChordR1, true), "keyboard ignores shoulders");
    expect(title_start_held(kTitleChordL1 | kTitleChordR1, false), "pad: L1 and R1");
    expect(!title_start_held(kTitleChordL1, false), "pad: L1 alone");
    expect(title_start_pressed(kTitleChordSpace, 0, true), "space edge");
    expect(!title_start_pressed(kTitleChordSpace, kTitleChordSpace, true), "space hold");
    expect(title_start_pressed(kTitleChordL1 | kTitleChordR1, 0, false), "shoulders edge");
}

void test_title_input_mode_switching() {
    expect(!menu_navigation_controller_led(kInputModeKeyboardMouse, true), "keyboard mode ignores host pad lead");
    expect(menu_navigation_controller_led(kInputModeController, false), "controller mode always pad");
    expect(title_prefers_keyboard_prompt(kInputModeKeyboardMouse, true), "keyboard mode wants space prompt");
    expect(title_prefers_keyboard_prompt(kInputModeAuto, false), "auto after keyboard uses space");
    expect(!title_prefers_keyboard_prompt(kInputModeAuto, true), "auto after pad uses shoulders");

    const std::uint32_t shoulders = kTitleChordL1 | kTitleChordR1;
    expect(title_start_pressed(kTitleChordSpace, 0, title_prefers_keyboard_prompt(kInputModeAuto, false)),
           "auto keyboard: space starts after switch");
    expect(!title_start_pressed(shoulders, 0, title_prefers_keyboard_prompt(kInputModeAuto, false)),
           "auto keyboard: shoulders do not start");
    expect(title_start_pressed(shoulders, 0, title_prefers_keyboard_prompt(kInputModeAuto, true)),
           "auto pad: shoulders start");
    expect(!title_start_pressed(kTitleChordSpace, 0, title_prefers_keyboard_prompt(kInputModeAuto, true)),
           "auto pad: space alone does not start");
    expect(title_start_pressed(kTitleChordSpace, shoulders, title_prefers_keyboard_prompt(kInputModeAuto, false)),
           "switching auto to keyboard: space edge after shoulders held");
}

void test_report_issue_url() {
    expect(std::strstr(galaxy::main_menu::kReportIssueUrl, "TheAbsentTourist/Nebula-Modernized/issues/new") != nullptr,
           "report issue URL");
}

void test_menu_navigation() {
    expect(menu_neighbor(MenuButton::Play, 1) == MenuButton::Settings, "down from play");
    expect(menu_neighbor(MenuButton::Settings, 1) == MenuButton::Quit, "down from settings");
    expect(menu_neighbor(MenuButton::Quit, 1) == MenuButton::GitHub, "down to github");
    expect(menu_neighbor(MenuButton::GitHub, -1) == MenuButton::Quit, "up from github");
    expect(menu_neighbor(MenuButton::Play, -1) == MenuButton::Play, "up from play stays");
}

void test_vertical_layout_common() {
    constexpr float kNominalPillHeight = 42.0f;
    // Measured PicLogo / PicLogoGalaxy art span on 16:9 (~504 px at 1440p → ~160 layout lines).
    constexpr float kNominalLogoArtHeight = 160.0f;
    constexpr float kNominalCopyrightHeight = 18.0f;
    constexpr float kScreenHalf = galaxy::main_menu::kAuthoredScreenLines * 0.5f;
    const float stack_gap = galaxy::main_menu::stack_gap_for_pill(kNominalPillHeight);

    auto assert_layout = [&](const galaxy::main_menu::VerticalLayout& layout, float screen_half, const char* label) {
        (void)label;
        expect(layout.logo_bottom_y > layout.play_top_y + galaxy::main_menu::kLogoGapAbovePlay - 1e-3f,
               "logo bottom clears play top");
        expect(layout.logo_top_y <= screen_half - galaxy::main_menu::kLogoTopMargin + 1e-3f,
               "logo top within top margin");
        expect(layout.quit_bottom_y >= layout.copyright_top_y + galaxy::main_menu::kQuitGapAboveCopyright - 1e-3f,
               "quit sits above copyright");
        expect(layout.copyright_bottom_y >= -screen_half + galaxy::main_menu::kCopyrightBottomMargin - 1e-3f,
               "copyright stays above the bottom margin");
        expect(layout.copyright_top_y < layout.quit_bottom_y, "copyright is below quit");
        expect(layout.play_center_y < 10.0f + 1e-3f, "play lowered from the old fixed y=10 slot");
        expect(layout.logo_scale >= galaxy::main_menu::kLogoPreferredScale - 1e-4f,
               "16:9 upper band allows the preferred logo scale");
        const float upper_bottom = layout.play_top_y + galaxy::main_menu::kLogoGapAbovePlay;
        const float upper_top = screen_half - galaxy::main_menu::kLogoTopMargin;
        const float upper_mid = (upper_top + upper_bottom) * 0.5f;
        expect(std::fabs(layout.logo_center_y - upper_mid) < 1e-3f, "logo is centred in the upper band");
        const float visible_height = layout.logo_top_y - layout.logo_bottom_y;
        const float available = upper_top - upper_bottom;
        expect(visible_height > 140.0f, "visible logo is not shrunk to a tiny band");
        const bool at_preferred_scale = layout.logo_scale >= galaxy::main_menu::kLogoPreferredScale - 1e-4f;
        expect(visible_height >= available * 0.75f - 1e-3f || at_preferred_scale,
               "visible logo fills the band or runs at the preferred scale cap");
    };

    galaxy::main_menu::VerticalLayoutInput input16{};
    input16.screen_half_height = kScreenHalf;
    input16.pill_height = kNominalPillHeight;
    input16.stack_gap = stack_gap;
    input16.logo_art_height = kNominalLogoArtHeight;
    input16.copyright_height = kNominalCopyrightHeight;
    const galaxy::main_menu::VerticalLayout layout16 = galaxy::main_menu::compute_vertical_layout(input16);
    assert_layout(layout16, kScreenHalf, "16:9");

    // 4:3: taller layout canvas (vertical_fit > 1) keeps the same gaps with more vertical room.
    constexpr float kFourThreeVerticalFit = 16.0f / 9.0f / (4.0f / 3.0f);
    galaxy::main_menu::VerticalLayoutInput input43 = input16;
    input43.screen_half_height = kScreenHalf * kFourThreeVerticalFit;
    const galaxy::main_menu::VerticalLayout layout43 = galaxy::main_menu::compute_vertical_layout(input43);
    assert_layout(layout43, input43.screen_half_height, "4:3");
    expect(layout43.logo_scale >= layout16.logo_scale - 1e-4f, "4:3 allows equal or larger logo scale");
    expect(std::fabs(layout43.play_center_y - layout16.play_center_y) < 1e-3f,
           "4:3 uses the same stack anchor; extra height goes to the logo");
    expect(layout43.copyright_bottom_y < layout16.copyright_bottom_y, "4:3 copyright sits nearer the taller bottom edge");
}

void test_vertical_layout_without_logo_does_not_push_stack_past_copyright() {
    constexpr float kNominalPillHeight = 42.0f;
    constexpr float kScreenHalf = galaxy::main_menu::kAuthoredScreenLines * 0.5f;
    const float stack_gap = galaxy::main_menu::stack_gap_for_pill(kNominalPillHeight);

    galaxy::main_menu::VerticalLayoutInput input{};
    input.screen_half_height = kScreenHalf;
    input.pill_height = kNominalPillHeight;
    input.stack_gap = stack_gap;
    input.logo_art_height = 0.0f;
    input.copyright_height = 18.0f;

    const galaxy::main_menu::VerticalLayout layout = galaxy::main_menu::compute_vertical_layout(input);
    const float quit_bottom = layout.quit_center_y - kNominalPillHeight * 0.5f;
    expect(quit_bottom >= layout.copyright_top_y + galaxy::main_menu::kQuitGapAboveCopyright - 1e-3f,
           "zero measured logo height still respects the copyright band");
}

void test_vertical_layout_logo_lowers_stack() {
    constexpr float kNominalPillHeight = 42.0f;
    constexpr float kScreenHalf = galaxy::main_menu::kAuthoredScreenLines * 0.5f;
    const float stack_gap = galaxy::main_menu::stack_gap_for_pill(kNominalPillHeight);

    galaxy::main_menu::VerticalLayoutInput without_logo{};
    without_logo.screen_half_height = kScreenHalf;
    without_logo.pill_height = kNominalPillHeight;
    without_logo.stack_gap = stack_gap;
    without_logo.logo_art_height = 0.0f;

    galaxy::main_menu::VerticalLayoutInput with_logo = without_logo;
    with_logo.logo_art_height = 220.0f;

    const galaxy::main_menu::VerticalLayout layout_plain =
        galaxy::main_menu::compute_vertical_layout(without_logo);
    const galaxy::main_menu::VerticalLayout layout_with_logo =
        galaxy::main_menu::compute_vertical_layout(with_logo);

    expect(layout_with_logo.play_center_y <= layout_plain.play_center_y + 1e-3f,
           "measured logo height lowers the pill stack when needed");
    expect(layout_with_logo.logo_scale > 0.0f, "logo scale is positive when art height is set");
    expect(layout_with_logo.settings_center_y == layout_with_logo.play_center_y - stack_gap,
           "settings tracks play with uniform stack gap");
    expect(layout_with_logo.quit_center_y == layout_with_logo.play_center_y - 2.0f * stack_gap,
           "quit tracks play with uniform stack gap");
}

void test_logo_and_copyright_pane_math() {
    constexpr float kLogoCenter = 110.0f;
    constexpr float kArtCenterOffset = -24.0f;
    constexpr float kLogoScale = galaxy::main_menu::kLogoPreferredScale;
    const float logo_translate =
        galaxy::main_menu::logo_pane_translate_y(kLogoCenter, kArtCenterOffset, kLogoScale);
    expect(std::fabs((logo_translate + kArtCenterOffset * kLogoScale) - kLogoCenter) < 1e-4f,
           "logo pane translate centres measured art");

    constexpr float kCopyrightCenter = -203.0f;
    constexpr float kAuthoredScale = 1.0f;
    const float local_scale = galaxy::main_menu::copyright_pane_local_scale(kAuthoredScale, kLogoScale);
    expect(std::fabs(local_scale * kLogoScale - kAuthoredScale) < 1e-4f, "copyright keeps authored screen scale");
    const float local_y = galaxy::main_menu::copyright_pane_local_y(kCopyrightCenter, logo_translate, kLogoScale);
    expect(std::fabs((logo_translate + local_y * kLogoScale) - kCopyrightCenter) < 1e-4f,
           "copyright lands at the bottom-band centre");
    const float local_x = galaxy::main_menu::copyright_pane_local_x(0.0f, kLogoScale);
    expect(std::fabs(local_x) < 1e-4f, "copyright stays horizontally centred");
}

void test_inflated_logo_span_shrinks_scale() {
    constexpr float kNominalPillHeight = 42.0f;
    constexpr float kScreenHalf = galaxy::main_menu::kAuthoredScreenLines * 0.5f;
    constexpr float kNominalLogoArtHeight = 160.0f;
    const float stack_gap = galaxy::main_menu::stack_gap_for_pill(kNominalPillHeight);

    galaxy::main_menu::VerticalLayoutInput art_only{};
    art_only.screen_half_height = kScreenHalf;
    art_only.pill_height = kNominalPillHeight;
    art_only.stack_gap = stack_gap;
    art_only.logo_art_height = kNominalLogoArtHeight;
    art_only.copyright_height = 18.0f;

    galaxy::main_menu::VerticalLayoutInput inflated = art_only;
    inflated.logo_art_height = 310.0f;

    const galaxy::main_menu::VerticalLayout layout_art = galaxy::main_menu::compute_vertical_layout(art_only);
    const galaxy::main_menu::VerticalLayout layout_inflated = galaxy::main_menu::compute_vertical_layout(inflated);
    expect(layout_art.logo_scale > layout_inflated.logo_scale + 0.1f,
           "inflated measured quad height shrinks visible logo scale");
    expect(layout_art.logo_scale >= galaxy::main_menu::kLogoPreferredScale - 1e-4f,
           "letter-only quad height keeps the preferred scale");
}

void test_logo_art_height_clamps_to_preferred_scale() {
    constexpr float kNominalPillHeight = 42.0f;
    constexpr float kScreenHalf = galaxy::main_menu::kAuthoredScreenLines * 0.5f;
    constexpr float kMeasuredArtHeight = 160.0f;
    const float stack_gap = galaxy::main_menu::stack_gap_for_pill(kNominalPillHeight);

    galaxy::main_menu::VerticalLayoutInput input{};
    input.screen_half_height = kScreenHalf;
    input.pill_height = kNominalPillHeight;
    input.stack_gap = stack_gap;
    input.logo_art_height = kMeasuredArtHeight;
    input.copyright_height = 18.0f;

    const galaxy::main_menu::VerticalLayout layout = galaxy::main_menu::compute_vertical_layout(input);
    const float upper_bottom = layout.play_top_y + galaxy::main_menu::kLogoGapAbovePlay;
    const float upper_top = kScreenHalf - galaxy::main_menu::kLogoTopMargin;
    const float available = upper_top - upper_bottom;

    expect(layout.logo_scale <= galaxy::main_menu::kLogoPreferredScale + 1e-4f,
           "logo scale never exceeds the preferred cap");
    expect(layout.logo_scale >= galaxy::main_menu::kLogoPreferredScale - 1e-4f,
           "16:9 upper band allows the preferred logo scale at measured art height");
    expect(std::fabs(layout.logo_top_y - layout.logo_bottom_y - kMeasuredArtHeight * layout.logo_scale) < 1e-3f,
           "layout band tracks measured art height");
    expect(layout.logo_top_y <= upper_top + 1e-3f, "logo top respects the top margin");
    expect(layout.logo_bottom_y + 1e-3f >= layout.play_top_y + galaxy::main_menu::kLogoGapAbovePlay,
           "logo bottom respects the gap above play");
    expect(kMeasuredArtHeight * layout.logo_scale <= available + 1e-3f,
           "scaled art height fits the upper band");
}

void test_logo_1440p_pixel_margins() {
    // Map layout lines to 2560×1440 pixels (456 lines tall, +Y up from centre).
    // Measured menu pills are taller than the layout-file midpoint used in other tests.
    constexpr float kNominalPillHeight = 60.0f;
    constexpr float kScreenHalf = galaxy::main_menu::kAuthoredScreenLines * 0.5f;
    constexpr float kMeasuredArtHeight = 160.0f;
    constexpr float kPixelsPerLine = 1440.0f / galaxy::main_menu::kAuthoredScreenLines;
    const float stack_gap = galaxy::main_menu::stack_gap_for_pill(kNominalPillHeight);

    galaxy::main_menu::VerticalLayoutInput input{};
    input.screen_half_height = kScreenHalf;
    input.pill_height = kNominalPillHeight;
    input.stack_gap = stack_gap;
    input.logo_art_height = kMeasuredArtHeight;
    input.copyright_height = 18.0f;

    const galaxy::main_menu::VerticalLayout layout = galaxy::main_menu::compute_vertical_layout(input);

    const auto canvas_y_to_screen_px = [&](float canvas_y) {
        return (kScreenHalf - canvas_y) * kPixelsPerLine;
    };

    const float play_top_px = canvas_y_to_screen_px(layout.play_top_y);
    const float logo_top_px = canvas_y_to_screen_px(layout.logo_top_y);
    const float logo_bottom_px = canvas_y_to_screen_px(layout.logo_bottom_y);
    const float logo_width_px =
        kMeasuredArtHeight * layout.logo_scale * (596.0f / 350.0f) * kPixelsPerLine;

    expect(layout.logo_scale >= 0.95f - 1e-4f && layout.logo_scale <= 1.05f + 1e-4f,
           "effective logo scale is ~1.00× on 16:9");
    expect(logo_top_px >= 40.0f && logo_top_px <= 60.0f, "logo top has breathing room below the screen edge");
    expect(play_top_px - logo_bottom_px >= 40.0f && play_top_px - logo_bottom_px <= 60.0f,
           "logo bottom has breathing room above play");
    expect(logo_bottom_px - logo_top_px >= 495.0f && logo_bottom_px - logo_top_px <= 525.0f,
           "logo renders about 500–520 px tall");
    expect(logo_width_px >= 820.0f && logo_width_px <= 920.0f,
           "logo renders about 850–900 px wide");
}

}  // namespace

int main() {
    try {
        test_play_label();
        test_title_start();
        test_title_input_mode_switching();
        test_menu_navigation();
        test_vertical_layout_common();
        test_vertical_layout_without_logo_does_not_push_stack_past_copyright();
        test_vertical_layout_logo_lowers_stack();
        test_logo_and_copyright_pane_math();
        test_inflated_logo_span_shrinks_scale();
        test_logo_art_height_clamps_to_preferred_scale();
        test_logo_1440p_pixel_margins();
        test_report_issue_url();
        std::cout << "main_menu_tests ok\n";
        return 0;
    } catch (const std::exception& exception) {
        std::cerr << "main_menu_tests failed: " << exception.what() << '\n';
        return 1;
    }
}