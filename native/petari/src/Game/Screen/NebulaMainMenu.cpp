#include "Game/Screen/NebulaMainMenu.hpp"

#include "Game/Map/FileSelector.hpp"
#include "Game/Screen/NebulaMainMenuButton.hpp"
#include "Game/Screen/NebulaMenuFocus.hpp"
#include "Game/Screen/LayoutManager.hpp"
#include "Game/Screen/NebulaUi.hpp"
#include "Game/Screen/TitleSequenceProduct.hpp"
#include "Game/Util/LayoutUtil.hpp"
#include "Game/Util/ObjUtil.hpp"
#include "Game/System/NebulaHost.hpp"
#include "Game/System/UserFile.hpp"
#include "Game/Util/PlayerInputUtil.hpp"
#include <Game/Ui/Layout.hpp>
#include <Game/Ui/Pane.hpp>
#include <Game/Ui/Picture.hpp>
#include <Game/Ui/TextBox.hpp>
#include <galaxy/main_menu.h>
#include <cstring>

namespace {
    struct PaneVerticalSpan {
        f32 mMinY = 0.0f;
        f32 mMaxY = 0.0f;
        bool mValid = false;
    };

    struct PaneScreenXform {
        f32 mX = 0.0f;
        f32 mY = 0.0f;
        f32 mScaleX = 1.0f;
        f32 mScaleY = 1.0f;
    };

    bool paneHasName(const Ui::Pane* pPane, const char* pName) {
        return pPane != nullptr && pName != nullptr && pPane->mName != nullptr && MR::isEqualString(pPane->mName, pName);
    }

    bool isLogoArtPaneName(const Ui::Pane* pPane) {
        return paneHasName(pPane, "PicLogo") || paneHasName(pPane, "PicLogoGalaxy");
    }

    bool isNonLogoArtPaneName(const Ui::Pane* pPane) {
        return paneHasName(pPane, "PicNintendo") || paneHasName(pPane, "PicFlash") || paneHasName(pPane, "PicBloomA") ||
               paneHasName(pPane, "PicBloomB");
    }

    void unionSpanY(PaneVerticalSpan* pSpan, f32 bottom, f32 top) {
        if (!pSpan->mValid) {
            pSpan->mMinY = bottom;
            pSpan->mMaxY = top;
            pSpan->mValid = true;
            return;
        }
        if (bottom < pSpan->mMinY) {
            pSpan->mMinY = bottom;
        }
        if (top > pSpan->mMaxY) {
            pSpan->mMaxY = top;
        }
    }

    void unionPaneVerticalSpan(PaneVerticalSpan* pSpan, const Ui::Pane* pPane, f32 parentX, f32 parentY, f32 parentScaleX,
                               f32 parentScaleY, bool namedArtOnly, bool insideArt) {
        if (pPane == nullptr || isNonLogoArtPaneName(pPane)) {
            return;
        }
        const bool artPane = insideArt || isLogoArtPaneName(pPane);
        if (!pPane->IsVisible() && !(namedArtOnly && artPane)) {
            return;
        }
        const f32 localX = parentX + pPane->mTranslate.x * parentScaleX;
        const f32 localY = parentY + pPane->mTranslate.y * parentScaleY;
        const f32 scaleX = parentScaleX * pPane->mScale.x;
        const f32 scaleY = parentScaleY * pPane->mScale.y;
        const bool art = artPane;
        if (!namedArtOnly || art) {
            const f32 drawHeight = pPane->GetDrawSize().height * scaleY;
            if (drawHeight > 0.0f) {
                const f32 half = drawHeight * 0.5f;
                unionSpanY(pSpan, localY - half, localY + half);
            }
        }
        for (const Ui::Pane* pChild : pPane->GetChildList()) {
            unionPaneVerticalSpan(pSpan, pChild, localX, localY, scaleX, scaleY, namedArtOnly, art);
        }
    }

