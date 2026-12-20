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

#include <cassert>
#include <string>
#include <vector>

#include "cursor.h"
#include "dialog.h" // IWYU pragma: associated
#include "difficulty.h"
#include "game.h"
#include "game_assets.h"
#include "game_hotkeys.h"
#include "game_over.h"
#include "icn.h"
#include "image.h"
#include "localevent.h"
#include "maps.h"
#include "maps_fileinfo.h"
#include "math_base.h"
#include "player_info.h"
#include "screen.h"
#include "settings.h"
#include "translations.h"
#include "ui_button.h"
#include "ui_dialog.h"
#include "ui_text.h"
#include "ui_tool.h"
#if defined( TARGET_NINTENDO_3DS )
#define MapEvent CtrSvcMapEvent
#include <3ds.h>
#undef MapEvent
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "color.h"
#include "game_string.h"
#include "race.h"
#include "timing.h"
#include "ui_3ds.h"
#endif

namespace
{
    enum GameInfoCoordinates
    {
        SCENARIO_INFO_VALUES_BOX_WIDTH = 80,
        DIALOG_CONTENT_WIDTH = 420,
        SCENARIO_INFO_BOX_INNER_MARGIN = 11,
        SCENARIO_INFO_ROW_OUTER_MARGIN = 16,
        DESCRIPTION_INNER_MARGIN = 6,
        SCENARIO_DESCRIPTION_OUTER_MARGIN = 11,
        // This is the shadow offset from the original ICN::SCENIBKG image.
        DIALOG_SHADOW_OFFSET_X = 16,
        DIALOG_SHADOW_OFFSET_Y = 4 + 12, // This ICN has been modified with a 12 px larger shadow.
        DIALOG_BORDER_WIDTH = 18,
        // The following values are calculated using the previous values.
        SCENARIO_INFO_ROW_OFFSET = DIALOG_BORDER_WIDTH + SCENARIO_INFO_ROW_OUTER_MARGIN,
        SCENARIO_MAP_DIFFICULTY_OFFSET = SCENARIO_INFO_ROW_OFFSET,
        SCENARIO_GAME_DIFFICULTY_OFFSET = SCENARIO_INFO_ROW_OFFSET + SCENARIO_INFO_VALUES_BOX_WIDTH + SCENARIO_INFO_BOX_INNER_MARGIN,
        SCENARIO_RATING_OFFSET = SCENARIO_INFO_ROW_OFFSET + SCENARIO_INFO_VALUES_BOX_WIDTH * 2 + SCENARIO_INFO_BOX_INNER_MARGIN * 2,
        SCENARIO_MAP_SIZE_OFFSET = SCENARIO_INFO_ROW_OFFSET + SCENARIO_INFO_VALUES_BOX_WIDTH * 3 + SCENARIO_INFO_BOX_INNER_MARGIN * 3,
        SCENARIO_DESCRIPTION_OFFSET = DIALOG_BORDER_WIDTH + SCENARIO_DESCRIPTION_OUTER_MARGIN + DESCRIPTION_INNER_MARGIN,
        SCENARIO_DESCRIPTION_WIDTH = 350,
        PLAYER_INFO_ROW_OFFSET = DIALOG_BORDER_WIDTH + 6,
        CONDITION_LABEL_OFFSET = DIALOG_BORDER_WIDTH,
        CONDITION_LABEL_WIDTH = 93,
        CONDITION_DESCRIPTION_OFFSET = CONDITION_LABEL_OFFSET + CONDITION_LABEL_WIDTH + DESCRIPTION_INNER_MARGIN,
        CONDITION_DESCRIPTION_WIDTH = 266,
        OK_BUTTON_OFFSET = DIALOG_CONTENT_WIDTH / 2,
    };
}

