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
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "castle.h"
#include "color.h"
#include "cursor.h"
#include "dialog.h" // IWYU pragma: associated
#include "game.h"
#include "game_assets.h"
#include "game_hotkeys.h"
#include "heroes.h"
#include "heroes_base.h"
#include "icn.h"
#include "image.h"
#include "kingdom.h"
#include "localevent.h"
#include "math_base.h"
#include "monster.h"
#include "mp2.h"
#include "players.h"
#include "resource.h"
#include "screen.h"
#include "settings.h"
#include "translations.h"
#include "ui_button.h"
#include "ui_dialog.h"
#include "ui_text.h"
#include "ui_tool.h"
#include "ui_window.h"
#include "world.h"
#if defined( TARGET_NINTENDO_3DS )
#define MapEvent CtrSvcMapEvent
#include <3ds.h>
#undef MapEvent
#include <array>
#include <cmath>
#include <cstdlib>

#include "timing.h"
#include "tools.h"
#include "ui_3ds.h"
#endif

namespace
{
    struct ValueColors : std::pair<int, PlayerColorsSet>
    {
        ValueColors( int value, PlayerColorsSet colors )
            : std::pair<int, PlayerColorsSet>( value, colors )
        {}

        static bool SortValueGreat( const ValueColors & v1, const ValueColors & v2 )
        {
            return v1.first > v2.first;
        }
    };

    void UpdateValuesColors( std::vector<ValueColors> & v, const int value, const PlayerColor color )
    {
        const auto it = std::find_if( v.begin(), v.end(), [value]( const ValueColors & vc ) { return vc.first == value; } );

        if ( it == v.end() ) {
            v.emplace_back( value, static_cast<PlayerColorsSet>( color ) );
        }
        else {
            ( *it ).second |= color;
        }
    }

    void getInfo( std::vector<ValueColors> & v, const PlayerColorsVector & colors, const std::function<int( const PlayerColor )> & getValue )
    {
        // 'getValue' should contain a callable function.
        assert( getValue );

        v.clear();

        for ( const PlayerColor color : colors ) {
            UpdateValuesColors( v, getValue( color ), color );
        }

        std::sort( v.begin(), v.end(), ValueColors::SortValueGreat );
    }

    int getWoodOreValue( const PlayerColor color )
    {
        const Funds & funds = world.GetKingdom( color ).GetFunds();
        return funds.Get( Resource::WOOD ) + funds.Get( Resource::ORE );
    }

    int getGemsCrSlfMerValue( const PlayerColor color )
    {
        const Funds & funds = world.GetKingdom( color ).GetFunds();
        return funds.Get( Resource::GEMS ) + funds.Get( Resource::CRYSTAL ) + funds.Get( Resource::SULFUR ) + funds.Get( Resource::MERCURY );
    }

    void drawFlags( const std::vector<ValueColors> & v, const fheroes2::Point & pos, const int32_t step, const size_t count, fheroes2::Image & output )
    {
        const size_t flagGroups = std::min( count, v.size() );

        if ( flagGroups == 0 ) {
            return;
        }

        const int32_t sptireWidth = Assets::getImage( ICN::TOWNWIND, 22 ).width();
        const int32_t offsetY = pos.y - 4;

        for ( size_t i = 0; i < flagGroups; ++i ) {
            const PlayerColorsVector colors( v[i].second );

            int32_t offsetX = pos.x + static_cast<int32_t>( i ) * step - ( static_cast<int32_t>( colors.size() ) * sptireWidth ) / 2 + 3;

            for ( const PlayerColor color : colors ) {
                const fheroes2::Sprite & flag = Assets::getImage( ICN::TOWNWIND, 22 + Color::GetIndex( color ) );
                fheroes2::Blit( flag, output, offsetX, offsetY );
                offsetX += sptireWidth;
            }
        }
    }

    void drawHeroStats( const Heroes * hero, const int32_t offsetX, int32_t offsetY, fheroes2::Image & output )
    {
        fheroes2::Text text( _( "Att." ), fheroes2::FontType::smallWhite() );
        text.draw( offsetX, offsetY, output );
        text.set( std::to_string( hero->GetAttack() ), fheroes2::FontType::smallWhite() );
        text.draw( offsetX + 50 - text.width(), offsetY, output );

        offsetY += 11;
        text.set( _( "Def." ), fheroes2::FontType::smallWhite() );
        text.draw( offsetX, offsetY, output );
        text.set( std::to_string( hero->GetDefense() ), fheroes2::FontType::smallWhite() );
        text.draw( offsetX + 50 - text.width(), offsetY, output );

        offsetY += 11;
        text.set( _( "Power" ), fheroes2::FontType::smallWhite() );
        text.draw( offsetX, offsetY, output );
        text.set( std::to_string( hero->GetPower() ), fheroes2::FontType::smallWhite() );
        text.draw( offsetX + 50 - text.width(), offsetY, output );

        offsetY += 11;
        text.set( _( "Knowl" ), fheroes2::FontType::smallWhite() );
        text.draw( offsetX, offsetY, output );
        text.set( std::to_string( hero->GetKnowledge() ), fheroes2::FontType::smallWhite() );
        text.draw( offsetX + 50 - text.width(), offsetY, output );
    }

