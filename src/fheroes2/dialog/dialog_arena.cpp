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
#include "icn.h"
#include "image.h"
#include "localevent.h"
#include "math_base.h"
#include "screen.h"
#include "settings.h"
#include "skill.h"
#include "translations.h"
#include "ui_button.h"
#include "ui_dialog.h"
#include "ui_text.h"
#if defined( TARGET_NINTENDO_3DS )
#define MapEvent CtrSvcMapEvent
#include <3ds.h>
#undef MapEvent
#include <algorithm>
#include <array>

#include "ui_3ds.h"
#endif

namespace
{
    void InfoSkillClear( const fheroes2::Rect & rect1, const fheroes2::Rect & rect2, const fheroes2::Rect & rect3 )
    {
        fheroes2::Display & display = fheroes2::Display::instance();

        fheroes2::Blit( Assets::getImage( ICN::XPRIMARY, 0 ), display, rect1.x, rect1.y );
        fheroes2::Blit( Assets::getImage( ICN::XPRIMARY, 1 ), display, rect2.x, rect2.y );
        fheroes2::Blit( Assets::getImage( ICN::XPRIMARY, 2 ), display, rect3.x, rect3.y );
    }

    void InfoSkillSelect( int skill, const fheroes2::Rect & rect1, const fheroes2::Rect & rect2, const fheroes2::Rect & rect3 )
    {
        fheroes2::Display & display = fheroes2::Display::instance();

        switch ( skill ) {
        case Skill::Primary::ATTACK:
            fheroes2::Blit( Assets::getImage( ICN::XPRIMARY, 4 ), display, rect1.x, rect1.y );
            break;
        case Skill::Primary::DEFENSE:
            fheroes2::Blit( Assets::getImage( ICN::XPRIMARY, 5 ), display, rect2.x, rect2.y );
            break;
        case Skill::Primary::POWER:
            fheroes2::Blit( Assets::getImage( ICN::XPRIMARY, 6 ), display, rect3.x, rect3.y );
            break;
        default:
            break;
        }
    }

    int InfoSkillNext( int skill )
    {
        switch ( skill ) {
        case Skill::Primary::ATTACK:
            return Skill::Primary::DEFENSE;
        case Skill::Primary::DEFENSE:
            return Skill::Primary::POWER;
        default:
            break;
        }

        return Skill::Primary::UNKNOWN;
    }

    int InfoSkillPrev( int skill )
    {
        switch ( skill ) {
        case Skill::Primary::POWER:
            return Skill::Primary::DEFENSE;
        case Skill::Primary::DEFENSE:
            return Skill::Primary::ATTACK;
        default:
            break;
        }

        return Skill::Primary::UNKNOWN;
    }
}

