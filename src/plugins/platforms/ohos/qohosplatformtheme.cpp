// Copyright (C) 2025 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include "private/qohosplatformtheme_p.h"
#include "qohosiconengine.h"
#include "qohospixelmapconversions.h"
#include "qohosplatformtheme.h"
#include "qohosplatformscreen.h"
#include "qohosplatformdialoghelper.h"
#include "qohosplatformintegration.h"
#include "qohossystemtrayicon.h"
#include <QtCore/private/qcore_ohos_p.h>
#include <QtCore/private/qohoscommon_p.h>
#include <QtCore/private/qohoslogger_p.h>
#include <QtGui/private/qguiapplication_p.h>
#include <QtGui/private/qhighdpiscaling_p.h>
#include <QtGui/private/qohosimageconversions_p.h>
#include <QtGui/private/qabstractfileiconengine_p.h>
#include <initializer_list>
#include <memory>
#include <multimedia/image_framework/image/image_source_native.h>
#include <qarkui/qarkuiutils.h>
#include <qohosjsmain.h>
#include <qohosjsutils.h>
#include <qohosqpaenums.h>
#include <qohosutils.h>
#include <qpa/qplatformfontdatabase.h>
#include <qpa/qplatformintegration.h>
#include <string>
#include <tuple>

QT_BEGIN_NAMESPACE