    void drawHeroIcons( const PlayerColorsVector & colors, const bool drawStats, const fheroes2::Point & pos, const int32_t step, const int frameIcnID,
                        fheroes2::Image & output )
    {
        int32_t offsetX = pos.x + 1;

        for ( const PlayerColor color : colors ) {
            const Heroes * hero = world.GetKingdom( color ).GetBestHero();
            if ( hero == nullptr ) {
                offsetX += step;
                continue;
            }

            const fheroes2::Sprite & window = Assets::getImage( frameIcnID, 22 );
            fheroes2::Blit( window, output, offsetX - window.width() / 2, pos.y - 4 );

            const fheroes2::Sprite & icon = hero->GetPortrait( PORT_SMALL );
            fheroes2::Copy( icon, 0, 0, output, offsetX - icon.width() / 2, pos.y, icon.width(), icon.height() );

            if ( drawStats ) {
                drawHeroStats( hero, offsetX - 26, pos.y + 34, output );
            }

            offsetX += step;
        }
    }

    void drawPersonality( const PlayerColorsVector & colors, const fheroes2::Point & pos, const int32_t step, fheroes2::Image & output )
    {
        int32_t offsetX = pos.x;

        for ( const PlayerColor color : colors ) {
            const Player * player = Players::Get( color );
            const fheroes2::Text text( player->isControlHuman() ? _( "Human" ) : player->GetPersonalityString(), fheroes2::FontType::smallWhite() );
            text.draw( offsetX - text.width() / 2, pos.y, output );

            offsetX += step;
        }
    }

    void drawBestMonsterIcons( const PlayerColorsVector & colors, const fheroes2::Point & pos, const int32_t step, fheroes2::Image & output )
    {
        int32_t offsetX = pos.x;

        for ( const PlayerColor color : colors ) {
            const Monster monster = world.GetKingdom( color ).GetStrongestMonster();
            if ( monster.isValid() ) {
                const fheroes2::Sprite & sprite = Assets::getImage( ICN::MONS32, monster.GetSpriteIndex() );
                fheroes2::Blit( sprite, output, offsetX - sprite.width() / 2, pos.y - sprite.height() / 2 );
            }

            offsetX += step;
        }
    }

    const char * getPlayerOrderString( const size_t player )
    {
        switch ( player ) {
        case 0:
            return _( "1st" );
        case 1:
            return _( "2nd" );
        case 2:
            return _( "3rd" );
        case 3:
            return _( "4th" );
        case 4:
            return _( "5th" );
        case 5:
            return _( "6th" );
        default:
            // The engine supports up to 6 players. Check your logic!
            assert( 0 );
        }

        return {};
    }
}

