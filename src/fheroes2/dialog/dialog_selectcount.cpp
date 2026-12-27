/***************************************************************************
 *   fheroes2: https://github.com/ihhub/fheroes2                           *
 *   Copyright (C) 2019 - 2026                                             *
 *                                                                         *
 *   Free Heroes2 Engine: http://sourceforge.net/projects/fheroes2         *
 *   Copyright (C) 2009 by Andrey Afletdinov <fheroes2@gmail.com>          *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.             *
 ***************************************************************************/

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "cursor.h"
#include "dialog.h" // IWYU pragma: associated
#include "game_assets.h"
#include "game_delays.h"
#include "icn.h"
#include "image.h"
#include "localevent.h"
#include "math_base.h"
#include "math_tools.h"
#include "screen.h"
#include "settings.h"
#include "system.h"
#include "translations.h"
#include "ui_button.h"
#include "ui_dialog.h"
#include "ui_keyboard.h"
#include "ui_language.h"
#include "ui_text.h"
#include "ui_tool.h"
#include "ui_window.h"
#if defined( TARGET_NINTENDO_3DS )
#define MapEvent CtrSvcMapEvent
#include <3ds.h>
#undef MapEvent
#include <array>
#include <cmath>
#include <cstdlib>

#include "timing.h"
#include "ui_3ds.h"
#endif

namespace
{
    bool SwitchMaxMinButtons( fheroes2::ButtonBase & minButton, fheroes2::ButtonBase & maxButton, const int32_t currentValue, const int32_t minimumValue )
    {
        const bool isMinValue = ( currentValue <= minimumValue );

        if ( ( isMinValue && minButton.isHidden() && maxButton.isVisible() ) || ( !isMinValue && minButton.isVisible() && maxButton.isHidden() ) ) {
            // The MIN/MAX buttons switch is not needed.
            return false;
        }

        if ( isMinValue ) {
            minButton.hide();
            maxButton.show();
            maxButton.draw();
        }
        else {
            maxButton.hide();
            minButton.show();
            minButton.draw();
        }

        return true;
    }
}

