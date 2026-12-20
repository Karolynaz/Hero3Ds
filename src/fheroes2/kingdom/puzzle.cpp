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

#include "puzzle.h"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include "artifact_ultimate.h"
#include "audio.h"
#include "audio_manager.h"
#include "cursor.h"
#include "dialog.h"
#include "game_assets.h"
#include "game_delays.h"
#include "game_hotkeys.h"
#include "game_interface.h"
#include "icn.h"
#include "image.h"
#include "interface_gamearea.h"
#include "interface_radar.h"
#include "localevent.h"
#include "logging.h"
#include "math_base.h"
#include "mus.h"
#include "rand.h"
#include "screen.h"
#include "serialize.h"
#include "settings.h"
#include "translations.h"
#include "ui_button.h"
#include "ui_constants.h"
#include "ui_dialog.h"
#include "ui_tool.h"
#include "ui_window.h"
#include "world.h"
#if defined( TARGET_NINTENDO_3DS )
#define MapEvent CtrSvcMapEvent
#include <3ds.h>
#undef MapEvent
#include <cmath>
#include <cstdlib>

#include "timing.h"
#include "ui_3ds.h"
#include "ui_text.h"
#endif

namespace
{
    bool ClosedTilesExists( const Puzzle & pzl, const std::vector<uint8_t> & zone )
    {
        return std::any_of( zone.begin(), zone.end(), [&pzl]( const uint8_t tile ) { return !pzl.test( tile ); } );
    }

    void ZoneOpenFirstTiles( Puzzle & pzl, size_t & opens, const std::vector<uint8_t> & zone )
    {
        while ( opens ) {
            std::vector<uint8_t>::const_iterator it = zone.begin();
            while ( it != zone.end() && pzl.test( *it ) )
                ++it;

            if ( it != zone.end() ) {
                pzl.set( *it );
                --opens;
            }
            else
                break;
        }
    }

    void drawPuzzle( const Puzzle & pzl, const fheroes2::Image & sf, int32_t dstx, int32_t dsty )
    {
        fheroes2::Display & display = fheroes2::Display::instance();

        // Immediately reveal the entire puzzle in developer mode
        if ( IS_DEVEL() ) {
            assert( sf.singleLayer() );

            fheroes2::Copy( sf, 0, 0, display, dstx, dsty, sf.width(), sf.height() );

            return;
        }

        for ( size_t i = 0; i < pzl.size(); ++i ) {
            const fheroes2::Sprite & piece = Assets::getImage( ICN::PUZZLE, static_cast<uint32_t>( i ) );

            fheroes2::Blit( piece, display, dstx + piece.x() - fheroes2::borderWidthPx, dsty + piece.y() - fheroes2::borderWidthPx );
        }
    }

    bool revealPuzzle( const Puzzle & pzl, const fheroes2::Image & sf, int32_t dstx, int32_t dsty, fheroes2::Button & buttonExit,
                       const std::function<fheroes2::Rect()> * drawControlPanel = nullptr )
    {
        // In developer mode, the entire puzzle should already be revealed
        if ( IS_DEVEL() ) {
            return false;
        }

        // The game area puzzle image should be single-layer.
        assert( sf.singleLayer() );

        fheroes2::Display & display = fheroes2::Display::instance();
        LocalEvent & le = LocalEvent::Get();

        const std::vector<Game::DelayType> delayTypes = { Game::DelayType::PUZZLE_FADE_DELAY };
        Game::passAnimationDelay( Game::DelayType::PUZZLE_FADE_DELAY );

        int alpha = 250;

        while ( alpha >= 0 && le.HandleEvents( Game::isDelayNeeded( delayTypes ) ) ) {
            buttonExit.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonExit.area() ) );
            // If exit button was pressed before reveal animation is finished, return true to indicate early exit.
            if ( le.MouseClickLeft( buttonExit.area() ) || Game::HotKeyCloseWindow() ) {
                return true;
            }

            if ( le.isMouseRightButtonPressedInArea( buttonExit.area() ) ) {
                fheroes2::showStandardTextMessage( _( "Exit" ), _( "Exit this menu." ), 0 );
            }