namespace {

QColor makeInactiveOrDisabledFromColor(const QColor &color)
{
    auto disabledColor = color;
    disabledColor.setAlphaF(qBound(0.0, color.alphaF() * 0.4, 1.0));

    return disabledColor;
}

QColor makeOverlayCompositedOnSurface(const QColor &overlay, const QColor &surface)
{
    const auto alpha = overlay.alphaF();

    return QColor::fromRgbF(
        overlay.redF() * alpha + surface.redF() * (1.0 - alpha),
        overlay.greenF() * alpha + surface.greenF() * (1.0 - alpha),
        overlay.blueF() * alpha + surface.blueF() * (1.0 - alpha));
}

struct PalettesColors
{
    QColor activeWindow;
    QColor inactiveWindow;
    QColor activeButtonText;
    QColor inactiveButtonText;
    QColor activeHighlight;
    QColor inactiveHighlight;
    QColor clickEffect;
    QColor hover;
    QColor foregroundContrary;
    QColor highlighted;
    QColor inactiveHighlighted;
    QColor textPrimary;
    QColor inactiveTextPrimary;
    QColor disabledTextPrimary;
    QColor inactiveText;
    QColor componentNormal;
    QColor componentActivated;
    QColor indicatorArrow;
    QColor scrollBarSlider;
    QColor switchBgOff;
    QColor switchOutlineOff;
    QColor window;
};

PalettesColors makePalettesColorsLight(const QColor &accentColor)
{
    const auto activeWindow = QColor("#FFFFFFFF");
    const auto activeButtonText = QColor("#0A59F7");
    const auto textPrimary = QColor("#FF182431");

    return {
        .activeWindow = activeWindow,
        .inactiveWindow = makeInactiveOrDisabledFromColor(activeWindow),
        .activeButtonText = activeButtonText,
        .inactiveButtonText = makeInactiveOrDisabledFromColor(activeButtonText),
        .activeHighlight = accentColor,
        .inactiveHighlight = makeInactiveOrDisabledFromColor(accentColor),
        .clickEffect = QColor("#1A000000"),
        .hover = QColor("#0D000000"),
        .foregroundContrary = QColor("#FFFFFF"),
        .highlighted = accentColor,
        .inactiveHighlighted = makeInactiveOrDisabledFromColor(accentColor),
        .textPrimary = textPrimary,
        .inactiveTextPrimary = textPrimary,
        .disabledTextPrimary = makeInactiveOrDisabledFromColor(textPrimary),
        .inactiveText = makeInactiveOrDisabledFromColor(textPrimary),
        .componentNormal = QColor("#19182431"),
        .componentActivated = QColor("#007DFF"),
        .indicatorArrow = QColor("#E5182431"),
        .scrollBarSlider = QColor("#182431"),
        .switchBgOff = QColor("#33FFFFFF"),
        .switchOutlineOff = QColor("#66182431"),
        .window = QColor("#FFF1F3F5"),
    };
};

PalettesColors makePalettesColorsDark(const QColor &accentColor)
{
    const auto activeWindow = QColor("#18181A");
    const auto activeButtonText = QColor("#3F97E9");
    const auto textPrimary = QColor("#DBFFFFFF");

    return {
        .activeWindow = activeWindow,
        .inactiveWindow = makeInactiveOrDisabledFromColor(activeWindow),
        .activeButtonText = activeButtonText,
        .inactiveButtonText = makeInactiveOrDisabledFromColor(activeButtonText),
        .activeHighlight = accentColor,
        .inactiveHighlight = makeInactiveOrDisabledFromColor(accentColor),
        .clickEffect = QColor("#26FFFFFF"),
        .hover = QColor("#19FFFFFF"),
        .foregroundContrary = QColor("#E5E5E5"),
        .highlighted = accentColor,
        .inactiveHighlighted = makeInactiveOrDisabledFromColor(accentColor),
        .textPrimary = textPrimary,
        .inactiveTextPrimary = textPrimary,
        .disabledTextPrimary = makeInactiveOrDisabledFromColor(textPrimary),
        .inactiveText = makeInactiveOrDisabledFromColor(textPrimary),
        .componentNormal = QColor("#19FFFFFF"),
        .componentActivated = QColor("#3F97E9"),
        .indicatorArrow = QColor("#DBFFFFFF"),
        .scrollBarSlider = QColor("#FFFFFF"),
        .switchBgOff = QColor("#33000000"),
        .switchOutlineOff = QColor("#66FFFFFF"),
        .window = QColor("#FF000000"),
    };
}

struct ButtonPaletteColors
{
    QColor activeButton;
    QColor inactiveButton;
    QColor focusedOutline;
    QColor enabledDefaultButtonText;
};

ButtonPaletteColors makeButtonPaletteColorsLight(const QColor &accentColor)
{
    const auto activeButton = QColor("#0C182431");

    return {
        .activeButton = activeButton,
        .inactiveButton = makeInactiveOrDisabledFromColor(activeButton),
        .focusedOutline = accentColor,
        .enabledDefaultButtonText = QColor("#FFFFFFFF"),
    };
};

ButtonPaletteColors makeButtonPaletteColorsDark(const QColor &accentColor)
{
    const auto activeButton = QColor("#19FFFFFF");

    return {
        .activeButton = activeButton,
        .inactiveButton = makeInactiveOrDisabledFromColor(activeButton),
        .focusedOutline = accentColor,
        .enabledDefaultButtonText = QColor("#E5E5E5"),
    };
}

struct ToolButtonPaletteColors
{
    QColor windowButtonBackground;
};

ToolButtonPaletteColors makeToolButtonPaletteColorsLight()
{
    return {
        .windowButtonBackground = QColor("#FFD0CFD5"),
    };
};

ToolButtonPaletteColors makeToolButtonPaletteColorsDark()
{
    return {
        .windowButtonBackground = QColor("#FFD0CFD5"),
    };
};

struct SystemPaletteColors
{
    QColor activeWindowFrame;
    QColor textHint;
    QColor textTertiary;
};

SystemPaletteColors makeSystemButtonPaletteColorsLight()
{
    return {
        .activeWindowFrame = QColor("#FFE4E4E4"),
        .textHint = QColor("#99182431"),
        .textTertiary = QColor("#66182431"),
    };
};

SystemPaletteColors makeSystemButtonPaletteColorsDark()
{
    return {
        .activeWindowFrame = QColor("#FF000000"),
        .textHint = QColor("#99FFFFFF"),
        .textTertiary = QColor("#66FFFFFF"),
    };
}

struct MenuPaletteColors
{
    QColor listSeparator;
    QColor inactiveText;
};

MenuPaletteColors makeMenuPaletteColorsLight(const PalettesColors &palettes)
{
    return {
        .listSeparator = QColor("#1A000000"),
        .inactiveText = makeInactiveOrDisabledFromColor(palettes.textPrimary),
    };
};

MenuPaletteColors makeMenuPaletteColorsDark(const PalettesColors &palettes)
{
    return {
        .listSeparator = QColor("#33FFFFFF"),
        .inactiveText = makeInactiveOrDisabledFromColor(palettes.textPrimary),
    };
}

struct TabBarPaletteColors
{
    QColor activeWindowText;
    QColor inactiveWindowText;
    QColor disabledWindowText;
};

TabBarPaletteColors makeTabBarPaletteColorsLight(const QColor &accentColor)
{
    const auto inactiveWindowText = QColor("#99182431");

    return {
        .activeWindowText = accentColor,
        .inactiveWindowText = inactiveWindowText,
        .disabledWindowText = makeInactiveOrDisabledFromColor(inactiveWindowText),
    };
};

TabBarPaletteColors makeTabBarPaletteColorsDark(const QColor &accentColor)
{
    const auto inactiveWindowText = QColor("#99FFFFFF");

    return {
        .activeWindowText = accentColor,
        .inactiveWindowText = inactiveWindowText,
        .disabledWindowText = makeInactiveOrDisabledFromColor(inactiveWindowText),
    };
}

struct TextLineEditPaletteColors
{
    QColor textEditBackground;
    QColor inactiveTextEditBackground;
};

TextLineEditPaletteColors makeTextLineEditPaletteColorsLight()
{
    const auto textEditBackground = QColor("#0C182431");
    return {
        .textEditBackground = textEditBackground,
        .inactiveTextEditBackground = makeInactiveOrDisabledFromColor(textEditBackground),
    };
};

TextLineEditPaletteColors makeTextLineEditPaletteColorsDark()
{
    const auto textEditBackground = QColor("#19FFFFFF");
    return {
        .textEditBackground = textEditBackground,
        .inactiveTextEditBackground = makeInactiveOrDisabledFromColor(textEditBackground),
    };
}

struct ComboBoxPaletteColors
{
    QColor buttonBackground;
};

ComboBoxPaletteColors makeComboBoxPaletteColorsLight()
{
    return {
        .buttonBackground = QColor("#0C000000"),
    };
};

ComboBoxPaletteColors makeComboBoxPaletteColorsDark()
{
    return {
        .buttonBackground = QColor("#33FFFFFF"),
    };
}

struct GroupboxPaletteColors
{
    QColor background;
    QColor groupBoxFrame;
    QColor shadowXS;
};

GroupboxPaletteColors makeGroupboxPaletteColorsLight()
{
    return {
        .background = QColor("#00000000"),
        .groupBoxFrame = QColor("#66000000"),
        .shadowXS = QColor("#19000000"),
    };
};

GroupboxPaletteColors makeGroupboxPaletteColorsDark()
{
    return {
        .background = QColor("#00000000"),
        .groupBoxFrame = QColor("#66FFFFFF"),
        .shadowXS = QColor("#19FFFFFF"),
    };
}

struct HeaderPaletteColors
{
    QColor activeButton;
};

HeaderPaletteColors makeHeaderPaletteColorsLight()
{
    return {
        .activeButton = QColor("#FFFFFFFF"),
    };
};

HeaderPaletteColors makeHeaderPaletteColorsDark()
{
    return {
        .activeButton = QColor("#FF18181A"),
    };
}

struct TooltipPaletteColors
{
    QColor toolTipBorder;
    QColor toolTipBase;
};

TooltipPaletteColors makeTooltipPaletteColorsLight()
{
    return {
        .toolTipBorder = QColor("#1A000000"),
        .toolTipBase = QColor("#FFFFFFFF"),
    };
};

TooltipPaletteColors makeTooltipPaletteColorsDark()
{
    return {
        .toolTipBorder = QColor("#1AFFFFFF"),
        .toolTipBase = QColor("#404040"),
    };
}

struct AllPalletesColors
{
    PalettesColors palettes;
    ButtonPaletteColors button;
    ToolButtonPaletteColors toolButton;
    SystemPaletteColors system;
    MenuPaletteColors menu;
    TabBarPaletteColors tabBar;
    TextLineEditPaletteColors textLineEdit;
    ComboBoxPaletteColors comboBox;
    GroupboxPaletteColors groupBox;
    HeaderPaletteColors header;
    TooltipPaletteColors toolTip;
};

AllPalletesColors makeAllPalettesColorsLight(const QColor &accentColor)
{
    const auto palettes = makePalettesColorsLight(accentColor);

    return {
        .palettes = palettes,
        .button = makeButtonPaletteColorsLight(accentColor),
        .toolButton = makeToolButtonPaletteColorsLight(),
        .system = makeSystemButtonPaletteColorsLight(),
        .menu = makeMenuPaletteColorsLight(palettes),
        .tabBar = makeTabBarPaletteColorsLight(accentColor),
        .textLineEdit = makeTextLineEditPaletteColorsLight(),
        .comboBox = makeComboBoxPaletteColorsLight(),
        .groupBox = makeGroupboxPaletteColorsLight(),
        .header = makeHeaderPaletteColorsLight(),
        .toolTip = makeTooltipPaletteColorsLight(),
    };
}

AllPalletesColors makeAllPalettesColorsDark(const QColor &accentColor)
{
    const auto palettes = makePalettesColorsDark(accentColor);

    return {
        .palettes = palettes,
        .button = makeButtonPaletteColorsDark(accentColor),
        .toolButton = makeToolButtonPaletteColorsDark(),
        .system = makeSystemButtonPaletteColorsDark(),
        .menu = makeMenuPaletteColorsDark(palettes),
        .tabBar = makeTabBarPaletteColorsDark(accentColor),
        .textLineEdit = makeTextLineEditPaletteColorsDark(),
        .comboBox = makeComboBoxPaletteColorsDark(),
        .groupBox = makeGroupboxPaletteColorsDark(),
        .header = makeHeaderPaletteColorsDark(),
        .toolTip = makeTooltipPaletteColorsDark(),
    };
}

AllPalletesColors makeAllPalettesColors(Qt::ColorScheme scheme, const QColor &accentColor)
{
    switch (scheme) {
    case Qt::ColorScheme::Light: return makeAllPalettesColorsLight(accentColor);
    case Qt::ColorScheme::Dark: return makeAllPalettesColorsDark(accentColor);
    default:
        break;
    }

    qOhosReportFatalErrorAndAbort(
        "%s: got unsupported ColorScheme: %d", Q_FUNC_INFO, static_cast<int>(scheme));
}

constexpr int mouseDoubleClickDistance = 60;
constexpr int mouseDoubleClickInterval = 300;

QPalette makePalette(
    const QPalette &basePalette, std::initializer_list<std::tuple<QPalette::ColorGroup, QPalette::ColorRole, const QColor &>> brushEntries)
{
    auto palette = basePalette;

    for (const auto &brushEntry : brushEntries) {
        palette.setBrush(
            std::get<QPalette::ColorGroup>(brushEntry),
            std::get<QPalette::ColorRole>(brushEntry),
            std::get<const QColor &>(brushEntry));
    }

    return palette;
}

QPalette makeBasePalette(const AllPalletesColors &palettesColors)
{
    const auto &colors = palettesColors.palettes;
    const auto button = makeOverlayCompositedOnSurface(
        palettesColors.button.activeButton, colors.activeWindow);

    QPalette palette(button, colors.activeWindow);

    const auto textVersions = {
        std::make_pair(QPalette::Active, colors.textPrimary),
        std::make_pair(QPalette::Inactive, colors.inactiveTextPrimary),
        std::make_pair(QPalette::Disabled, colors.disabledTextPrimary)};

    for (const auto &groupAndText : textVersions) {
        palette.setColor(groupAndText.first, QPalette::WindowText, groupAndText.second);
        palette.setColor(groupAndText.first, QPalette::Text, groupAndText.second);
        palette.setColor(groupAndText.first, QPalette::ButtonText, groupAndText.second);
    }
    palette.setColor(QPalette::BrightText, colors.foregroundContrary);

    return palette;
}

QPalette makeButtonPalette(const AllPalletesColors &palettesColors)
{
    return makePalette(
        makeBasePalette(palettesColors),
        {
            {QPalette::Active, QPalette::AlternateBase, palettesColors.palettes.componentActivated},

            {QPalette::Active, QPalette::Button, palettesColors.button.activeButton},
            {QPalette::Disabled, QPalette::Button, palettesColors.button.inactiveButton},
            {QPalette::Inactive, QPalette::Button, palettesColors.button.inactiveButton},

            {QPalette::Active, QPalette::ButtonText, palettesColors.palettes.activeButtonText},
            {QPalette::Disabled, QPalette::ButtonText, palettesColors.palettes.inactiveButtonText},
            {QPalette::Inactive, QPalette::ButtonText, palettesColors.palettes.inactiveButtonText},

            {QPalette::All, QPalette::BrightText, palettesColors.button.enabledDefaultButtonText},

            {QPalette::Active, QPalette::Light, palettesColors.palettes.hover},
            {QPalette::Active, QPalette::Dark, palettesColors.palettes.clickEffect},

            {QPalette::Active, QPalette::Highlight, palettesColors.button.focusedOutline},
            {QPalette::Active, QPalette::WindowText, palettesColors.palettes.indicatorArrow}
        });
}

QPalette makeToolButtonPalette(const AllPalletesColors &palettesColors)
{
    return makePalette(
        makeButtonPalette(palettesColors),
        {
            {QPalette::Active, QPalette::AlternateBase, palettesColors.toolButton.windowButtonBackground},
        });
}

QPalette makeSystemPalette(const AllPalletesColors &palettesColors)
{
    return makePalette(
        makeBasePalette(palettesColors),
        {
            {QPalette::Active, QPalette::Window, palettesColors.palettes.activeWindow},
            {QPalette::Disabled, QPalette::Window, palettesColors.palettes.activeWindow},
            {QPalette::Inactive, QPalette::Window, palettesColors.palettes.activeWindow},

            {QPalette::Active, QPalette::WindowText, palettesColors.palettes.textPrimary},
            {QPalette::Disabled, QPalette::WindowText, palettesColors.palettes.disabledTextPrimary},
            {QPalette::Inactive, QPalette::WindowText, palettesColors.palettes.inactiveTextPrimary},

            {QPalette::Active, QPalette::Text, palettesColors.palettes.textPrimary},
            {QPalette::Disabled, QPalette::Text, palettesColors.palettes.disabledTextPrimary},
            {QPalette::Inactive, QPalette::Text, palettesColors.palettes.inactiveTextPrimary},

            {QPalette::Active, QPalette::Base, palettesColors.palettes.window},
            {QPalette::Disabled, QPalette::Base, palettesColors.palettes.window},
            {QPalette::Inactive, QPalette::Base, palettesColors.palettes.window},

            {QPalette::Active, QPalette::AlternateBase, palettesColors.palettes.textPrimary},

            {QPalette::Active, QPalette::Highlight, palettesColors.palettes.highlighted},

            {QPalette::All, QPalette::PlaceholderText, palettesColors.system.textHint},
            {QPalette::Disabled, QPalette::PlaceholderText, palettesColors.system.textTertiary},

            {QPalette::Active, QPalette::Midlight, palettesColors.palettes.scrollBarSlider},

            {QPalette::Active, QPalette::Mid, palettesColors.palettes.componentNormal},
            {QPalette::Active, QPalette::Shadow, palettesColors.groupBox.shadowXS}
        });
}

QPalette makeCheckBoxOrRadioButtonPalette(const AllPalletesColors &palettesColors)
{
    return makePalette(
        makeBasePalette(palettesColors),
        {
            {QPalette::Inactive, QPalette::Base, palettesColors.palettes.switchBgOff},
            {QPalette::Inactive, QPalette::Button, palettesColors.palettes.switchOutlineOff},
            {QPalette::Active, QPalette::Button, palettesColors.palettes.highlighted},
            {QPalette::Active, QPalette::Highlight, palettesColors.palettes.highlighted},
            {QPalette::Active, QPalette::WindowText, palettesColors.palettes.highlighted},
            {QPalette::Inactive, QPalette::WindowText, palettesColors.palettes.inactiveText},
            {QPalette::Disabled, QPalette::WindowText, palettesColors.palettes.inactiveHighlighted},
            {QPalette::Active, QPalette::Light, palettesColors.palettes.hover},
            {QPalette::Active, QPalette::Dark, palettesColors.palettes.clickEffect},
        });
}

QPalette makeComboBoxPalette(const AllPalletesColors &palettesColors)
{
    return makePalette(
        makeBasePalette(palettesColors),
        {
            {QPalette::Active, QPalette::AlternateBase, palettesColors.palettes.componentActivated},
            {QPalette::All, QPalette::Base, palettesColors.palettes.window},
            {QPalette::All, QPalette::Window, palettesColors.palettes.window},
            {QPalette::Active, QPalette::Text, palettesColors.palettes.highlighted},
            {QPalette::Disabled, QPalette::Text, palettesColors.palettes.inactiveText},
            {QPalette::Inactive, QPalette::Text, palettesColors.palettes.inactiveHighlighted},
            {QPalette::Active, QPalette::Light, palettesColors.palettes.hover},
            {QPalette::Active, QPalette::Dark, palettesColors.palettes.clickEffect},
            {QPalette::Active, QPalette::WindowText, palettesColors.palettes.indicatorArrow},
            {QPalette::All, QPalette::Button, palettesColors.comboBox.buttonBackground}
        });
}

QPalette makeMenuPalette(const AllPalletesColors &palettesColors)
{
    return makePalette(
        makeBasePalette(palettesColors),
        {
            {QPalette::Active, QPalette::Window, palettesColors.palettes.activeWindow},
            {QPalette::Inactive, QPalette::Base, palettesColors.palettes.switchBgOff},
            {QPalette::Inactive, QPalette::Button, palettesColors.palettes.switchOutlineOff},
            {QPalette::Active, QPalette::Button, palettesColors.palettes.highlighted},

            {QPalette::Active, QPalette::Text, palettesColors.palettes.textPrimary},
            {QPalette::Disabled, QPalette::Text, palettesColors.menu.inactiveText},
            {QPalette::Inactive, QPalette::Text, palettesColors.menu.inactiveText},

            {QPalette::Active, QPalette::Light, palettesColors.palettes.hover},
            {QPalette::Active, QPalette::Dark, palettesColors.palettes.clickEffect},

            {QPalette::Active, QPalette::Mid, palettesColors.menu.listSeparator}
        });
}

QPalette makeMenuBarPalette(const AllPalletesColors &palettesColors)
{
    return makePalette(
        makeBasePalette(palettesColors),
        {
            {QPalette::Active, QPalette::ButtonText, palettesColors.palettes.textPrimary},
            {QPalette::Disabled, QPalette::ButtonText, palettesColors.menu.inactiveText},
            {QPalette::Inactive, QPalette::ButtonText, palettesColors.menu.inactiveText},
        });
}

QPalette makeTabBarPalette(const AllPalletesColors &palettesColors)
{
    return makePalette(
        makeBasePalette(palettesColors),
        {
            {QPalette::Active, QPalette::WindowText, palettesColors.tabBar.activeWindowText},
            {QPalette::Inactive, QPalette::WindowText, palettesColors.tabBar.inactiveWindowText},
            {QPalette::Disabled, QPalette::WindowText, palettesColors.tabBar.disabledWindowText},

            {QPalette::Active, QPalette::Window, palettesColors.palettes.activeWindow},
            {QPalette::Inactive, QPalette::Window, palettesColors.palettes.inactiveWindow},
            {QPalette::Disabled, QPalette::Window, palettesColors.palettes.inactiveWindow},

            {QPalette::Active, QPalette::Highlight, palettesColors.palettes.activeHighlight},
            {QPalette::Inactive, QPalette::Highlight, palettesColors.palettes.inactiveHighlight},
            {QPalette::Disabled, QPalette::Highlight, palettesColors.palettes.inactiveHighlight},
        });
}

QPalette makeTextLineEditPalette(const AllPalletesColors &palettesColors)
{
    return makePalette(
        makeSystemPalette(palettesColors),
        {
            {QPalette::Active, QPalette::AlternateBase, palettesColors.palettes.componentActivated},
            {QPalette::All, QPalette::Base, palettesColors.textLineEdit.textEditBackground},
            {QPalette::Disabled, QPalette::Base, palettesColors.textLineEdit.inactiveTextEditBackground},
            {QPalette::All, QPalette::Text, palettesColors.palettes.textPrimary},
            {QPalette::Disabled, QPalette::Text, palettesColors.palettes.disabledTextPrimary},
        });
}

QPalette makeTextEditPalette(const AllPalletesColors &palettesColors)
{
    return makePalette(
        makeTextLineEditPalette(palettesColors),
        {
            {QPalette::All, QPalette::Base, palettesColors.palettes.activeWindow},
        });
}

QPalette makeGroupBoxPalette(const AllPalletesColors &palettesColors)
{
    return makePalette(
        makeBasePalette(palettesColors),
        {
            {QPalette::Active, QPalette::Button, palettesColors.palettes.highlighted},
            {QPalette::Inactive, QPalette::Button, palettesColors.palettes.switchOutlineOff},
            {QPalette::Active, QPalette::Base, palettesColors.system.activeWindowFrame},
            {QPalette::Inactive, QPalette::Base, palettesColors.palettes.switchBgOff},
            {QPalette::Active, QPalette::AlternateBase, palettesColors.groupBox.groupBoxFrame},
            {QPalette::Active, QPalette::Window, palettesColors.groupBox.background},
            {QPalette::Inactive, QPalette::Window, palettesColors.groupBox.background},
            {QPalette::Active, QPalette::Window, palettesColors.palettes.window},
            {QPalette::Disabled, QPalette::Window, palettesColors.palettes.window},
            {QPalette::Active, QPalette::Text, palettesColors.palettes.highlighted},
            {QPalette::Inactive, QPalette::Text, palettesColors.palettes.highlighted},
            {QPalette::Disabled, QPalette::Text, palettesColors.palettes.inactiveHighlighted},
            {QPalette::Current, QPalette::Text, palettesColors.palettes.highlighted},
            {QPalette::Disabled, QPalette::WindowText, palettesColors.palettes.inactiveHighlighted},
            {QPalette::Active, QPalette::ButtonText, palettesColors.palettes.textPrimary},
            {QPalette::Disabled, QPalette::ButtonText, palettesColors.palettes.inactiveHighlighted},
            {QPalette::Active, QPalette::Dark, palettesColors.palettes.clickEffect},
            {QPalette::Active, QPalette::Light, palettesColors.palettes.hover},
            {QPalette::Active, QPalette::Shadow, palettesColors.groupBox.shadowXS},
            {QPalette::Active, QPalette::Midlight, palettesColors.palettes.scrollBarSlider},
            {QPalette::Active, QPalette::Mid, palettesColors.palettes.componentNormal}
        });
}

QPalette makeHeaderPalette(const AllPalletesColors &palettesColors)
{
    return makePalette(
        makeBasePalette(palettesColors),
        {
            {QPalette::Active, QPalette::Button, palettesColors.header.activeButton},
            {QPalette::Inactive, QPalette::Button, palettesColors.header.activeButton},
            {QPalette::Disabled, QPalette::Button, palettesColors.palettes.inactiveWindow},

            {QPalette::Current, QPalette::ButtonText, palettesColors.palettes.activeButtonText},
            {QPalette::Active, QPalette::ButtonText, palettesColors.palettes.activeButtonText},
            {QPalette::Inactive, QPalette::ButtonText, palettesColors.palettes.activeButtonText},
            {QPalette::Disabled, QPalette::ButtonText, palettesColors.palettes.inactiveButtonText},
        });
}

QPalette makeItemViewPalette(const AllPalletesColors &palettesColors)
{
    return makePalette(
        makeSystemPalette(palettesColors),
        {
            {QPalette::Active, QPalette::Base, palettesColors.palettes.window},
            {QPalette::Inactive, QPalette::Base, palettesColors.palettes.window},
            {QPalette::Disabled, QPalette::Base, palettesColors.palettes.window},

            {QPalette::Active, QPalette::AlternateBase, palettesColors.palettes.activeWindow},
            {QPalette::Inactive, QPalette::AlternateBase, palettesColors.palettes.activeWindow},
            {QPalette::Disabled, QPalette::AlternateBase, palettesColors.palettes.inactiveWindow},
            {QPalette::Current, QPalette::AlternateBase, palettesColors.palettes.activeWindow},

            {QPalette::Active, QPalette::Highlight, palettesColors.palettes.activeHighlight},
            {QPalette::Inactive, QPalette::Highlight, palettesColors.palettes.activeHighlight},
            {QPalette::Disabled, QPalette::Highlight, palettesColors.palettes.inactiveHighlight},

            {QPalette::Active, QPalette::Window, palettesColors.palettes.activeWindow},
            {QPalette::Inactive, QPalette::Window, palettesColors.palettes.activeWindow},
            {QPalette::Disabled, QPalette::Window, palettesColors.palettes.inactiveWindow},

            {QPalette::Active, QPalette::Text, palettesColors.palettes.activeHighlight},
            {QPalette::Inactive, QPalette::Text, palettesColors.palettes.activeHighlight},
            {QPalette::Disabled, QPalette::Text, palettesColors.palettes.inactiveHighlight},

            {QPalette::Active, QPalette::HighlightedText, palettesColors.palettes.activeWindow},
            {QPalette::Inactive, QPalette::HighlightedText, palettesColors.palettes.activeWindow},
            {QPalette::Disabled, QPalette::HighlightedText, palettesColors.palettes.inactiveWindow},

            {QPalette::Active, QPalette::Dark, palettesColors.palettes.activeWindow},
            {QPalette::Inactive, QPalette::Dark, palettesColors.palettes.activeWindow},
            {QPalette::Disabled, QPalette::Dark, palettesColors.palettes.inactiveWindow},
            {QPalette::Current, QPalette::Dark, palettesColors.palettes.activeWindow},
            {QPalette::All, QPalette::Dark, palettesColors.palettes.activeWindow},

            {QPalette::Active, QPalette::Light, palettesColors.palettes.hover},
            {QPalette::Inactive, QPalette::Light, palettesColors.palettes.activeWindow},
            {QPalette::Disabled, QPalette::Light, palettesColors.palettes.inactiveWindow},

            {QPalette::Active, QPalette::Mid, palettesColors.palettes.activeWindow},
            {QPalette::Inactive, QPalette::Mid, palettesColors.palettes.activeWindow},
            {QPalette::Disabled, QPalette::Mid, palettesColors.palettes.inactiveWindow},
            {QPalette::Current, QPalette::Mid, palettesColors.palettes.activeWindow},
            {QPalette::All, QPalette::Mid, palettesColors.palettes.activeWindow},
        });
}

QPalette makeLabelPalette(const AllPalletesColors &palettesColors)
{
    return makePalette(
        makeBasePalette(palettesColors),
        {
            {QPalette::Active, QPalette::WindowText, palettesColors.palettes.textPrimary},
            {QPalette::Disabled, QPalette::WindowText, palettesColors.palettes.disabledTextPrimary},
            {QPalette::Inactive, QPalette::WindowText, palettesColors.palettes.inactiveTextPrimary},

            {QPalette::Active, QPalette::Text, palettesColors.palettes.textPrimary},
            {QPalette::Disabled, QPalette::Text, palettesColors.palettes.disabledTextPrimary},
            {QPalette::Inactive, QPalette::Text, palettesColors.palettes.inactiveTextPrimary},
        });
}

QPalette makeToolTipPalette(const AllPalletesColors &palettesColors)
{
    return makePalette(
        makeBasePalette(palettesColors),
        {
            {QPalette::All, QPalette::Base, palettesColors.toolTip.toolTipBorder},
            {QPalette::All, QPalette::ToolTipBase, palettesColors.toolTip.toolTipBase},
            {QPalette::All, QPalette::ToolTipText, palettesColors.palettes.highlighted},
        });
}

QFont makeSystemFont()
{
    auto font = QGuiApplicationPrivate::platformIntegration()->fontDatabase()->defaultFont();
    font.setPointSize(16);

    return font;
}

QFont makeTitleFont()
{
    auto font = QGuiApplicationPrivate::platformIntegration()->fontDatabase()->defaultFont();
    font.setPointSize(12);
    font.setBold(false);

    return font;
}

QFont makeGroupBoxTitleFont()
{
    auto font = QGuiApplicationPrivate::platformIntegration()->fontDatabase()->defaultFont();
    font.setPointSize(20);
    font.setBold(true);

    return font;
}

QFont makePushButtonFont()
{
    auto font = QGuiApplicationPrivate::platformIntegration()->fontDatabase()->defaultFont();
    font.setPointSize(16);

    return font;
}

QFont makeListViewFont()
{
    auto font = QGuiApplicationPrivate::platformIntegration()->fontDatabase()->defaultFont();
    font.setPointSize(16);

    return font;
}

QFont makeMenuFont()
{
    auto font = QGuiApplicationPrivate::platformIntegration()->fontDatabase()->defaultFont();
    font.setPointSize(16);

    return font;
}

QFont makeTipLabelFont()
{
    auto font = QGuiApplicationPrivate::platformIntegration()->fontDatabase()->defaultFont();
    font.setPointSize(14);

    return font;
}

QHash<QPlatformTheme::Font, QFont> makeFontsMap()
{
    return {
        {QPlatformTheme::DockWidgetTitleFont, makeTitleFont()},
        {QPlatformTheme::GroupBoxTitleFont, makeGroupBoxTitleFont()},
        {QPlatformTheme::ListViewFont, makeListViewFont()},
        {QPlatformTheme::MenuBarFont, makeMenuFont()},
        {QPlatformTheme::MenuFont, makeMenuFont()},
        {QPlatformTheme::MenuItemFont, makeMenuFont()},
        {QPlatformTheme::PushButtonFont, makePushButtonFont()},
        {QPlatformTheme::SystemFont, makeSystemFont()},
        {QPlatformTheme::TipLabelFont, makeTipLabelFont()},
    };
}

QHash<QPlatformTheme::Palette, QPalette> makePalettesMap(Qt::ColorScheme scheme, const QColor &accentColor)
{
    const AllPalletesColors palettesColors = makeAllPalettesColors(scheme, accentColor);
    return {
        {QPlatformTheme::ButtonPalette, makeButtonPalette(palettesColors)},
        {QPlatformTheme::CheckBoxPalette, makeCheckBoxOrRadioButtonPalette(palettesColors)},
        {QPlatformTheme::ComboBoxPalette, makeComboBoxPalette(palettesColors)},
        {QPlatformTheme::GroupBoxPalette, makeGroupBoxPalette(palettesColors)},
        {QPlatformTheme::HeaderPalette, makeHeaderPalette(palettesColors)},
        {QPlatformTheme::ItemViewPalette, makeItemViewPalette(palettesColors)},
        {QPlatformTheme::LabelPalette, makeLabelPalette(palettesColors)},
        {QPlatformTheme::MenuPalette, makeMenuPalette(palettesColors)},
        {QPlatformTheme::MenuBarPalette, makeMenuBarPalette(palettesColors)},
        {QPlatformTheme::RadioButtonPalette, makeCheckBoxOrRadioButtonPalette(palettesColors)},
        {QPlatformTheme::SystemPalette, makeSystemPalette(palettesColors)},
        {QPlatformTheme::TabBarPalette, makeTabBarPalette(palettesColors)},
        {QPlatformTheme::TextEditPalette, makeTextEditPalette(palettesColors)},
        {QPlatformTheme::TextLineEditPalette, makeTextLineEditPalette(palettesColors)},
        {QPlatformTheme::ToolButtonPalette, makeToolButtonPalette(palettesColors)},
        {QPlatformTheme::ToolTipPalette, makeToolTipPalette(palettesColors)},
    };
}

std::optional<bool> mapOhosThemeFromColorScheme(
    Qt::ColorScheme scheme)
{
    switch (scheme) {
    case Qt::ColorScheme::Unknown:
        return std::nullopt;
    case Qt::ColorScheme::Light:
        return false;
    case Qt::ColorScheme::Dark:
        return true;
    };
    return std::nullopt;
}

Qt::ColorScheme mapOhosThemeToColorScheme(
    std::optional<bool> darkModeFlag)
{
    if (darkModeFlag.has_value()) {
        if (!darkModeFlag.value_or(false))
            return Qt::ColorScheme::Light;
        else
            return Qt::ColorScheme::Dark;
    } else {
        return Qt::ColorScheme::Unknown;
    }
}

using OhosConfigurationColorMode = QtOhosQpa::enums::ohos::app::ability::ConfigurationConstant::ColorMode;

OhosConfigurationColorMode mapOhosConfigurationColorModeFromJs(QOhosJsState &jsState, QNapi::Number colorModeJsEnum)
{
    constexpr auto fallbackColorMode = OhosConfigurationColorMode::COLOR_MODE_NOT_SET;
    auto optColorMode = jsState.tryMapOhosEnumFromJs<OhosConfigurationColorMode>(colorModeJsEnum);
    return optColorMode.value_or(fallbackColorMode);
};

void setOhosConfigColorMode(OhosConfigurationColorMode colorMode)
{
    if (QtOhos::isOhosNoUiChildMode()) {
        qCWarning(QtForOhos, "%s: cannot set a color mode in 'no UI child mode'", Q_FUNC_INFO);
        return;
    }

    QOhosJsThreadGateway::runAndWait(
        [&](QOhosJsState &jsState) {
            auto optQAbility = jsState.defaultQAbility();
            if (!optQAbility) {
                qCWarning(QtForOhos, "%s: cannot set a color mode without a UIAbility", Q_FUNC_INFO);
                return;
            }

            const auto jsColorMode = jsState.mapOhosEnumToJs(colorMode);
            optQAbility->eval("context.getApplicationContext().setColorMode(*)", {jsColorMode});
        },
        Q_FUNC_INFO);
}

std::optional<bool> mapOhosConfigurationColorModeToDarkModeFlag(OhosConfigurationColorMode colorMode)
{
    switch (colorMode) {
    case OhosConfigurationColorMode::COLOR_MODE_NOT_SET:
        return std::nullopt;
    case OhosConfigurationColorMode::COLOR_MODE_LIGHT:
        return false;
    case OhosConfigurationColorMode::COLOR_MODE_DARK:
        return true;
    }

    return std::nullopt;
}

QColor readAccentColor(QOhosJsState &jsState)
{
    auto optQAbility = jsState.defaultQAbility();
    if (!optQAbility)
        return {};

    const auto argb = static_cast<uint32_t>(
        optQAbility->eval<QNapi::Number>(
            "context.resourceManager.getColorByNameSync(*)",
            {"ohos_id_color_emphasize"}));
    return QColor::fromRgba(argb);
}

struct OhosThemeConfig
{
    OhosConfigurationColorMode colorMode = OhosConfigurationColorMode::COLOR_MODE_NOT_SET;
    QColor accentColor;