    bool measureTitleLogoArt(Ui::Pane* pLogoPane, f32* pHeight, f32* pCenterY) {
        if (pLogoPane == nullptr || pHeight == nullptr || pCenterY == nullptr) {
            return false;
        }
        const Vec3f savedTranslate = pLogoPane->mTranslate;
        const Vec2f savedScale = pLogoPane->mScale;
        pLogoPane->mTranslate.set(0.0f, 0.0f, 0.0f);
        pLogoPane->mScale.set(1.0f, 1.0f);

        PaneVerticalSpan span;
        for (const Ui::Pane* pChild : pLogoPane->GetChildList()) {
            unionPaneVerticalSpan(&span, pChild, 0.0f, 0.0f, 1.0f, 1.0f, true, false);
        }
        pLogoPane->mTranslate = savedTranslate;
        pLogoPane->mScale = savedScale;

        if (span.mValid) {
            *pHeight = span.mMaxY - span.mMinY;
            *pCenterY = (span.mMinY + span.mMaxY) * 0.5f;
            return *pHeight > 0.0f;
        }
        const f32 height = pLogoPane->mSize.height;
        if (height > 0.0f) {
            *pHeight = height;
            *pCenterY = 0.0f;
            return true;
        }
        return false;
    }

    PaneScreenXform parentScreenXform(const Ui::Pane* pPane) {
        PaneScreenXform out;
        if (pPane == nullptr) {
            return out;
        }
        const Ui::Pane* pParent = pPane->GetParent();
        if (pParent == nullptr) {
            return out;
        }
        const PaneScreenXform ancestor = parentScreenXform(pParent);
        out.mX = ancestor.mX + pParent->mTranslate.x * ancestor.mScaleX;
        out.mY = ancestor.mY + pParent->mTranslate.y * ancestor.mScaleY;
        out.mScaleX = ancestor.mScaleX * pParent->mScale.x;
        out.mScaleY = ancestor.mScaleY * pParent->mScale.y;
        return out;
    }

    bool paneSubtreeContains(const Ui::Pane* pSubtree, const Ui::Pane* pTarget) {
        if (pSubtree == nullptr || pTarget == nullptr) {
            return false;
        }
        if (pSubtree == pTarget) {
            return true;
        }
        for (const Ui::Pane* pChild : pSubtree->GetChildList()) {
            if (paneSubtreeContains(pChild, pTarget)) {
                return true;
            }
        }
        return false;
    }

    bool paneSubtreeHasName(const Ui::Pane* pSubtree, const char* pName) {
        if (pSubtree == nullptr || pName == nullptr) {
            return false;
        }
        if (paneHasName(pSubtree, pName)) {
            return true;
        }
        for (const Ui::Pane* pChild : pSubtree->GetChildList()) {
            if (paneSubtreeHasName(pChild, pName)) {
                return true;
            }
        }
        return false;
    }

    void hideNonLogoTitleChrome(LayoutActor* pLogo, Ui::Pane* pLogoRoot, Ui::Pane* pLogoPane) {
        if (pLogo == nullptr || pLogoRoot == nullptr || pLogoPane == nullptr) {
            return;
        }
        for (Ui::Pane* pChild : pLogoRoot->GetChildList()) {
            const bool keep = paneSubtreeContains(pChild, pLogoPane) || paneSubtreeHasName(pChild, "PicFlash") ||
                              paneSubtreeHasName(pChild, "PicNintendo");
            if (keep) {
                MR::showPaneRecursive(pChild);
            } else if (pChild->mName != nullptr) {
                MR::hidePaneRecursive(pLogo, pChild->mName);
            } else {
                MR::hidePaneRecursive(pChild);
            }
        }
        MR::showPaneRecursive(pLogoPane);
        pLogoPane->SetVisible(true);
        if (Ui::Pane* pNintendo = MR::getPane(pLogo, "PicNintendo")) {
            MR::showPaneRecursive(pNintendo);
            pNintendo->SetVisible(true);
        }
    }