void Dialog::GameInfo()
{
    fheroes2::Display & display = fheroes2::Display::instance();
    Settings & conf = Settings::Get();
    const Maps::FileInfo & mapInfo = conf.getCurrentMapInfo();

    const auto mapLanguage = mapInfo.getSupportedLanguage();

    // setup cursor
    const CursorRestorer cursorRestorer( true, Cursor::POINTER );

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

        const bool hasNotes = !mapInfo.creatorNotes.empty();
        fheroes2::ButtonSprite btnAbout = fheroes2::make3DSButton( _( "About" ), { 16, 240 + 194, 138, 28 } );
        fheroes2::ButtonSprite btnOk = fheroes2::make3DSButton( _( "Okay" ), hasNotes ? fheroes2::Rect{ 166, 240 + 194, 138, 28 } : fheroes2::Rect{ 96, 240 + 194, 128, 28 } );
        fheroes2::set3DSDialogFocus( nullptr );

        std::string fullBody;
        if ( !mapInfo.description.empty() ) {
            fullBody += mapInfo.description;
            fullBody += "\n\n";
        }
        fullBody += _( "Victory Conditions" );
        fullBody += ": ";
        for ( const auto & ls : GameOver::GetActualDescription( mapInfo.ConditionWins(), mapLanguage ) ) {
            fullBody += ls.text;
        }
        fullBody += "\n\n";
        fullBody += _( "Loss Conditions" );
        fullBody += ": ";
        for ( const auto & ls : GameOver::GetActualDescription( mapInfo.ConditionLoss(), mapLanguage ) ) {
            fullBody += ls.text;
        }

        const fheroes2::Rect textRoi{ 20, 62, 348, 158 };
        fheroes2::Text bodyText( fullBody, fheroes2::FontType::smallWhite(), mapLanguage );
        const int32_t totalH = bodyText.height( textRoi.width );
        const int32_t maxScroll = std::max<int32_t>( 0, totalH - textRoi.height );
        double scroll = 0.0;

        const auto drawTop = [&]() {
            fheroes2::draw3DSPanel( { 0, 0, 400, 240 }, mapInfo.name );

            const std::string meta = std::string( _( "Map: " ) ) + Difficulty::String( mapInfo.difficulty ) + "  " + _( "Game: " )
                                     + Difficulty::String( Game::getDifficulty() ) + "  " + _( "Rating: " ) + std::to_string( Game::GetRating() ) + "%  "
                                     + _( "Size: " ) + Maps::SizeString( mapInfo.width );
            fheroes2::Text metaTxt( meta, fheroes2::FontType::smallYellow() );
            if ( metaTxt.width() > 372 ) {
                metaTxt.fitToOneRow( 372 );
            }
            metaTxt.draw( ( 400 - metaTxt.width() ) / 2, 38, display );

            fheroes2::Fill( display, 15, 57, 358, 168, colorCardBg );
            fheroes2::DrawRect( display, { 15, 57, 358, 168 }, colorBronze );

            const int32_t scrollPx = static_cast<int32_t>( std::lround( scroll ) );
            bodyText.drawInRoi( textRoi.x, textRoi.y - scrollPx, textRoi.width, display, textRoi );
            if ( maxScroll > 0 ) {
                fheroes2::draw3DSScrollbar( display, { 378, 57, 10, 168 }, scrollPx, maxScroll, textRoi.height, totalH );
            }
        };

        const auto drawBottom = [&]() {
            fheroes2::draw3DSPanel( { 0, 240, 320, 240 }, _( "Players" ) );
            int32_t py = 240 + 38;
            for ( const Player * player : conf.GetPlayers() ) {
                if ( !player || py > 240 + 166 ) {
                    continue;
                }
                const fheroes2::Rect rowRect{ 16, py, 288, 22 };
                fheroes2::Fill( display, rowRect.x, rowRect.y, rowRect.width, rowRect.height, colorCardBg );
                fheroes2::DrawRect( display, rowRect, player->isControlHuman() ? colorGold : colorBronze );

                const fheroes2::Sprite & flag = Assets::getImage( ICN::TOWNWIND, 22 + Color::GetIndex( player->GetColor() ) );
                fheroes2::Blit( flag, display, rowRect.x + 6, rowRect.y + ( rowRect.height - flag.height() ) / 2 );

                fheroes2::Text nameTxt( player->GetName(), player->isControlHuman() ? fheroes2::FontType::smallYellow() : fheroes2::FontType::smallWhite() );
                if ( nameTxt.width() > 118 ) {
                    nameTxt.fitToOneRow( 118 );
                }
                nameTxt.draw( rowRect.x + 28, rowRect.y + 6, display );

                const fheroes2::Text raceTxt( Race::String( player->GetRace() ), fheroes2::FontType::smallWhite() );
                raceTxt.draw( rowRect.x + 152, rowRect.y + 6, display );

                const fheroes2::Text ctrlTxt( player->isControlHuman() ? _( "Human" ) : _( "AI" ), fheroes2::FontType::smallYellow() );
                ctrlTxt.draw( rowRect.x + rowRect.width - 8 - ctrlTxt.width(), rowRect.y + 6, display );

                py += 25;
            }
            if ( hasNotes ) {
                btnAbout.draw();
            }
            btnOk.draw();
        };

        drawTop();
        drawBottom();
        display.render();

        fheroes2::Time frameTimer;
        int32_t lastScrollPx = 0;
        int pressedBtn = -1;
        LocalEvent & le = LocalEvent::Get();
        le.reset();

        while ( le.HandleEvents() ) {
            const double dt = std::clamp( frameTimer.getS(), 0.001, 0.05 );
            frameTimer.reset();

            const uint32_t down = hidKeysDown();
            const uint32_t held = hidKeysHeld();
            circlePosition cpad{};
            hidCircleRead( &cpad );

            if ( down & ( KEY_A | KEY_B | KEY_SELECT ) ) {
                break;
            }

            if ( maxScroll > 0 ) {
                double axis = 0.0;
                if ( std::abs( cpad.dy ) > 20 ) {
                    axis = -static_cast<double>( cpad.dy ) / 156.0;
                }
                else if ( held & ( KEY_DUP | KEY_L ) ) {
                    axis = -1.0;
                }
                else if ( held & ( KEY_DDOWN | KEY_R ) ) {
                    axis = 1.0;
                }
                if ( axis != 0.0 ) {
                    scroll = std::clamp<double>( scroll + axis * 180.0 * dt, 0.0, static_cast<double>( maxScroll ) );
                }
            }

            bool dirty = false;
            if ( down & KEY_TOUCH ) {
                touchPosition tp{};
                hidTouchRead( &tp );
                const fheroes2::Point pt( tp.px, tp.py + 240 );
                if ( hasNotes && ( btnAbout.area() & pt ) ) {
                    pressedBtn = 0;
                }
                else if ( btnOk.area() & pt ) {
                    pressedBtn = 1;
                }
            }
            else if ( !( held & KEY_TOUCH ) && pressedBtn >= 0 ) {
                const int action = pressedBtn;
                pressedBtn = -1;
                if ( action == 0 && hasNotes ) {
                    fheroes2::showStandardTextMessage( _( "About" ), mapInfo.creatorNotes, Dialog::OK );
                    fheroes2::set3DSDialogDimBackground( false );
                    fheroes2::set3DSDialogCancelable( true );
                    fheroes2::set3DSDialogCustomNav( true );
                    le.reset();
                    dirty = true;
                }
                else if ( action == 1 ) {
                    break;
                }
            }

            const int32_t curScrollPx = static_cast<int32_t>( std::lround( scroll ) );
            if ( dirty || curScrollPx != lastScrollPx ) {
                lastScrollPx = curScrollPx;
                drawTop();
                if ( dirty ) {
                    drawBottom();
                }
                display.render();
            }
        }

        screenRestorer.restore();
        display.render();
        return;
    }