    bool operator==(const OhosThemeConfig &other) const
    {
        return colorMode == other.colorMode && accentColor == other.accentColor;
    }

    bool operator!=(const OhosThemeConfig &other) const
    {
        return !(*this == other);
    }
};

QOhosSupplier<OhosThemeConfig> makeOhosThemeConfigDataSource(
    QOhosConsumer<OhosThemeConfig> valueChangedHandler)
{
    return QtOhos::makeOhosConfigValueDataSource<OhosThemeConfig>(
        [](QOhosJsState &jsState) {
            auto optQAbility = jsState.defaultQAbility();
            if (!optQAbility)
                return OhosThemeConfig{};

            return OhosThemeConfig{
                .colorMode = mapOhosConfigurationColorModeFromJs(
                    jsState, optQAbility->eval<QNapi::Number>("context.config.colorMode")),
                .accentColor = readAccentColor(jsState),
            };
        },
        [](QOhosJsState &jsState, const QNapi::Object &config) {
            return OhosThemeConfig{
                .colorMode = mapOhosConfigurationColorModeFromJs(jsState, config.get<QNapi::Number>("colorMode")),
                .accentColor = readAccentColor(jsState),
            };
        },
        std::move(valueChangedHandler));
}

std::shared_ptr<::OH_ImageSourceNative> tryConvertEncodedImageToImageSource(
    QNapi::TypedArrayOf<std::uint8_t> encodedImage)
{
    ::OH_ImageSourceNative *imageSource = nullptr;
    const auto errorCode = QArkUi::callArkUi(
        Q_OHOS_NAMED_FUNC(::OH_ImageSourceNative_CreateFromData),
        encodedImage.Data(), encodedImage.ByteLength(), &imageSource);
    if (errorCode != ::IMAGE_SUCCESS) {
        qOhosPrintfWarning(
            "%s: cannot create image source from %zu bytes: %d", Q_FUNC_INFO,
            encodedImage.ByteLength(), errorCode);
        return nullptr;
    }

    return std::shared_ptr<::OH_ImageSourceNative>(
        imageSource,
        [](::OH_ImageSourceNative *imageSource) {
            const auto errorCode = QArkUi::callArkUi(
                Q_OHOS_NAMED_FUNC(::OH_ImageSourceNative_Release), imageSource);
            if (errorCode != ::IMAGE_SUCCESS) {
                qOhosPrintfError(
                    "%s: cannot release image source %p: %d", Q_FUNC_INFO, imageSource,
                    errorCode);
            }
        });
}

std::shared_ptr<::OH_ImageSource_Info> makeImageSourceInfo()
{
    ::OH_ImageSource_Info *imageSourceInfo = nullptr;
    QArkUi::callArkUiOrFailOnErrorResult(
        Q_OHOS_NAMED_FUNC(::OH_ImageSourceInfo_Create), &imageSourceInfo);

    return std::shared_ptr<::OH_ImageSource_Info>(
        imageSourceInfo,
        [](::OH_ImageSource_Info *imageSourceInfo) {
            const auto errorCode = QArkUi::callArkUi(
                Q_OHOS_NAMED_FUNC(::OH_ImageSourceInfo_Release), imageSourceInfo);
            if (errorCode != ::IMAGE_SUCCESS) {
                qOhosPrintfError(
                    "%s: cannot release image source info %p: %d", Q_FUNC_INFO,
                    imageSourceInfo, errorCode);
            }
        });
}

std::optional<QSize> tryReadImageSourceSize(::OH_ImageSourceNative *imageSource)
{
    auto imageSourceInfo = makeImageSourceInfo();

    constexpr std::int32_t firstImageIndex = 0;
    const auto errorCode = QArkUi::callArkUi(
        Q_OHOS_NAMED_FUNC(::OH_ImageSourceNative_GetImageInfo),
        imageSource, firstImageIndex, imageSourceInfo.get());
    if (errorCode != ::IMAGE_SUCCESS) {
        qOhosPrintfWarning("%s: cannot read image info: %d", Q_FUNC_INFO, errorCode);
        return std::nullopt;
    }

    std::uint32_t width;
    QArkUi::callArkUiOrFailOnErrorResult(
        Q_OHOS_NAMED_FUNC(::OH_ImageSourceInfo_GetWidth), imageSourceInfo.get(), &width);

    std::uint32_t height;
    QArkUi::callArkUiOrFailOnErrorResult(
        Q_OHOS_NAMED_FUNC(::OH_ImageSourceInfo_GetHeight), imageSourceInfo.get(), &height);

    if (width == 0 || height == 0) {
        qOhosPrintfWarning(
            "%s: image source reports an empty size (%u x %u)", Q_FUNC_INFO, width, height);
        return std::nullopt;
    }

    return QSize(width, height);
}

std::shared_ptr<::OH_DecodingOptions> makeDecodingOptions()
{
    ::OH_DecodingOptions *decodingOptions = nullptr;
    QArkUi::callArkUiOrFailOnErrorResult(
        Q_OHOS_NAMED_FUNC(::OH_DecodingOptions_Create), &decodingOptions);

    return std::shared_ptr<::OH_DecodingOptions>(
        decodingOptions,
        [](::OH_DecodingOptions *decodingOptions) {
            const auto errorCode = QArkUi::callArkUi(
                Q_OHOS_NAMED_FUNC(::OH_DecodingOptions_Release), decodingOptions);
            if (errorCode != ::IMAGE_SUCCESS) {
                qOhosPrintfError(
                    "%s: cannot release decoding options %p: %d", Q_FUNC_INFO, decodingOptions,
                    errorCode);
            }
        });
}

std::shared_ptr<::OH_PixelmapNative> tryConvertImageSourceToPixelMap(
    ::OH_ImageSourceNative *imageSource, ::OH_DecodingOptions *decodingOptions)
{
    ::OH_PixelmapNative *pixelMap = nullptr;
    const auto errorCode = QArkUi::callArkUi(
        Q_OHOS_NAMED_FUNC(::OH_ImageSourceNative_CreatePixelmap),
        imageSource, decodingOptions, &pixelMap);
    if (errorCode != ::IMAGE_SUCCESS) {
        qOhosPrintfWarning("%s: cannot decode image: %d", Q_FUNC_INFO, errorCode);
        return nullptr;
    }

    return wrapOhosNativePixelMapPtr(pixelMap);
}

std::optional<QImage> tryDecodeFileIconContent(
    QOhosJsState &, QNapi::TypedArrayOf<std::uint8_t> fileIconContent, const QSize &requestedSize)
{
    auto imageSource = tryConvertEncodedImageToImageSource(fileIconContent);
    if (!imageSource)
        return std::nullopt;

    const auto optSourceSize = tryReadImageSourceSize(imageSource.get());
    if (!optSourceSize)
        return std::nullopt;

    const auto targetSize = optSourceSize->scaled(requestedSize, Qt::KeepAspectRatio);
    if (targetSize.isEmpty()) {
        qOhosPrintfWarning(
            "%s: empty target size for source (%d x %d) and request (%d x %d)", Q_FUNC_INFO,
            optSourceSize->width(), optSourceSize->height(), requestedSize.width(),
            requestedSize.height());
        return std::nullopt;
    }

    ::Image_Size desiredSize{
        .width = static_cast<std::uint32_t>(targetSize.width()),
        .height = static_cast<std::uint32_t>(targetSize.height()),
    };

    auto decodingOptions = makeDecodingOptions();
    QArkUi::callArkUiOrFailOnErrorResult(
        Q_OHOS_NAMED_FUNC(::OH_DecodingOptions_SetDesiredSize),
        decodingOptions.get(), &desiredSize);
    QArkUi::callArkUiOrFailOnErrorResult(
        Q_OHOS_NAMED_FUNC(::OH_DecodingOptions_SetPixelFormat),
        decodingOptions.get(), ::PIXEL_FORMAT_RGBA_8888);

    auto pixelMap = tryConvertImageSourceToPixelMap(imageSource.get(), decodingOptions.get());
    if (!pixelMap)
        return std::nullopt;

    auto image = createQImageFromNativePixelMap(pixelMap.get());
    const auto alphaType = getPixelMapAlphaType(pixelMap.get());
    const bool presumedPremultiplied = image.format() == QImage::Format_RGBA8888
        && alphaType == ::PIXELMAP_ALPHA_TYPE::PIXELMAP_ALPHA_TYPE_UNKNOWN;
    if (presumedPremultiplied)
        image.reinterpretAsFormat(QImage::Format_RGBA8888_Premultiplied);
    return image;
}

std::optional<QPixmap> tryGetFilePixmapByResourceObject(
    QOhosJsState &jsState, QNapi::Object resource, const QSize &requestedSize)
{
    std::string undocumentedParamsPropertyName("params");
    auto optParams = QNapi::getOptionalPropOrEmpty<QNapi::Value>(resource, undocumentedParamsPropertyName);
    if (optParams.IsEmpty()) {
        qOhosPrintfWarning(
            "%s: expected '%s' property not found in resource object, ignore getting pixmap",
            Q_FUNC_INFO, undocumentedParamsPropertyName.c_str());
        return std::nullopt;
    }
    if (!optParams.IsArray()) {
        qOhosPrintfWarning(
            "%s: '%s' property is not an array, ignore getting pixmap",
            Q_FUNC_INFO, undocumentedParamsPropertyName.c_str());
        return std::nullopt;
    }

    auto params = QNapi::getArrayElements<std::vector<std::string>, QNapi::String>(
        QNapi::checkedCast<QNapi::Array>(optParams));
    if (params.empty()) {
        qOhosPrintfWarning(
            "%s: '%s' property is empty, ignore getting pixmap",
            Q_FUNC_INFO, undocumentedParamsPropertyName.c_str());
        return std::nullopt;
    }

    const auto resourceIdentifier = params.front();
    const auto lastSeparatorPosition = resourceIdentifier.rfind('.');
    if (lastSeparatorPosition == std::string::npos) {
        qOhosPrintfWarning(
            "%s: '%s' property has unknown resource name, ignore getting pixmap",
            Q_FUNC_INFO, undocumentedParamsPropertyName.c_str());
        return std::nullopt;
    }

    const auto simpleName = resourceIdentifier.substr(lastSeparatorPosition + 1);
    auto resourceContentBuffer = jsState.eval<QNapi::TypedArrayOf<std::uint8_t>>(
        "@ohos.resourceManager.getSysResourceManager().getMediaByNameSync(*)", {simpleName});

    auto optImage = tryDecodeFileIconContent(jsState, resourceContentBuffer, requestedSize);
    return optImage
        ? std::optional(QPixmap::fromImage(*optImage))
        : std::nullopt;
}

std::optional<QPixmap> tryGetFilePixmapByFilenameExtension(
    QOhosJsState &jsState, const std::string &filenameExtension, const QSize &requestedSize)
{
    std::string ohosDotFilenameExtension = "." + filenameExtension;
    auto uniformDataType = jsState.eval<QNapi::String>(
        "@ohos.data.uniformTypeDescriptor.getUniformDataTypeByFilenameExtension(*)",
        {ohosDotFilenameExtension});

    auto resourceValue = jsState.eval(
        "@kit.FileManagerServiceKit.fileManagerService.getFileIconSync(*)", {uniformDataType});
    if (resourceValue.IsObject()) {
        return tryGetFilePixmapByResourceObject(
            jsState, QNapi::checkedCast<QNapi::Object>(resourceValue), requestedSize);
    } else {
        qOhosPrintfWarning("%s: got unhandled resource result type, ignore it", Q_FUNC_INFO);
        return std::nullopt;
    }
}

class QOhosFileIconEngine : public QAbstractFileIconEngine
{
public:
    explicit QOhosFileIconEngine(const QFileInfo &info, QPlatformTheme::IconOptions opts);

