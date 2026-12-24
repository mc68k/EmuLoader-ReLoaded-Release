#include "NightMode.h"

#include "WinIni.h"

#include <QDir>
#include <QFileInfo>

namespace eld {

NightMode::NightMode() {
    // DefaultColorColor of uNightMode.dfm's color boxes, and ReadNightModeSettings' defaults
    look.toolBarWindowsTheme = false;
    look.toolBarGradient = true;
    look.toolBarTop = 4734774;
    look.toolBarBottom = 1513239;
    look.searchFilterFont = 6576720;
    look.searchFieldFont = 9469548;
    look.searchTextFont = 11836807;
    look.searchTextBack = 4734774;
    look.listBack = 1513239;
    look.listTile = true;
    look.listImageEnabled = true;
    look.listImage = "resources\\images\\bkgrd_dark.png";
    look.selGradient = look.selAlphaBlend = look.selRoundCorners = true;
    look.selTop = 20985;
    look.selBottom = 8290;
    look.selFrame = 1513239;
    look.selFont = 44287;
    look.selMissTop = 5636091;
    look.selMissBottom = 44287;
    look.selMissFrame = 1513239;
    look.selMissFont = 1513239;
    look.selInactiveTop = 9141097;
    look.selInactiveBottom = 4734774;
    look.selInactiveFrame = 1513239;
    look.selInactiveFont = 0xE8E8E8; // near white: silver on the slate bar was dimmer than the other rows
    look.statusGradient = true;
    look.statusTop = 1513239;
    look.statusBottom = 1052429;
    look.statusFont = 11836807;
    look.splitterGrip = false;
    look.splitterStyle = 1;    // the night splitters are one color (and the hot one under the mouse)
    look.imgSplitterStyle = 1;
    look.splitterSingle = 1513239;
    look.splitterSingleHot = 20985;
    look.imageBorder = 1513239;
    look.hintColor = 1513239;
    look.hintFrameColor = 4734774;
    look.hintText = 20985;
    look.hintShadow = 1513239;
    look.hintFrame = false;
    look.hintShadowOn = false;
    look.hintItalic = false;
    look.hintOpacity = 190;
    look.hintPosition = 8;
    look.imgSplitterGrip = true;
    look.imgSplitterSingle = 1513239;
    look.imgSplitterSingleHot = 20985;
    look.docsBack = 1513239;
    look.docsBorder = 1513239;
    look.docsFontColor = 11836807;  // clrGamesListHeaderFontColor
    look.docsStatusBar = true;
    look.headerFontColor = 0xF0FBFF; // clCream
}

const std::vector<NightMode::IntField>& NightMode::intFields() {
    static const std::vector<IntField> f = {
        {"GamesListHeader", "GamesListHeaderBackgroundColor", "GamesListHeaderBackgroundColor", &NightMode::headerBack},
        {"GamesListHeader", "GamesListHeaderBackgroundColorHover", "GamesListHeaderBackgroundColorHover", &NightMode::headerHover},
        {"GamesListHeader", "GamesListHeaderBackgroundColorDown", "GamesListHeaderBackgroundColorDown", &NightMode::headerDown},
        {"SearchGamesPanel", "TextFrameColor", "SearchGamesPanelEditBoxCustomFrameColor", &NightMode::searchFrame},
        {"SearchGamesPanel", "TextFocusedFrameColor", "SearchGamesPanelEditBoxCustomFocusedFrameColor", &NightMode::searchFocusedFrame},
        {"Panels", "BackgroundTopColor", "SearchGamesPanelTopColor", &NightMode::panelsTop},
        {"Panels", "BackgroundBottomColor", "SearchGamesPanelBottomColor", &NightMode::panelsBottom},
        {"Panels", "InnerFrameColor", "SearchGamesPanelInnerFrameColor", &NightMode::panelsInnerFrame},
        {"Panels", "OuterFrameColor", "SearchGamesPanelOuterFrameColor", &NightMode::panelsOuterFrame},
        {"Panels", "TitleFontColor", "PanelColorsTitleFontColor", &NightMode::titleFont},
        {"Panels", "TitleShadowColor", "PanelColorsTitleShadowFontColor", &NightMode::titleShadow},
        {"Panels", "Title2FontColor", "PanelColorsTitle2FontColor", &NightMode::title2Font},
        {"Panels", "Title2ShadowColor", "PanelColorsTitle2ShadowFontColor", &NightMode::title2Shadow},
        {"Panels", "ImageCategoryTextFontColor", "PanelColorsImageCategoryTextFontColor", &NightMode::imageCategoryText},
        {"Panels", "ImageZipTextFontColor", "PanelColorsImageZipTextFontColor", &NightMode::imageZipText},
        {"Buttons", "FontColor", "ButtonColorFontColor", &NightMode::buttonFont},
        {"Buttons", "GradientTop", "ButtonColorGradientTop", &NightMode::buttonTop},
        {"Buttons", "GradientBottom", "ButtonColorGradientBottom", &NightMode::buttonBottom},
        {"Buttons", "FrameColor", "ButtonColorFrameColor", &NightMode::buttonFrame},
        {"Buttons", "FrameColorFocused", "ButtonColorFrameColorFocused", &NightMode::buttonFocusedFrame},
        {"Buttons", "GradientTopHover", "ButtonColorGradientTopHover", &NightMode::buttonHoverTop},
        {"Buttons", "GradientBottomHover", "ButtonColorGradientBottomHover", &NightMode::buttonHoverBottom},
        {"Buttons", "FrameColorHover", "ButtonColorFrameColorHover", &NightMode::buttonHoverFrame},
        {"Buttons", "GradientTopSelected", "ButtonColorGradientTopSelected", &NightMode::buttonSelectedTop},
        {"Buttons", "GradientBottomSelected", "ButtonColorGradientBottomSelected", &NightMode::buttonSelectedBottom},
        {"Buttons", "FrameColorSelected", "ButtonColorFrameColorSelected", &NightMode::buttonSelectedFrame},
        {"Buttons", "GradientTopDisabled", "ButtonColorGradientTopDisabled", &NightMode::buttonDisabledTop},
        {"Buttons", "GradientBottomDisabled", "ButtonColorGradientBottomDisabled", &NightMode::buttonDisabledBottom},
        {"Buttons", "FrameColorDisabled", "ButtonColorFrameColorDisabled", &NightMode::buttonDisabledFrame},
        {"Buttons", "FontColorDisabled", "ButtonColorFontColorDisabled", &NightMode::buttonDisabledFont},
        {"Buttons", "FontShadowColorDisabled", "ButtonColorFontShadowColorDisabled", &NightMode::buttonDisabledShadow},
        {"MenuPopup", "FrameColor", "MenuPopupMenuFrameColor", &NightMode::menuFrame},
    };
    return f;
}

const std::vector<NightMode::BoolField>& NightMode::boolFields() {
    static const std::vector<BoolField> f = {
        {"Panels", "GradientBar", "SearchGamesPanelGradientBar", &NightMode::panelsGradient},
        {"Panels", "TitleShadowEnabled", "PanelColorsTitleShadowEnabled", &NightMode::titleShadowOn},
        {"Panels", "Title2ShadowEnabled", "PanelColorsTitle2ShadowEnabled", &NightMode::title2ShadowOn},
        {"Buttons", "FontShadowUseDisabled", "LabelButtonColorFontShadowColorDisabled", &NightMode::buttonDisabledShadowOn},
    };
    return f;
}

int* NightMode::intValue(const QString& control) {
    QString c = control;
    if (c.startsWith("NightMode")) c = c.mid(9);
    for (const IntField& f : intFields())
        if (c == f.control) return &(this->*(f.member));
    for (const LightMode::IntField& f : LightMode::intFields())
        if (c == f.control) return &(look.*(f.member));
    if (c == "HintBox_Opacity") return &look.hintOpacity;
    if (c == "HintBox_Position") return &look.hintPosition;
    return nullptr;
}

bool* NightMode::boolValue(const QString& control) {
    QString c = control;
    if (c.startsWith("NightMode")) c = c.mid(9);
    for (const BoolField& f : boolFields())
        if (c == f.control) return &(this->*(f.member));
    for (const LightMode::BoolField& f : LightMode::boolFields())
        if (c == f.control) return &(look.*(f.member));
    return nullptr;
}

bool NightMode::load(const QString& file) {
    if (!QFileInfo::exists(file)) return false;
    look.load(file); // the keys it shares with lightmode.ini
    WinIni ini;
    ini.load(file);
    for (const IntField& f : intFields()) this->*(f.member) = ini.readInteger(f.section, f.key, this->*(f.member));
    for (const BoolField& f : boolFields()) this->*(f.member) = ini.readBool(f.section, f.key, this->*(f.member));
    look.headerFontColor = ini.readInteger("GamesListHeader", "FontColor", look.headerFontColor);
    look.headerFontName = ini.readString("GamesListHeader", "FontName", look.headerFontName);
    look.headerFontSize = ini.readInteger("GamesListHeader", "FontSize", look.headerFontSize);
    look.headerFontStyle = ini.readInteger("GamesListHeader", "FontType", look.headerFontStyle);
    checkTheme = ini.readString("Buttons", "CheckBoxRadioButtonProfile", checkTheme);
    overlayIconFolder = ini.readString("ToolBar", "OverlayIconFolder", overlayIconFolder);
    return true;
}

bool NightMode::save(const QString& file) const {
    QDir().mkpath(QFileInfo(file).absolutePath());
    if (!look.save(file)) return false;
    WinIni ini;
    ini.load(file);
    for (const IntField& f : intFields()) ini.writeInteger(f.section, f.key, this->*(f.member));
    for (const BoolField& f : boolFields()) ini.writeInteger(f.section, f.key, (this->*(f.member)) ? 1 : 0);
    // the night file has its own header font keys
    for (const char* k : {"ColumnsHeaderFontColor", "ColumnsHeaderFontName", "ColumnsHeaderFontSize", "ColumnsHeaderFontStyle"})
        ini.deleteKey("GamesListHeader", k);
    ini.writeInteger("GamesListHeader", "FontColor", look.headerFontColor);
    ini.writeString("GamesListHeader", "FontName", look.headerFontName);
    ini.writeInteger("GamesListHeader", "FontSize", look.headerFontSize);
    ini.writeInteger("GamesListHeader", "FontType", look.headerFontStyle);
    ini.writeString("Buttons", "CheckBoxRadioButtonProfile", checkTheme);
    ini.writeString("ToolBar", "OverlayIconFolder", overlayIconFolder);
    return ini.save(file);
}

QStringList NightMode::profiles(const QString& folder) {
    QStringList out;
    for (const QFileInfo& f : QDir(folder).entryInfoList({"*.ini"}, QDir::Files, QDir::Name | QDir::IgnoreCase))
        out << f.completeBaseName();
    if (!out.contains("Default", Qt::CaseInsensitive)) out.prepend("Default");
    return out;
}

} // namespace eld