            if ( Game::validateAnimationDelay( Game::DelayType::PUZZLE_FADE_DELAY ) ) {
                fheroes2::Copy( sf, 0, 0, display, dstx, dsty, sf.width(), sf.height() );

                for ( size_t i = 0; i < pzl.size(); ++i ) {
                    const fheroes2::Sprite & piece = Assets::getImage( ICN::PUZZLE, static_cast<uint32_t>( i ) );

                    uint8_t pieceAlpha = 255;
                    if ( pzl.test( i ) )
                        pieceAlpha = static_cast<uint8_t>( alpha );

                    fheroes2::AlphaBlit( piece, display, dstx + piece.x() - fheroes2::borderWidthPx, dsty + piece.y() - fheroes2::borderWidthPx, pieceAlpha );
                }

                if ( drawControlPanel ) {
                    display.render( ( *drawControlPanel )() );
                }

                display.render( { dstx, dsty, sf.width(), sf.height() } );

                if ( alpha <= 0 ) {
                    break;
                }

                alpha -= 10;
                assert( alpha >= 0 );
            }
        }

        return false;
    }

    void ShowStandardDialog( const Puzzle & pzl, const fheroes2::Image & sf )
    {
        fheroes2::Display & display = fheroes2::Display::instance();

        const bool isEvilInterface = Settings::Get().isEvilInterfaceEnabled();

        // Puzzle map is called only for the Adventure Map, not Editor.
        Interface::AdventureMap & adventureMapInterface = Interface::AdventureMap::Get();
        const fheroes2::Rect & radarArea = adventureMapInterface.getRadar().GetArea();

        fheroes2::ImageRestorer back( display, fheroes2::borderWidthPx, fheroes2::borderWidthPx, sf.width(), sf.height() );
        fheroes2::ImageRestorer radarRestorer( display, radarArea.x, radarArea.y, radarArea.width, radarArea.height );

        fheroes2::fadeOutDisplay( back.rect(), false );

        fheroes2::Copy( Assets::getImage( ( isEvilInterface ? ICN::EVIWPUZL : ICN::VIEWPUZL ), 0 ), 0, 0, display, radarArea );
        display.updateNextRenderRoi( radarArea );

        const int exitButtonIcnID = ( isEvilInterface ? ICN::BUTTON_SMALL_EXIT_EVIL : ICN::BUTTON_SMALL_EXIT_GOOD );
        fheroes2::Button buttonExit( radarArea.x + 32, radarArea.y + radarArea.height - 37, exitButtonIcnID, 0, 1 );
        buttonExit.setPosition( radarArea.x + ( radarArea.width - buttonExit.area().width ) / 2, buttonExit.area().y );
        fheroes2::addGradientShadow( Assets::getImage( exitButtonIcnID, 0 ), display, buttonExit.area().getPosition(), { -5, 5 } );

        buttonExit.draw();

        drawPuzzle( pzl, sf, fheroes2::borderWidthPx, fheroes2::borderWidthPx );

        display.updateNextRenderRoi( radarArea );

        fheroes2::fadeInDisplay( back.rect(), false );

        const bool earlyExit = revealPuzzle( pzl, sf, fheroes2::borderWidthPx, fheroes2::borderWidthPx, buttonExit );

        LocalEvent & le = LocalEvent::Get();

        while ( !earlyExit && le.HandleEvents() ) {
            buttonExit.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonExit.area() ) );
            if ( le.MouseClickLeft( buttonExit.area() ) || Game::HotKeyCloseWindow() ) {
                break;
            }

            if ( le.isMouseRightButtonPressedInArea( buttonExit.area() ) ) {
                fheroes2::showStandardTextMessage( _( "Exit" ), _( "Exit this menu." ), 0 );
            }
        }

        // Fade from puzzle map to adventure map.
        fheroes2::fadeOutDisplay( back.rect(), false );
        back.restore();
        radarRestorer.restore();
        display.updateNextRenderRoi( radarArea );
        fheroes2::fadeInDisplay( back.rect(), false );

        adventureMapInterface.getGameArea().SetUpdateCursor();
    }

    void ShowExtendedDialog( const Puzzle & pzl, const fheroes2::Image & sf )
    {
        fheroes2::Display & display = fheroes2::Display::instance();

        // Puzzle map is called only for the Adventure Map, not Editor.
        Interface::AdventureMap & adventureMapInterface = Interface::AdventureMap::Get();
        Interface::GameArea & gameArea = adventureMapInterface.getGameArea();
        const fheroes2::Rect & gameAreaRoi = gameArea.GetROI();
        const Interface::Radar & radar = adventureMapInterface.getRadar();
        const fheroes2::Rect & radarArea = radar.GetArea();

        const fheroes2::ImageRestorer radarRestorer( display, radarArea.x, radarArea.y, radarArea.width, radarArea.height );

        const fheroes2::StandardWindow border( gameAreaRoi.x + ( gameAreaRoi.width - sf.width() ) / 2, gameAreaRoi.y + ( gameAreaRoi.height - sf.height() ) / 2,
                                               sf.width(), sf.height(), false );

        const fheroes2::Rect & puzzleArea = border.activeArea();

        fheroes2::Image background( puzzleArea.width, puzzleArea.height );

        const Settings & conf = Settings::Get();
        const bool isEvilInterface = conf.isEvilInterfaceEnabled();
        const bool isHideInterface = conf.isHideInterfaceEnabled();

        if ( isEvilInterface ) {
            background.fill( fheroes2::GetColorId( 80, 80, 80 ) );
        }
        else {
            background.fill( fheroes2::GetColorId( 128, 64, 32 ) );
        }

        fheroes2::Copy( background, 0, 0, display, puzzleArea );

        const int exitButtonIcnID = ( isEvilInterface ? ICN::BUTTON_SMALL_EXIT_EVIL : ICN::BUTTON_SMALL_EXIT_GOOD );
        fheroes2::Button buttonExit( radarArea.x + 32, radarArea.y + radarArea.height - 37, exitButtonIcnID, 0, 1 );
        buttonExit.setPosition( radarArea.x + ( radarArea.width - buttonExit.area().width ) / 2, buttonExit.area().y );
        fheroes2::addGradientShadow( Assets::getImage( exitButtonIcnID, 0 ), display, buttonExit.area().getPosition(), { -5, 5 } );

        const fheroes2::Rect & radarRect = radar.GetRect();

        const std::function<fheroes2::Rect()> drawControlPanel = [&display, isEvilInterface, isHideInterface, &radarRect, &radarArea, &buttonExit, exitButtonIcnID]() {
            if ( isHideInterface ) {
                Dialog::FrameBorder::RenderRegular( radarRect );
            }

            fheroes2::Copy( Assets::getImage( ( isEvilInterface ? ICN::EVIWPUZL : ICN::VIEWPUZL ), 0 ), 0, 0, display, radarArea );
            display.updateNextRenderRoi( radarArea );

            buttonExit.draw();
            fheroes2::addGradientShadow( Assets::getImage( exitButtonIcnID, 0 ), display, buttonExit.area().getPosition(), { -5, 5 } );

            return radarRect;
        };

        drawPuzzle( pzl, sf, puzzleArea.x, puzzleArea.y );
        drawControlPanel();

        display.updateNextRenderRoi( border.totalArea() );
        fheroes2::fadeInDisplay( border.activeArea(), true );

        const bool earlyExit = revealPuzzle( pzl, sf, puzzleArea.x, puzzleArea.y, buttonExit, isHideInterface ? &drawControlPanel : nullptr );

        LocalEvent & le = LocalEvent::Get();

        while ( le.HandleEvents() && !earlyExit ) {
            buttonExit.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonExit.area() ) );
            if ( le.MouseClickLeft( buttonExit.area() ) || Game::HotKeyCloseWindow() ) {
                break;
            }

            if ( le.isMouseRightButtonPressedInArea( buttonExit.area() ) ) {
                fheroes2::showStandardTextMessage( _( "Exit" ), _( "Exit this menu." ), 0 );
            }
        }

        fheroes2::fadeOutDisplay( border.activeArea(), true );

        gameArea.SetUpdateCursor();
    }