bool Dialog::SelectCount( std::string header, const int32_t min, const int32_t max, int32_t & selectedValue, const int32_t step,
                          const fheroes2::DialogElement * topUiElement, const fheroes2::DialogElement * bottomUiElement )
{
    const CursorRestorer cursorRestorer( true, Cursor::POINTER );

#if defined( TARGET_NINTENDO_3DS )
    {
        fheroes2::Display & display = fheroes2::Display::instance();
        fheroes2::ImageRestorer screenRestorer( display, 0, 0, display.width(), display.height() );
        const fheroes2::Scope3DSNativeDialog nativeScope( true );
        fheroes2::set3DSDialogDimBackground( false );
        fheroes2::set3DSDialogCancelable( true );
        fheroes2::set3DSDialogCustomNav( true );

        const uint8_t colorCardBg = fheroes2::GetColorId( 0x24, 0x14, 0x0A );
        const uint8_t colorGold = fheroes2::GetColorId( 0xE8, 0xC4, 0x58 );
        const uint8_t colorBronze = fheroes2::GetColorId( 0x8C, 0x62, 0x28 );

        const int32_t safeStep = std::max<int32_t>( 1, step );
        int32_t val = std::clamp<int32_t>( selectedValue, min, max );

        const auto fmtSigned = []( const int32_t v ) -> std::string { return ( v >= 0 ? "+" : "" ) + std::to_string( v ); };

        fheroes2::ButtonSprite btnM10 = fheroes2::make3DSButton( fmtSigned( -10 * safeStep ), { 16, 240 + 52, 64, 30 } );
        fheroes2::ButtonSprite btnM1 = fheroes2::make3DSButton( fmtSigned( -safeStep ), { 88, 240 + 52, 64, 30 } );
        fheroes2::ButtonSprite btnP1 = fheroes2::make3DSButton( fmtSigned( safeStep ), { 168, 240 + 52, 64, 30 } );
        fheroes2::ButtonSprite btnP10 = fheroes2::make3DSButton( fmtSigned( 10 * safeStep ), { 240, 240 + 52, 64, 30 } );
        fheroes2::ButtonSprite btnMin = fheroes2::make3DSButton( _( "Min" ), { 16, 240 + 96, 90, 28 } );
        fheroes2::ButtonSprite btnHalf = fheroes2::make3DSButton( _( "Half" ), { 115, 240 + 96, 90, 28 } );
        fheroes2::ButtonSprite btnMax = fheroes2::make3DSButton( _( "Max" ), { 214, 240 + 96, 90, 28 } );
        fheroes2::ButtonSprite btnOk = fheroes2::make3DSButton( _( "Okay" ), { 24, 240 + 192, 128, 30 } );
        fheroes2::ButtonSprite btnCancel = fheroes2::make3DSButton( _( "Cancel" ), { 168, 240 + 192, 128, 30 } );
        fheroes2::set3DSDialogFocus( nullptr );

        const fheroes2::Rect sliderRect{ 20, 240 + 142, 280, 22 };

        const auto drawTop = [&]() {
            fheroes2::draw3DSPanel( { 0, 0, 400, 240 }, header );
            int32_t curY = 44;
            if ( topUiElement ) {
                const fheroes2::Size s = topUiElement->area();
                topUiElement->draw( display, { ( 400 - s.width ) / 2, curY } );
                curY += s.height + 10;
            }
            const int32_t cardY = std::clamp<int32_t>( curY, 44, bottomUiElement ? 104 : 110 );
            const fheroes2::Rect card{ 40, cardY, 320, 68 };
            fheroes2::Fill( display, card.x, card.y, card.width, card.height, colorCardBg );
            fheroes2::DrawRect( display, card, colorGold );

            const fheroes2::Text valTxt( std::string( _( "Selected: " ) ) + std::to_string( val ), fheroes2::FontType::normalYellow() );
            valTxt.draw( ( 400 - valTxt.width() ) / 2, card.y + 10, display );

            const fheroes2::Text rangeTxt( std::string( _( "Range: " ) ) + std::to_string( min ) + " .. " + std::to_string( max ), fheroes2::FontType::smallWhite() );
            rangeTxt.draw( ( 400 - rangeTxt.width() ) / 2, card.y + 30, display );

            const fheroes2::Rect bar{ 56, card.y + 46, 288, 12 };
            fheroes2::Fill( display, bar.x, bar.y, bar.width, bar.height, fheroes2::GetColorId( 14, 9, 6 ) );
            const int32_t span = std::max<int32_t>( 1, max - min );
            const int32_t fillW = static_cast<int32_t>( static_cast<int64_t>( bar.width - 2 ) * ( val - min ) / span );
            if ( fillW > 0 ) {
                fheroes2::Fill( display, bar.x + 1, bar.y + 1, fillW, bar.height - 2, colorGold );
            }
            fheroes2::DrawRect( display, bar, colorBronze );

            if ( bottomUiElement ) {
                const fheroes2::Size s = bottomUiElement->area();
                bottomUiElement->draw( display, { ( 400 - s.width ) / 2, std::min<int32_t>( 228 - s.height, card.y + card.height + 8 ) } );
            }
        };

        const auto drawBottom = [&]() {
            fheroes2::draw3DSPanel( { 0, 240, 320, 240 }, _( "Select Amount" ) );
            btnM10.draw();
            btnM1.draw();
            btnP1.draw();
            btnP10.draw();
            btnMin.draw();
            btnHalf.draw();
            btnMax.draw();

            fheroes2::Fill( display, sliderRect.x, sliderRect.y, sliderRect.width, sliderRect.height, colorCardBg );
            fheroes2::DrawRect( display, sliderRect, colorBronze );
            const int32_t span = std::max<int32_t>( 1, max - min );
            const int32_t knobX = sliderRect.x + 2 + static_cast<int32_t>( static_cast<int64_t>( sliderRect.width - 14 ) * ( val - min ) / span );
            fheroes2::Fill( display, sliderRect.x + 1, sliderRect.y + 1, std::max<int32_t>( 0, knobX - sliderRect.x ), sliderRect.height - 2,
                            fheroes2::GetColorId( 0x4E, 0x2F, 0x14 ) );
            fheroes2::Fill( display, knobX, sliderRect.y + 2, 10, sliderRect.height - 4, colorGold );

            btnOk.draw();
            btnCancel.draw();
        };

        drawTop();
        drawBottom();
        display.render();

        bool ok = false;
        bool draggingSlider = false;
        int pressedBtn = -1;
        LocalEvent & le = LocalEvent::Get();
        le.reset();

        const auto setFromSlider = [&]( const int32_t tx ) -> bool {
            const int32_t ratio = std::clamp<int32_t>( tx - sliderRect.x, 0, sliderRect.width );
            int32_t next = min + static_cast<int32_t>( static_cast<int64_t>( max - min ) * ratio / sliderRect.width );
            if ( safeStep > 1 ) {
                next = min + ( ( next - min ) / safeStep ) * safeStep;
            }
            next = std::clamp<int32_t>( next, min, max );
            if ( next != val ) {
                val = next;
                return true;
            }
            return false;
        };

        while ( le.HandleEvents() ) {
            const uint32_t down = hidKeysDown();
            const uint32_t held = hidKeysHeld();
            bool dirty = false;
            bool exitNow = false;

            if ( down & ( KEY_A | KEY_START ) ) {
                ok = true;
                break;
            }
            if ( down & ( KEY_B | KEY_SELECT ) ) {
                ok = false;
                break;
            }
            if ( down & KEY_DLEFT ) {
                val = std::clamp<int32_t>( val - safeStep, min, max );
                dirty = true;
            }
            else if ( down & KEY_DRIGHT ) {
                val = std::clamp<int32_t>( val + safeStep, min, max );
                dirty = true;
            }
            else if ( down & KEY_DDOWN ) {
                val = std::clamp<int32_t>( val - 10 * safeStep, min, max );
                dirty = true;
            }
            else if ( down & KEY_DUP ) {
                val = std::clamp<int32_t>( val + 10 * safeStep, min, max );
                dirty = true;
            }
            else if ( down & KEY_L ) {
                val = min;
                dirty = true;
            }
            else if ( down & KEY_R ) {
                val = max;
                dirty = true;
            }

            if ( down & KEY_TOUCH ) {
                touchPosition tp{};
                hidTouchRead( &tp );
                const fheroes2::Point pt( tp.px, tp.py + 240 );
                if ( sliderRect & pt ) {
                    draggingSlider = true;
                    dirty = setFromSlider( pt.x ) || dirty;
                }
                else if ( btnM10.area() & pt ) {
                    pressedBtn = 0;
                }
                else if ( btnM1.area() & pt ) {
                    pressedBtn = 1;
                }
                else if ( btnP1.area() & pt ) {
                    pressedBtn = 2;
                }
                else if ( btnP10.area() & pt ) {
                    pressedBtn = 3;
                }
                else if ( btnMin.area() & pt ) {
                    pressedBtn = 4;
                }
                else if ( btnHalf.area() & pt ) {
                    pressedBtn = 5;
                }
                else if ( btnMax.area() & pt ) {
                    pressedBtn = 6;
                }
                else if ( btnOk.area() & pt ) {
                    pressedBtn = 7;
                }
                else if ( btnCancel.area() & pt ) {
                    pressedBtn = 8;
                }
            }
            else if ( held & KEY_TOUCH ) {
                if ( draggingSlider ) {
                    touchPosition tp{};
                    hidTouchRead( &tp );
                    dirty = setFromSlider( tp.px ) || dirty;
                }
            }
            else {
                draggingSlider = false;
                if ( pressedBtn >= 0 ) {
                    const int action = pressedBtn;
                    pressedBtn = -1;
                    switch ( action ) {
                    case 0:
                        val = std::clamp<int32_t>( val - 10 * safeStep, min, max );
                        dirty = true;
                        break;
                    case 1:
                        val = std::clamp<int32_t>( val - safeStep, min, max );
                        dirty = true;
                        break;
                    case 2:
                        val = std::clamp<int32_t>( val + safeStep, min, max );
                        dirty = true;
                        break;
                    case 3:
                        val = std::clamp<int32_t>( val + 10 * safeStep, min, max );
                        dirty = true;
                        break;
                    case 4:
                        val = min;
                        dirty = true;
                        break;
                    case 5:
                        val = min + ( max - min ) / 2;
                        dirty = true;
                        break;
                    case 6:
                        val = max;
                        dirty = true;
                        break;
                    case 7:
                        ok = true;
                        exitNow = true;
                        break;
                    case 8:
                        ok = false;
                        exitNow = true;
                        break;
                    default:
                        break;
                    }
                }
            }

            if ( exitNow ) {
                break;
            }
            if ( dirty ) {
                drawTop();
                drawBottom();
                display.render();
            }
        }

        selectedValue = ok ? val : 0;
        screenRestorer.restore();
        display.render();
        return ok;
    }
#endif

    const fheroes2::Text headerText( std::move( header ), fheroes2::FontType::normalWhite() );
    const int32_t elementOffset{ 10 };
    const int32_t selectionAreaHeight{ 30 };
    const int32_t headerHeight = headerText.height( fheroes2::boxAreaWidthPx );
    const int32_t topUiWidth = topUiElement ? topUiElement->area().width : 0;
    const int32_t topUiHeight = topUiElement ? topUiElement->area().height : 0;
    const int32_t bottomUiWidth = bottomUiElement ? bottomUiElement->area().width : 0;
    const int32_t bottomUiHeight = bottomUiElement ? bottomUiElement->area().height : 0;
    const int32_t uiAdditionalOffset = ( topUiHeight > 0 ? elementOffset : 0 ) + ( bottomUiHeight > 0 ? elementOffset : 0 );

    int32_t offsetY = headerHeight + elementOffset;

    const FrameBox box( offsetY + topUiHeight + selectionAreaHeight + bottomUiHeight + uiAdditionalOffset, true );

    const fheroes2::Rect & windowArea = box.GetArea();

    fheroes2::Display & display = fheroes2::Display::instance();
    headerText.draw( windowArea.x, windowArea.y, fheroes2::boxAreaWidthPx, display );

    offsetY += windowArea.y;
    const fheroes2::Point topUiOffset{ windowArea.x + ( windowArea.width - topUiWidth ) / 2, offsetY };
    if ( topUiElement ) {
        topUiElement->draw( display, topUiOffset );
        offsetY += elementOffset + topUiHeight;
    }

    const fheroes2::Size valueSelectionSize{ fheroes2::ValueSelectionDialogElement::getArea() };
    const fheroes2::Rect selectionBoxArea{ windowArea.x + 38, offsetY, valueSelectionSize.width, valueSelectionSize.height };

    fheroes2::ValueSelectionDialogElement valueSelectionElement( min, max, selectedValue, step, selectionBoxArea.getPosition() );
    valueSelectionElement.ignoreMouseWheelEventRoiCheck();
    valueSelectionElement.draw( display );

    offsetY += valueSelectionSize.height + elementOffset;

    const fheroes2::Point bottomUiOffset{ windowArea.x + ( windowArea.width - bottomUiWidth ) / 2, offsetY };
    if ( bottomUiElement ) {
        bottomUiElement->draw( display, bottomUiOffset );
    }

    fheroes2::ButtonGroup btnGroups( box.GetArea(), Dialog::OK | Dialog::CANCEL );
    assert( btnGroups.getButtonsCount() == 2 );

    const auto & buttonOkay = btnGroups.button( 0 );
    const auto & buttonCancel = btnGroups.button( 1 );
    btnGroups.draw();

    const fheroes2::Point minMaxButtonOffset( selectionBoxArea.x + selectionBoxArea.width + 6, selectionBoxArea.y );
    const bool isEvilInterface = Settings::Get().isEvilInterfaceEnabled();
    fheroes2::Button buttonMax( minMaxButtonOffset.x, minMaxButtonOffset.y, isEvilInterface ? ICN::UNIFORM_EVIL_MAX_BUTTON : ICN::UNIFORM_GOOD_MAX_BUTTON, 0, 1 );
    fheroes2::Button buttonMin( minMaxButtonOffset.x, minMaxButtonOffset.y, isEvilInterface ? ICN::UNIFORM_EVIL_MIN_BUTTON : ICN::UNIFORM_GOOD_MIN_BUTTON, 0, 1 );

    const fheroes2::Rect interactionElementsRect( fheroes2::getBoundaryRect( fheroes2::getBoundaryRect( buttonMin.area(), buttonMax.area() ), selectionBoxArea ) );

    SwitchMaxMinButtons( buttonMin, buttonMax, selectedValue, min );

    display.render();

    const fheroes2::Rect topUiRect = topUiElement ? fheroes2::Rect{ topUiOffset, topUiElement->area() } : fheroes2::Rect{};
    const fheroes2::Rect bottomUiRect = bottomUiElement ? fheroes2::Rect{ bottomUiOffset, bottomUiElement->area() } : fheroes2::Rect{};

    int result = Dialog::ZERO;
    std::string typedValueBuf;
    LocalEvent & le = LocalEvent::Get();

    while ( result == Dialog::ZERO && le.HandleEvents() ) {
        bool needRedraw = false;

        if ( buttonMax.isVisible() ) {
            buttonMax.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonMax.area() ) );
        }

        if ( buttonMin.isVisible() ) {
            buttonMin.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonMin.area() ) );
        }

        if ( topUiElement && topUiElement->update( display, bottomUiOffset ) ) {
            needRedraw = true;
        }

        if ( bottomUiElement && bottomUiElement->update( display, bottomUiOffset ) ) {
            needRedraw = true;
        }

        if ( const auto value = fheroes2::processIntegerValueTyping( min, max, typedValueBuf ); value ) {
            valueSelectionElement.setValue( *value );

            needRedraw = true;
        }
        else if ( buttonMax.isVisible() && le.MouseClickLeft( buttonMax.area() ) ) {
            valueSelectionElement.setValue( max );
            typedValueBuf.clear();

            needRedraw = true;
        }
        else if ( buttonMax.isVisible() && le.isMouseRightButtonPressedInArea( buttonMax.area() ) ) {
            fheroes2::showStandardTextMessage( _( "MAX" ), _( "Click to select the maximum amount." ), Dialog::ZERO );
        }
        else if ( buttonMin.isVisible() && le.MouseClickLeft( buttonMin.area() ) ) {
            valueSelectionElement.setValue( min );
            typedValueBuf.clear();

            needRedraw = true;
        }
        else if ( buttonMin.isVisible() && le.isMouseRightButtonPressedInArea( buttonMin.area() ) ) {
            fheroes2::showStandardTextMessage( _( "MIN" ), _( "Click to select the minimum amount." ), Dialog::ZERO );
        }
        else if ( valueSelectionElement.processEvents() ) {
            typedValueBuf.clear();

            needRedraw = true;
        }
        else if ( topUiElement && ( le.isMouseLeftButtonReleasedInArea( topUiRect ) || le.isMouseRightButtonPressedInArea( topUiRect ) ) ) {
            topUiElement->processEvents( topUiOffset );
            display.render();
        }
        else if ( bottomUiElement && ( le.isMouseLeftButtonReleasedInArea( bottomUiRect ) || le.isMouseRightButtonPressedInArea( bottomUiRect ) ) ) {
            bottomUiElement->processEvents( bottomUiOffset );
        }
        else if ( le.isMouseRightButtonPressedInArea( buttonOkay.area() ) ) {
            fheroes2::showStandardTextMessage( _( "Okay" ), _( "Click to apply the entered number." ), Dialog::ZERO );
        }
        else if ( le.isMouseRightButtonPressedInArea( buttonCancel.area() ) ) {
            fheroes2::showStandardTextMessage( _( "Cancel" ), _( "Exit this menu without doing anything." ), Dialog::ZERO );
        }
        else {
            result = btnGroups.processEvents();
        }

        if ( needRedraw ) {
            const bool redrawMinMax = SwitchMaxMinButtons( buttonMin, buttonMax, valueSelectionElement.getValue(), min );

            valueSelectionElement.draw( display );

            display.render( redrawMinMax ? interactionElementsRect : selectionBoxArea );
        }
    }

    selectedValue = ( result == Dialog::OK ) ? valueSelectionElement.getValue() : 0;

    return result == Dialog::OK;
}