int Dialog::SelectSkillFromArena()
{
    fheroes2::Display & display = fheroes2::Display::instance();
    const int system = Settings::Get().isEvilInterfaceEnabled() ? ICN::SYSTEME : ICN::SYSTEM;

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

        const std::array<int, 3> skills = { Skill::Primary::ATTACK, Skill::Primary::DEFENSE, Skill::Primary::POWER };
        const std::array<uint32_t, 3> baseIdx = { 0, 1, 2 };
        const std::array<uint32_t, 3> selIdx = { 4, 5, 6 };

        int sel = 0;
        std::array<fheroes2::ButtonSprite, 3> btns = {
            fheroes2::make3DSButton( std::string( Skill::Primary::String( skills[0] ) ) + " +2", { 32, 240 + 44, 256, 36 } ),
            fheroes2::make3DSButton( std::string( Skill::Primary::String( skills[1] ) ) + " +2", { 32, 240 + 88, 256, 36 } ),
            fheroes2::make3DSButton( std::string( Skill::Primary::String( skills[2] ) ) + " +2", { 32, 240 + 132, 256, 36 } ),
        };
        fheroes2::ButtonSprite btnOk = fheroes2::make3DSButton( _( "Okay" ), { 90, 240 + 184, 140, 32 } );

        const auto drawTop = [&]() {
            fheroes2::draw3DSPanel( { 0, 0, 400, 240 }, _( "Arena" ) );
            const fheroes2::Text body(
                _( "You enter the arena and face a pack of vicious lions. You handily defeat them, to the wild cheers of the crowd. Impressed by your skill, the aged trainer of gladiators agrees to train you in a skill of your choice." ),
                fheroes2::FontType::smallWhite() );
            body.draw( 20, 40, 360, display );

            for ( int i = 0; i < 3; ++i ) {
                const fheroes2::Rect card{ 26 + i * 120, 126, 108, 94 };
                fheroes2::Fill( display, card.x, card.y, card.width, card.height, colorCardBg );
                fheroes2::DrawRect( display, card, sel == i ? colorGold : colorBronze );
                const fheroes2::Sprite & spr = Assets::getImage( ICN::XPRIMARY, sel == i ? selIdx[i] : baseIdx[i] );
                fheroes2::drawFittedSprite3DS( spr, display, { card.x + 12, card.y + 8, 84, 62 } );
                const fheroes2::Text lbl( Skill::Primary::String( skills[i] ), sel == i ? fheroes2::FontType::smallYellow() : fheroes2::FontType::smallWhite() );
                lbl.draw( card.x + ( card.width - lbl.width() ) / 2, card.y + 74, display );
            }
        };

        const auto drawBottom = [&]() {
            fheroes2::draw3DSPanel( { 0, 240, 320, 240 }, _( "Choose Skill (+2)" ) );
            fheroes2::set3DSDialogFocus( &btns[sel] );
            for ( int i = 0; i < 3; ++i ) {
                btns[i].release();
                btns[i].draw();
            }
            btnOk.draw();
        };

        drawTop();
        drawBottom();
        display.render();

        int pressedOk = 0;
        LocalEvent & le = LocalEvent::Get();
        le.reset();

        while ( le.HandleEvents() ) {
            const uint32_t down = hidKeysDown();
            const uint32_t held = hidKeysHeld();
            bool dirty = false;
            bool exitNow = false;

            if ( down & ( KEY_DUP | KEY_DLEFT ) ) {
                sel = ( sel + 2 ) % 3;
                dirty = true;
            }
            else if ( down & ( KEY_DDOWN | KEY_DRIGHT ) ) {
                sel = ( sel + 1 ) % 3;
                dirty = true;
            }
            else if ( down & ( KEY_A | KEY_START ) ) {
                break;
            }

            if ( down & KEY_TOUCH ) {
                touchPosition tp{};
                hidTouchRead( &tp );
                const fheroes2::Point pt( tp.px, tp.py + 240 );
                if ( btnOk.area() & pt ) {
                    pressedOk = 1;
                }
                else {
                    for ( int i = 0; i < 3; ++i ) {
                        if ( btns[i].area() & pt ) {
                            if ( sel == i ) {
                                exitNow = true;
                            }
                            else {
                                sel = i;
                                dirty = true;
                            }
                            break;
                        }
                    }
                }
            }
            else if ( !( held & KEY_TOUCH ) && pressedOk ) {
                pressedOk = 0;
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
        return skills[sel];
    }
#endif

    fheroes2::Text title( _( "Arena" ), fheroes2::FontType::normalYellow() );

    fheroes2::Text textbox(
        _( "You enter the arena and face a pack of vicious lions. You handily defeat them, to the wild cheers of the crowd. Impressed by your skill, the aged trainer of gladiators agrees to train you in a skill of your choice." ),
        fheroes2::FontType::normalWhite() );
    const fheroes2::Sprite & sprite = Assets::getImage( ICN::XPRIMARY, 0 );
    const int spacer = 10;

    const Dialog::FrameBox box( title.height( fheroes2::boxAreaWidthPx ) + textbox.height( fheroes2::boxAreaWidthPx ) + 2 * spacer + sprite.height() + 15, true );

    const fheroes2::Rect & box_rt = box.GetArea();
    fheroes2::Point dst_pt( box_rt.x, box_rt.y );

    title.draw( dst_pt.x, dst_pt.y + 2, fheroes2::boxAreaWidthPx, display );
    dst_pt.y += title.height( fheroes2::boxAreaWidthPx ) + spacer;

    textbox.draw( dst_pt.x, dst_pt.y + 2, fheroes2::boxAreaWidthPx, display );
    dst_pt.y += textbox.height( fheroes2::boxAreaWidthPx ) + spacer;

    int res = Skill::Primary::ATTACK;

    const int spacingX = ( box_rt.width - sprite.width() * 3 ) / 4;

    fheroes2::Rect rect1( dst_pt.x + spacingX, dst_pt.y, sprite.width(), sprite.height() );
    fheroes2::Rect rect2( rect1.x + sprite.width() + spacingX, dst_pt.y, sprite.width(), sprite.height() );
    fheroes2::Rect rect3( rect2.x + sprite.width() + spacingX, dst_pt.y, sprite.width(), sprite.height() );

    InfoSkillClear( rect1, rect2, rect3 );
    InfoSkillSelect( res, rect1, rect2, rect3 );

    // info texts
    const int32_t skillTextWidth = 60;

    fheroes2::Text text( Skill::Primary::String( Skill::Primary::ATTACK ), fheroes2::FontType::smallWhite() );
    dst_pt.x = rect1.x + ( rect1.width - skillTextWidth ) / 2;
    dst_pt.y = rect1.y + rect1.height + 5;
    text.draw( dst_pt.x, dst_pt.y + 2, skillTextWidth, display );

    text.set( Skill::Primary::String( Skill::Primary::DEFENSE ), fheroes2::FontType::smallWhite() );
    dst_pt.x = rect2.x + ( rect2.width - skillTextWidth ) / 2;
    dst_pt.y = rect2.y + rect2.height + 5;
    text.draw( dst_pt.x, dst_pt.y + 2, skillTextWidth, display );

    text.set( Skill::Primary::String( Skill::Primary::POWER ), fheroes2::FontType::smallWhite() );
    dst_pt.x = rect3.x + ( rect3.width - skillTextWidth ) / 2;
    dst_pt.y = rect3.y + rect3.height + 5;
    text.draw( dst_pt.x, dst_pt.y + 2, skillTextWidth, display );

    // buttons
    dst_pt.x = box_rt.x + ( box_rt.width - Assets::getImage( system, 1 ).width() ) / 2;
    dst_pt.y = box_rt.y + box_rt.height - Assets::getImage( system, 1 ).height();
    fheroes2::Button buttonOk( dst_pt.x, dst_pt.y, system, 1, 2 );

    LocalEvent & le = LocalEvent::Get();

    buttonOk.draw();
    display.render();

    // message loop
    while ( le.HandleEvents() ) {
        bool redraw = false;

        buttonOk.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonOk.area() ) );

        if ( Game::HotKeyPressEvent( Game::HotKeyEvent::DEFAULT_LEFT ) && Skill::Primary::UNKNOWN != InfoSkillPrev( res ) ) {
            res = InfoSkillPrev( res );
            redraw = true;
        }
        else if ( Game::HotKeyPressEvent( Game::HotKeyEvent::DEFAULT_RIGHT ) && Skill::Primary::UNKNOWN != InfoSkillNext( res ) ) {
            res = InfoSkillNext( res );
            redraw = true;
        }
        else if ( le.MouseClickLeft( rect1 ) ) {
            res = Skill::Primary::ATTACK;
            redraw = true;
        }
        else if ( le.MouseClickLeft( rect2 ) ) {
            res = Skill::Primary::DEFENSE;
            redraw = true;
        }
        else if ( le.MouseClickLeft( rect3 ) ) {
            res = Skill::Primary::POWER;
            redraw = true;
        }
        else if ( le.isMouseRightButtonPressedInArea( rect1 ) ) {
            fheroes2::PrimarySkillDialogElement( Skill::Primary::ATTACK, "" ).showPopup( Dialog::ZERO );
        }
        else if ( le.isMouseRightButtonPressedInArea( rect2 ) ) {
            fheroes2::PrimarySkillDialogElement( Skill::Primary::DEFENSE, "" ).showPopup( Dialog::ZERO );
        }
        else if ( le.isMouseRightButtonPressedInArea( rect3 ) ) {
            fheroes2::PrimarySkillDialogElement( Skill::Primary::POWER, "" ).showPopup( Dialog::ZERO );
        }

        if ( redraw ) {
            InfoSkillClear( rect1, rect2, rect3 );
            InfoSkillSelect( res, rect1, rect2, rect3 );
            display.render();
        }

        if ( Game::HotKeyPressEvent( Game::HotKeyEvent::DEFAULT_OKAY ) || le.MouseClickLeft( buttonOk.area() ) )
            break;
    }

    return res;
}