#if defined( TARGET_NINTENDO_3DS )
    void Show3DSDialog( const Puzzle & pzl, const fheroes2::Image & sf )
    {
        fheroes2::Display & display = fheroes2::Display::instance();
        fheroes2::ImageRestorer screenRestorer( display, 0, 0, display.width(), display.height() );
        const fheroes2::Scope3DSNativeDialog nativeScope( true );
        fheroes2::set3DSDialogDimBackground( false );
        fheroes2::set3DSDialogCancelable( true );
        fheroes2::set3DSDialogCustomNav( true );

        fheroes2::Image composite( sf.width(), sf.height() );
        composite._disableTransformLayer();

        const auto buildComposite = [&]( const int alpha ) {
            fheroes2::Copy( sf, 0, 0, composite, 0, 0, sf.width(), sf.height() );
            if ( IS_DEVEL() ) {
                return;
            }
            for ( size_t i = 0; i < pzl.size(); ++i ) {
                const fheroes2::Sprite & piece = Assets::getImage( ICN::PUZZLE, static_cast<uint32_t>( i ) );
                const uint8_t pieceAlpha = pzl.test( i ) ? static_cast<uint8_t>( alpha ) : 255;
                fheroes2::AlphaBlit( piece, composite, piece.x() - fheroes2::borderWidthPx, piece.y() - fheroes2::borderWidthPx, pieceAlpha );
            }
        };

        bool panMode = false;
        int32_t panX = std::max<int32_t>( 0, ( sf.width() - 400 ) / 2 );
        int32_t panY = std::max<int32_t>( 0, ( sf.height() - 240 ) / 2 );

        const auto drawTop = [&]() {
            fheroes2::Fill( display, 0, 0, 400, 240, 0 );
            if ( !panMode ) {
                fheroes2::drawFittedSprite3DS( composite, display, { 0, 0, 400, 240 } );
            }
            else {
                const int32_t maxPanX = std::max<int32_t>( 0, composite.width() - 400 );
                const int32_t maxPanY = std::max<int32_t>( 0, composite.height() - 240 );
                panX = std::clamp<int32_t>( panX, 0, maxPanX );
                panY = std::clamp<int32_t>( panY, 0, maxPanY );
                const int32_t dstX = ( composite.width() < 400 ) ? ( 400 - composite.width() ) / 2 : 0;
                const int32_t dstY = ( composite.height() < 240 ) ? ( 240 - composite.height() ) / 2 : 0;
                const int32_t copyW = std::min<int32_t>( 400 - dstX, composite.width() - panX );
                const int32_t copyH = std::min<int32_t>( 240 - dstY, composite.height() - panY );
                if ( copyW > 0 && copyH > 0 ) {
                    fheroes2::Copy( composite, panX, panY, display, dstX, dstY, copyW, copyH );
                }
            }
        };

        fheroes2::ButtonSprite btnZoom = fheroes2::make3DSButton( _( "View: 1:1 Pan" ), { 44, 240 + 136, 232, 30 } );
        fheroes2::ButtonSprite btnExit = fheroes2::make3DSButton( _( "Exit" ), { 86, 240 + 178, 148, 30 } );
        int pressedBtn = -1;

        const auto drawBottom = [&]() {
            fheroes2::draw3DSPanel( { 0, 240, 320, 240 }, _( "Puzzle Map" ) );
            const size_t revealed = IS_DEVEL() ? pzl.size() : pzl.count();
            const std::string progress = std::string( _( "Pieces Revealed: " ) ) + std::to_string( revealed ) + " / " + std::to_string( pzl.size() );
            const fheroes2::Text progTxt( progress, fheroes2::FontType::normalYellow() );
            progTxt.draw( ( 320 - progTxt.width() ) / 2, 240 + 44, display );

            const fheroes2::Rect bar{ 36, 240 + 68, 248, 16 };
            fheroes2::Fill( display, bar.x, bar.y, bar.width, bar.height, fheroes2::GetColorId( 0x24, 0x14, 0x0A ) );
            const int32_t fillW = pzl.size() > 0 ? static_cast<int32_t>( static_cast<size_t>( bar.width - 2 ) * revealed / pzl.size() ) : 0;
            if ( fillW > 0 ) {
                fheroes2::Fill( display, bar.x + 1, bar.y + 1, fillW, bar.height - 2, fheroes2::GetColorId( 0xE8, 0xC4, 0x58 ) );
            }
            fheroes2::DrawRect( display, bar, fheroes2::GetColorId( 0x8C, 0x62, 0x28 ) );

            const fheroes2::Text hint( panMode ? _( "Use Circle Pad or D-Pad to pan the map." ) : _( "Visit Obelisks to uncover the Ultimate Artifact." ),
                                       fheroes2::FontType::smallWhite() );
            hint.draw( 24, 240 + 96, 272, display );

            btnZoom = fheroes2::make3DSButton( panMode ? _( "View: Fit Full Map" ) : _( "View: 1:1 Pan" ), { 44, 240 + 136, 232, 30 } );
            fheroes2::set3DSDialogFocus( nullptr );
            if ( pressedBtn == 0 ) {
                btnZoom.press();
            }
            else {
                btnZoom.release();
            }
            btnZoom.draw();
            if ( pressedBtn == 1 ) {
                btnExit.press();
            }
            else {
                btnExit.release();
            }
            btnExit.draw();
        };

        buildComposite( IS_DEVEL() ? 0 : 250 );
        drawTop();
        drawBottom();
        display.render();

        LocalEvent & le = LocalEvent::Get();
        le.reset();

        if ( !IS_DEVEL() ) {
            const std::vector<Game::DelayType> delayTypes = { Game::DelayType::PUZZLE_FADE_DELAY };
            Game::passAnimationDelay( Game::DelayType::PUZZLE_FADE_DELAY );
            int alpha = 250;
            while ( alpha >= 0 && le.HandleEvents( Game::isDelayNeeded( delayTypes ) ) ) {
                const uint32_t down = hidKeysDown();
                if ( down & ( KEY_A | KEY_B | KEY_X | KEY_TOUCH ) ) {
                    buildComposite( 0 );
                    drawTop();
                    display.render();
                    break;
                }
                if ( Game::validateAnimationDelay( Game::DelayType::PUZZLE_FADE_DELAY ) ) {
                    buildComposite( alpha );
                    drawTop();
                    display.render();
                    if ( alpha <= 0 ) {
                        break;
                    }
                    alpha -= 10;
                }
            }
        }

        fheroes2::Time frameTimer;
        while ( le.HandleEvents() ) {
            const double dt = std::clamp( frameTimer.getS(), 0.001, 0.05 );
            frameTimer.reset();

            const uint32_t down = hidKeysDown();
            const uint32_t held = hidKeysHeld();
            circlePosition cpad{};
            hidCircleRead( &cpad );

            bool topDirty = false;
            bool bottomDirty = false;
            bool exitNow = false;

            if ( down & ( KEY_B | KEY_SELECT ) ) {
                exitNow = true;
            }
            else if ( down & ( KEY_X | KEY_L | KEY_R ) ) {
                panMode = !panMode;
                topDirty = true;
                bottomDirty = true;
            }

            if ( !exitNow && panMode ) {
                double dx = 0.0;
                double dy = 0.0;
                if ( std::abs( cpad.dx ) > 20 ) {
                    dx = static_cast<double>( cpad.dx ) / 156.0;
                }
                if ( std::abs( cpad.dy ) > 20 ) {
                    dy = -static_cast<double>( cpad.dy ) / 156.0;
                }
                if ( held & KEY_DLEFT ) {
                    dx = -1.0;
                }
                if ( held & KEY_DRIGHT ) {
                    dx = 1.0;
                }
                if ( held & KEY_DUP ) {
                    dy = -1.0;
                }
                if ( held & KEY_DDOWN ) {
                    dy = 1.0;
                }
                if ( dx != 0.0 || dy != 0.0 ) {
                    const int32_t prevX = panX;
                    const int32_t prevY = panY;
                    const int32_t maxPanX = std::max<int32_t>( 0, composite.width() - 400 );
                    const int32_t maxPanY = std::max<int32_t>( 0, composite.height() - 240 );
                    panX = std::clamp<int32_t>( panX + static_cast<int32_t>( std::lround( dx * 220.0 * dt ) ), 0, maxPanX );
                    panY = std::clamp<int32_t>( panY + static_cast<int32_t>( std::lround( dy * 220.0 * dt ) ), 0, maxPanY );
                    if ( panX != prevX || panY != prevY ) {
                        topDirty = true;
                    }
                }
            }

            if ( !exitNow ) {
                if ( down & KEY_TOUCH ) {
                    touchPosition tp{};
                    hidTouchRead( &tp );
                    const fheroes2::Point pt( tp.px, tp.py + 240 );
                    if ( btnZoom.area() & pt ) {
                        pressedBtn = 0;
                        bottomDirty = true;
                    }
                    else if ( btnExit.area() & pt ) {
                        pressedBtn = 1;
                        bottomDirty = true;
                    }
                }
                else if ( !( held & KEY_TOUCH ) && pressedBtn >= 0 ) {
                    const int action = pressedBtn;
                    pressedBtn = -1;
                    if ( action == 0 ) {
                        panMode = !panMode;
                        topDirty = true;
                        bottomDirty = true;
                    }
                    else if ( action == 1 ) {
                        exitNow = true;
                    }
                }
            }

            if ( exitNow ) {
                break;
            }
            if ( topDirty ) {
                drawTop();
            }
            if ( bottomDirty ) {
                drawBottom();
            }
            if ( topDirty || bottomDirty ) {
                display.render();
            }
        }

        screenRestorer.restore();
        display.render();
        Interface::AdventureMap::Get().getGameArea().SetUpdateCursor();
    }