    void applyCopyrightPaneTransform(LayoutActor* pLogo, const galaxy::main_menu::VerticalLayout& rLayout, f32 authoredScaleX,
                                     f32 authoredScaleY) {
        Ui::Pane* pNintendo = MR::getPane(pLogo, "PicNintendo");
        if (pNintendo == nullptr) {
            return;
        }
        pNintendo->SetVisible(true);
        const PaneScreenXform parent = parentScreenXform(pNintendo);
        pNintendo->mScale.set(galaxy::main_menu::copyright_pane_local_scale(authoredScaleX, parent.mScaleX),
                              galaxy::main_menu::copyright_pane_local_scale(authoredScaleY, parent.mScaleY));
        pNintendo->mTranslate.set(galaxy::main_menu::copyright_pane_local_x(parent.mX, parent.mScaleX),
                                  galaxy::main_menu::copyright_pane_local_y(rLayout.copyright_center_y, parent.mY, parent.mScaleY), 0.0f);
    }

    void applyTitleLogoPaneTransform(LayoutActor* pLogo, const galaxy::main_menu::VerticalLayout& rLayout, f32 artCenterY,
                                     f32 copyrightScaleX, f32 copyrightScaleY) {
        if (pLogo == nullptr || pLogo->getLayoutManager() == nullptr || pLogo->getLayoutManager()->mLayout == nullptr) {
            return;
        }
        Ui::Pane* pLogoRoot = pLogo->getLayoutManager()->mLayout->mpRootPane;
        if (pLogoRoot == nullptr) {
            return;
        }
        Ui::Pane* pLogoPane = MR::getPane(pLogo, "SMGTitleLogo");
        if (pLogoPane == nullptr) {
            return;
        }

        pLogoRoot->mScale.set(1.0f, 1.0f);
        pLogoRoot->mTranslate.set(0.0f, 0.0f, 0.0f);
        hideNonLogoTitleChrome(pLogo, pLogoRoot, pLogoPane);

        const f32 logoScale = rLayout.logo_scale > 0.0f ? rLayout.logo_scale : 1.0f;
        pLogoPane->mScale.set(logoScale, logoScale);
        pLogoPane->mTranslate.set(0.0f, galaxy::main_menu::logo_pane_translate_y(rLayout.logo_center_y, artCenterY, logoScale), 0.0f);
        applyCopyrightPaneTransform(pLogo, rLayout, copyrightScaleX, copyrightScaleY);
    }

    void refreshTitleLogoDrawMatrices(LayoutManager* pManager) {
        if (pManager == nullptr || pManager->mLayout == nullptr) {
            return;
        }
        pManager->mLayout->CalculateMtx(pManager->mDrawInfo);
        pManager->copyPaneMtxRefs();
    }

    NebulaMainMenuButton* buttonFor(FileSelector* /*pOwner*/, galaxy::main_menu::MenuButton which, NebulaMainMenuButton* play,
                                    NebulaMainMenuButton* settings, NebulaMainMenuButton* quit, NebulaMainMenuButton* github) {
        switch (which) {
        case galaxy::main_menu::MenuButton::Play:
            return play;
        case galaxy::main_menu::MenuButton::Settings:
            return settings;
        case galaxy::main_menu::MenuButton::Quit:
            return quit;
        case galaxy::main_menu::MenuButton::GitHub:
            return github;
        }
        return play;
    }

    bool anySaveCreated(const FileSelector* pOwner) {
        if (pOwner->mUserFile == nullptr) {
            return false;
        }
        for (int id = 1; id <= 6; id++) {
            if (pOwner->mUserFile[id - 1].isCreated()) {
                return true;
            }
        }
        return false;
    }

    const char* playTextId(const FileSelector* pOwner) {
        return galaxy::main_menu::play_label(anySaveCreated(pOwner)) == galaxy::main_menu::PlayLabel::NewGame ? "NewGame" : "LauncherPlay";
    }
};  // namespace