    QSize actualSize(const QSize &size, QIcon::Mode, QIcon::State) override;

protected:
    QPixmap filePixmap(const QSize &size, QIcon::Mode mode, QIcon::State) override;
    QString cacheKey() const override;
};

QOhosFileIconEngine::QOhosFileIconEngine(const QFileInfo &info, QPlatformTheme::IconOptions opts)
    : QAbstractFileIconEngine(info, opts)
{
}

QPixmap QOhosFileIconEngine::filePixmap(const QSize &size, QIcon::Mode, QIcon::State)
{
    if (size.isEmpty())
        return QPixmap();

    auto fileNameSuffix = fileInfo().suffix();
    auto optPixmap = QOhosJsThreadGateway::eval(
        [&](QOhosJsState &jsState) {
            return tryGetFilePixmapByFilenameExtension(jsState, fileNameSuffix.toStdString(), size);
        },
        Q_FUNC_INFO);

    return optPixmap.value_or(QPixmap());
}

QString QOhosFileIconEngine::cacheKey() const
{
    return QStringLiteral("qt_.") + fileInfo().suffix();
}

QSize QOhosFileIconEngine::actualSize(const QSize &size, QIcon::Mode mode, QIcon::State state)
{
    const QSize pixmapSize = pixmap(size, mode, state).size();
    return pixmapSize.isEmpty() ? QSize() : pixmapSize.scaled(size, Qt::KeepAspectRatio);
}

}