#endif
}

Puzzle::Puzzle()
{
    Rand::Shuffle( zone1_order );
    Rand::Shuffle( zone2_order );
    Rand::Shuffle( zone3_order );
    Rand::Shuffle( zone4_order );
}

Puzzle & Puzzle::operator=( const char * str )
{
    while ( str && *str ) {
        *this <<= 1;
        if ( *str == 0x31 )
            set( 0 );
        ++str;
    }

    return *this;
}

void Puzzle::Update( uint32_t open_obelisk, uint32_t total_obelisk )
{
    const uint32_t open_puzzle = open_obelisk * numOfPuzzleTiles / total_obelisk;
    size_t need_puzzle = open_puzzle > count() ? open_puzzle - count() : 0;

    if ( need_puzzle && ClosedTilesExists( *this, zone1_order ) )
        ZoneOpenFirstTiles( *this, need_puzzle, zone1_order );

    if ( need_puzzle && ClosedTilesExists( *this, zone2_order ) )
        ZoneOpenFirstTiles( *this, need_puzzle, zone2_order );

    if ( need_puzzle && ClosedTilesExists( *this, zone3_order ) )
        ZoneOpenFirstTiles( *this, need_puzzle, zone3_order );

    if ( need_puzzle && ClosedTilesExists( *this, zone4_order ) )
        ZoneOpenFirstTiles( *this, need_puzzle, zone4_order );
}