#endif

    const bool isEvilInterface = conf.isEvilInterfaceEnabled();
    const fheroes2::Sprite & window = Assets::getImage( isEvilInterface ? ICN::SCENIBKG_EVIL : ICN::SCENIBKG, 0 );

    const fheroes2::Point dialogOffset( ( display.width() - window.width() - DIALOG_SHADOW_OFFSET_X ) / 2, ( display.height() - window.height() ) / 2 );
    const fheroes2::Point shadowOffset( dialogOffset.x + DIALOG_SHADOW_OFFSET_X, dialogOffset.y + DIALOG_SHADOW_OFFSET_Y / 2 );

    fheroes2::ImageRestorer restorer( display, dialogOffset.x, shadowOffset.y, window.width(), window.height() );

    fheroes2::Blit( window, display, dialogOffset.x, shadowOffset.y );

    const int32_t buttonAboutWidth = Assets::getImage( ICN::BUTTON_MAP_ABOUT_GOOD, 0 ).width();

    fheroes2::Button buttonAbout( dialogOffset.x + 401 - buttonAboutWidth, dialogOffset.y + 36, isEvilInterface ? ICN::BUTTON_MAP_ABOUT_EVIL : ICN::BUTTON_MAP_ABOUT_GOOD,
                                  0, 1 );

    const bool isCreatorInfoPresent{ !mapInfo.creatorNotes.empty() };
    if ( isCreatorInfoPresent ) {
        // Make sure that this is a Resurrection map.
        assert( mapInfo.version == GameVersion::RESURRECTION );

        buttonAbout.draw();
    }
    else {
        buttonAbout.hide();
    }

    const int32_t scenarioNameMaxWidth{ 349 };
    const fheroes2::Rect scenarioNameRoi{ 37 + shadowOffset.x, 29 + shadowOffset.y, scenarioNameMaxWidth - ( isCreatorInfoPresent ? buttonAboutWidth : 0 ), 19 };

    fheroes2::Text text( mapInfo.name, fheroes2::FontType::normalWhite(), mapLanguage );
    // We deduct 2 to have at least 1 pixel space between text and text field borders.
    text.fitToOneRow( scenarioNameRoi.width - 2 );
    if ( isCreatorInfoPresent ) {
        // We need to center the map name according to the center of the frame.
        const int32_t noShiftWidth = scenarioNameMaxWidth - buttonAboutWidth * 2 - 2;
        if ( text.width() <= noShiftWidth ) {
            text.draw( scenarioNameRoi.x, shadowOffset.y + 32, scenarioNameMaxWidth, display );
        }
        else {
            // It seems that we need to shift the scenario name to the left.
            const int32_t offsetX = scenarioNameRoi.width - text.width() - 1;
            text.draw( scenarioNameRoi.x + offsetX, shadowOffset.y + 32, display );
        }
    }
    else {
        text.draw( scenarioNameRoi.x, shadowOffset.y + 32, scenarioNameRoi.width, display );
    }

    text.set( _( "Map\nDifficulty" ), fheroes2::FontType::smallWhite() );
    text.draw( shadowOffset.x + SCENARIO_MAP_DIFFICULTY_OFFSET, shadowOffset.y + 56, SCENARIO_INFO_VALUES_BOX_WIDTH, display );

    text.set( _( "Game\nDifficulty" ), fheroes2::FontType::smallWhite() );
    text.draw( shadowOffset.x + SCENARIO_GAME_DIFFICULTY_OFFSET, shadowOffset.y + 56, SCENARIO_INFO_VALUES_BOX_WIDTH, display );

    text.set( _( "Rating" ), fheroes2::FontType::smallWhite() );
    text.draw( shadowOffset.x + SCENARIO_RATING_OFFSET, shadowOffset.y + 78 - text.height( SCENARIO_INFO_VALUES_BOX_WIDTH ), SCENARIO_INFO_VALUES_BOX_WIDTH, display );

    text.set( _( "Map Size" ), fheroes2::FontType::smallWhite() );
    text.draw( shadowOffset.x + SCENARIO_MAP_SIZE_OFFSET, shadowOffset.y + 78 - text.height( SCENARIO_INFO_VALUES_BOX_WIDTH ), SCENARIO_INFO_VALUES_BOX_WIDTH, display );

    text.set( Difficulty::String( mapInfo.difficulty ), fheroes2::FontType::smallWhite() );
    text.draw( shadowOffset.x + SCENARIO_MAP_DIFFICULTY_OFFSET, shadowOffset.y + 84, SCENARIO_INFO_VALUES_BOX_WIDTH, display );

    text.set( Difficulty::String( Game::getDifficulty() ), fheroes2::FontType::smallWhite() );
    text.draw( shadowOffset.x + SCENARIO_GAME_DIFFICULTY_OFFSET, shadowOffset.y + 84, SCENARIO_INFO_VALUES_BOX_WIDTH, display );

    text.set( std::to_string( Game::GetRating() ) + " %", fheroes2::FontType::smallWhite() );
    text.draw( shadowOffset.x + SCENARIO_RATING_OFFSET, shadowOffset.y + 84, SCENARIO_INFO_VALUES_BOX_WIDTH, display );

    text.set( Maps::SizeString( mapInfo.width ), fheroes2::FontType::smallWhite() );
    text.draw( shadowOffset.x + SCENARIO_MAP_SIZE_OFFSET, shadowOffset.y + 84, SCENARIO_INFO_VALUES_BOX_WIDTH, display );

    const fheroes2::Rect scenarioDescripionRoi{ shadowOffset.x + SCENARIO_DESCRIPTION_OFFSET, shadowOffset.y + 107, SCENARIO_DESCRIPTION_WIDTH, 37 };

    text.set( mapInfo.description, fheroes2::FontType::smallWhite(), mapLanguage );
    text.fitToArea( scenarioDescripionRoi.width, scenarioDescripionRoi.height );
    text.draw( scenarioDescripionRoi.x, scenarioDescripionRoi.y, scenarioDescripionRoi.width, display );

    text.set( _( "Opponents" ), fheroes2::FontType::smallWhite() );
    text.draw( shadowOffset.x, shadowOffset.y + 152, DIALOG_CONTENT_WIDTH, display );

    text.set( _( "Class" ), fheroes2::FontType::smallWhite() );
    text.draw( shadowOffset.x, shadowOffset.y + 229, DIALOG_CONTENT_WIDTH, display );

    Interface::PlayersInfo playersInfo;

    playersInfo.UpdateInfo( conf.GetPlayers(), fheroes2::Point( shadowOffset.x + PLAYER_INFO_ROW_OFFSET, shadowOffset.y + 165 ),
                            fheroes2::Point( shadowOffset.x + PLAYER_INFO_ROW_OFFSET, shadowOffset.y + 240 ) );
    playersInfo.RedrawInfo( true );

    text.set( _( "Victory\nConditions" ), fheroes2::FontType::smallWhite() );
    text.draw( shadowOffset.x + CONDITION_LABEL_OFFSET, shadowOffset.y + 347, CONDITION_LABEL_WIDTH, display );

    std::unique_ptr<fheroes2::TextBase> conditionsText
        = fheroes2::getLocalizedText( GameOver::GetActualDescription( mapInfo.ConditionWins(), mapLanguage ), fheroes2::FontType::smallWhite() );
    conditionsText->setUniformVerticalAlignment( false );
    conditionsText->draw( shadowOffset.x + CONDITION_DESCRIPTION_OFFSET, shadowOffset.y + 350, CONDITION_DESCRIPTION_WIDTH, display );

    text.set( _( "Loss\nConditions" ), fheroes2::FontType::smallWhite() );
    text.setUniformVerticalAlignment( true );
    text.draw( shadowOffset.x + CONDITION_LABEL_OFFSET, shadowOffset.y + 392, CONDITION_LABEL_WIDTH, display );

    conditionsText = fheroes2::getLocalizedText( GameOver::GetActualDescription( mapInfo.ConditionLoss(), mapLanguage ), fheroes2::FontType::smallWhite() );
    conditionsText->setUniformVerticalAlignment( false );
    conditionsText->draw( shadowOffset.x + CONDITION_DESCRIPTION_OFFSET, shadowOffset.y + 398, CONDITION_DESCRIPTION_WIDTH, display );

    const int buttonOkIcnId = isEvilInterface ? ICN::BUTTON_SMALL_OKAY_EVIL : ICN::BUTTON_SMALL_OKAY_GOOD;
    fheroes2::Button buttonOk( shadowOffset.x + OK_BUTTON_OFFSET - Assets::getImage( buttonOkIcnId, 0 ).width() / 2, shadowOffset.y + 426, buttonOkIcnId, 0, 1 );

    buttonOk.draw();

    display.render();

    LocalEvent & le = LocalEvent::Get();

    while ( le.HandleEvents() ) {
        buttonOk.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonOk.area() ) );

        if ( isCreatorInfoPresent ) {
            buttonAbout.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonAbout.area() ) );
        }

        if ( le.MouseClickLeft( buttonOk.area() ) || Game::HotKeyCloseWindow() ) {
            break;
        }

        if ( isCreatorInfoPresent ) {
            if ( le.MouseClickLeft( buttonAbout.area() ) ) {
                fheroes2::showStandardTextMessage( _( "About" ), mapInfo.creatorNotes, Dialog::OK );
            }
            else if ( le.isMouseRightButtonPressedInArea( buttonAbout.area() ) ) {
                fheroes2::showStandardTextMessage( _( "About" ), _( "Click to read notes from the map creator." ), Dialog::ZERO );
            }
        }

        if ( le.isMouseRightButtonPressedInArea( scenarioDescripionRoi ) ) {
            const fheroes2::Text header( _( "Map Description" ), fheroes2::FontType::normalYellow() );
            const fheroes2::Text body( mapInfo.description, fheroes2::FontType::normalWhite(), mapLanguage );
            fheroes2::showMessage( header, body, Dialog::ZERO, {} );
        }
        else if ( le.isMouseRightButtonPressedInArea( scenarioNameRoi ) ) {
            text.set( mapInfo.name, fheroes2::FontType::normalYellow(), mapLanguage );
            fheroes2::showMessage( text, fheroes2::Text{}, Dialog::ZERO );
        }
        else if ( le.isMouseRightButtonPressedInArea( buttonOk.area() ) ) {
            fheroes2::showStandardTextMessage( _( "Okay" ), _( "Exit this menu." ), 0 );
        }
        else {
            playersInfo.readOnlyEventProcessing();
        }
    }
}