QOhosPlatformTheme::QOhosPlatformTheme()
    : m_fontsSupplier(QtOhos::makeMemoizingSupplier<std::shared_ptr<const QHash<Font, QFont>>>(
        []() {
            return QtOhos::moveToSharedPtr(makeFontsMap());
        }))
    , m_wheelScrollLines(defaultWheelScrollLines)
{
    auto themeConfigDataSource = std::make_shared<QOhosSupplier<OhosThemeConfig>>(
        makeOhosThemeConfigDataSource(
            [this](const auto &) {
                refreshPalettes();
                QWindowSystemInterface::handleThemeChange<QWindowSystemInterface::SynchronousDelivery>();
            }));

    m_ohosConfigDarkModeFlagSupplier = [themeConfigDataSource]() {
        return mapOhosConfigurationColorModeToDarkModeFlag((*themeConfigDataSource)().colorMode);
    };

    m_ohosAccentColorSupplier = [themeConfigDataSource]() {
        return (*themeConfigDataSource)().accentColor;
    };

    refreshPalettes();
}

void QOhosPlatformTheme::requestColorScheme(Qt::ColorScheme scheme)
{
    std::optional<bool> isDarkMode = mapOhosThemeFromColorScheme(scheme);
    setOhosConfigColorMode(
        isDarkMode.has_value()
            ? isDarkMode.value()
                ? OhosConfigurationColorMode::COLOR_MODE_DARK
                : OhosConfigurationColorMode::COLOR_MODE_LIGHT
            : OhosConfigurationColorMode::COLOR_MODE_NOT_SET);
}