void NebulaMainMenuDetail::LogoLayout::setPlacement(const galaxy::main_menu::VerticalLayout& layout, const bool enabled) {
    mPlacement = layout;
    mPlacementEnabled = enabled;
}

void NebulaMainMenuDetail::LogoLayout::setLogoArtMetrics(const f32 artCenterY, const f32 copyrightScaleX, const f32 copyrightScaleY) {
    mLogoArtCenterY = artCenterY;
    mCopyrightScaleX = copyrightScaleX;
    mCopyrightScaleY = copyrightScaleY;
}

void NebulaMainMenuDetail::LogoLayout::calcAnim() {
    LayoutActor::calcAnim();
    if (!mPlacementEnabled) {
        return;
    }
    applyTitleLogoPaneTransform(this, mPlacement, mLogoArtCenterY, mCopyrightScaleX, mCopyrightScaleY);
    refreshTitleLogoDrawMatrices(getLayoutManager());
}

NebulaMainMenu::NebulaMainMenu()
    : mOwner(nullptr), mLogo(nullptr), mPlay(nullptr), mSettings(nullptr), mQuit(nullptr), mGitHub(nullptr), mFocused(galaxy::main_menu::MenuButton::Play),
      mPendingAction(Action::None), mActive(false), mMeasuredLogoArtHeight(0.0f), mMeasuredLogoArtCenterY(0.0f), mMeasuredCopyrightHeight(0.0f),
      mCopyrightAuthoredScaleX(1.0f), mCopyrightAuthoredScaleY(1.0f), mCopyrightAuthoredSaved(false), mVerticalLayout() {}

NebulaMainMenu::~NebulaMainMenu() {
    kill();
}

void NebulaMainMenu::init(FileSelector* pOwner) {
    mOwner = pOwner;
    mLogo = new NebulaMainMenuDetail::LogoLayout();
    mLogo->kill();
    mPlay = new NebulaMainMenuButton("NebulaMainMenuPlay", NebulaMainMenuButton::Kind_Play);
    mPlay->initWithoutIter();
    mSettings = new NebulaMainMenuButton("NebulaMainMenuSettings", NebulaMainMenuButton::Kind_Settings);
    mSettings->initWithoutIter();
    mQuit = new NebulaMainMenuButton("NebulaMainMenuQuit", NebulaMainMenuButton::Kind_Quit);
    mQuit->initWithoutIter();
    mGitHub = new NebulaMainMenuButton("NebulaMainMenuGitHub", NebulaMainMenuButton::Kind_GitHub);
    mGitHub->initWithoutIter();
    MR::Text16 label;
    NebulaUi::getText(label, "SettingsTitle");
    mSettings->setLabel(label.c_str());
    NebulaUi::getText(label, "Quit");
    mQuit->setLabel(label.c_str());
    refreshPlayLabel();
}

void NebulaMainMenu::refreshPlayLabelText() {
    if (mOwner == nullptr || mPlay == nullptr) {
        return;
    }
    MR::Text16 label;
    NebulaUi::getText(label, playTextId(mOwner));
    mPlay->setLabel(label.c_str());
}

void NebulaMainMenu::refreshPlayLabel() {
    refreshPlayLabelText();
    layoutAll();
}

void NebulaMainMenu::syncLayout() {
    if (!mActive) {
        return;
    }
    layoutAll();
}

