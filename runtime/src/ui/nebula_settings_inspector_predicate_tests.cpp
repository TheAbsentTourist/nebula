// Shared inspector-browsing predicate: same rules on host, runtime, and the in-game Settings menu
// (native/petari/src/Game/Screen/NebulaSettingsMenu.cpp via inspectorBrowsingStatus).
#include <nebula_settings_inspector.h>

#include <cstdio>

int main() {
    bool ok = true;
    auto check = [&](const bool pass, const char* what) {
        if (!pass) {
            std::fprintf(stderr, "nebula_settings_inspector_predicate_tests: %s\n", what);
        }
        ok = ok && pass;
    };
    auto shows = [&](const unsigned s, const char* name) {
        check(nebula_settings_status_shows_inspector(s) != 0, name);
    };
    auto hides = [&](const unsigned s, const char* name) {
        check(nebula_settings_status_shows_inspector(s) == 0, name);
    };

    shows(NEBULA_SETTINGS_STATUS_HELP, "Help");
    shows(NEBULA_SETTINGS_STATUS_CAPTURE_KEY, "CaptureKey");
    shows(NEBULA_SETTINGS_STATUS_CAPTURE_PAD, "CapturePad");
    shows(NEBULA_SETTINGS_STATUS_MESSAGE, "Message");
    shows(NEBULA_SETTINGS_STATUS_SAVE_FAILED, "SaveFailed");
    shows(NEBULA_SETTINGS_STATUS_PENDING, "Pending");
    shows(NEBULA_SETTINGS_STATUS_APPLIED, "Applied");
    shows(NEBULA_SETTINGS_STATUS_PREPARING, "Preparing");
    shows(NEBULA_SETTINGS_STATUS_LANGUAGE_RESTART, "LanguageRestart");
    shows(NEBULA_SETTINGS_STATUS_MODS_RESTART, "ModsRestart");
    shows(NEBULA_SETTINGS_STATUS_GPU_RESTART, "GpuRestart");
    shows(NEBULA_SETTINGS_STATUS_RENDERER_RESTART, "RendererRestart");

    hides(NEBULA_SETTINGS_STATUS_LEAVE, "Leave");
    hides(NEBULA_SETTINGS_STATUS_MODS_RESTART_ASK, "ModsRestartAsk");
    hides(NEBULA_SETTINGS_STATUS_JOYCON, "JoyCon");
    hides(NEBULA_SETTINGS_STATUS_DIAGNOSTICS_ASK, "DiagnosticsAsk");
    hides(NEBULA_SETTINGS_STATUS_DLSS_ASK, "DlssAsk");
    hides(NEBULA_SETTINGS_STATUS_KEEP_DISPLAY, "KeepDisplay");
    hides(NEBULA_SETTINGS_STATUS_ARRANGE, "Arrange");
    hides(NEBULA_SETTINGS_STATUS_MOD_ABOUT, "ModAbout");
    hides(NEBULA_SETTINGS_STATUS_HDR_CALIBRATION, "HdrCalibration");
    hides(NEBULA_SETTINGS_STATUS_PREVIEW_RECORDING, "PreviewRecording");
    hides(NEBULA_SETTINGS_STATUS_INPUT_RECORDING, "InputRecording");
    hides(NEBULA_SETTINGS_STATUS_FIRST_BOOT, "FirstBoot");

    std::fprintf(stderr, "nebula_settings_inspector_predicate_tests: %s\n", ok ? "every case holds" : "FAILED");
    return ok ? 0 : 1;
}