Qt::ColorScheme QOhosPlatformTheme::colorScheme() const
{
    return mapOhosThemeToColorScheme(m_ohosConfigDarkModeFlagSupplier());
}

void QOhosPlatformTheme::refreshPalettes()
{
    if (const auto currentColorScheme = colorScheme(); currentColorScheme != Qt::ColorScheme::Unknown)
        m_themePalette = makePalettesMap(currentColorScheme, m_ohosAccentColorSupplier());
}

QPlatformDialogHelper *QOhosPlatformTheme::createPlatformDialogHelper(DialogType type) const
{
    auto _dbg = make_QCScopedDebug("QOhosPlatformTheme::createPlatformDialogHelper");
    return QOhosDialogs::createHelper(type);
}

bool QOhosPlatformTheme::usePlatformNativeDialog(QPlatformTheme::DialogType type) const
{
    auto _dbg = make_QCScopedDebug("QOhosPlatformTheme::usePlatformNativeDialog");
    return (type == QOhosPlatformTheme::FileDialog);
}

QVariant QOhosPlatformTheme::themeHint(ThemeHint hint) const
{
    switch (hint) {
    case StyleNames:
        return QStringList(QString::fromUtf8(ohosThemeName));
    case MouseDoubleClickDistance:
    case TouchDoubleTapDistance:
    {
        auto *primaryScreen = qGuiApp->primaryScreen();
        auto *platformScreen = primaryScreen != nullptr
            ? static_cast<QOhosPlatformScreen *>(primaryScreen->handle())
            : nullptr;
        return platformScreen != nullptr
            ? QHighDpi::fromNativePixels(
                QHighDpi::toNative(
                    mouseDoubleClickDistance, platformScreen->pixelScalingCoefficient()),
                platformScreen)
            : mouseDoubleClickDistance;
    }
    case MouseDoubleClickInterval:
        return mouseDoubleClickInterval;
    case WheelScrollLines:
        return m_wheelScrollLines;
    case MenuBarFocusOnAltPressRelease:
        return true;
    case PreferFileIconFromTheme:
        return true;
    default:
        return QPlatformTheme::themeHint(hint);
    }
}

