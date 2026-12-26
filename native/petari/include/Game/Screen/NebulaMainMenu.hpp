#pragma once

#include <galaxy/main_menu.h>

class FileSelector;
class NebulaMainMenuButton;
#include "Game/Screen/TitleSequenceProduct.hpp"

namespace NebulaMainMenuDetail {
// Main-menu title logo: reapplies measured placement after layout animation each frame.
class LogoLayout final : public TitleSequenceProductSub::LogoLayout {
public:
    void setPlacement(const galaxy::main_menu::VerticalLayout& layout, bool enabled);
    void setLogoArtMetrics(f32 artCenterY, f32 copyrightScaleX, f32 copyrightScaleY);
    void calcAnim() override;

private:
    galaxy::main_menu::VerticalLayout mPlacement{};
    f32 mLogoArtCenterY = 0.0f;
    f32 mCopyrightScaleX = 1.0f;
    f32 mCopyrightScaleY = 1.0f;
    bool mPlacementEnabled = false;
};
}  // namespace NebulaMainMenuDetail

// Title -> Main Menu: logo, sky backdrop, and four actions before the file ring.
class NebulaMainMenu {
public:
    enum class Action {
        None,
        Play,
        Settings,
        Quit,
        GitHub,
    };

    NebulaMainMenu();
    ~NebulaMainMenu();

    void init(FileSelector* pOwner);
    void appear(bool resetFocusToPlay = true);
    void disappear();
    void restoreFocus();
    void kill();
    bool isActive() const;
    void update(FileSelector* pOwner);
    Action takeAction();

    void refreshPlayLabel();
    // Re-measure logo art and recompute pill/logo placement (after title camera is stable).
    void syncLayout();
    galaxy::main_menu::MenuButton focusedButton() const { return mFocused; }

private:
    void layoutAll();
    void layoutMenuButtons();
    void layoutGitHubButton();
    void measureLogoArt();
    void recomputeVerticalLayout();
    void applyTitleLogoPlacement();
    void refreshPlayLabelText();
    void offerFocus();
    void applyPadNavigation();
    bool focusButton(galaxy::main_menu::MenuButton button);

    FileSelector* mOwner;
    NebulaMainMenuDetail::LogoLayout* mLogo;
    NebulaMainMenuButton* mPlay;
    NebulaMainMenuButton* mSettings;
    NebulaMainMenuButton* mQuit;
    NebulaMainMenuButton* mGitHub;
    galaxy::main_menu::MenuButton mFocused;
    Action mPendingAction;
    bool mActive;
    f32 mMeasuredLogoArtHeight;
    f32 mMeasuredLogoArtCenterY;
    f32 mMeasuredCopyrightHeight;
    f32 mCopyrightAuthoredScaleX;
    f32 mCopyrightAuthoredScaleY;
    bool mCopyrightAuthoredSaved;
    galaxy::main_menu::VerticalLayout mVerticalLayout;
};