bool Dialog::inputString( const fheroes2::TextBase & title, const fheroes2::TextBase & body, std::string & result, const size_t charLimit, const bool isMultiLine,
                          const std::optional<fheroes2::SupportedLanguage> & textLanguage )
{
    fheroes2::Display & display = fheroes2::Display::instance();

    // setup cursor
    const CursorRestorer cursorRestorer( true, Cursor::POINTER );

#if defined( TARGET_NINTENDO_3DS )
    fheroes2::ImageRestorer screenRestorer( display, 0, 0, display.width(), display.height() );
    const fheroes2::Scope3DSNativeDialog nativeScope( true );
    fheroes2::set3DSDialogDimBackground( false );
    fheroes2::set3DSDialogCancelable( true );
    fheroes2::set3DSDialogCustomNav( true );
    fheroes2::set3DSDialogFocus( nullptr );

    const uint8_t colorCardBg = fheroes2::GetColorId( 0x24, 0x14, 0x0A );
    const uint8_t colorGold = fheroes2::GetColorId( 0xE8, 0xC4, 0x58 );
    const uint8_t colorBronze = fheroes2::GetColorId( 0x8C, 0x62, 0x28 );

    if ( charLimit > 0 && result.size() > charLimit ) {
        result.resize( charLimit );
    }

    const std::string headerText = title.empty() ? std::string( _( "Text Input" ) ) : title.text();
    const std::string bodyStr = body.text();

    const std::array<fheroes2::Rect, 3> btnRects{ {
        { 24, 240 + 54, 272, 34 },
        { 24, 240 + 104, 272, 34 },
        { 24, 240 + 154, 272, 34 },
    } };
    const std::array<std::string, 3> btnLabels{ _( "Edit Text" ), _( "Okay" ), _( "Cancel" ) };

    struct BtnSprites
    {
        fheroes2::Sprite def;
        fheroes2::Sprite foc;
        fheroes2::Sprite prs;
        fheroes2::Sprite dis;
    };
    std::array<BtnSprites, 3> btnSprites;
    for ( size_t i = 0; i < 3; ++i ) {
        fheroes2::make3DSButtonSprites( btnLabels[i], btnRects[i].width, btnRects[i].height, btnSprites[i].def, btnSprites[i].foc, btnSprites[i].prs, btnSprites[i].dis );
    }

    const auto isEnabled = [&]( const size_t i ) -> bool { return ( i == 1 ) ? !result.empty() : true; };

    int focusIdx = result.empty() ? 0 : 1;
    int pressedIdx = -1;

    const auto drawAll = [&]() {
        // Top screen
        fheroes2::draw3DSPanel( { 0, 0, 400, 240 }, headerText );
        int32_t previewY = 50;
        if ( !bodyStr.empty() ) {
            const fheroes2::Text bTxt( bodyStr, fheroes2::FontType::normalWhite(), textLanguage );
            bTxt.draw( 20, 44, 360, display );
            previewY = std::clamp<int32_t>( 44 + bTxt.height( 360 ) + 14, 70, 130 );
        }

        const fheroes2::Rect previewBox{ 20, previewY, 360, isMultiLine ? std::max<int32_t>( 64, 224 - previewY ) : 58 };
        fheroes2::Fill( display, previewBox.x, previewBox.y, previewBox.width, previewBox.height, colorCardBg );
        fheroes2::DrawRect( display, previewBox, colorGold );

        if ( result.empty() ) {
            const fheroes2::Text placeholder( _( "(Tap Edit Text to enter text)" ), fheroes2::FontType::smallWhite() );
            placeholder.draw( previewBox.x + ( previewBox.width - placeholder.width() ) / 2, previewBox.y + ( previewBox.height - placeholder.height() ) / 2, display );
        }
        else if ( isMultiLine ) {
            const fheroes2::Text previewTxt( result, fheroes2::FontType::normalYellow(), textLanguage );
            previewTxt.drawInRoi( previewBox.x + 10, previewBox.y + 8, previewBox.width - 20, display,
                                  { previewBox.x + 6, previewBox.y + 6, previewBox.width - 12, previewBox.height - 12 } );
        }
        else {
            fheroes2::Text previewTxt( result, fheroes2::FontType::normalYellow(), textLanguage );
            previewTxt.fitToOneRow( previewBox.width - 20 );
            previewTxt.draw( previewBox.x + ( previewBox.width - previewTxt.width() ) / 2, previewBox.y + ( previewBox.height - previewTxt.height() ) / 2, display );
        }

        if ( charLimit > 0 ) {
            const std::string countStr = std::to_string( result.size() ) + " / " + std::to_string( charLimit );
            const fheroes2::Text countTxt( countStr, fheroes2::FontType::smallWhite() );
            countTxt.draw( previewBox.x + previewBox.width - countTxt.width(), std::min<int32_t>( 224, previewBox.y + previewBox.height + 6 ), display );
        }

        // Bottom screen
        fheroes2::draw3DSPanel( { 0, 240, 320, 240 }, _( "Text Input" ) );
        for ( size_t i = 0; i < 3; ++i ) {
            const bool en = isEnabled( i );
            const fheroes2::Sprite & spr = !en ? btnSprites[i].dis : ( pressedIdx == static_cast<int>( i ) ? btnSprites[i].prs : ( focusIdx == static_cast<int>( i ) ? btnSprites[i].foc : btnSprites[i].def ) );
            fheroes2::Copy( spr, 0, 0, display, btnRects[i].x, btnRects[i].y, btnRects[i].width, btnRects[i].height );
        }
        const fheroes2::Text hint( _( "X: Edit   A: Select   B: Cancel" ), fheroes2::FontType::smallYellow() );
        hint.draw( ( 320 - hint.width() ) / 2, 240 + 206, display );
        (void)colorBronze;
    };

    const auto moveFocus = [&]( const int dir ) {
        for ( int step = 1; step <= 3; ++step ) {
            const int candidate = ( focusIdx + dir * step + 3 ) % 3;
            if ( isEnabled( static_cast<size_t>( candidate ) ) ) {
                focusIdx = candidate;
                break;
            }
        }
    };

    drawAll();
    display.render();

    bool accepted = false;
    LocalEvent & le = LocalEvent::Get();
    le.reset();

    while ( le.HandleEvents() ) {
        const uint32_t down = hidKeysDown();
        const uint32_t held = hidKeysHeld();
        bool dirty = false;
        int activate = -1;

        if ( down & KEY_B ) {
            break;
        }
        if ( down & KEY_DUP ) {
            moveFocus( -1 );
            dirty = true;
        }
        else if ( down & KEY_DDOWN ) {
            moveFocus( 1 );
            dirty = true;
        }
        else if ( down & KEY_X ) {
            focusIdx = 0;
            activate = 0;
        }
        else if ( down & ( KEY_A | KEY_START ) ) {
            if ( isEnabled( static_cast<size_t>( focusIdx ) ) ) {
                activate = focusIdx;
            }
        }

        if ( down & KEY_TOUCH ) {
            touchPosition tp{};
            hidTouchRead( &tp );
            const fheroes2::Point pt( tp.px, tp.py + 240 );
            for ( size_t i = 0; i < 3; ++i ) {
                if ( isEnabled( i ) && ( btnRects[i] & pt ) ) {
                    focusIdx = static_cast<int>( i );
                    pressedIdx = static_cast<int>( i );
                    dirty = true;
                    break;
                }
            }
        }
        else if ( !( held & KEY_TOUCH ) && pressedIdx >= 0 ) {
            activate = pressedIdx;
            pressedIdx = -1;
            dirty = true;
        }

        if ( activate == 0 ) {
            if ( textLanguage.has_value() ) {
                const fheroes2::LanguageSwitcher switcher( *textLanguage );
                fheroes2::openVirtualKeyboard( result, charLimit );
            }
            else {
                fheroes2::openVirtualKeyboard( result, charLimit );
            }
            if ( charLimit > 0 && result.size() > charLimit ) {
                result.resize( charLimit );
            }
            focusIdx = result.empty() ? 0 : 1;
            le.reset();
            dirty = true;
        }
        else if ( activate == 1 && !result.empty() ) {
            accepted = true;
            break;
        }
        else if ( activate == 2 ) {
            break;
        }

        if ( dirty ) {
            drawAll();
            display.render();
        }
    }

    if ( !accepted ) {
        result.clear();
    }
    screenRestorer.restore();
    display.render();
    return accepted;
#else

    result.reserve( ( charLimit == 0 ) ? 48 : charLimit );
    size_t charInsertPos = result.size();

    const bool hasTitle = !title.empty();

    const bool isEvilInterface = Settings::Get().isEvilInterfaceEnabled();

    const int32_t titleHeight = hasTitle ? title.height( fheroes2::boxAreaWidthPx ) + 10 : 0;
    const int32_t keyBoardButtonExtraHeight = 20;

    const fheroes2::Sprite & inputArea = Assets::getImage( ( isEvilInterface ? ICN::BUYBUILD : ICN::BUYBUILE ), 3 );

    const int32_t inputAreaWidth = isMultiLine ? 226 : inputArea.width();
    const int32_t inputAreaHeight = isMultiLine ? 265 : inputArea.height();

    const int32_t textboxHeight = body.height( fheroes2::boxAreaWidthPx );

    const int32_t frameBoxHeight = 10 + titleHeight + textboxHeight + 10 + inputAreaHeight + keyBoardButtonExtraHeight;
    const FrameBox box( frameBoxHeight, true );
    const fheroes2::Rect & frameBoxArea = box.GetArea();

    // Title text.
    if ( hasTitle ) {
        title.draw( frameBoxArea.x, frameBoxArea.y + 12, fheroes2::boxAreaWidthPx, display );
    }

    // Header text.
    body.draw( frameBoxArea.x, frameBoxArea.y + 12 + titleHeight, fheroes2::boxAreaWidthPx, display );

    fheroes2::Point dst_pt{ frameBoxArea.x + ( frameBoxArea.width - inputAreaWidth ) / 2, frameBoxArea.y + 10 + titleHeight + textboxHeight + 10 };

    fheroes2::Rect inputAreaOffset;
    if ( isMultiLine ) {
        inputAreaOffset = { 5, 5, -10, -10 };
        fheroes2::StandardWindow::applyTextBackgroundShading( display, { dst_pt.x, dst_pt.y, inputAreaWidth, inputAreaHeight } );
    }
    else {
        inputAreaOffset = { 13, 1, -26, -3 };
        fheroes2::Blit( inputArea, display, dst_pt.x, dst_pt.y );
    }

    const fheroes2::Rect textInputArea( dst_pt.x + inputAreaOffset.x, dst_pt.y + inputAreaOffset.y, inputAreaWidth + inputAreaOffset.width,
                                        inputAreaHeight + inputAreaOffset.height );

    // We add extra 4 pixels to the click area width to help setting the cursor at the end of the line if it is fully filled with text characters.
    const fheroes2::Rect textEditClickArea{ textInputArea.x, textInputArea.y, textInputArea.width + 4, textInputArea.height };

    fheroes2::TextInputField textInput( textInputArea, isMultiLine, true, display, textLanguage );
    textInput.draw( result, static_cast<int32_t>( charInsertPos ) );

    const int okayButtonICNID = isEvilInterface ? ICN::UNIFORM_EVIL_OKAY_BUTTON : ICN::UNIFORM_GOOD_OKAY_BUTTON;

    dst_pt.x = frameBoxArea.x;
    dst_pt.y = frameBoxArea.y + frameBoxArea.height - Assets::getImage( okayButtonICNID, 0 ).height();
    fheroes2::Button buttonOk( dst_pt.x, dst_pt.y, okayButtonICNID, 0, 1 );

    const int cancelButtonIcnID = isEvilInterface ? ICN::UNIFORM_EVIL_CANCEL_BUTTON : ICN::UNIFORM_GOOD_CANCEL_BUTTON;
    const fheroes2::Sprite & cancelButtonIcn = Assets::getImage( cancelButtonIcnID, 0 );

    dst_pt.x = frameBoxArea.x + frameBoxArea.width - cancelButtonIcn.width();
    dst_pt.y = frameBoxArea.y + frameBoxArea.height - cancelButtonIcn.height();
    fheroes2::Button buttonCancel( dst_pt.x, dst_pt.y, cancelButtonIcnID, 0, 1 );

    const int buttonVirtualKBIcnID = isEvilInterface ? ICN::BUTTON_VIRTUAL_KEYBOARD_EVIL : ICN::BUTTON_VIRTUAL_KEYBOARD_GOOD;
    const fheroes2::Sprite & buttonVirtualKBIcn = Assets::getImage( buttonVirtualKBIcnID, 0 );

    dst_pt.x = frameBoxArea.x + ( frameBoxArea.width - buttonVirtualKBIcn.width() ) / 2;
    dst_pt.y -= 30;
    // This dialog uses the "uniform" background so the pressed button sprite ID is 2.
    fheroes2::Button buttonVirtualKB( dst_pt.x, dst_pt.y, buttonVirtualKBIcnID, 0, 2 );

    if ( result.empty() ) {
        buttonOk.disable();
    }
    else {
        buttonOk.enable();
    }

    buttonOk.draw();
    buttonCancel.draw();
    buttonVirtualKB.draw();

    display.render();

    LocalEvent & le = LocalEvent::Get();

    Game::AnimateResetDelay( Game::DelayType::CURSOR_BLINK_DELAY );

    const bool isInGameKeyboardRequired = System::isVirtualKeyboardSupported();

    while ( le.HandleEvents() ) {
        bool redraw = false;

        if ( buttonOk.isEnabled() ) {
            buttonOk.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonOk.area() ) );
        }

        buttonCancel.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonCancel.area() ) );
        buttonVirtualKB.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonVirtualKB.area() ) );

        // In this dialog we input text so we need to use hotkeys that cannot be use in text typing.
        if ( ( !isMultiLine && le.isKeyPressed( fheroes2::Key::KEY_ENTER ) ) || ( buttonOk.isEnabled() && le.MouseClickLeft( buttonOk.area() ) ) ) {
            return !result.empty();
        }

        if ( le.isKeyPressed( fheroes2::Key::KEY_ESCAPE ) || le.MouseClickLeft( buttonCancel.area() ) ) {
            result.clear();
            return false;
        }

        if ( le.MouseClickLeft( buttonVirtualKB.area() ) || ( isInGameKeyboardRequired && le.MouseClickLeft( textEditClickArea ) ) ) {
            if ( textLanguage.has_value() ) {
                // `textLanguage` certainly contains a value so we can simply access it without calling the `.value()` method.
                const fheroes2::LanguageSwitcher switcher( *textLanguage );
                fheroes2::openVirtualKeyboard( result, charLimit );
            }
            else {
                fheroes2::openVirtualKeyboard( result, charLimit );
            }

            if ( charLimit > 0 && result.size() > charLimit ) {
                result.resize( charLimit );
            }
            charInsertPos = result.size();
            redraw = true;
        }
        else if ( le.isAnyKeyPressed()
                  && ( charLimit == 0 || charLimit > result.size() || le.getPressedKeyValue() == fheroes2::Key::KEY_BACKSPACE
                       || le.getPressedKeyValue() == fheroes2::Key::KEY_UP || le.getPressedKeyValue() == fheroes2::Key::KEY_DOWN
                       || le.getPressedKeyValue() == fheroes2::Key::KEY_DELETE || le.getPressedKeyValue() == fheroes2::Key::KEY_LEFT
                       || le.getPressedKeyValue() == fheroes2::Key::KEY_RIGHT ) ) {
            // Handle new line input for multi-line texts only.
            if ( isMultiLine && le.getPressedKeyValue() == fheroes2::Key::KEY_ENTER ) {
                // We should verify the height of the text before allowing to enter one more line.
                std::string tmp = result;
                tmp.insert( charInsertPos, 1, '\n' );
                if ( textInput.height( tmp ) <= textInputArea.height ) {
                    result = std::move( tmp );
                    ++charInsertPos;
                }
            }
            else if ( isMultiLine && ( le.getPressedKeyValue() == fheroes2::Key::KEY_UP || le.getPressedKeyValue() == fheroes2::Key::KEY_DOWN ) ) {
                const size_t newPos = textInput.getCursorPositionInAdjacentLine( charInsertPos, le.getPressedKeyValue() == fheroes2::Key::KEY_UP );
                if ( newPos == charInsertPos ) {
                    continue;
                }
                charInsertPos = newPos;
            }
            else if ( ( le.getPressedKeyValue() == fheroes2::Key::KEY_DELETE ) || ( le.getPressedKeyValue() == fheroes2::Key::KEY_BACKSPACE ) ) {
                // Character deletion shouldn't check any length as we are reducing the existing text.
                // This is useful when the text is actually bigger that the text window and it is not possible to enter anything
                // but we have to allow to delete characters.
                charInsertPos = InsertKeySym( result, charInsertPos, le.getPressedKeyValue(), LocalEvent::getCurrentKeyModifiers() );
            }
            else {
                // We should verify the height of the text before allowing to enter one more line.
                std::string tmp = result;
                const size_t tempCharInsertPos = InsertKeySym( tmp, charInsertPos, le.getPressedKeyValue(), LocalEvent::getCurrentKeyModifiers() );

                if ( !isMultiLine || ( textInput.height( tmp ) <= textInputArea.height ) ) {
                    result = std::move( tmp );
                    charInsertPos = tempCharInsertPos;
                }
            }
            redraw = true;
        }
        else if ( le.MouseClickLeft( textEditClickArea ) ) {
            size_t newPos;
            if ( textLanguage.has_value() ) {
                // `textLanguage` certainly contains a value so we can simply access it without calling the `.value()` method.
                const fheroes2::LanguageSwitcher switcher( *textLanguage );
                newPos = textInput.getCursorInTextPosition( le.getMouseLeftButtonPressedPos() );
            }
            else {
                newPos = textInput.getCursorInTextPosition( le.getMouseLeftButtonPressedPos() );
            }

            if ( newPos != charInsertPos ) {
                charInsertPos = newPos;
                redraw = true;
            }
        }
        else if ( le.isMouseRightButtonPressedInArea( buttonCancel.area() ) ) {
            fheroes2::showStandardTextMessage( _( "Cancel" ), _( "Exit this menu without doing anything." ), Dialog::ZERO );
        }
        else if ( le.isMouseRightButtonPressedInArea( buttonOk.area() ) ) {
            fheroes2::showStandardTextMessage( _( "Okay" ), _( "Click to apply the entered text." ), Dialog::ZERO );
        }
        else if ( le.isMouseRightButtonPressedInArea( buttonVirtualKB.area() ) ) {
            fheroes2::showStandardTextMessage( _( "Open Virtual Keyboard" ), _( "Click to open the Virtual Keyboard dialog." ), Dialog::ZERO );
        }

        if ( redraw ) {
            bool redrawOkButton = false;
            if ( result.empty() && buttonOk.isEnabled() ) {
                buttonOk.disable();
                redrawOkButton = true;
            }
            else if ( !result.empty() && !buttonOk.isEnabled() ) {
                buttonOk.enable();
                redrawOkButton = true;
            }

            if ( redrawOkButton ) {
                buttonOk.draw();
                display.updateNextRenderRoi( buttonOk.area() );
            }

            textInput.draw( result, static_cast<int32_t>( charInsertPos ) );

            display.render( textInput.getOverallArea() );
        }
        else if ( textInput.eventProcessing() ) {
            // Text input blinking cursor render is done when the render of the filename (with cursor) is not planned.
            display.render( textInput.getCursorArea() );
        }
    }

    return !result.empty();
