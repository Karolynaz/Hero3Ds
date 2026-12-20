/***************************************************************************
 *   fheroes2: https://github.com/ihhub/fheroes2                           *
 *   Copyright (C) 2019 - 2026                                             *
 *                                                                         *
 *   Free Heroes2 Engine: http://sourceforge.net/projects/fheroes2         *
 *   Copyright (C) 2011 by Andrey Afletdinov <fheroes2@gmail.com>          *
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

#include "battle_only.h"

#include <cassert>
#include <cstddef>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "army_bar.h"
#include "army_troop.h"
#include "battle.h"
#include "color.h"
#include "cursor.h"
#include "dialog.h"
#include "dialog_selectitems.h"
#include "game_assets.h"
#include "game_hotkeys.h"
#include "heroes.h"
#include "heroes_base.h"
#include "heroes_indicator.h"
#include "icn.h"
#include "image.h"
#include "localevent.h"
#include "monster.h"
#include "pal.h"
#include "race.h"
#include "rand.h"
#include "screen.h"
#include "settings.h"
#include "skill.h"
#include "skill_bar.h"
#include "spell_book.h"
#include "til.h"
#include "tools.h"
#include "translations.h"
#include "ui_button.h"
#include "ui_dialog.h"
#include "ui_text.h"
#include "ui_window.h"
#include "world.h"
#if defined( TARGET_NINTENDO_3DS )
#define MapEvent CtrSvcMapEvent
#include <3ds.h>
#undef MapEvent
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "timing.h"
#include "ui_3ds.h"
#endif

namespace
{
    const std::array<PlayerColor, 2> playerColor{ PlayerColor::BLUE, PlayerColor::RED };
    const std::array<int32_t, 2> moraleAndLuckOffsetX{ 34, 571 };
    const std::array<int32_t, 2> armyOffsetX{ 36, 381 };

    constexpr fheroes2::Size terrainIconSize{ 32, 32 };

    const std::array<fheroes2::Rect, 2> primarySkillArea{ fheroes2::Rect{ 216, 51, 34, 133 }, fheroes2::Rect{ 389, 51, 34, 133 } };
    const std::array<fheroes2::Rect, 2> secondarySkillArea{ fheroes2::Rect{ 22, 199, 265, 34 }, fheroes2::Rect{ 353, 199, 265, 34 } };
    const std::array<fheroes2::Rect, 2> artifactArea{ fheroes2::Rect{ 23, 347, 250, 70 }, fheroes2::Rect{ 367, 347, 250, 70 } };

    const Troop defaultMonster{ Monster::PEASANT, 100 };

    const fheroes2::Rect primarySkillTextRoi{ 262, 61, 115, 109 };
    const fheroes2::Rect titleTextRoi{ 72, 26, 496, 19 };

    constexpr fheroes2::Rect defendingHeroTypeCheckboxArea{ 616, 422, 19, 19 };
    constexpr int32_t defendingHeroTypeNameMaxWidth{ 342 };

    const std::array<fheroes2::Rect, 2> heroPortraitArea{ fheroes2::Rect{ 88, 66, 111, 105 }, fheroes2::Rect{ 440, 66, 111, 105 } };
    const std::array<fheroes2::Rect, 2> heroPortraitInternalArea{ fheroes2::Rect{ 93, 72, 101, 93 }, fheroes2::Rect{ 445, 72, 101, 93 } };

    const fheroes2::Point shadowOffset{ -5, 5 };

    void prepareBackround( fheroes2::Image & output, const fheroes2::Point offset, const bool isEvilInterface )
    {
        const auto & heroMeetingImage = Assets::getImage( ICN::SWAPWIN, 0 );

        // Render hero portrait area.
        for ( const fheroes2::Rect & area : heroPortraitArea ) {
            fheroes2::Blit( heroMeetingImage, area.x, area.y, output, area.x + offset.x, area.y + offset.y, area.width, area.height );
        }

        // Render dialog's title.
        fheroes2::Blit( heroMeetingImage, titleTextRoi.x, titleTextRoi.y, output, titleTextRoi.x + offset.x, titleTextRoi.y + offset.y, titleTextRoi.width,
                        titleTextRoi.height );
        if ( isEvilInterface ) {
            fheroes2::ApplyPalette( output, titleTextRoi.x + offset.x, titleTextRoi.y + offset.y, output, titleTextRoi.x + offset.x, titleTextRoi.y + offset.y,
                                    titleTextRoi.width, titleTextRoi.height, PAL::GetPalette( PAL::PaletteType::GOOD_TO_EVIL_INTERFACE ) );
        }

        // Shadow generation requires an input image. We know that the image has no transparent pixels.
        // So, instead of cropping an image we just create 'fake' black images because it's faster to do.
        fheroes2::Sprite tempImage( heroPortraitArea[0].width, heroPortraitArea[0].height );
        tempImage.fill( 0 );

        for ( const fheroes2::Rect & area : heroPortraitArea ) {
            fheroes2::addGradientShadow( tempImage, output, { area.x + offset.x, area.y + offset.y }, shadowOffset );
        }

        tempImage.resize( titleTextRoi.width, titleTextRoi.height );
        tempImage.fill( 0 );

        fheroes2::addGradientShadow( tempImage, output, { titleTextRoi.x + offset.x, titleTextRoi.y + offset.y }, shadowOffset );
    }

    int32_t getMaxDefendingHeroAreaWidth()
    {
        const fheroes2::Sprite & cell = Assets::getImage( ICN::CELLWIN, 1 );
        fheroes2::Text text( _( "Human" ), fheroes2::FontType::smallWhite() );
        text.fitToOneRow( defendingHeroTypeNameMaxWidth );

        return cell.width() + 5 + text.width();
    }

    void renderDefendingHeroTypeUI( const int heroType, const fheroes2::Point offset, const bool isEvilInterface, fheroes2::Image & output )
    {
        const fheroes2::Sprite & cell = Assets::getImage( ICN::CELLWIN, 1 );

        fheroes2::Blit( cell, output, offset.x, offset.y );
        if ( ( heroType & CONTROL_HUMAN ) == CONTROL_HUMAN ) {
            const fheroes2::Sprite & mark = Assets::getImage( ICN::CELLWIN, 2 );
            fheroes2::Blit( mark, output, offset.x + mark.x(), offset.y + mark.y() );
        }

        if ( isEvilInterface ) {
            fheroes2::ApplyPalette( output, offset.x, offset.y, output, offset.x, offset.y, cell.width(), cell.height(),
                                    PAL::GetPalette( PAL::PaletteType::GOOD_TO_EVIL_INTERFACE ) );
        }

        fheroes2::Text text( _( "Human" ), fheroes2::FontType::smallWhite() );
        text.fitToOneRow( defendingHeroTypeNameMaxWidth );
        text.draw( offset.x + cell.width() + 5, offset.y + 5, output );
    }

    void renderTerrain( const fheroes2::Point offset, const int32_t terrainType, fheroes2::Image & output )
    {
        const fheroes2::Text text{ _( "Terrain" ), fheroes2::FontType::smallWhite() };
        text.draw( offset.x + ( terrainIconSize.width + 2 - text.width() ) / 2, offset.y - 10, output );

        uint32_t imageIndex{ 0 };
        if ( terrainType == Maps::Ground::UNKNOWN ) {
            imageIndex = Maps::Ground::getRandomTerrainImageIndex( Maps::Ground::SWAMP, false );
        }
        else {
            imageIndex = Maps::Ground::getRandomTerrainImageIndex( terrainType, false );
        }

        fheroes2::DrawRect( output, { offset.x, offset.y, terrainIconSize.width + 2, terrainIconSize.height + 2 }, 113 );

        const auto & terrainSelectionSprite = Assets::getTileImage( TIL::GROUND32, imageIndex, 0 );

        fheroes2::Copy( terrainSelectionSprite, 0, 0, output, offset.x + 1, offset.y + 1, terrainIconSize.width, terrainIconSize.height );
        if ( terrainType == Maps::Ground::UNKNOWN ) {
            fheroes2::ApplyPalette( output, offset.x + 1, offset.y + 1, output, offset.x + 1, offset.y + 1, terrainIconSize.width, terrainIconSize.height,
                                    PAL::GetPalette( PAL::PaletteType::PURPLE ) );

            const fheroes2::Text unknownTerrainText{ "?", fheroes2::FontType::normalYellow() };
            unknownTerrainText.draw( offset.x + terrainIconSize.width / 2 - 4, offset.y + terrainIconSize.height / 2 - 5, output );
        }
    }

    constexpr int32_t getNextTerrain( const int32_t terrainType )
    {
        switch ( terrainType ) {
        case Maps::Ground::UNKNOWN:
            return Maps::Ground::WATER;
        case Maps::Ground::WATER:
            return Maps::Ground::GRASS;
        case Maps::Ground::GRASS:
            return Maps::Ground::SNOW;
        case Maps::Ground::SNOW:
            return Maps::Ground::SWAMP;
        case Maps::Ground::SWAMP:
            return Maps::Ground::LAVA;
        case Maps::Ground::LAVA:
            return Maps::Ground::DESERT;
        case Maps::Ground::DESERT:
            return Maps::Ground::DIRT;
        case Maps::Ground::DIRT:
            return Maps::Ground::WASTELAND;
        case Maps::Ground::WASTELAND:
            return Maps::Ground::BEACH;
        case Maps::Ground::BEACH:
            return Maps::Ground::UNKNOWN;
        default:
            // How did you end up here? Did you add a new terrain type?
            assert( 0 );
            break;
        }

        return Maps::Ground::UNKNOWN;
    }

    constexpr int32_t getPrevTerrain( const int32_t terrainType )
    {
        switch ( terrainType ) {
        case Maps::Ground::BEACH:
            return Maps::Ground::WASTELAND;
        case Maps::Ground::WASTELAND:
            return Maps::Ground::DIRT;
        case Maps::Ground::DIRT:
            return Maps::Ground::DESERT;
        case Maps::Ground::DESERT:
            return Maps::Ground::LAVA;
        case Maps::Ground::LAVA:
            return Maps::Ground::SWAMP;
        case Maps::Ground::SWAMP:
            return Maps::Ground::SNOW;
        case Maps::Ground::SNOW:
            return Maps::Ground::GRASS;
        case Maps::Ground::GRASS:
            return Maps::Ground::WATER;
        case Maps::Ground::WATER:
            return Maps::Ground::UNKNOWN;
        case Maps::Ground::UNKNOWN:
            return Maps::Ground::BEACH;
        default:
            // How did you end up here? Did you add a new terrain type?
            assert( 0 );
            break;
        }

        return Maps::Ground::UNKNOWN;
    }
}

Battle::Only::Only()
{
    armyInfo[1].armyId = 1;

    for ( auto & info : armyInfo ) {
        info.monster.GetTroop( 0 )->Set( defaultMonster );
        info.monsterBackup.Assign( info.monster );
    }

    armyInfo[0].controlType = CONTROL_HUMAN;
    armyInfo[0].player.SetControl( armyInfo[0].controlType );
    armyInfo[0].player.SetColor( playerColor[0] );

    armyInfo[1].controlType = CONTROL_AI;
    armyInfo[1].player.SetControl( armyInfo[1].controlType );
    armyInfo[1].player.SetColor( playerColor[1] );
}

bool Battle::Only::setup( const bool allowBackup, bool & resetBattleSetup )
{
    resetBattleSetup = false;

    // setup cursor
    const CursorRestorer cursorRestorer( true, Cursor::POINTER );

    fheroes2::Display & display = fheroes2::Display::instance();

    armyInfo[0].player.SetControl( armyInfo[0].controlType );
    armyInfo[1].player.SetControl( armyInfo[1].controlType );

    for ( auto & info : armyInfo ) {
        info.hero = nullptr;
        info.monster.Reset();
        info.monster.GetTroop( 0 )->Set( defaultMonster );

        if ( !_backupCompleted || !allowBackup ) {
            continue;
        }

        if ( info.isHeroPresent ) {
            info.hero = world.GetHeroes( info.heroBackup.GetID() );
            info.hero->GetSecondarySkills().FillMax( Skill::Secondary() );

            copyHero( info.heroBackup, *info.hero );
        }
        else {
            info.monster.Assign( info.monsterBackup );
        }
    }

    if ( !_backupCompleted || !allowBackup ) {
        armyInfo[0].hero = world.GetHeroes( Heroes::LORDKILBURN );
        armyInfo[0].isHeroPresent = true;

        _terrainType = Maps::Ground::UNKNOWN;
    }
    else {
        _terrainType = _backupTerrainType;
    }

#if defined( TARGET_NINTENDO_3DS )
    {
        for ( auto & info : armyInfo ) {
            if ( info.hero != nullptr ) {
                info.hero->GetSecondarySkills().FillMax( Skill::Secondary() );
                info.hero->SetSpellPoints( info.hero->GetMaxSpellPoints() );
            }
        }

        fheroes2::ImageRestorer screenRestorer( display, 0, 0, display.width(), display.height() );
        const fheroes2::Scope3DSNativeDialog nativeScope( true );
        fheroes2::set3DSDialogDimBackground( false );
        fheroes2::set3DSDialogCancelable( true );
        fheroes2::set3DSDialogCustomNav( true );

        const uint8_t colorCardBg = fheroes2::GetColorId( 0x24, 0x14, 0x0A );
        const uint8_t colorSelBg = fheroes2::GetColorId( 0x4E, 0x2F, 0x14 );
        const uint8_t colorGold = fheroes2::GetColorId( 0xE8, 0xC4, 0x58 );
        const uint8_t colorBronze = fheroes2::GetColorId( 0x8C, 0x62, 0x28 );

        int activeSide = 0;
        int32_t sel = 0;
        int32_t scrollIdx = 0;
        constexpr int32_t visibleRows = 5;
        constexpr int32_t rowH = 24;
        constexpr int32_t listX = 14;
        constexpr int32_t listY = 240 + 64;
        constexpr int32_t listW = 278;
        constexpr int32_t listH = visibleRows * rowH;

        fheroes2::ButtonSprite btnTabAtt = fheroes2::make3DSButton( _( "Attacker" ), { 14, 240 + 34, 142, 24 } );
        fheroes2::ButtonSprite btnTabDef = fheroes2::make3DSButton( _( "Defender" ), { 164, 240 + 34, 142, 24 } );
        fheroes2::ButtonSprite btnStart = fheroes2::make3DSButton( _( "Start" ), { 14, 240 + 196, 94, 28 } );
        fheroes2::ButtonSprite btnReset = fheroes2::make3DSButton( _( "Reset" ), { 113, 240 + 196, 94, 28 } );
        fheroes2::ButtonSprite btnExit = fheroes2::make3DSButton( _( "Exit" ), { 212, 240 + 196, 94, 28 } );

        const auto armiesValid = [&]() -> bool {
            const Army & a0 = armyInfo[0].hero ? armyInfo[0].hero->GetArmy() : armyInfo[0].monster;
            const Army & a1 = armyInfo[1].hero ? armyInfo[1].hero->GetArmy() : armyInfo[1].monster;
            return a0.isValid() && a1.isValid();
        };

        const auto getTerrainName = [&]() -> std::string {
            return ( _terrainType == Maps::Ground::UNKNOWN ) ? std::string( _( "Random" ) ) : std::string( Maps::Ground::String( _terrainType ) );
        };

        struct MenuEntry
        {
            std::string label;
            bool enabled;
            int action;
        };

        const auto buildMenu = [&]() -> std::vector<MenuEntry> {
            const ArmyInfo & info = armyInfo[static_cast<size_t>( activeSide )];
            const bool hasHero = ( info.hero != nullptr );
            std::vector<MenuEntry> items;
            items.push_back( { hasHero ? ( std::string( _( "Hero: " ) ) + info.hero->GetName() ) : std::string( _( "Select Hero" ) ), true, 0 } );
            if ( activeSide == 1 && hasHero ) {
                items.push_back( { _( "Clear Hero (Monsters)" ), true, 1 } );
            }
            items.push_back( { _( "Edit Army (5 Slots)" ), true, 2 } );
            items.push_back( { _( "Primary Skills" ), hasHero, 3 } );
            items.push_back( { _( "Secondary Skills" ), hasHero, 4 } );
            items.push_back( { _( "Artifacts" ), hasHero, 5 } );
            if ( activeSide == 1 && hasHero ) {
                items.push_back( { std::string( _( "Control: " ) ) + ( info.player.isControlAI() ? _( "AI" ) : _( "Human" ) ), true, 6 } );
            }
            items.push_back( { std::string( _( "Terrain: " ) ) + getTerrainName(), true, 7 } );
            return items;
        };

        const auto drawCard = [&]( const int idx, const fheroes2::Rect & card ) {
            const ArmyInfo & info = armyInfo[static_cast<size_t>( idx )];
            const bool isActive = ( idx == activeSide );
            fheroes2::Fill( display, card.x, card.y, card.width, card.height, colorCardBg );
            fheroes2::DrawRect( display, card, isActive ? colorGold : colorBronze );

            const std::string role = ( idx == 0 ) ? std::string( _( "Attacker (Human)" ) )
                                                  : ( std::string( _( "Defender (" ) ) + ( info.hero && info.player.isControlHuman() ? _( "Human)" ) : _( "AI)" ) ) );
            const fheroes2::Text roleTxt( role, fheroes2::FontType::smallYellow() );
            roleTxt.draw( card.x + 6, card.y + 4, display );

            const Army & army = info.hero ? info.hero->GetArmy() : info.monster;
            const fheroes2::Rect portRect{ card.x + 6, card.y + 20, 44, 38 };
            fheroes2::Fill( display, portRect.x, portRect.y, portRect.width, portRect.height, fheroes2::GetColorId( 14, 9, 6 ) );
            fheroes2::DrawRect( display, portRect, colorBronze );
            if ( info.hero != nullptr ) {
                const fheroes2::Sprite & port = info.hero->GetPortrait( PORT_MEDIUM );
                if ( !port.empty() ) {
                    fheroes2::drawFittedSprite3DS( port, display, { portRect.x + 1, portRect.y + 1, portRect.width - 2, portRect.height - 2 } );
                }
                fheroes2::Text nameTxt( info.hero->GetName(), fheroes2::FontType::normalWhite() );
                if ( nameTxt.width() > card.width - 60 ) {
                    nameTxt.fitToOneRow( card.width - 60 );
                }
                nameTxt.draw( card.x + 56, card.y + 19, display );
                const fheroes2::Text raceTxt( Race::String( info.hero->GetRace() ), fheroes2::FontType::smallWhite() );
                raceTxt.draw( card.x + 56, card.y + 34, display );
                const std::string stats = "A:" + std::to_string( info.hero->GetAttack() ) + " D:" + std::to_string( info.hero->GetDefense() )
                                          + " P:" + std::to_string( info.hero->GetPower() ) + " K:" + std::to_string( info.hero->GetKnowledge() );
                const fheroes2::Text statsTxt( stats, fheroes2::FontType::smallYellow() );
                statsTxt.draw( card.x + 56, card.y + 47, display );
            }
            else {
                const Troop * first = army.GetFirstValid();
                if ( first && first->isValid() ) {
                    const fheroes2::Sprite & mSpr = Assets::getImage( ICN::MONS32, first->GetSpriteIndex() );
                    fheroes2::drawFittedSprite3DS( mSpr, display, { portRect.x + 2, portRect.y + 2, portRect.width - 4, portRect.height - 4 } );
                }
                const fheroes2::Text nameTxt( _( "Monsters" ), fheroes2::FontType::normalWhite() );
                nameTxt.draw( card.x + 56, card.y + 25, display );
                const fheroes2::Text subTxt( _( "No Hero" ), fheroes2::FontType::smallWhite() );
                subTxt.draw( card.x + 56, card.y + 42, display );
            }

            fheroes2::DrawRect( display, { card.x + 6, card.y + 63, card.width - 12, 1 }, colorBronze );
            for ( size_t s = 0; s < Army::maximumTroopCount; ++s ) {
                const Troop * tr = army.GetTroop( s );
                std::string line;
                if ( tr && tr->isValid() ) {
                    line = std::to_string( tr->GetCount() ) + " " + tr->GetName();
                }
                else {
                    line = _( "(empty)" );
                }
                fheroes2::Text tTxt( std::move( line ), ( tr && tr->isValid() ) ? fheroes2::FontType::smallWhite() : fheroes2::FontType::smallWhite() );
                if ( tTxt.width() > card.width - 16 ) {
                    tTxt.fitToOneRow( card.width - 16 );
                }
                tTxt.draw( card.x + 8, card.y + 69 + static_cast<int32_t>( s ) * 15, display );
            }

            if ( info.hero != nullptr ) {
                int skillCount = 0;
                for ( const auto & sk : info.hero->GetSecondarySkills().ToVector() ) {
                    if ( sk.isValid() ) {
                        ++skillCount;
                    }
                }
                int artCount = 0;
                for ( const auto & art : info.hero->GetBagArtifacts() ) {
                    if ( art.isValid() ) {
                        ++artCount;
                    }
                }
                const std::string footer = "SP:" + std::to_string( info.hero->GetMaxSpellPoints() ) + "  Sk:" + std::to_string( skillCount )
                                           + "  Art:" + std::to_string( artCount );
                const fheroes2::Text fTxt( footer, fheroes2::FontType::smallYellow() );
                fTxt.draw( card.x + 8, card.y + 148, display );
            }
        };

        const auto drawTop = [&]() {
            fheroes2::draw3DSPanel( { 0, 0, 400, 240 }, _( "Battle Only" ) );
            drawCard( 0, { 12, 34, 184, 166 } );
            drawCard( 1, { 204, 34, 184, 166 } );

            const uint32_t imageIndex
                = Maps::Ground::getRandomTerrainImageIndex( _terrainType == Maps::Ground::UNKNOWN ? Maps::Ground::SWAMP : _terrainType, false );
            const auto & terrainSprite = Assets::getTileImage( TIL::GROUND32, imageIndex, 0 );
            fheroes2::drawFittedSprite3DS( terrainSprite, display, { 14, 205, 22, 22 } );
            fheroes2::DrawRect( display, { 13, 204, 24, 24 }, colorBronze );
            const fheroes2::Text tTxt( std::string( _( "Terrain: " ) ) + getTerrainName(), fheroes2::FontType::smallYellow() );
            tTxt.draw( 42, 211, display );

            const fheroes2::Text hint( _( "L/R: Switch Side" ), fheroes2::FontType::smallWhite() );
            hint.draw( 386 - hint.width(), 211, display );
        };

        const auto drawBottom = [&]( const std::vector<MenuEntry> & items ) {
            fheroes2::draw3DSPanel( { 0, 240, 320, 240 }, activeSide == 0 ? _( "Attacker Setup" ) : _( "Defender Setup" ) );

            fheroes2::set3DSDialogFocus( activeSide == 0 ? &btnTabAtt : &btnTabDef );
            btnTabAtt.release();
            btnTabDef.release();
            btnTabAtt.draw();
            btnTabDef.draw();

            const int32_t maxScrollIdx = std::max<int32_t>( 0, static_cast<int32_t>( items.size() ) - visibleRows );
            sel = std::clamp<int32_t>( sel, 0, std::max<int32_t>( 0, static_cast<int32_t>( items.size() ) - 1 ) );
            if ( sel < scrollIdx ) {
                scrollIdx = sel;
            }
            else if ( sel >= scrollIdx + visibleRows ) {
                scrollIdx = sel - visibleRows + 1;
            }
            scrollIdx = std::clamp<int32_t>( scrollIdx, 0, maxScrollIdx );

            fheroes2::Fill( display, listX - 1, listY - 1, listW + 2, listH + 2, colorCardBg );
            fheroes2::DrawRect( display, { listX - 1, listY - 1, listW + 2, listH + 2 }, colorBronze );

            for ( int32_t i = 0; i < visibleRows; ++i ) {
                const int32_t idx = scrollIdx + i;
                if ( idx >= static_cast<int32_t>( items.size() ) ) {
                    break;
                }
                const MenuEntry & entry = items[static_cast<size_t>( idx )];
                const fheroes2::Rect rowRect{ listX, listY + i * rowH, listW, rowH };
                const bool isSel = ( idx == sel );
                fheroes2::Fill( display, rowRect.x, rowRect.y, rowRect.width, rowRect.height, isSel ? colorSelBg : colorCardBg );
                if ( isSel ) {
                    fheroes2::DrawRect( display, rowRect, colorGold );
                }
                fheroes2::Text txt( entry.label, !entry.enabled ? fheroes2::FontType::smallWhite()
                                                 : isSel         ? fheroes2::FontType::normalYellow()
                                                                 : fheroes2::FontType::normalWhite() );
                if ( txt.width() > listW - 14 ) {
                    txt.fitToOneRow( listW - 14 );
                }
                txt.draw( rowRect.x + 6, rowRect.y + ( rowH - txt.height() ) / 2 + 1, display );
            }

            if ( maxScrollIdx > 0 ) {
                fheroes2::draw3DSScrollbar( display, { 296, listY, 10, listH }, scrollIdx, maxScrollIdx, visibleRows, static_cast<int32_t>( items.size() ) );
            }

            if ( armiesValid() ) {
                btnStart.enable();
            }
            else {
                btnStart.disable();
            }
            btnStart.draw();
            btnReset.draw();
            btnExit.draw();
        };

        auto items = buildMenu();
        drawTop();
        drawBottom( items );
        display.render();

        bool result = false;
        fheroes2::Time frameTimer;
        int prevDir = 0;
        double dirRepeat = 0.0;
        int pressedBtn = -1;
        LocalEvent & le = LocalEvent::Get();
        le.reset();

        const auto runAction = [&]( const int action ) -> bool {
            ArmyInfo & first = armyInfo[static_cast<size_t>( activeSide )];
            const ArmyInfo & second = armyInfo[static_cast<size_t>( 1 - activeSide )];

            if ( action == 0 ) {
                const int hid = Dialog::selectHeroes( first.hero ? first.hero->GetID() : Heroes::UNKNOWN );
                if ( second.hero && hid == second.hero->GetID() ) {
                    fheroes2::showStandardTextMessage( _( "Error" ), _( "Please select another hero." ), Dialog::OK );
                }
                else if ( hid != Heroes::UNKNOWN ) {
                    first.hero = world.GetHeroes( hid );
                    if ( first.hero ) {
                        first.hero->GetSecondarySkills().FillMax( Skill::Secondary() );
                        first.hero->SetSpellPoints( first.hero->GetMaxSpellPoints() );
                        first.monster.Reset();
                        first.monster.GetTroop( 0 )->Set( defaultMonster );
                    }
                }
            }
            else if ( action == 1 && activeSide == 1 ) {
                first.hero = nullptr;
                first.player.SetControl( CONTROL_AI );
                if ( !first.monster.isValid() ) {
                    first.monster.GetTroop( 0 )->Set( defaultMonster );
                }
            }
            else if ( action == 2 ) {
                Army & army = first.hero ? first.hero->GetArmy() : first.monster;
                int slotFocus = 0;
                while ( true ) {
                    std::vector<std::string> slotLabels;
                    slotLabels.reserve( Army::maximumTroopCount );
                    for ( size_t s = 0; s < Army::maximumTroopCount; ++s ) {
                        const Troop * tr = army.GetTroop( s );
                        std::string lbl = std::string( _( "Slot " ) ) + std::to_string( s + 1 ) + ": ";
                        if ( tr && tr->isValid() ) {
                            lbl += std::to_string( tr->GetCount() ) + " " + tr->GetName();
                        }
                        else {
                            lbl += _( "(empty)" );
                        }
                        slotLabels.push_back( std::move( lbl ) );
                    }
                    const int slot = fheroes2::show3DSMenu( _( "Edit Army" ), slotLabels, {}, true, _( "Select a slot to edit monster and count." ), slotFocus );
                    if ( slot < 0 ) {
                        break;
                    }
                    slotFocus = slot;
                    Troop * tr = army.GetTroop( static_cast<size_t>( slot ) );
                    if ( !tr ) {
                        continue;
                    }
                    const bool occupied = tr->isValid();
                    int editMode = 0;
                    if ( occupied ) {
                        editMode = fheroes2::show3DSMenu( tr->GetName(), { _( "Change Monster / Count" ), _( "Change Count Only" ), _( "Clear Slot" ) }, {}, true );
                        if ( editMode < 0 ) {
                            continue;
                        }
                    }
                    if ( editMode == 2 ) {
                        tr->Reset();
                        continue;
                    }
                    Monster mon = tr->isValid() ? Monster( tr->GetID() ) : Monster( Monster::PEASANT );
                    if ( editMode == 0 ) {
                        const Monster chosen = Dialog::selectMonster( mon.GetID() );
                        if ( !chosen.isValid() ) {
                            continue;
                        }
                        mon = chosen;
                    }
                    int32_t cnt = tr->isValid() ? static_cast<int32_t>( tr->GetCount() ) : 10;
                    if ( Dialog::SelectCount( mon.GetName(), 1, 65000, cnt, 1 ) ) {
                        tr->Set( mon, static_cast<uint32_t>( std::max<int32_t>( 1, cnt ) ) );
                    }
                }
            }
            else if ( action == 3 && first.hero != nullptr ) {
                int sFocus = 0;
                while ( true ) {
                    const std::vector<std::string> sLabels = {
                        std::string( _( "Attack: " ) ) + std::to_string( first.hero->getAttackBaseValue() ),
                        std::string( _( "Defense: " ) ) + std::to_string( first.hero->getDefenseBaseValue() ),
                        std::string( _( "Spell Power: " ) ) + std::to_string( first.hero->getPowerBaseValue() ),
                        std::string( _( "Knowledge: " ) ) + std::to_string( first.hero->getKnowledgeBaseValue() ),
                    };
                    const int sIdx = fheroes2::show3DSMenu( _( "Primary Skills" ), sLabels, {}, true, _( "Select a primary skill to adjust." ), sFocus );
                    if ( sIdx < 0 ) {
                        break;
                    }
                    sFocus = sIdx;
                    int32_t val = 0;
                    const char * sName = "";
                    if ( sIdx == 0 ) {
                        val = first.hero->getAttackBaseValue();
                        sName = _( "Attack" );
                    }
                    else if ( sIdx == 1 ) {
                        val = first.hero->getDefenseBaseValue();
                        sName = _( "Defense" );
                    }
                    else if ( sIdx == 2 ) {
                        val = first.hero->getPowerBaseValue();
                        sName = _( "Spell Power" );
                    }
                    else {
                        val = first.hero->getKnowledgeBaseValue();
                        sName = _( "Knowledge" );
                    }
                    if ( Dialog::SelectCount( sName, 0, 99, val, 1 ) ) {
                        if ( sIdx == 0 ) {
                            first.hero->setAttackBaseValue( val );
                        }
                        else if ( sIdx == 1 ) {
                            first.hero->setDefenseBaseValue( val );
                        }
                        else if ( sIdx == 2 ) {
                            first.hero->setPowerBaseValue( val );
                        }
                        else {
                            first.hero->setKnowledgeBaseValue( val );
                        }
                        first.hero->SetSpellPoints( first.hero->GetMaxSpellPoints() );
                    }
                }
            }
            else if ( action == 4 && first.hero != nullptr ) {
                int sFocus = 0;
                auto & vec = first.hero->GetSecondarySkills().ToVector();
                while ( true ) {
                    std::vector<std::string> sLabels;
                    sLabels.reserve( vec.size() );
                    for ( size_t s = 0; s < vec.size(); ++s ) {
                        sLabels.push_back( std::string( _( "Slot " ) ) + std::to_string( s + 1 ) + ": " + ( vec[s].isValid() ? vec[s].GetName() : _( "(empty)" ) ) );
                    }
                    const int sIdx = fheroes2::show3DSMenu( _( "Secondary Skills" ), sLabels, {}, true, _( "Select a secondary skill slot." ), sFocus );
                    if ( sIdx < 0 ) {
                        break;
                    }
                    sFocus = sIdx;
                    Skill::Secondary & slotSkill = vec[static_cast<size_t>( sIdx )];
                    int mode = 0;
                    if ( slotSkill.isValid() ) {
                        mode = fheroes2::show3DSMenu( slotSkill.GetName(), { _( "Replace Skill" ), _( "Remove Skill" ) }, {}, true );
                        if ( mode < 0 ) {
                            continue;
                        }
                    }
                    if ( mode == 1 ) {
                        slotSkill.Reset();
                    }
                    else {
                        const Skill::Secondary prev = slotSkill;
                        slotSkill.Reset();
                        const Skill::Secondary chosen = Dialog::selectSecondarySkill( *first.hero );
                        if ( chosen.isValid() ) {
                            slotSkill = chosen;
                        }
                        else {
                            slotSkill = prev;
                        }
                    }
                }
            }
            else if ( action == 5 && first.hero != nullptr ) {
                int aFocus = 0;
                auto & bag = first.hero->GetBagArtifacts();
                while ( true ) {
                    std::vector<std::string> aLabels;
                    aLabels.reserve( bag.size() );
                    for ( size_t a = 0; a < bag.size(); ++a ) {
                        aLabels.push_back( std::string( _( "Slot " ) ) + std::to_string( a + 1 ) + ": " + ( bag[a].isValid() ? bag[a].GetName() : _( "(empty)" ) ) );
                    }
                    const int aIdx = fheroes2::show3DSMenu( _( "Artifacts" ), aLabels, {}, true, _( "Select an artifact slot." ), aFocus );
                    if ( aIdx < 0 ) {
                        break;
                    }
                    aFocus = aIdx;
                    Artifact & slotArt = bag[static_cast<size_t>( aIdx )];
                    int mode = 0;
                    if ( slotArt.isValid() ) {
                        mode = fheroes2::show3DSMenu( slotArt.GetName(), { _( "Replace Artifact" ), _( "Remove Artifact" ) }, {}, true );
                        if ( mode < 0 ) {
                            continue;
                        }
                    }
                    if ( mode == 1 ) {
                        slotArt.Reset();
                    }
                    else {
                        const Artifact chosen = Dialog::selectArtifact( slotArt.GetID(), false );
                        if ( chosen.isValid() ) {
                            slotArt = chosen;
                        }
                    }
                    first.hero->SetSpellPoints( first.hero->GetMaxSpellPoints() );
                }
            }
            else if ( action == 6 && activeSide == 1 && first.hero != nullptr ) {
                first.player.SetControl( first.player.isControlAI() ? CONTROL_HUMAN : CONTROL_AI );
            }
            else if ( action == 7 ) {
                _terrainType = getNextTerrain( _terrainType );
            }

            fheroes2::set3DSDialogDimBackground( false );
            fheroes2::set3DSDialogCancelable( true );
            fheroes2::set3DSDialogCustomNav( true );
            le.reset();
            return true;
        };

        while ( le.HandleEvents() ) {
            const double dt = std::clamp( frameTimer.getS(), 0.001, 0.05 );
            frameTimer.reset();

            const uint32_t down = hidKeysDown();
            const uint32_t held = hidKeysHeld();
            circlePosition cpad{};
            hidCircleRead( &cpad );

            bool dirty = false;
            bool exitLoop = false;

            if ( down & KEY_B ) {
                break;
            }
            if ( ( down & KEY_START ) && armiesValid() ) {
                result = true;
                break;
            }
            if ( down & KEY_L ) {
                if ( activeSide != 0 ) {
                    activeSide = 0;
                    sel = 0;
                    scrollIdx = 0;
                    dirty = true;
                }
            }
            else if ( down & KEY_R ) {
                if ( activeSide != 1 ) {
                    activeSide = 1;
                    sel = 0;
                    scrollIdx = 0;
                    dirty = true;
                }
            }
            else if ( down & KEY_A ) {
                if ( sel >= 0 && static_cast<size_t>( sel ) < items.size() && items[static_cast<size_t>( sel )].enabled ) {
                    dirty = runAction( items[static_cast<size_t>( sel )].action );
                }
            }
            else if ( ( down & KEY_DLEFT ) && sel >= 0 && static_cast<size_t>( sel ) < items.size() && items[static_cast<size_t>( sel )].action == 7 ) {
                _terrainType = getPrevTerrain( _terrainType );
                dirty = true;
            }
            else if ( ( down & KEY_DRIGHT ) && sel >= 0 && static_cast<size_t>( sel ) < items.size() && items[static_cast<size_t>( sel )].action == 7 ) {
                _terrainType = getNextTerrain( _terrainType );
                dirty = true;
            }

            const int dpadDir = static_cast<int>( ( held & KEY_DDOWN ) != 0 ) - static_cast<int>( ( held & KEY_DUP ) != 0 );
            const int stickDir = ( cpad.dy > 60 ) ? -1 : ( ( cpad.dy < -60 ) ? 1 : 0 );
            const int dir = dpadDir ? dpadDir : stickDir;
            if ( dir != 0 ) {
                dirRepeat += dt;
                if ( dir != prevDir || dirRepeat >= 0.22 ) {
                    const int32_t next = std::clamp<int32_t>( sel + dir, 0, std::max<int32_t>( 0, static_cast<int32_t>( items.size() ) - 1 ) );
                    if ( next != sel ) {
                        sel = next;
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
                if ( btnTabAtt.area() & pt ) {
                    if ( activeSide != 0 ) {
                        activeSide = 0;
                        sel = 0;
                        scrollIdx = 0;
                        dirty = true;
                    }
                }
                else if ( btnTabDef.area() & pt ) {
                    if ( activeSide != 1 ) {
                        activeSide = 1;
                        sel = 0;
                        scrollIdx = 0;
                        dirty = true;
                    }
                }
                else if ( btnStart.isEnabled() && ( btnStart.area() & pt ) ) {
                    pressedBtn = 0;
                }
                else if ( btnReset.area() & pt ) {
                    pressedBtn = 1;
                }
                else if ( btnExit.area() & pt ) {
                    pressedBtn = 2;
                }
                else if ( pt.x >= listX && pt.x < listX + listW && pt.y >= listY && pt.y < listY + listH ) {
                    const int32_t idx = scrollIdx + ( pt.y - listY ) / rowH;
                    if ( idx >= 0 && idx < static_cast<int32_t>( items.size() ) ) {
                        if ( idx == sel && items[static_cast<size_t>( idx )].enabled ) {
                            dirty = runAction( items[static_cast<size_t>( idx )].action );
                        }
                        else {
                            sel = idx;
                            dirty = true;
                        }
                    }
                }
            }
            else if ( !( held & KEY_TOUCH ) && pressedBtn >= 0 ) {
                const int action = pressedBtn;
                pressedBtn = -1;
                if ( action == 0 && armiesValid() ) {
                    result = true;
                    exitLoop = true;
                }
                else if ( action == 1 ) {
                    resetBattleSetup = true;
                    result = true;
                    exitLoop = true;
                }
                else if ( action == 2 ) {
                    result = false;
                    exitLoop = true;
                }
            }

            if ( exitLoop ) {
                break;
            }

            if ( dirty ) {
                items = buildMenu();
                drawTop();
                drawBottom( items );
                display.render();
            }
        }

        screenRestorer.restore();
        display.render();
        return result;
    }
#endif

    const fheroes2::StandardWindow frameborder( fheroes2::Display::DEFAULT_WIDTH, fheroes2::Display::DEFAULT_HEIGHT, true, display );

    const fheroes2::Point windowOffset( frameborder.activeArea().x, frameborder.activeArea().y );

    const fheroes2::Text dialogTitle( _( "Battle Only" ), fheroes2::FontType::normalYellow() );
    dialogTitle.drawInRoi( windowOffset.x + ( frameborder.activeArea().width - dialogTitle.width() ) / 2, windowOffset.y + 7, display, frameborder.activeArea() );

    for ( size_t i = 0; i < armyInfo.size(); ++i ) {
        armyInfo[i].portraitRoi = { windowOffset.x + heroPortraitInternalArea[i].x, windowOffset.y + heroPortraitInternalArea[i].y, heroPortraitInternalArea[i].width,
                                    heroPortraitInternalArea[i].height };
    }

    const bool isEvilInterface = Settings::Get().isEvilInterfaceEnabled();
    prepareBackround( display, windowOffset, isEvilInterface );

    fheroes2::ImageRestorer primaryTextRoiRestorer( display, windowOffset.x + primarySkillTextRoi.x, windowOffset.y + primarySkillTextRoi.y, primarySkillTextRoi.width,
                                                    primarySkillTextRoi.height );
    fheroes2::ImageRestorer titleRoiRestorer( display, windowOffset.x + titleTextRoi.x, windowOffset.y + titleTextRoi.y, titleTextRoi.width, titleTextRoi.height );

    redrawOpponents( windowOffset );
    redrawOpponentsStats( windowOffset );

    for ( auto & info : armyInfo ) {
        if ( info.hero != nullptr ) {
            info.hero->GetSecondarySkills().FillMax( Skill::Secondary() );

            updateHero( info, windowOffset );
        }
        else {
            info.ui.army = std::make_unique<ArmyBar>( &info.monster, true, false, true );
            info.ui.army->setTableSize( { 5, 1 } );
            info.ui.army->setRenderingOffset( { windowOffset.x + armyOffsetX[info.armyId], windowOffset.y + 267 } );
            info.ui.army->setInBetweenItemsOffset( { 2, 0 } );
        }

        info.ui.redraw( display );
    }

    const int32_t heroTypeAreaWidth = getMaxDefendingHeroAreaWidth();
    const fheroes2::Rect defendingHeroTypeRoi{ defendingHeroTypeCheckboxArea.x + windowOffset.x - heroTypeAreaWidth, defendingHeroTypeCheckboxArea.y + windowOffset.y,
                                               heroTypeAreaWidth, defendingHeroTypeCheckboxArea.height };

    if ( armyInfo[1].hero != nullptr ) {
        renderDefendingHeroTypeUI( armyInfo[1].player.GetControl(), defendingHeroTypeRoi.getPosition(), isEvilInterface, display );
    }

    const int32_t buttonResetIcn = ( isEvilInterface ? ICN::BUTTON_RESET_EVIL : ICN::BUTTON_RESET_GOOD );
    const int32_t buttonStartIcn = ( isEvilInterface ? ICN::BUTTON_START_EVIL : ICN::BUTTON_START_GOOD );
    const int32_t buttonExitIcn = ( isEvilInterface ? ICN::BUTTON_SMALL_EXIT_EVIL : ICN::BUTTON_SMALL_EXIT_GOOD );

    constexpr int32_t buttonYOffset{ 446 };
    fheroes2::Button buttonReset( windowOffset.x + 30, windowOffset.y + buttonYOffset, buttonResetIcn, 0, 1 );
    fheroes2::Button buttonStart( windowOffset.x + 178, windowOffset.y + buttonYOffset, buttonStartIcn, 0, 1 );
    fheroes2::Button buttonExit( windowOffset.x + 366, windowOffset.y + buttonYOffset, buttonExitIcn, 0, 1 );

    fheroes2::addGradientShadow( Assets::getImage( buttonResetIcn, 0 ), display, buttonReset.area().getPosition(), shadowOffset );
    fheroes2::addGradientShadow( Assets::getImage( buttonStartIcn, 0 ), display, buttonStart.area().getPosition(), shadowOffset );
    fheroes2::addGradientShadow( Assets::getImage( buttonExitIcn, 0 ), display, buttonExit.area().getPosition(), shadowOffset );

    auto updateStartButton = [&buttonStart]( const Army & first, const Army & second ) {
        const bool isArmyValid = ( first.isValid() && second.isValid() );
        if ( isArmyValid && !buttonStart.isEnabled() ) {
            buttonStart.enable();
            buttonStart.draw();
            return true;
        }

        if ( !isArmyValid && buttonStart.isEnabled() ) {
            buttonStart.disable();
            buttonStart.draw();
            return true;
        }

        return false;
    };

    buttonStart.draw();
    buttonExit.draw();
    buttonReset.draw();

    const fheroes2::Rect terrainArea{ windowOffset.x + 306, windowOffset.y + 272, terrainIconSize.width, terrainIconSize.height };
    renderTerrain( terrainArea.getPosition(), _terrainType, display );

    display.render();

    bool result = false;

    bool renderAttackingHeroType{ false };

    LocalEvent & le = LocalEvent::Get();
    while ( le.HandleEvents() ) {
        bool updateSpellPoints = false;
        bool needRender = false;
        bool needRedrawOpponentsStats = false;
        bool needRedrawControlInfo = false;

        if ( buttonStart.isEnabled() ) {
            buttonStart.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonStart.area() ) );
        }
        if ( buttonExit.isEnabled() ) {
            buttonExit.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonExit.area() ) );
        }
        if ( buttonReset.isEnabled() ) {
            buttonReset.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonReset.area() ) );
        }

        if ( buttonStart.isEnabled() && ( le.MouseClickLeft( buttonStart.area() ) || Game::HotKeyPressEvent( Game::HotKeyEvent::DEFAULT_OKAY ) ) ) {
            result = true;

            break;
        }
        if ( le.MouseClickLeft( buttonReset.area() ) ) {
            resetBattleSetup = true;
            result = true;

            break;
        }

        if ( le.MouseClickLeft( buttonExit.area() ) || Game::HotKeyPressEvent( Game::HotKeyEvent::DEFAULT_CANCEL ) ) {
            break;
        }

        if ( le.isMouseRightButtonPressedInArea( buttonStart.area() ) ) {
            fheroes2::showStandardTextMessage( _( "Start" ), _( "Start the battle." ), 0 );
        }
        else if ( le.isMouseRightButtonPressedInArea( buttonExit.area() ) ) {
            fheroes2::showStandardTextMessage( _( "Exit" ), _( "Exit this menu." ), 0 );
        }
        else if ( le.isMouseRightButtonPressedInArea( buttonReset.area() ) ) {
            fheroes2::showStandardTextMessage( _( "Reset" ), _( "Reset to default settings." ), 0 );
        }
        else if ( le.isMouseRightButtonPressedInArea( terrainArea ) ) {
            if ( _terrainType == Maps::Ground::UNKNOWN ) {
                fheroes2::showStandardTextMessage( _( "Terrain" ), _( "The battle will take place on a randomly selected terrain. Click to change the terrain type." ),
                                                   0 );
            }
            else {
                std::string message = _( "The battle will take place on %{terrain-type} terrain. Click to change the terrain type." );
                StringReplace( message, "%{terrain-type}", StringLower( Maps::Ground::String( _terrainType ) ) );
                fheroes2::showStandardTextMessage( _( "Terrain" ), std::move( message ), 0 );
            }
        }

        if ( le.MouseClickLeft( terrainArea ) || le.isMouseWheelDownInArea( terrainArea ) ) {
            _terrainType = getNextTerrain( _terrainType );
            renderTerrain( terrainArea.getPosition(), _terrainType, display );
            needRender = true;
        }
        else if ( le.isMouseWheelUpInArea( terrainArea ) ) {
            _terrainType = getPrevTerrain( _terrainType );
            renderTerrain( terrainArea.getPosition(), _terrainType, display );
            needRender = true;
        }

        for ( const auto & [firstId, secondId] : { std::pair<int32_t, int32_t>( 0, 1 ), std::pair<int32_t, int32_t>( 1, 0 ) } ) {
            ArmyInfo & first = armyInfo[firstId];
            const ArmyInfo & second = armyInfo[secondId];

            if ( le.MouseClickLeft( first.portraitRoi ) ) {
                const int hid = Dialog::selectHeroes( first.hero ? first.hero->GetID() : Heroes::UNKNOWN );
                if ( second.hero && hid == second.hero->GetID() ) {
                    fheroes2::showStandardTextMessage( _( "Error" ), _( "Please select another hero." ), Dialog::OK );
                }
                else if ( Heroes::UNKNOWN != hid ) {
                    first.hero = world.GetHeroes( hid );

                    if ( first.hero ) {
                        first.hero->GetSecondarySkills().FillMax( Skill::Secondary() );
                    }

                    updateHero( first, windowOffset );

                    needRender = needRender || updateStartButton( first.monster, second.monster );
                }

                titleRoiRestorer.restore();
                redrawOpponents( windowOffset );

                first.needRedraw = true;
                needRedrawOpponentsStats = true;

                // User can not click two hero portraits at the same time so we can break the loop.
                break;
            }

            if ( le.isMouseRightButtonPressedInArea( first.portraitRoi ) ) {
                fheroes2::showStandardTextMessage( _( "Hero" ), _( "Click to select a hero." ), Dialog::ZERO );

                // User can not click two hero portraits at the same time so we can break the loop.
                break;
            }
        }

        if ( !renderAttackingHeroType && armyInfo[1].hero != nullptr ) {
            needRedrawControlInfo = true;
            renderAttackingHeroType = true;
        }

        for ( const auto & [firstId, secondId] : { std::pair<int32_t, int32_t>{ 0, 1 }, std::pair<int32_t, int32_t>{ 1, 0 } } ) {
            const ArmyUI & firstUI = armyInfo[firstId].ui;
            const ArmyUI & secondUI = armyInfo[secondId].ui;

            if ( firstUI.army != nullptr && le.isMouseCursorPosInArea( firstUI.army->GetArea() ) && firstUI.army->QueueEventProcessing() ) {
                if ( firstUI.artifact != nullptr && firstUI.artifact->isSelected() ) {
                    firstUI.artifact->ResetSelected();
                }

                if ( secondUI.artifact != nullptr && secondUI.artifact->isSelected() ) {
                    secondUI.artifact->ResetSelected();
                }

                if ( secondUI.army != nullptr && secondUI.army->isSelected() ) {
                    secondUI.army->ResetSelected();
                }

                armyInfo[firstId].needRedraw = true;

                needRender = needRender || updateStartButton( armyInfo[firstId].monster, armyInfo[secondId].monster );
            }
            else if ( firstUI.artifact != nullptr && le.isMouseCursorPosInArea( firstUI.artifact->GetArea() ) && firstUI.artifact->QueueEventProcessing() ) {
                if ( firstUI.army != nullptr && firstUI.army->isSelected() ) {
                    firstUI.army->ResetSelected();
                }

                if ( secondUI.artifact != nullptr && secondUI.artifact->isSelected() ) {
                    secondUI.artifact->ResetSelected();
                }

                if ( secondUI.army != nullptr && secondUI.army->isSelected() ) {
                    secondUI.army->ResetSelected();
                }

                armyInfo[firstId].needRedraw = true;
                updateSpellPoints = true;
                needRedrawOpponentsStats = true;
            }
            else if ( firstUI.morale != nullptr && le.isMouseCursorPosInArea( firstUI.morale->GetArea() ) ) {
                MoraleIndicator::QueueEventProcessing( *firstUI.morale );
            }
            else if ( firstUI.luck != nullptr && le.isMouseCursorPosInArea( firstUI.luck->GetArea() ) ) {
                LuckIndicator::QueueEventProcessing( *firstUI.luck );
            }
            else if ( firstUI.primarySkill != nullptr && le.isMouseCursorPosInArea( firstUI.primarySkill->GetArea() ) ) {
                if ( firstUI.primarySkill->QueueEventProcessing() ) {
                    updateSpellPoints = true;
                    needRedrawOpponentsStats = true;
                }
            }
            else if ( firstUI.secondarySkill != nullptr && le.isMouseCursorPosInArea( firstUI.secondarySkill->GetArea() )
                      && firstUI.secondarySkill->QueueEventProcessing() ) {
                armyInfo[firstId].needRedraw = true;
            }
        }

        if ( armyInfo[1].hero != nullptr ) {
            if ( le.MouseClickLeft( defendingHeroTypeRoi ) ) {
                if ( armyInfo[1].player.isControlAI() ) {
                    armyInfo[1].player.SetControl( CONTROL_HUMAN );
                }
                else {
                    armyInfo[1].player.SetControl( CONTROL_AI );
                }

                needRedrawControlInfo = true;
            }
            else if ( le.isMouseRightButtonPressedInArea( defendingHeroTypeRoi ) ) {
                fheroes2::showStandardTextMessage( _( "Human" ), _( "If this checkbox is checked, the defending hero is going be human-controlled." ), 0 );
            }
        }

        if ( updateSpellPoints ) {
            for ( Heroes * hero : { armyInfo[0].hero, armyInfo[1].hero } ) {
                if ( hero == nullptr ) {
                    continue;
                }

                hero->SetSpellPoints( hero->GetMaxSpellPoints() );
            }
        }

        if ( needRedrawOpponentsStats ) {
            primaryTextRoiRestorer.restore();
            redrawOpponentsStats( windowOffset );

            needRender = true;
        }

        for ( const int32_t i : { 0, 1 } ) {
            if ( armyInfo[i].needRedraw ) {
                armyInfo[i].ui.redraw( display );
                armyInfo[i].needRedraw = false;

                needRender = true;
            }
        }

        if ( needRedrawControlInfo ) {
            assert( armyInfo[1].hero != nullptr );
            renderDefendingHeroTypeUI( armyInfo[1].player.GetControl(), defendingHeroTypeRoi.getPosition(), isEvilInterface, display );

            needRender = true;
        }

        if ( needRender ) {
            display.render();
        }
    }

    armyInfo[0].ui = {};
    armyInfo[1].ui = {};

    return result;
}

void Battle::Only::updateHero( ArmyInfo & info, const fheroes2::Point & offset )
{
    info.ui.resetForNewHero();

    if ( info.hero == nullptr ) {
        return;
    }

    info.monster.Reset();
    info.monster.GetTroop( 0 )->Set( defaultMonster );

    updateArmyUI( info.ui, info.hero, offset, info.armyId );
}

void Battle::Only::redrawOpponents( const fheroes2::Point & offset ) const
{
    std::string message = _( "%{race1} %{name1} vs %{race2} %{name2}" );

    if ( armyInfo[0].hero ) {
        StringReplace( message, "%{name1}", armyInfo[0].hero->GetName() );
        StringReplace( message, "%{race1}", std::string_view( Race::String( armyInfo[0].hero->GetRace() ) ) );
    }
    else {
        StringReplace( message, "%{race1}", "" );
        StringReplace( message, " %{name1}", _( "Monsters" ) );
    }
    if ( armyInfo[1].hero ) {
        StringReplace( message, "%{name2}", armyInfo[1].hero->GetName() );
        StringReplace( message, "%{race2}", std::string_view( Race::String( armyInfo[1].hero->GetRace() ) ) );
    }
    else {
        StringReplace( message, "%{race2}", "" );
        StringReplace( message, " %{name2}", _( "Monsters" ) );
    }

    fheroes2::Display & display = fheroes2::Display::instance();
    const fheroes2::Rect textRoi( offset.x + 89, offset.y + 27, 462, 17 );

    fheroes2::Text text( std::move( message ), fheroes2::FontType::normalWhite() );
    text.drawInRoi( offset.x + 320 - text.width() / 2, offset.y + 29, display, textRoi );

    for ( const size_t idx : { 0, 1 } ) {
        if ( armyInfo[idx].hero ) {
            const fheroes2::Sprite & port = armyInfo[idx].hero->GetPortrait( PORT_BIG );
            if ( !port.empty() ) {
                fheroes2::Copy( port, 0, 0, display, armyInfo[idx].portraitRoi );
            }
        }
        else {
            fheroes2::Fill( display, armyInfo[idx].portraitRoi.x, armyInfo[idx].portraitRoi.y, armyInfo[idx].portraitRoi.width, armyInfo[idx].portraitRoi.height, 0 );
            text.set( _( "N/A" ), fheroes2::FontType::normalWhite() );
            text.draw( armyInfo[idx].portraitRoi.x + ( armyInfo[idx].portraitRoi.width - text.width() ) / 2,
                       armyInfo[idx].portraitRoi.y + armyInfo[idx].portraitRoi.height / 2 - 8, display );
        }
    }
}

void Battle::Only::redrawOpponentsStats( const fheroes2::Point & top ) const
{
    fheroes2::RedrawPrimarySkillInfo( top, armyInfo[0].ui.primarySkill.get(), armyInfo[1].ui.primarySkill.get() );
}

void Battle::Only::StartBattle()
{
    assert( armyInfo[0].hero != nullptr );

    Settings & conf = Settings::Get();

    conf.GetPlayers().Init( armyInfo[0].player.GetColor() | armyInfo[1].player.GetColor() );
    world.InitKingdoms();

    conf.SetCurrentColor( armyInfo[0].player.GetColor() );

    for ( const int32_t idx : { 0, 1 } ) {
        Players::SetPlayerRace( armyInfo[idx].player.GetColor(), armyInfo[idx].player.GetRace() );
        Players::SetPlayerControl( armyInfo[idx].player.GetColor(), armyInfo[idx].player.GetControl() );
        armyInfo[idx].controlType = armyInfo[idx].player.GetControl();

        armyInfo[idx].isHeroPresent = ( armyInfo[idx].hero != nullptr );

        if ( !armyInfo[idx].isHeroPresent ) {
            armyInfo[idx].monsterBackup.Assign( armyInfo[idx].monster );
            continue;
        }

        armyInfo[idx].hero->SetSpellPoints( armyInfo[idx].hero->GetMaxSpellPoints() );
        armyInfo[idx].hero->Recruit( armyInfo[idx].player.GetColor(), { idx, idx } );

        copyHero( *armyInfo[idx].hero, armyInfo[idx].heroBackup );

        armyInfo[idx].monster.Reset();
        armyInfo[idx].monster.GetTroop( 0 )->Set( defaultMonster );
        armyInfo[idx].monsterBackup.Assign( armyInfo[idx].monster );
    }

    _backupTerrainType = _terrainType;

    _backupCompleted = true;

    Battle::Loader( ( armyInfo[0].hero ? armyInfo[0].hero->GetArmy() : armyInfo[0].monster ), ( armyInfo[1].hero ? armyInfo[1].hero->GetArmy() : armyInfo[1].monster ),
                    1 );

    conf.SetCurrentColor( PlayerColor::NONE );
}

void Battle::Only::reset()
{
    armyInfo[0].reset();
    armyInfo[1].reset();

    _terrainType = Maps::Ground::UNKNOWN;
}

void Battle::Only::copyHero( const Heroes & in, Heroes & out )
{
    out.attack = in.attack;
    out.defense = in.defense;
    out.knowledge = in.knowledge;
    out.power = in.power;
    out._id = in._id;
    out._portrait = in._portrait;
    out._race = in._race;

    out._secondarySkills.ToVector() = in._secondarySkills.ToVector();
    out._army.Assign( in._army );

    out._bagArtifacts = in._bagArtifacts;
    out._spellBook = in._spellBook;

    out.SetSpellPoints( out.GetMaxSpellPoints() );
}

void Battle::Only::updateArmyUI( ArmyUI & ui, Heroes * hero, const fheroes2::Point & offset, const uint8_t armyId )
{
    assert( hero != nullptr );

    ui.morale = std::make_unique<MoraleIndicator>( hero );
    ui.morale->SetPos( { offset.x + moraleAndLuckOffsetX[armyId], offset.y + 75 } );

    ui.luck = std::make_unique<LuckIndicator>( hero );
    ui.luck->SetPos( { offset.x + moraleAndLuckOffsetX[armyId], offset.y + 115 } );

    ui.primarySkill = std::make_unique<PrimarySkillsBar>( hero, true, true, false );
    ui.primarySkill->setTableSize( { 1, 4 } );
    ui.primarySkill->setInBetweenItemsOffset( { 0, -1 } );
    ui.primarySkill->SetTextOff( armyId == 0 ? 70 : -70, -25 );
    ui.primarySkill->setRenderingOffset( { offset.x + primarySkillArea[armyId].x, offset.y + 51 } );

    ui.secondarySkill = std::make_unique<SecondarySkillsBar>( *hero, true, true );
    ui.secondarySkill->setTableSize( { 8, 1 } );
    ui.secondarySkill->setInBetweenItemsOffset( { -1, 0 } );
    ui.secondarySkill->SetContent( hero->GetSecondarySkills().ToVector() );
    ui.secondarySkill->setRenderingOffset( { offset.x + secondarySkillArea[armyId].x, offset.y + 199 } );

    ui.artifact = std::make_unique<ArtifactsBar>( hero, true, false, true, true, nullptr );
    ui.artifact->setTableSize( { 7, 2 } );
    ui.artifact->setInBetweenItemsOffset( { 2, 2 } );
    ui.artifact->SetContent( hero->GetBagArtifacts() );
    ui.artifact->setRenderingOffset( { offset.x + artifactArea[armyId].x, offset.y + 347 } );

    ui.army = std::make_unique<ArmyBar>( &hero->GetArmy(), true, false, true );
    ui.army->setTableSize( { 5, 1 } );
    ui.army->setRenderingOffset( { offset.x + armyOffsetX[armyId], offset.y + 267 } );
    ui.army->setInBetweenItemsOffset( { 2, 0 } );
}

int32_t Battle::Only::terrainType() const
{
    if ( _terrainType == Maps::Ground::UNKNOWN ) {
        const std::vector<int32_t> terrainTypes{ Maps::Ground::DESERT, Maps::Ground::SNOW, Maps::Ground::SWAMP, Maps::Ground::WASTELAND, Maps::Ground::BEACH,
                                                 Maps::Ground::LAVA,   Maps::Ground::DIRT, Maps::Ground::GRASS, Maps::Ground::WATER };

        return Rand::Get( terrainTypes );
    }

    return _terrainType;
}

void Battle::Only::ArmyUI::redraw( fheroes2::Image & output ) const
{
    if ( morale ) {
        morale->Redraw();
    }

    if ( luck ) {
        luck->Redraw();
    }

    if ( primarySkill ) {
        primarySkill->Redraw( output );
    }

    if ( secondarySkill ) {
        secondarySkill->Redraw( output );
    }

    if ( artifact ) {
        artifact->Redraw( output );
    }

    if ( army ) {
        army->Redraw( output );
    }
}

void Battle::Only::ArmyUI::resetForNewHero()
{
    if ( morale ) {
        morale->redrawOnlyBackground();
    }

    if ( luck ) {
        luck->redrawOnlyBackground();
    }

    *this = {};
}

void Battle::Only::ArmyInfo::reset()
{
    ui = {};
    hero = nullptr;

    monster.Reset();
    monster.GetTroop( 0 )->Set( defaultMonster );
}