void Puzzle::ShowMapsDialog() const
{
    const fheroes2::Image & sf = world.GetUltimateArtifact().GetPuzzleMapSurface();
    if ( sf.empty() )
        return;

    const fheroes2::Display & display = fheroes2::Display::instance();

    // Set the cursor image. After this dialog the Game Area will be shown, so it does not require a cursor restorer.
    Cursor::Get().SetThemes( Cursor::POINTER );

    // restore the original music on exit
    const AudioManager::MusicRestorer musicRestorer;

    AudioManager::PlayMusic( MUS::PUZZLE, Music::PlaybackMode::PLAY_ONCE );

#if defined( TARGET_NINTENDO_3DS )
    Show3DSDialog( *this, sf );
    return;
#endif

    if ( display.isDefaultSize() && !Settings::Get().isHideInterfaceEnabled() ) {
        ShowStandardDialog( *this, sf );
    }
    else {
        ShowExtendedDialog( *this, sf );
    }
}

OStreamBase & operator<<( OStreamBase & stream, const Puzzle & pzl )
{
    stream << pzl.to_string<char, std::char_traits<char>, std::allocator<char>>();

    stream << static_cast<uint8_t>( pzl.zone1_order.size() );
    for ( const uint8_t tile : pzl.zone1_order ) {
        stream << tile;
    }

    stream << static_cast<uint8_t>( pzl.zone2_order.size() );
    for ( const uint8_t tile : pzl.zone2_order ) {
        stream << tile;
    }

    stream << static_cast<uint8_t>( pzl.zone3_order.size() );
    for ( const uint8_t tile : pzl.zone3_order ) {
        stream << tile;
    }

    stream << static_cast<uint8_t>( pzl.zone4_order.size() );
    for ( const uint8_t tile : pzl.zone4_order ) {
        stream << tile;
    }

    return stream;
}

IStreamBase & operator>>( IStreamBase & stream, Puzzle & pzl )
{
    std::string str;

    stream >> str;
    pzl = str.c_str();

    uint8_t size{ 0 };

    stream >> size;
    pzl.zone1_order.resize( size );
    for ( uint8_t i = 0; i < size; ++i ) {
        stream >> pzl.zone1_order[i];
    }

    stream >> size;
    pzl.zone2_order.resize( size );
    for ( uint8_t i = 0; i < size; ++i ) {
        stream >> pzl.zone2_order[i];
    }

    stream >> size;
    pzl.zone3_order.resize( size );
    for ( uint8_t i = 0; i < size; ++i ) {
        stream >> pzl.zone3_order[i];
    }

    stream >> size;
    pzl.zone4_order.resize( size );
    for ( uint8_t i = 0; i < size; ++i ) {
        stream >> pzl.zone4_order[i];
    }

    return stream;
}