#endif
}

int Dialog::ArmySplitTroop( const int32_t freeSlots, const int32_t redistributeMax, int32_t & redistributeCount, bool & useFastSplit, const std::string & troopName )
{
    assert( redistributeCount >= 0 );
    assert( freeSlots > 0 );

    fheroes2::Display & display = fheroes2::Display::instance();

    // setup cursor
    const CursorRestorer cursorRestorer( true, Cursor::POINTER );

    const int32_t redistributeMin = std::min<int32_t>( 1, redistributeMax );

#if defined( TARGET_NINTENDO_3DS )
    {
        fheroes2::ImageRestorer screenRestorer( display, 0, 0, display.width(), display.height() );
        const fheroes2::Scope3DSNativeDialog nativeScope( true );
        fheroes2::set3DSDialogDimBackground( false );
        fheroes2::set3DSDialogCancelable( true );
        fheroes2::set3DSDialogCustomNav( true );

        const uint8_t colorCardBg = fheroes2::GetColorId( 0x24, 0x14, 0x0A );
        const uint8_t colorGold = fheroes2::GetColorId( 0xE8, 0xC4, 0x58 );
        const uint8_t colorBronze = fheroes2::GetColorId( 0x8C, 0x62, 0x28 );

        int32_t val = std::clamp<int32_t>( redistributeCount, redistributeMin, redistributeMax );
        int32_t fastSplitStacks = useFastSplit && freeSlots > 1 ? 2 : 0;

        fheroes2::ButtonSprite btnM10 = fheroes2::make3DSButton( "-10", { 16, 240 + 44, 64, 28 } );
        fheroes2::ButtonSprite btnM1 = fheroes2::make3DSButton( "-1", { 88, 240 + 44, 64, 28 } );
        fheroes2::ButtonSprite btnP1 = fheroes2::make3DSButton( "+1", { 168, 240 + 44, 64, 28 } );
        fheroes2::ButtonSprite btnP10 = fheroes2::make3DSButton( "+10", { 240, 240 + 44, 64, 28 } );
        fheroes2::ButtonSprite btnMin = fheroes2::make3DSButton( _( "Min" ), { 16, 240 + 82, 90, 28 } );
        fheroes2::ButtonSprite btnHalf = fheroes2::make3DSButton( _( "Half" ), { 115, 240 + 82, 90, 28 } );
        fheroes2::ButtonSprite btnMax = fheroes2::make3DSButton( _( "Max" ), { 214, 240 + 82, 90, 28 } );
        fheroes2::ButtonSprite btnOk = fheroes2::make3DSButton( _( "Okay" ), { 24, 240 + 192, 128, 30 } );
        fheroes2::ButtonSprite btnCancel = fheroes2::make3DSButton( _( "Cancel" ), { 168, 240 + 192, 128, 30 } );
        fheroes2::set3DSDialogFocus( nullptr );

        std::vector<fheroes2::ButtonSprite> fastButtons;
        if ( freeSlots > 1 ) {
            const int32_t count = freeSlots - 1;
            const int32_t bw = 54;
            const int32_t gap = 8;
            const int32_t totalW = count * bw + ( count - 1 ) * gap;
            const int32_t sx = ( 320 - totalW ) / 2;
            for ( int32_t i = 0; i < count; ++i ) {
                fastButtons.push_back( fheroes2::make3DSButton( std::to_string( i + 2 ), { sx + i * ( bw + gap ), 240 + 144, bw, 28 } ) );
            }
        }

        const auto drawTop = [&]() {
            fheroes2::draw3DSPanel( { 0, 0, 400, 240 }, troopName );
            const fheroes2::Text prompt( _( "How many creatures do you wish to move?" ), fheroes2::FontType::normalWhite() );
            prompt.draw( 24, 48, 352, display );

            const fheroes2::Rect boxMove{ 28, 92, 162, 72 };
            const fheroes2::Rect boxMax{ 210, 92, 162, 72 };
            fheroes2::Fill( display, boxMove.x, boxMove.y, boxMove.width, boxMove.height, colorCardBg );
            fheroes2::DrawRect( display, boxMove, colorGold );
            fheroes2::Fill( display, boxMax.x, boxMax.y, boxMax.width, boxMax.height, colorCardBg );
            fheroes2::DrawRect( display, boxMax, colorBronze );

            const fheroes2::Text l1( fastSplitStacks > 0 ? _( "Even Split" ) : _( "Move" ), fheroes2::FontType::smallYellow() );
            l1.draw( boxMove.x + ( boxMove.width - l1.width() ) / 2, boxMove.y + 12, display );
            const fheroes2::Text v1( fastSplitStacks > 0 ? ( std::to_string( fastSplitStacks ) + " stacks" ) : std::to_string( val ), fheroes2::FontType::normalWhite() );
            v1.draw( boxMove.x + ( boxMove.width - v1.width() ) / 2, boxMove.y + 38, display );

            const fheroes2::Text l2( _( "Max Available" ), fheroes2::FontType::smallYellow() );
            l2.draw( boxMax.x + ( boxMax.width - l2.width() ) / 2, boxMax.y + 12, display );
            const fheroes2::Text v2( std::to_string( redistributeMax ), fheroes2::FontType::normalWhite() );
            v2.draw( boxMax.x + ( boxMax.width - v2.width() ) / 2, boxMax.y + 38, display );

            const fheroes2::Rect bar{ 40, 184, 320, 14 };
            fheroes2::Fill( display, bar.x, bar.y, bar.width, bar.height, fheroes2::GetColorId( 14, 9, 6 ) );
            const int32_t span = std::max<int32_t>( 1, redistributeMax );
            const int32_t fillW = static_cast<int32_t>( static_cast<int64_t>( bar.width - 2 ) * val / span );
            if ( fillW > 0 ) {
                fheroes2::Fill( display, bar.x + 1, bar.y + 1, fillW, bar.height - 2, colorGold );
            }
            fheroes2::DrawRect( display, bar, colorBronze );
        };

        const auto drawBottom = [&]() {
            fheroes2::draw3DSPanel( { 0, 240, 320, 240 }, _( "Split Army" ) );
            btnM10.draw();
            btnM1.draw();
            btnP1.draw();
            btnP10.draw();
            btnMin.draw();
            btnHalf.draw();
            btnMax.draw();

            if ( !fastButtons.empty() ) {
                const fheroes2::Text fsTxt( _( "Fast split evenly into:" ), fheroes2::FontType::smallYellow() );
                fsTxt.draw( ( 320 - fsTxt.width() ) / 2, 240 + 124, display );
                for ( size_t i = 0; i < fastButtons.size(); ++i ) {
                    if ( fastSplitStacks == static_cast<int32_t>( i + 2 ) ) {
                        fastButtons[i].press();
                    }
                    else {
                        fastButtons[i].release();
                    }
                    fastButtons[i].draw();
                }
            }
            btnOk.draw();
            btnCancel.draw();
        };

        drawTop();
        drawBottom();
        display.render();

        bool ok = false;
        int pressedBtn = -1;
        LocalEvent & le = LocalEvent::Get();
        le.reset();

        while ( le.HandleEvents() ) {
            const uint32_t down = hidKeysDown();
            const uint32_t held = hidKeysHeld();
            bool dirty = false;
            bool exitNow = false;

            if ( down & ( KEY_A | KEY_START ) ) {
                ok = true;
                break;
            }
            if ( down & ( KEY_B | KEY_SELECT ) ) {
                ok = false;
                break;
            }
            if ( down & KEY_DLEFT ) {
                val = std::clamp<int32_t>( val - 1, redistributeMin, redistributeMax );
                fastSplitStacks = 0;
                dirty = true;
            }
            else if ( down & KEY_DRIGHT ) {
                val = std::clamp<int32_t>( val + 1, redistributeMin, redistributeMax );
                fastSplitStacks = 0;
                dirty = true;
            }
            else if ( down & KEY_DDOWN ) {
                val = std::clamp<int32_t>( val - 10, redistributeMin, redistributeMax );
                fastSplitStacks = 0;
                dirty = true;
            }
            else if ( down & KEY_DUP ) {
                val = std::clamp<int32_t>( val + 10, redistributeMin, redistributeMax );
                fastSplitStacks = 0;
                dirty = true;
            }
            else if ( down & KEY_L ) {
                val = redistributeMin;
                fastSplitStacks = 0;
                dirty = true;
            }
            else if ( down & KEY_R ) {
                val = redistributeMax;
                fastSplitStacks = 0;
                dirty = true;
            }

            if ( down & KEY_TOUCH ) {
                touchPosition tp{};
                hidTouchRead( &tp );
                const fheroes2::Point pt( tp.px, tp.py + 240 );
                if ( btnM10.area() & pt ) {
                    pressedBtn = 0;
                }
                else if ( btnM1.area() & pt ) {
                    pressedBtn = 1;
                }
                else if ( btnP1.area() & pt ) {
                    pressedBtn = 2;
                }
                else if ( btnP10.area() & pt ) {
                    pressedBtn = 3;
                }
                else if ( btnMin.area() & pt ) {
                    pressedBtn = 4;
                }
                else if ( btnHalf.area() & pt ) {
                    pressedBtn = 5;
                }
                else if ( btnMax.area() & pt ) {
                    pressedBtn = 6;
                }
                else if ( btnOk.area() & pt ) {
                    pressedBtn = 7;
                }
                else if ( btnCancel.area() & pt ) {
                    pressedBtn = 8;
                }
                else {
                    for ( size_t i = 0; i < fastButtons.size(); ++i ) {
                        if ( fastButtons[i].area() & pt ) {
                            fastSplitStacks = static_cast<int32_t>( i + 2 );
                            dirty = true;
                            break;
                        }
                    }
                }
            }
            else if ( !( held & KEY_TOUCH ) && pressedBtn >= 0 ) {
                const int action = pressedBtn;
                pressedBtn = -1;
                switch ( action ) {
                case 0:
                    val = std::clamp<int32_t>( val - 10, redistributeMin, redistributeMax );
                    fastSplitStacks = 0;
                    dirty = true;
                    break;
                case 1:
                    val = std::clamp<int32_t>( val - 1, redistributeMin, redistributeMax );
                    fastSplitStacks = 0;
                    dirty = true;
                    break;
                case 2:
                    val = std::clamp<int32_t>( val + 1, redistributeMin, redistributeMax );
                    fastSplitStacks = 0;
                    dirty = true;
                    break;
                case 3:
                    val = std::clamp<int32_t>( val + 10, redistributeMin, redistributeMax );
                    fastSplitStacks = 0;
                    dirty = true;
                    break;
                case 4:
                    val = redistributeMin;
                    fastSplitStacks = 0;
                    dirty = true;
                    break;
                case 5:
                    val = redistributeMin + ( redistributeMax - redistributeMin ) / 2;
                    fastSplitStacks = 0;
                    dirty = true;
                    break;
                case 6:
                    val = redistributeMax;
                    fastSplitStacks = 0;
                    dirty = true;
                    break;
                case 7:
                    ok = true;
                    exitNow = true;
                    break;
                case 8:
                    ok = false;
                    exitNow = true;
                    break;
                default:
                    break;
                }
            }

            if ( exitNow ) {
                break;
            }
            if ( dirty ) {
                drawTop();
                drawBottom();
                display.render();
            }
        }

        screenRestorer.restore();
        display.render();

        if ( !ok ) {
            return 0;
        }
        redistributeCount = val;
        if ( fastSplitStacks > 0 ) {
            useFastSplit = true;
            return fastSplitStacks;
        }
        useFastSplit = false;
        return 2;
    }
#endif
    const int spacer = 10;
    const fheroes2::Text header( troopName, fheroes2::FontType::normalYellow() );
    const int32_t headerHeight = header.height() + 6;

    const std::string msg( _( "How many creatures do you wish to move?" ) );
    fheroes2::Text titleText( msg, fheroes2::FontType::normalWhite() );
    titleText.setUniformVerticalAlignment( false );
    const int32_t titleHeight = headerHeight + titleText.rows( fheroes2::boxAreaWidthPx ) * titleText.height();

    fheroes2::Text slotSeparationText( _( "Select how many units to separate into:" ), fheroes2::FontType::normalWhite() );
    slotSeparationText.setUniformVerticalAlignment( false );
    const int32_t bodyHeight = slotSeparationText.rows( fheroes2::boxAreaWidthPx ) * slotSeparationText.height();

    const int defaultYPosition = 160;
    const int boxHeight = freeSlots > 1 ? 63 + spacer + titleHeight + bodyHeight : 45;
    const int boxYPosition = defaultYPosition + ( ( display.height() - fheroes2::Display::DEFAULT_HEIGHT ) / 2 ) - boxHeight;

    const ResizableFrameBox box( fheroes2::boxAreaWidthPx, boxHeight, boxYPosition, true );

    const fheroes2::Rect & pos = box.GetArea();
    const int center = pos.x + pos.width / 2;
    const int textTopOffset = 13;

    header.draw( pos.x, pos.y + 2, fheroes2::boxAreaWidthPx, display );
    titleText.draw( pos.x, pos.y + 2 + headerHeight, fheroes2::boxAreaWidthPx, display );

    const fheroes2::Size valueSelectionSize{ fheroes2::ValueSelectionDialogElement::getArea() };
    const fheroes2::Rect selectionBoxArea{ pos.x + 70, pos.y + textTopOffset + titleHeight, valueSelectionSize.width, valueSelectionSize.height };

    fheroes2::ValueSelectionDialogElement valueSelectionElement( redistributeMin, redistributeMax, redistributeCount, 1, selectionBoxArea.getPosition() );
    valueSelectionElement.ignoreMouseWheelEventRoiCheck();
    valueSelectionElement.draw( display );

    fheroes2::MovableSprite ssp;
    std::vector<fheroes2::Rect> vrts( freeSlots - 1 );

    if ( freeSlots > 1 ) {
        std::vector<fheroes2::Sprite> sprites( freeSlots - 1 );

        int spriteIconIdx = 21;
        const int deltaX = 10;
        const int deltaXStart = ( freeSlots - 2 ) * -5;

        for ( int32_t i = 0; i < freeSlots - 1; ++i ) {
            sprites[i] = Assets::getImage( ICN::REQUESTS, spriteIconIdx );
            ++spriteIconIdx;

            const int spriteWidth = sprites[i].width();
            const int offset = spriteWidth * ( 2 * i + 1 - freeSlots ) / 2;
            vrts[i] = { center + offset + deltaXStart + i * deltaX, pos.y + textTopOffset + titleHeight + bodyHeight + 45, spriteWidth, sprites[i].height() };
        }

        slotSeparationText.draw( pos.x, pos.y + textTopOffset + titleHeight + 37, fheroes2::boxAreaWidthPx, display );

        for ( int32_t i = 0; i < freeSlots - 1; ++i ) {
            fheroes2::Blit( sprites[i], display, vrts[i].x, vrts[i].y );
        }

        ssp.resize( sprites[0].width(), sprites[0].height() );
        ssp.reset();

        fheroes2::DrawBorder( ssp, 214 );

        if ( useFastSplit ) {
            ssp.setPosition( vrts[0].x, vrts[0].y );
            ssp.show();
        }
    }

    fheroes2::ButtonGroup btnGroups( box.GetArea(), Dialog::OK | Dialog::CANCEL );
    btnGroups.draw();

    const fheroes2::Point minMaxButtonOffset( pos.x + 165, pos.y + textTopOffset + titleHeight );
    const bool isEvilInterface = Settings::Get().isEvilInterfaceEnabled();
    fheroes2::Button buttonMax( minMaxButtonOffset.x, minMaxButtonOffset.y, isEvilInterface ? ICN::UNIFORM_EVIL_MAX_BUTTON : ICN::UNIFORM_GOOD_MAX_BUTTON, 0, 1 );
    fheroes2::Button buttonMin( minMaxButtonOffset.x, minMaxButtonOffset.y, isEvilInterface ? ICN::UNIFORM_EVIL_MIN_BUTTON : ICN::UNIFORM_GOOD_MIN_BUTTON, 0, 1 );

    SwitchMaxMinButtons( buttonMin, buttonMax, redistributeCount, redistributeMin );

    display.render();

    int btnResult = Dialog::ZERO;
    std::string typedValueBuf;
    LocalEvent & le = LocalEvent::Get();

    while ( btnResult == Dialog::ZERO && le.HandleEvents() ) {
        bool needRedraw = false;

        if ( buttonMax.isVisible() ) {
            buttonMax.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonMax.area() ) );
        }

        if ( buttonMin.isVisible() ) {
            buttonMin.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonMin.area() ) );
        }

        if ( const auto value = fheroes2::processIntegerValueTyping( redistributeMin, redistributeMax, typedValueBuf ); value ) {
            valueSelectionElement.setValue( *value );

            needRedraw = true;
        }
        else if ( buttonMax.isVisible() && le.MouseClickLeft( buttonMax.area() ) ) {
            valueSelectionElement.setValue( redistributeMax );
            typedValueBuf.clear();

            needRedraw = true;
        }
        else if ( buttonMin.isVisible() && le.MouseClickLeft( buttonMin.area() ) ) {
            valueSelectionElement.setValue( redistributeMin );
            typedValueBuf.clear();

            needRedraw = true;
        }
        else if ( valueSelectionElement.processEvents() ) {
            typedValueBuf.clear();

            needRedraw = true;
        }
        else {
            btnResult = btnGroups.processEvents();
        }

        if ( !ssp.empty() ) {
            for ( const auto & rt : vrts ) {
                if ( le.MouseClickLeft( rt ) ) {
                    ssp.setPosition( rt.x, rt.y );
                    ssp.show();

                    display.render( pos );
                }
            }
        }

        if ( needRedraw ) {
            SwitchMaxMinButtons( buttonMin, buttonMax, valueSelectionElement.getValue(), redistributeMin );

            if ( !ssp.empty() ) {
                ssp.hide();
            }

            valueSelectionElement.draw( display );

            if ( buttonMax.isVisible() ) {
                buttonMax.draw();
            }

            if ( buttonMin.isVisible() ) {
                buttonMin.draw();
            }

            display.render( pos );
        }
    }

    int result = 0;

    if ( btnResult == Dialog::OK ) {
        redistributeCount = valueSelectionElement.getValue();

        if ( !ssp.isHidden() ) {
            const fheroes2::Rect rt( ssp.x(), ssp.y(), ssp.width(), ssp.height() );

            for ( int32_t i = 0; i < freeSlots - 1; ++i ) {
                if ( rt == vrts[i] ) {
                    result = i + 2;

                    break;
                }
            }

            useFastSplit = true;
        }
        else {
            result = 2;
            useFastSplit = false;
        }
    }

    return result;
}
