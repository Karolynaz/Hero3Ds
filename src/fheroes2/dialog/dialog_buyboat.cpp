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

#include "cursor.h"
#include "dialog.h" // IWYU pragma: associated
#include "game_assets.h"
#include "icn.h"
#include "image.h"
#include "localevent.h"
#include "math_base.h"
#include "payment.h"
#include "resource.h"
#include "screen.h"
#include "translations.h"
#include "ui_button.h"
#include "ui_text.h"
#if defined( TARGET_NINTENDO_3DS )
#define MapEvent CtrSvcMapEvent
#include <3ds.h>
#undef MapEvent
#include "ui_3ds.h"
#endif

int Dialog::BuyBoat( bool enable )
{
    fheroes2::Display & display = fheroes2::Display::instance();

    // setup cursor
    const CursorRestorer cursorRestorer( true, Cursor::POINTER );

#if defined( TARGET_NINTENDO_3DS )
    {
        fheroes2::ImageRestorer screenRestorer( display, 0, 0, display.width(), display.height() );
        const fheroes2::Scope3DSNativeDialog nativeScope( true );
        fheroes2::set3DSDialogDimBackground( false );
        fheroes2::set3DSDialogCancelable( true );
        fheroes2::set3DSDialogCustomNav( true );

        const fheroes2::Sprite & sprite = Assets::getImage( ICN::BOATWIND, 0 );
        Resource::BoxSprite rbs( PaymentConditions::BuyBoat(), 340 );

        fheroes2::draw3DSPanel( { 0, 0, 400, 240 }, _( "Shipyard" ) );
        const fheroes2::Text titleTxt( _( "Build a new ship:" ), fheroes2::FontType::normalYellow() );
        titleTxt.draw( ( 400 - titleTxt.width() ) / 2, 38, display );
        fheroes2::drawFittedSprite3DS( sprite, display, { 130, 58, 140, 86 } );
        const fheroes2::Text costTxt( _( "Resource cost:" ), fheroes2::FontType::normalWhite() );
        costTxt.draw( ( 400 - costTxt.width() ) / 2, 150, display );
        rbs.SetPos( 30, 168 );
        rbs.Redraw();

        fheroes2::draw3DSPanel( { 0, 240, 320, 240 }, _( "Confirm" ) );
        fheroes2::ButtonSprite btnOk = fheroes2::make3DSButton( _( "Build Ship" ), { 36, 240 + 78, 248, 40 } );
        fheroes2::ButtonSprite btnCancel = fheroes2::make3DSButton( _( "Cancel" ), { 36, 240 + 136, 248, 40 } );
        fheroes2::set3DSDialogFocus( nullptr );
        if ( !enable ) {
            btnOk.disable();
        }
        btnOk.draw();
        btnCancel.draw();
        display.render();

        int result = Dialog::CANCEL;
        int pressedBtn = -1;
        LocalEvent & le = LocalEvent::Get();
        le.reset();

        while ( le.HandleEvents() ) {
            const uint32_t down = hidKeysDown();
            const uint32_t held = hidKeysHeld();

            if ( down & ( KEY_B | KEY_SELECT ) ) {
                result = Dialog::CANCEL;
                break;
            }
            if ( enable && ( down & ( KEY_A | KEY_START ) ) ) {
                result = Dialog::OK;
                break;
            }
            if ( down & KEY_TOUCH ) {
                touchPosition tp{};
                hidTouchRead( &tp );
                const fheroes2::Point pt( tp.px, tp.py + 240 );
                if ( enable && ( btnOk.area() & pt ) ) {
                    pressedBtn = 0;
                }
                else if ( btnCancel.area() & pt ) {
                    pressedBtn = 1;
                }
            }
            else if ( !( held & KEY_TOUCH ) && pressedBtn >= 0 ) {
                result = ( pressedBtn == 0 && enable ) ? Dialog::OK : Dialog::CANCEL;
                pressedBtn = -1;
                break;
            }
        }

        screenRestorer.restore();
        display.render();
        return result;
    }
#endif

    Resource::BoxSprite rbs( PaymentConditions::BuyBoat(), fheroes2::boxAreaWidthPx );

    const fheroes2::Sprite & sprite = Assets::getImage( ICN::BOATWIND, 0 );
    fheroes2::Text text{ _( "Build a new ship:" ), fheroes2::FontType::normalWhite() };
    const int spacer = 10;

    Dialog::FrameBox box( text.height() + spacer + sprite.height() + spacer + text.height() + spacer + rbs.GetArea().height - 20, true );

    const fheroes2::Rect & box_rt = box.GetArea();
    fheroes2::Point dst_pt( box_rt.x + ( box_rt.width - text.width() ) / 2, box_rt.y );
    text.draw( dst_pt.x, dst_pt.y + 2, display );

    dst_pt.x = box_rt.x + ( box_rt.width - sprite.width() ) / 2;
    dst_pt.y = box_rt.y + text.height() + spacer;
    fheroes2::Blit( sprite, display, dst_pt.x, dst_pt.y );

    text.set( _( "Resource cost:" ), fheroes2::FontType::normalWhite() );
    dst_pt.x = box_rt.x + ( box_rt.width - text.width() ) / 2;
    dst_pt.y = dst_pt.y + sprite.height() + spacer;
    text.draw( dst_pt.x, dst_pt.y + 2, display );

    rbs.SetPos( box_rt.x, dst_pt.y + spacer );
    rbs.Redraw();

    // buttons
    fheroes2::ButtonGroup buttonGroup( box_rt, Dialog::OK | Dialog::CANCEL );
    fheroes2::ButtonBase & buttonOkay = buttonGroup.button( 0 );

    if ( !enable ) {
        buttonOkay.press();
        buttonOkay.disable();
    }

    buttonGroup.draw();
    display.render();

    LocalEvent & le = LocalEvent::Get();

    // message loop
    while ( le.HandleEvents() ) {
        const int result = buttonGroup.processEvents();
        if ( result != Dialog::ZERO ) {
            return result;
        }
    }

    return Dialog::ZERO;
}
