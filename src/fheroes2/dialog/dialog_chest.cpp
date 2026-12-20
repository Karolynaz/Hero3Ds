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

#include <cstdint>
#include <string>

#include "cursor.h"
#include "dialog.h" // IWYU pragma: associated
#include "game_assets.h"
#include "game_hotkeys.h"
#include "heroes.h"
#include "icn.h"
#include "image.h"
#include "kingdom.h"
#include "localevent.h"
#include "math_base.h"
#include "resource.h"
#include "screen.h"
#include "settings.h"
#include "translations.h"
#include "ui_button.h"
#include "ui_text.h"
#include "world.h"
#if defined( TARGET_NINTENDO_3DS )
#define MapEvent CtrSvcMapEvent
#include <3ds.h>
#undef MapEvent
#include <algorithm>

#include "ui_3ds.h"
#endif

bool Dialog::SelectGoldOrExp( const std::string & header, const std::string & message, uint32_t gold, uint32_t expr, const Heroes & hero )
{
    fheroes2::Display & display = fheroes2::Display::instance();

    // setup cursor
    const CursorRestorer cursorRestorer( true, Cursor::POINTER );

#if defined( TARGET_NINTENDO_3DS )
    {
        fheroes2::ImageRestorer screenRestorer( display, 0, 0, display.width(), display.height() );
        const fheroes2::Scope3DSNativeDialog nativeScope( true );
        fheroes2::set3DSDialogDimBackground( false );
        fheroes2::set3DSDialogCancelable( false );
        fheroes2::set3DSDialogCustomNav( true );

        const uint8_t colorCardBg = fheroes2::GetColorId( 0x24, 0x14, 0x0A );
        const uint8_t colorGold = fheroes2::GetColorId( 0xE8, 0xC4, 0x58 );
        const uint8_t colorBronze = fheroes2::GetColorId( 0x8C, 0x62, 0x28 );

        const fheroes2::Sprite & spriteGold = Assets::getImage( ICN::RESOURCE, 6 );
        const fheroes2::Sprite & spriteExpr = Assets::getImage( ICN::EXPMRL, 4 );
        const int32_t totalGold = world.GetKingdom( hero.GetColor() ).GetFunds().Get( Resource::GOLD );
        const uint32_t needExp = Heroes::GetExperienceFromLevel( hero.GetLevel() ) - hero.GetExperience();

        int sel = 0; // 0 = Gold, 1 = Experience
        fheroes2::ButtonSprite btnGold = fheroes2::make3DSButton( std::string( _( "Gold" ) ) + " (" + std::to_string( gold ) + ")", { 32, 240 + 68, 256, 44 } );
        fheroes2::ButtonSprite btnExp
            = fheroes2::make3DSButton( std::string( _( "Experience" ) ) + " (" + std::to_string( expr ) + ")", { 32, 240 + 132, 256, 44 } );

        const auto drawTop = [&]() {
            fheroes2::draw3DSPanel( { 0, 0, 400, 240 }, header );
            if ( !message.empty() ) {
                const fheroes2::Text msgTxt( message, fheroes2::FontType::normalWhite() );
                msgTxt.draw( 22, 42, 356, display );
            }

            const fheroes2::Rect cardG{ 22, 134, 170, 86 };
            const fheroes2::Rect cardE{ 208, 134, 170, 86 };
            fheroes2::Fill( display, cardG.x, cardG.y, cardG.width, cardG.height, colorCardBg );
            fheroes2::DrawRect( display, cardG, sel == 0 ? colorGold : colorBronze );
            fheroes2::Fill( display, cardE.x, cardE.y, cardE.width, cardE.height, colorCardBg );
            fheroes2::DrawRect( display, cardE, sel == 1 ? colorGold : colorBronze );

            fheroes2::drawFittedSprite3DS( spriteGold, display, { cardG.x + 52, cardG.y + 8, 66, 36 } );
            const fheroes2::Text gVal( std::to_string( gold ), fheroes2::FontType::normalYellow() );
            gVal.draw( cardG.x + ( cardG.width - gVal.width() ) / 2, cardG.y + 48, display );
            const fheroes2::Text gSub( std::string( _( "Total: " ) ) + std::to_string( totalGold ), fheroes2::FontType::smallWhite() );
            gSub.draw( cardG.x + ( cardG.width - gSub.width() ) / 2, cardG.y + 66, display );

            fheroes2::drawFittedSprite3DS( spriteExpr, display, { cardE.x + 52, cardE.y + 8, 66, 36 } );
            const fheroes2::Text eVal( std::to_string( expr ), fheroes2::FontType::normalYellow() );
            eVal.draw( cardE.x + ( cardE.width - eVal.width() ) / 2, cardE.y + 48, display );
            const fheroes2::Text eSub( std::string( _( "Need: " ) ) + std::to_string( needExp ), fheroes2::FontType::smallWhite() );
            eSub.draw( cardE.x + ( cardE.width - eSub.width() ) / 2, cardE.y + 66, display );
        };

        const auto drawBottom = [&]() {
            fheroes2::draw3DSPanel( { 0, 240, 320, 240 }, _( "Choose Reward" ) );
            fheroes2::set3DSDialogFocus( sel == 0 ? &btnGold : &btnExp );
            btnGold.release();
            btnExp.release();
            btnGold.draw();
            btnExp.draw();
            const fheroes2::Text hint( _( "Pad: Switch  A: Confirm" ), fheroes2::FontType::smallWhite() );
            hint.draw( ( 320 - hint.width() ) / 2, 240 + 198, display );
        };

        drawTop();
        drawBottom();
        display.render();

        bool chooseGold = true;
        int pressedBtn = -1;
        LocalEvent & le = LocalEvent::Get();
        le.reset();

        while ( le.HandleEvents() ) {
            const uint32_t down = hidKeysDown();
            const uint32_t held = hidKeysHeld();
            bool dirty = false;
            bool exitNow = false;

            if ( down & ( KEY_DUP | KEY_DDOWN | KEY_DLEFT | KEY_DRIGHT ) ) {
                sel = 1 - sel;
                dirty = true;
            }
            else if ( down & ( KEY_A | KEY_START ) ) {
                chooseGold = ( sel == 0 );
                break;
            }

            if ( down & KEY_TOUCH ) {
                touchPosition tp{};
                hidTouchRead( &tp );
                const fheroes2::Point pt( tp.px, tp.py + 240 );
                if ( btnGold.area() & pt ) {
                    sel = 0;
                    pressedBtn = 0;
                    dirty = true;
                }
                else if ( btnExp.area() & pt ) {
                    sel = 1;
                    pressedBtn = 1;
                    dirty = true;
                }
            }
            else if ( !( held & KEY_TOUCH ) && pressedBtn >= 0 ) {
                chooseGold = ( pressedBtn == 0 );
                pressedBtn = -1;
                exitNow = true;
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
        return chooseGold;
    }
#endif

    const fheroes2::Sprite & sprite_gold = Assets::getImage( ICN::RESOURCE, 6 );
    const fheroes2::Sprite & sprite_expr = Assets::getImage( ICN::EXPMRL, 4 );

    fheroes2::Text headerText( header, fheroes2::FontType::normalYellow() );
    fheroes2::Text messageText( message, fheroes2::FontType::normalWhite() );

    fheroes2::Text text{ std::to_string( gold ) + " (" + _( "Total: " ) + std::to_string( world.GetKingdom( hero.GetColor() ).GetFunds().Get( Resource::GOLD ) ) + ")",
                         fheroes2::FontType::smallWhite() };

    const int spacer = 10;
    const FrameBox box( headerText.height( fheroes2::boxAreaWidthPx ) + spacer + messageText.height( fheroes2::boxAreaWidthPx ) + spacer + sprite_expr.height() + 2
                            + text.height(),
                        true );

    const bool isEvilInterface = Settings::Get().isEvilInterfaceEnabled();
    const int buttonYesIcnID = isEvilInterface ? ICN::BUTTON_SMALL_YES_EVIL : ICN::BUTTON_SMALL_YES_GOOD;
    const int buttonNoIcnID = isEvilInterface ? ICN::BUTTON_SMALL_NO_EVIL : ICN::BUTTON_SMALL_NO_GOOD;

    const fheroes2::Sprite & buttonYesSprite = Assets::getImage( buttonYesIcnID, 0 );

    const int32_t buttonsYPosition = box.GetArea().y + box.GetArea().height - buttonYesSprite.height();
    const int32_t buttonYesXPosition = box.GetArea().x + box.GetArea().width / 2 - buttonYesSprite.width() - 20;

    fheroes2::Button buttonYes( buttonYesXPosition, buttonsYPosition, buttonYesIcnID, 0, 1 );

    const int32_t buttonNoXPosition = box.GetArea().x + box.GetArea().width / 2 + 20;

    fheroes2::Button buttonNo( buttonNoXPosition, buttonsYPosition, buttonNoIcnID, 0, 1 );

    fheroes2::Rect pos = box.GetArea();

    if ( !header.empty() ) {
        headerText.draw( pos.x, pos.y + 2, fheroes2::boxAreaWidthPx, display );
    }

    pos.y += headerText.height( fheroes2::boxAreaWidthPx ) + spacer;

    if ( !message.empty() ) {
        messageText.draw( pos.x, pos.y + 2, fheroes2::boxAreaWidthPx, display );
    }

    pos.y += messageText.height( fheroes2::boxAreaWidthPx ) + spacer;

    pos.y += sprite_expr.height();
    // sprite1
    pos.x = buttonYesXPosition + ( ( buttonYesSprite.width() - sprite_gold.width() ) / 2 );
    fheroes2::Blit( sprite_gold, display, pos.x, pos.y - sprite_gold.height() );
    // text
    text.draw( pos.x + sprite_gold.width() / 2 - text.width() / 2, pos.y + 4, display );

    // sprite2
    pos.x = buttonNoXPosition + ( ( Assets::getImage( buttonNoIcnID, 0 ).width() - sprite_expr.width() ) / 2 );
    fheroes2::Blit( sprite_expr, display, pos.x, pos.y - sprite_expr.height() );
    // text
    text.set( std::to_string( expr ) + " (" + _( "Need: " ) + std::to_string( Heroes::GetExperienceFromLevel( hero.GetLevel() ) - hero.GetExperience() ) + ")",
              fheroes2::FontType::smallWhite() );
    text.draw( pos.x + sprite_expr.width() / 2 - text.width() / 2, pos.y + 4, display );

    buttonYes.draw();
    buttonNo.draw();

    display.render();
    LocalEvent & le = LocalEvent::Get();
    bool result = false;

    // message loop
    while ( le.HandleEvents() ) {
        buttonYes.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonYes.area() ) );
        buttonNo.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonNo.area() ) );

        if ( Game::HotKeyPressEvent( Game::HotKeyEvent::DEFAULT_OKAY ) || le.MouseClickLeft( buttonYes.area() ) ) {
            result = true;
            break;
        }
        if ( Game::HotKeyPressEvent( Game::HotKeyEvent::DEFAULT_CANCEL ) || le.MouseClickLeft( buttonNo.area() ) ) {
            result = false;
            break;
        }
    }

    return result;
}