void Dialog::ThievesGuild( const bool oracle )
{
    // Set the cursor image.This dialog does not require a cursor restorer. It is called from other dialogs that have the same cursor
    // or from the Game Area that will set the appropriate cursor after this dialog is closed.
    Cursor::Get().SetThemes( Cursor::POINTER );

    fheroes2::Display & display = fheroes2::Display::instance();

#if defined( TARGET_NINTENDO_3DS )
    {
        fheroes2::ImageRestorer screenRestorer( display, 0, 0, display.width(), display.height() );
        const fheroes2::Scope3DSNativeDialog nativeScope( true );
        fheroes2::set3DSDialogDimBackground( false );
        fheroes2::set3DSDialogCancelable( true );
        fheroes2::set3DSDialogCustomNav( true );

        const PlayerColorsVector colors( Game::GetActualKingdomColors() );
        const uint32_t thievesGuildCount = oracle ? 0xFF : world.GetKingdom( Settings::Get().CurrentColor() ).GetCountBuilding( BUILD_THIEVESGUILD );
        const bool isEvilInterfaceTown = Settings::Get().isEvilInterfaceEnabled();

        struct GuildCategory
        {
            const char * title;
            uint32_t minGuilds;
            int kind;
        };

        const std::array<GuildCategory, 14> categories = { {
            { _( "Number of Towns" ), 1, 0 },
            { _( "Number of Castles" ), 1, 1 },
            { _( "Number of Heroes" ), 1, 2 },
            { _( "Gold in Treasury" ), 2, 3 },
            { _( "Wood & Ore" ), 2, 4 },
            { _( "Gems, Cr, Slf & Mer" ), 3, 5 },
            { _( "Obelisks Found" ), 3, 6 },
            { _( "Artifacts" ), 4, 7 },
            { _( "Total Army Strength" ), 4, 8 },
            { _( "Income" ), 5, 9 },
            { _( "Best Hero" ), 1, 10 },
            { _( "Best Hero Stats" ), 2, 11 },
            { _( "Personality" ), 3, 12 },
            { _( "Best Monster" ), 4, 13 },
        } };

        const uint8_t colorCardBg = fheroes2::GetColorId( 0x24, 0x14, 0x0A );
        const uint8_t colorSelBg = fheroes2::GetColorId( 0x4E, 0x2F, 0x14 );
        const uint8_t colorGold = fheroes2::GetColorId( 0xE8, 0xC4, 0x58 );
        const uint8_t colorBronze = fheroes2::GetColorId( 0x8C, 0x62, 0x28 );

        constexpr int32_t listX = 16;
        constexpr int32_t listY = 240 + 36;
        constexpr int32_t listW = 272;
        constexpr int32_t listH = 144;
        constexpr int32_t rowH = 24;
        constexpr int32_t visibleRows = 6;

        int32_t sel = 0;
        int32_t scrollIdx = 0;
        int32_t maxScrollIdx = std::max<int32_t>( 0, static_cast<int32_t>( categories.size() ) - visibleRows );
        bool pressedExit = false;

        fheroes2::ButtonSprite btnExit = fheroes2::make3DSButton( _( "Exit" ), { 96, 240 + 194, 128, 28 } );
        fheroes2::set3DSDialogFocus( nullptr );

        const auto ensureVisible = [&]() {
            if ( sel < scrollIdx ) {
                scrollIdx = sel;
            }
            else if ( sel >= scrollIdx + visibleRows ) {
                scrollIdx = sel - visibleRows + 1;
            }
            scrollIdx = std::clamp<int32_t>( scrollIdx, 0, maxScrollIdx );
        };

        const auto drawTop = [&]() {
            const GuildCategory & cat = categories[static_cast<size_t>( sel )];
            fheroes2::draw3DSPanel( { 0, 0, 400, 240 }, cat.title );

            if ( thievesGuildCount < cat.minGuilds ) {
                std::string msg = _( "Requires %{count} Thieves' Guilds to reveal this information." );
                StringReplace( msg, "%{count}", std::to_string( cat.minGuilds ) );
                const fheroes2::Text lockTxt( std::move( msg ), fheroes2::FontType::normalWhite() );
                lockTxt.draw( 24, 96, 352, display );
                return;
            }

            if ( cat.kind <= 9 ) {
                std::vector<ValueColors> ranked;
                switch ( cat.kind ) {
                case 0:
                    getInfo( ranked, colors, []( const PlayerColor c ) { return static_cast<int>( world.GetKingdom( c ).GetCountTown() ); } );
                    break;
                case 1:
                    getInfo( ranked, colors, []( const PlayerColor c ) { return static_cast<int>( world.GetKingdom( c ).GetCountCastle() ); } );
                    break;
                case 2:
                    getInfo( ranked, colors, []( const PlayerColor c ) { return static_cast<int>( world.GetKingdom( c ).GetHeroes().size() ); } );
                    break;
                case 3:
                    getInfo( ranked, colors, []( const PlayerColor c ) { return world.GetKingdom( c ).GetFunds().Get( Resource::GOLD ); } );
                    break;
                case 4:
                    getInfo( ranked, colors, getWoodOreValue );
                    break;
                case 5:
                    getInfo( ranked, colors, getGemsCrSlfMerValue );
                    break;
                case 6:
                    getInfo( ranked, colors, []( const PlayerColor c ) { return static_cast<int>( world.GetKingdom( c ).CountVisitedObjects( MP2::OBJ_OBELISK ) ); } );
                    break;
                case 7:
                    getInfo( ranked, colors, []( const PlayerColor c ) { return static_cast<int>( world.GetKingdom( c ).GetCountArtifacts() ); } );
                    break;
                case 8:
                    getInfo( ranked, colors, []( const PlayerColor c ) { return static_cast<int>( world.GetKingdom( c ).GetArmiesStrength() ); } );
                    break;
                case 9:
                    getInfo( ranked, colors, []( const PlayerColor c ) { return world.GetKingdom( c ).GetIncome().gold; } );
                    break;
                default:
                    break;
                }

                const size_t rowsToDraw = std::min<size_t>( 6, ranked.size() );
                for ( size_t i = 0; i < rowsToDraw; ++i ) {
                    const fheroes2::Rect rowRect{ 18, 40 + static_cast<int32_t>( i ) * 30, 364, 26 };
                    fheroes2::Fill( display, rowRect.x, rowRect.y, rowRect.width, rowRect.height, colorCardBg );
                    fheroes2::DrawRect( display, rowRect, i == 0 ? colorGold : colorBronze );

                    const fheroes2::Text rankTxt( getPlayerOrderString( i ), fheroes2::FontType::normalYellow() );
                    rankTxt.draw( rowRect.x + 8, rowRect.y + 6, display );

                    const PlayerColorsVector tiedColors( ranked[i].second );
                    int32_t flagX = rowRect.x + 50;
                    std::string names;
                    for ( size_t j = 0; j < tiedColors.size(); ++j ) {
                        const PlayerColor c = tiedColors[j];
                        const fheroes2::Sprite & flag = Assets::getImage( ICN::TOWNWIND, 22 + Color::GetIndex( c ) );
                        fheroes2::Blit( flag, display, flagX, rowRect.y + ( rowRect.height - flag.height() ) / 2 );
                        flagX += flag.width() + 3;
                        if ( !names.empty() ) {
                            names += ", ";
                        }
                        names += Color::String( c );
                    }
                    fheroes2::Text namesTxt( std::move( names ), fheroes2::FontType::normalWhite() );
                    const int32_t maxNamesW = rowRect.x + rowRect.width - flagX - 10;
                    if ( namesTxt.width() > maxNamesW && maxNamesW > 16 ) {
                        namesTxt.fitToOneRow( maxNamesW );
                    }
                    namesTxt.draw( flagX + 4, rowRect.y + 6, display );
                }
            }
            else {
                const int frameIcnID = isEvilInterfaceTown ? ICN::LOCATORE : ICN::LOCATORS;
                for ( size_t i = 0; i < colors.size() && i < 6; ++i ) {
                    const PlayerColor c = colors[i];
                    const int32_t col = static_cast<int32_t>( i % 2 );
                    const int32_t row = static_cast<int32_t>( i / 2 );
                    const fheroes2::Rect card{ 16 + col * 188, 40 + row * 62, 180, 56 };
                    fheroes2::Fill( display, card.x, card.y, card.width, card.height, colorCardBg );
                    fheroes2::DrawRect( display, card, colorBronze );

                    const fheroes2::Sprite & flag = Assets::getImage( ICN::TOWNWIND, 22 + Color::GetIndex( c ) );
                    fheroes2::Blit( flag, display, card.x + 6, card.y + 4 );
                    const fheroes2::Text cName( Color::String( c ), fheroes2::FontType::smallYellow() );
                    cName.draw( card.x + 10 + flag.width(), card.y + 5, display );

                    const Kingdom & kingdom = world.GetKingdom( c );
                    if ( cat.kind == 10 || cat.kind == 11 ) {
                        const Heroes * hero = kingdom.GetBestHero();
                        if ( hero == nullptr ) {
                            const fheroes2::Text noneTxt( _( "None" ), fheroes2::FontType::smallWhite() );
                            noneTxt.draw( card.x + 10, card.y + 28, display );
                        }
                        else {
                            const fheroes2::Sprite & port = hero->GetPortrait( PORT_SMALL );
                            fheroes2::drawFittedSprite3DS( port, display, { card.x + 6, card.y + 22, 34, 28 } );
                            const fheroes2::Sprite & frame = Assets::getImage( frameIcnID, 22 );
                            (void)frame;
                            if ( cat.kind == 10 ) {
                                fheroes2::Text hName( hero->GetName(), fheroes2::FontType::normalWhite() );
                                if ( hName.width() > card.width - 50 ) {
                                    hName.fitToOneRow( card.width - 50 );
                                }
                                hName.draw( card.x + 44, card.y + 29, display );
                            }
                            else {
                                const std::string stats1 = "A:" + std::to_string( hero->GetAttack() ) + "  D:" + std::to_string( hero->GetDefense() );
                                const std::string stats2 = "P:" + std::to_string( hero->GetPower() ) + "  K:" + std::to_string( hero->GetKnowledge() );
                                fheroes2::Text( stats1, fheroes2::FontType::smallWhite() ).draw( card.x + 46, card.y + 23, display );
                                fheroes2::Text( stats2, fheroes2::FontType::smallWhite() ).draw( card.x + 46, card.y + 37, display );
                            }
                        }
                    }
                    else if ( cat.kind == 12 ) {
                        const Player * player = Players::Get( c );
                        fheroes2::Text pTxt( player && player->isControlHuman() ? _( "Human" ) : ( player ? player->GetPersonalityString() : _( "Unknown" ) ),
                                             fheroes2::FontType::normalWhite() );
                        if ( pTxt.width() > card.width - 16 ) {
                            pTxt.fitToOneRow( card.width - 16 );
                        }
                        pTxt.draw( card.x + 8, card.y + 30, display );
                    }
                    else if ( cat.kind == 13 ) {
                        const Monster monster = kingdom.GetStrongestMonster();
                        if ( !monster.isValid() ) {
                            const fheroes2::Text noneTxt( _( "None" ), fheroes2::FontType::smallWhite() );
                            noneTxt.draw( card.x + 10, card.y + 28, display );
                        }
                        else {
                            const fheroes2::Sprite & mSpr = Assets::getImage( ICN::MONS32, monster.GetSpriteIndex() );
                            fheroes2::drawFittedSprite3DS( mSpr, display, { card.x + 6, card.y + 20, 34, 30 } );
                            fheroes2::Text mName( monster.GetName(), fheroes2::FontType::smallWhite() );
                            if ( mName.width() > card.width - 48 ) {
                                mName.fitToOneRow( card.width - 48 );
                            }
                            mName.draw( card.x + 44, card.y + 30, display );
                        }
                    }
                }
            }
        };

        const auto drawBottom = [&]() {
            fheroes2::draw3DSPanel( { 0, 240, 320, 240 }, oracle ? _( "Oracle" ) : _( "Thieves' Guild" ) );
            fheroes2::Fill( display, listX - 1, listY - 1, listW + 2, listH + 2, colorCardBg );
            fheroes2::DrawRect( display, { listX - 1, listY - 1, listW + 2, listH + 2 }, colorBronze );

            for ( int32_t i = 0; i < visibleRows; ++i ) {
                const int32_t idx = scrollIdx + i;
                if ( idx >= static_cast<int32_t>( categories.size() ) ) {
                    break;
                }
                const fheroes2::Rect rowRect{ listX, listY + i * rowH, listW, rowH };
                const bool isSel = ( idx == sel );
                const bool locked = thievesGuildCount < categories[static_cast<size_t>( idx )].minGuilds;
                fheroes2::Fill( display, rowRect.x, rowRect.y, rowRect.width, rowRect.height, isSel ? colorSelBg : colorCardBg );
                if ( isSel ) {
                    fheroes2::DrawRect( display, rowRect, colorGold );
                }
                std::string label = categories[static_cast<size_t>( idx )].title;
                if ( locked ) {
                    label += " (Locked)";
                }
                fheroes2::Text txt( std::move( label ), locked ? fheroes2::FontType::smallWhite()
                                                                : ( isSel ? fheroes2::FontType::normalYellow() : fheroes2::FontType::normalWhite() ) );
                if ( txt.width() > listW - 14 ) {
                    txt.fitToOneRow( listW - 14 );
                }
                txt.draw( rowRect.x + 6, rowRect.y + ( rowH - txt.height() ) / 2 + 1, display );
            }

            if ( maxScrollIdx > 0 ) {
                fheroes2::draw3DSScrollbar( display, { 294, listY, 10, listH }, scrollIdx, maxScrollIdx, visibleRows, static_cast<int32_t>( categories.size() ) );
            }
            if ( pressedExit ) {
                btnExit.press();
            }
            else {
                btnExit.release();
            }
            btnExit.draw();
        };

        ensureVisible();
        drawTop();
        drawBottom();
        display.render();

        fheroes2::Time frameTimer;
        int prevDir = 0;
        double dirRepeat = 0.0;
        LocalEvent & le = LocalEvent::Get();
        le.reset();

        while ( le.HandleEvents() ) {
            const double dt = std::clamp( frameTimer.getS(), 0.001, 0.05 );
            frameTimer.reset();

            const uint32_t down = hidKeysDown();
            const uint32_t held = hidKeysHeld();
            circlePosition cpad{};
            hidCircleRead( &cpad );

            bool dirty = false;
            bool exitNow = false;

            if ( down & ( KEY_B | KEY_SELECT ) ) {
                exitNow = true;
            }
            else if ( down & KEY_L ) {
                const int32_t next = std::max<int32_t>( 0, sel - visibleRows );
                if ( next != sel ) {
                    sel = next;
                    ensureVisible();
                    dirty = true;
                }
            }
            else if ( down & KEY_R ) {
                const int32_t next = std::min<int32_t>( static_cast<int32_t>( categories.size() ) - 1, sel + visibleRows );
                if ( next != sel ) {
                    sel = next;
                    ensureVisible();
                    dirty = true;
                }
            }

            const int dpadDir = static_cast<int>( ( held & KEY_DDOWN ) != 0 ) - static_cast<int>( ( held & KEY_DUP ) != 0 );
            const int stickDir = ( cpad.dy > 60 ) ? -1 : ( ( cpad.dy < -60 ) ? 1 : 0 );
            const int dir = dpadDir ? dpadDir : stickDir;
            if ( dir != 0 ) {
                dirRepeat += dt;
                if ( dir != prevDir || dirRepeat >= 0.22 ) {
                    const int32_t next = std::clamp<int32_t>( sel + dir, 0, static_cast<int32_t>( categories.size() ) - 1 );
                    if ( next != sel ) {
                        sel = next;
                        ensureVisible();
                        dirty = true;
                    }
                    dirRepeat = ( dir == prevDir ) ? 0.12 : 0.0;
                }
            }
            else {
                dirRepeat = 0.0;
            }
            prevDir = dir;

            if ( down & KEY_TOUCH ) {
                touchPosition tp{};
                hidTouchRead( &tp );
                const fheroes2::Point pt( tp.px, tp.py + 240 );
                if ( btnExit.area() & pt ) {
                    pressedExit = true;
                    dirty = true;
                }
                else if ( pt.x >= listX && pt.x < listX + listW && pt.y >= listY && pt.y < listY + listH ) {
                    const int32_t idx = scrollIdx + ( pt.y - listY ) / rowH;
                    if ( idx >= 0 && idx < static_cast<int32_t>( categories.size() ) && idx != sel ) {
                        sel = idx;
                        ensureVisible();
                        dirty = true;
                    }
                }
            }
            else if ( !( held & KEY_TOUCH ) && pressedExit ) {
                pressedExit = false;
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
        return;
    }
#endif

    fheroes2::Rect dialogRoi;
    fheroes2::Rect dialogWithShadowRoi;
    std::unique_ptr<fheroes2::StandardWindow> background;
    std::unique_ptr<fheroes2::ImageRestorer> restorer;

    if ( oracle ) {
        // We open a new dialog window for the Oracle.
        background = std::make_unique<fheroes2::StandardWindow>( fheroes2::Display::DEFAULT_WIDTH, fheroes2::Display::DEFAULT_HEIGHT, false );
        dialogRoi = background->activeArea();
        dialogWithShadowRoi = background->totalArea();
    }
    else {
        // The Thieves Guild dialog is opened from the castle dialog. We do not need to make a new dialog window.
        dialogRoi = { ( display.width() - fheroes2::Display::DEFAULT_WIDTH ) / 2, ( display.height() - fheroes2::Display::DEFAULT_HEIGHT ) / 2,
                      fheroes2::Display::DEFAULT_WIDTH, fheroes2::Display::DEFAULT_HEIGHT };
        restorer = std::make_unique<fheroes2::ImageRestorer>( display, dialogRoi.x, dialogRoi.y, dialogRoi.width, dialogRoi.height );
    }



    // Fade-out game screen only for 640x480 resolution and if 'renderBackgroundDialog' is false (we are replacing image in already opened dialog).
    const bool isDefaultScreenSize = display.isDefaultSize();
    if ( isDefaultScreenSize || !oracle ) {
        fheroes2::fadeOutDisplay( dialogRoi, !isDefaultScreenSize );
    }

    const bool isEvilInterfaceTown = Settings::Get().isEvilInterfaceEnabled();

    const fheroes2::Sprite & backgroundSprite = Assets::getImage( isEvilInterfaceTown ? ICN::STONEBAK_EVIL : ICN::STONEBAK, 0 );
    fheroes2::Copy( backgroundSprite, 0, 0, display, dialogRoi.x, dialogRoi.y, backgroundSprite.width(), backgroundSprite.height() );

    const uint32_t thievesGuildCount = oracle ? 0xFF : world.GetKingdom( Settings::Get().CurrentColor() ).GetCountBuilding( BUILD_THIEVESGUILD );

    std::vector<ValueColors> valuesForPlayerColors;
    const PlayerColorsVector colors( Game::GetActualKingdomColors() );
    const size_t playersCount = colors.size();
    valuesForPlayerColors.reserve( playersCount );
    const int32_t textOffsetX = dialogRoi.x + 207;
    const int32_t startOffsetX = dialogRoi.x + 264;
    const int32_t stepX = 68;
    fheroes2::Text text;
    fheroes2::Point offset( startOffsetX, dialogRoi.y + 3 );

    for ( size_t player = 0; player < playersCount; ++player ) {
        text.set( getPlayerOrderString( player ), fheroes2::FontType::normalWhite() );
        text.draw( offset.x - text.width() / 2, offset.y, display );
        offset.x += stepX;
    }

    // Status bar.
    const int32_t exitWidth = Assets::getImage( ICN::BUTTON_GUILDWELL_EXIT, 0 ).width();
    const int32_t bottomBarOffsetY = 461;

    const fheroes2::Sprite & bottomBar = Assets::getImage( ICN::SMALLBAR, 0 );
    const int32_t barHeight = bottomBar.height();
    offset.y = dialogRoi.y + bottomBarOffsetY;

    // ICN::SMALLBAR image's first column contains all black pixels. This should not be drawn.
    fheroes2::Copy( bottomBar, 1, 0, display, dialogRoi.x, offset.y, fheroes2::Display::DEFAULT_WIDTH / 2, barHeight );
    fheroes2::Copy( bottomBar, bottomBar.width() - fheroes2::Display::DEFAULT_WIDTH / 2 + exitWidth - 1, 0, display, dialogRoi.x + fheroes2::Display::DEFAULT_WIDTH / 2,
                    offset.y, fheroes2::Display::DEFAULT_WIDTH / 2 - exitWidth + 1, barHeight );

    // Exit button.
    offset.x = dialogRoi.x + fheroes2::Display::DEFAULT_WIDTH - exitWidth;
    fheroes2::Button buttonExit( offset.x, offset.y, ICN::BUTTON_GUILDWELL_EXIT, 0, 1 );

    // Text on status bar.
    text.set( oracle ? _( "Oracle: Player Rankings" ) : _( "Thieves' Guild: Player Rankings" ), fheroes2::FontType::normalWhite() );
    offset.x = dialogRoi.x + ( fheroes2::Display::DEFAULT_WIDTH - exitWidth - text.width() ) / 2;
    text.draw( offset.x, dialogRoi.y + 464, display );

    text.set( _( "Number of Towns:" ), fheroes2::FontType::normalWhite() );
    offset.y = dialogRoi.y + 31;
    text.draw( textOffsetX - text.width(), offset.y, display );

    offset.x = startOffsetX;
    getInfo( valuesForPlayerColors, colors, []( const PlayerColor color ) { return static_cast<int>( world.GetKingdom( color ).GetCountTown() ); } );
    drawFlags( valuesForPlayerColors, offset, stepX, playersCount, display );

    text.set( _( "Number of Castles:" ), fheroes2::FontType::normalWhite() );
    offset.y += 24;
    text.draw( textOffsetX - text.width(), offset.y, display );

    getInfo( valuesForPlayerColors, colors, []( const PlayerColor color ) { return static_cast<int>( world.GetKingdom( color ).GetCountCastle() ); } );
    drawFlags( valuesForPlayerColors, offset, stepX, playersCount, display );

    text.set( _( "Number of Heroes:" ), fheroes2::FontType::normalWhite() );
    offset.y += 24;
    text.draw( textOffsetX - text.width(), offset.y, display );

    getInfo( valuesForPlayerColors, colors, []( const PlayerColor color ) { return static_cast<int>( world.GetKingdom( color ).GetHeroes().size() ); } );
    drawFlags( valuesForPlayerColors, offset, stepX, playersCount, display );

    text.set( _( "Gold in Treasury:" ), fheroes2::FontType::normalWhite() );
    offset.y += 24;
    text.draw( textOffsetX - text.width(), offset.y, display );

    if ( thievesGuildCount > 1 ) {
        getInfo( valuesForPlayerColors, colors, []( const PlayerColor color ) { return world.GetKingdom( color ).GetFunds().Get( Resource::GOLD ); } );
        drawFlags( valuesForPlayerColors, offset, stepX, playersCount, display );
    }

    text.set( _( "Wood & Ore:" ), fheroes2::FontType::normalWhite() );
    offset.y += 24;
    text.draw( textOffsetX - text.width(), offset.y, display );

    if ( thievesGuildCount > 1 ) {
        getInfo( valuesForPlayerColors, colors, getWoodOreValue );
        drawFlags( valuesForPlayerColors, offset, stepX, playersCount, display );
    }

    text.set( _( "Gems, Cr, Slf & Mer:" ), fheroes2::FontType::normalWhite() );
    offset.y += 24;
    text.draw( textOffsetX - text.width(), offset.y, display );

    if ( thievesGuildCount > 2 ) {
        getInfo( valuesForPlayerColors, colors, getGemsCrSlfMerValue );
        drawFlags( valuesForPlayerColors, offset, stepX, playersCount, display );
    }

    text.set( _( "Obelisks Found:" ), fheroes2::FontType::normalWhite() );
    offset.y += 24;
    text.draw( textOffsetX - text.width(), offset.y, display );

    if ( thievesGuildCount > 2 ) {
        getInfo( valuesForPlayerColors, colors,
                 []( const PlayerColor color ) { return static_cast<int>( world.GetKingdom( color ).CountVisitedObjects( MP2::OBJ_OBELISK ) ); } );
        drawFlags( valuesForPlayerColors, offset, stepX, playersCount, display );
    }

    text.set( _( "Artifacts:" ), fheroes2::FontType::normalWhite() );
    offset.y += 24;
    text.draw( textOffsetX - text.width(), offset.y, display );

    if ( thievesGuildCount > 3 ) {
        getInfo( valuesForPlayerColors, colors, []( const PlayerColor color ) { return static_cast<int>( world.GetKingdom( color ).GetCountArtifacts() ); } );
        drawFlags( valuesForPlayerColors, offset, stepX, playersCount, display );
    }

    text.set( _( "Total Army Strength:" ), fheroes2::FontType::normalWhite() );
    offset.y += 24;
    text.draw( textOffsetX - text.width(), offset.y, display );

    if ( thievesGuildCount > 3 ) {
        getInfo( valuesForPlayerColors, colors, []( const PlayerColor color ) { return static_cast<int>( world.GetKingdom( color ).GetArmiesStrength() ); } );
        drawFlags( valuesForPlayerColors, offset, stepX, playersCount, display );
    }

    text.set( _( "Income:" ), fheroes2::FontType::normalWhite() );
    offset.y += 24;
    text.draw( textOffsetX - text.width(), offset.y, display );

    if ( thievesGuildCount > 4 ) {
        getInfo( valuesForPlayerColors, colors, []( const PlayerColor color ) { return world.GetKingdom( color ).GetIncome().gold; } );
        drawFlags( valuesForPlayerColors, offset, stepX, playersCount, display );
    }

    // Render color's names for each player.
    offset.y += 24;
    bool shiftVertically = false;
    for ( const PlayerColor color : colors ) {
        text.set( Color::String( color ), fheroes2::FontType::normalWhite() );
        text.draw( offset.x - text.width() / 2, shiftVertically ? ( offset.y + 15 ) : offset.y, display );
        offset.x += stepX;
        shiftVertically = !shiftVertically;
    }

    text.set( _( "Best Hero:" ), fheroes2::FontType::normalWhite() );
    offset.y += 38;
    text.draw( textOffsetX - text.width(), offset.y, display );

    offset.x = startOffsetX;
    offset.y -= 4;
    const int frameIcnID = isEvilInterfaceTown ? ICN::LOCATORE : ICN::LOCATORS;
    drawHeroIcons( colors, thievesGuildCount > 1, offset, stepX, frameIcnID, display );

    text.set( _( "Best Hero Stats:" ), fheroes2::FontType::normalWhite() );
    offset.y += 47;
    text.draw( textOffsetX - text.width(), offset.y, display );

    text.set( _( "Personality:" ), fheroes2::FontType::normalWhite() );
    offset.y += 42;
    text.draw( textOffsetX - text.width(), offset.y, display );

    offset.y += 3;
    if ( thievesGuildCount > 2 ) {
        drawPersonality( colors, offset, stepX, display );
    }

    text.set( _( "Best Monster:" ), fheroes2::FontType::normalWhite() );
    offset.y += 32;
    text.draw( textOffsetX - text.width(), offset.y, display );

    offset.y += text.height() / 2;
    if ( thievesGuildCount > 3 ) {
        drawBestMonsterIcons( colors, offset, stepX, display );
    }

    buttonExit.draw();

    // Fade-in thieves guild dialog.
    if ( oracle && !isDefaultScreenSize ) {
        // We need to expand the ROI for the next render to properly render window borders and shadow.
        display.updateNextRenderRoi( dialogWithShadowRoi );
    }

    // Use half fade if game resolution is not 640x480.
    fheroes2::fadeInDisplay( dialogRoi, !isDefaultScreenSize );

    LocalEvent & le = LocalEvent::Get();

    while ( le.HandleEvents() ) {
        buttonExit.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonExit.area() ) );

        if ( le.MouseClickLeft( buttonExit.area() ) || Game::HotKeyCloseWindow() ) {
            break;
        }
        if ( le.isMouseRightButtonPressedInArea( buttonExit.area() ) ) {
            fheroes2::showStandardTextMessage( _( "Exit" ), _( "Exit this menu." ), Dialog::ZERO );
        }
    }

    // Fade-out dialog.
    fheroes2::fadeOutDisplay( dialogRoi, !isDefaultScreenSize );

    if ( oracle ) {
        // Fade-in game screen only for 640x480 resolution.
        if ( isDefaultScreenSize ) {
            Game::setDisplayFadeIn();
        }
        else {
            display.updateNextRenderRoi( dialogWithShadowRoi );
        }
    }
    else {
        restorer->restore();
        fheroes2::fadeInDisplay( dialogRoi, !isDefaultScreenSize );
    }
}