void NebulaMainMenu::measureLogoArt() {
    if (mLogo == nullptr) {
        return;
    }
    Ui::Pane* pLogoPane = MR::getPane(mLogo, "SMGTitleLogo");
    if (pLogoPane != nullptr) {
        f32 artHeight = 0.0f;
        f32 artCenterY = 0.0f;
        if (measureTitleLogoArt(pLogoPane, &artHeight, &artCenterY)) {
            mMeasuredLogoArtHeight = artHeight;
            mMeasuredLogoArtCenterY = artCenterY;
        }
    }
    if (!mCopyrightAuthoredSaved) {
        if (Ui::Pane* pNintendo = MR::getPane(mLogo, "PicNintendo")) {
            const Vec3f savedLogoTranslate = pLogoPane != nullptr ? pLogoPane->mTranslate : Vec3f(0.0f, 0.0f, 0.0f);
            const Vec2f savedLogoScale = pLogoPane != nullptr ? pLogoPane->mScale : Vec2f(1.0f, 1.0f);
            if (pLogoPane != nullptr) {
                pLogoPane->mTranslate.set(0.0f, 0.0f, 0.0f);
                pLogoPane->mScale.set(1.0f, 1.0f);
            }
            mCopyrightAuthoredScaleX = pNintendo->mScale.x;
            mCopyrightAuthoredScaleY = pNintendo->mScale.y;
            const PaneScreenXform parent = parentScreenXform(pNintendo);
            const f32 drawHeight = pNintendo->GetDrawSize().height * parent.mScaleY * pNintendo->mScale.y;
            mMeasuredCopyrightHeight = drawHeight > 0.0f ? drawHeight : 0.0f;
            mCopyrightAuthoredSaved = true;
            if (pLogoPane != nullptr) {
                pLogoPane->mTranslate = savedLogoTranslate;
                pLogoPane->mScale = savedLogoScale;
            }
        }
    }
}

void NebulaMainMenu::recomputeVerticalLayout() {
    galaxy::main_menu::VerticalLayoutInput input;
    f32 screenWidth = 0.0f;
    f32 screenHeight = 0.0f;
    NebulaUi::readScreen(&screenWidth, &screenHeight);
    input.screen_half_height = screenHeight * 0.5f;
    input.pill_height = mPlay->pillHeight();
    input.stack_gap = galaxy::main_menu::stack_gap_for_pill(input.pill_height);
    input.logo_art_height = mMeasuredLogoArtHeight;
    input.copyright_height = mMeasuredCopyrightHeight;
    mVerticalLayout = galaxy::main_menu::compute_vertical_layout(input);
}

void NebulaMainMenu::layoutMenuButtons() {
    if (LayoutManager* pManager = mPlay->getLayoutManager()) {
        if (pManager->mLayout != nullptr && pManager->mLayout->mpRootPane != nullptr) {
            pManager->mLayout->mpRootPane->mTranslate.set(0.0f, 0.0f, 0.0f);
            pManager->mLayout->mpRootPane->mScale.set(1.0f, 1.0f);
        }
    }
    const f32 scale = mPlay->stackScale();
    const f32 stackPad = 20.0f * scale;
    f32 uniformMiddle = mPlay->labelMiddleWidth(scale);
    const f32 settingsMiddle = mSettings->labelMiddleWidth(scale);
    const f32 quitMiddle = mQuit->labelMiddleWidth(scale);
    if (settingsMiddle > uniformMiddle) {
        uniformMiddle = settingsMiddle;
    }
    if (quitMiddle > uniformMiddle) {
        uniformMiddle = quitMiddle;
    }
    uniformMiddle += stackPad;

    recomputeVerticalLayout();

    mPlay->layOutStackAt(Vec2f(0.0f, mVerticalLayout.play_center_y), uniformMiddle, scale);
    mSettings->layOutStackAt(Vec2f(0.0f, mVerticalLayout.settings_center_y), uniformMiddle, scale);
    mQuit->layOutStackAt(Vec2f(0.0f, mVerticalLayout.quit_center_y), uniformMiddle, scale);
}

void NebulaMainMenu::layoutGitHubButton() {
    mGitHub->layOutGitHubCorner(mPlay->pillHeight());
}

void NebulaMainMenu::layoutAll() {
    measureLogoArt();
    layoutMenuButtons();
    applyTitleLogoPlacement();
}