const QPalette *QOhosPlatformTheme::palette(Palette type) const
{
    if (const auto it = m_themePalette.find(type); it != m_themePalette.end())
        return &it.value();
    return QPlatformTheme::palette(type);
}

const QFont *QOhosPlatformTheme::font(Font type) const
{
    const auto fonts = m_fontsSupplier();
    const auto fontIter = fonts->find(type);
    return fontIter != fonts->end()
        ? &fontIter.value()
        : QPlatformTheme::font(type);
}

void QOhosPlatformTheme::setWheelScrollLines(int wheelScrollLines)
{
    m_wheelScrollLines = wheelScrollLines;
}

QPlatformSystemTrayIcon *QOhosPlatformTheme::createPlatformSystemTrayIcon() const
{
    return makeQOhosSystemTrayIcon().release();
}

QIcon QOhosPlatformTheme::fileIcon(const QFileInfo &fileInfo, QPlatformTheme::IconOptions iconOptions) const
{
    return !fileInfo.suffix().isEmpty()
        ? QIcon(new QOhosFileIconEngine(fileInfo, iconOptions))
        : QPlatformTheme::fileIcon(fileInfo, iconOptions);
}

QIconEngine *QOhosPlatformTheme::createIconEngine(const QString &iconName) const
{
    return tryCreateQOhosIconEngine(iconName);
}

QT_END_NAMESPACE