void NebulaMainMenu::applyTitleLogoPlacement() {
    if (mLogo == nullptr || !mActive) {
        return;
    }
    const bool placementReady = mMeasuredLogoArtHeight > 0.0f;
    mLogo->setLogoArtMetrics(mMeasuredLogoArtCenterY, mCopyrightAuthoredScaleX, mCopyrightAuthoredScaleY);
    mLogo->setPlacement(mVerticalLayout, placementReady);
    if (placementReady) {
        applyTitleLogoPaneTransform(mLogo, mVerticalLayout, mMeasuredLogoArtCenterY, mCopyrightAuthoredScaleX, mCopyrightAuthoredScaleY);
        refreshTitleLogoDrawMatrices(mLogo->getLayoutManager());
    }
}

void NebulaMainMenu::appear(const bool resetFocusToPlay) {
    mActive = true;
    mPendingAction = Action::None;
    if (resetFocusToPlay) {
        mFocused = galaxy::main_menu::MenuButton::Play;
    }
    refreshPlayLabelText();
    mLogo->appear();
    MR::startAnim(mLogo, "Appear", 0);
    MR::setAnimFrameAndStopAtEnd(mLogo, 0);
    layoutAll();
    mPlay->appearButton();
    mSettings->appearButton();
    mQuit->appearButton();
    mGitHub->appearButton();
    layoutGitHubButton();
    focusButton(mFocused);
}

void NebulaMainMenu::restoreFocus() {
    if (!mActive) {
        return;
    }
    offerFocus();
    focusButton(mFocused);
}

void NebulaMainMenu::disappear() {
    mActive = false;
    mMeasuredLogoArtHeight = 0.0f;
    mMeasuredLogoArtCenterY = 0.0f;
    mMeasuredCopyrightHeight = 0.0f;
    mCopyrightAuthoredScaleX = 1.0f;
    mCopyrightAuthoredScaleY = 1.0f;
    mCopyrightAuthoredSaved = false;
    mLogo->setPlacement(mVerticalLayout, false);
    mLogo->kill();
    mPlay->disappearButton();
    mSettings->disappearButton();
    mQuit->disappearButton();
    mGitHub->disappearButton();
}

void NebulaMainMenu::kill() {
    disappear();
}

bool NebulaMainMenu::isActive() const {
    return mActive;
}

bool NebulaMainMenu::focusButton(galaxy::main_menu::MenuButton button) {
    mFocused = button;
    NebulaMainMenuButton* pButton = buttonFor(mOwner, button, mPlay, mSettings, mQuit, mGitHub);
    return pButton != nullptr && pButton->takeMenuFocus();
}

void NebulaMainMenu::offerFocus() {
    mPlay->offerMenuFocus();
    mSettings->offerMenuFocus();
    mQuit->offerMenuFocus();
    mGitHub->offerMenuFocus();
}

void NebulaMainMenu::applyPadNavigation() {
    const NebulaMenuFocus::Direction press = NebulaMenuFocus::getPress();
    int delta = 0;
    if (press == NebulaMenuFocus::Direction_Down) {
        delta = 1;
    } else if (press == NebulaMenuFocus::Direction_Up) {
        delta = -1;
    }
    if (delta == 0) {
        return;
    }
    const galaxy::main_menu::MenuButton next = galaxy::main_menu::menu_neighbor(mFocused, delta);
    if (next != mFocused) {
        focusButton(next);
    }
}

void NebulaMainMenu::update(FileSelector* pOwner) {
    (void)pOwner;
    if (!mActive) {
        return;
    }
    offerFocus();
    applyPadNavigation();

    auto check = [&](NebulaMainMenuButton* pButton, Action action) {
        if (pButton != nullptr && pButton->isDecided()) {
            mPendingAction = action;
            pButton->resume();
        }
    };
    check(mPlay, Action::Play);
    check(mSettings, Action::Settings);
    check(mQuit, Action::Quit);
    check(mGitHub, Action::GitHub);
}

NebulaMainMenu::Action NebulaMainMenu::takeAction() {
    const Action action = mPendingAction;
    mPendingAction = Action::None;
    return action;
}