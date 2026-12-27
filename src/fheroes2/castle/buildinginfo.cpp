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

#include "buildinginfo.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <utility>

#include "army_troop.h"
#include "audio_manager.h"
#include "castle.h"
#include "castle_building_info.h"
#include "cursor.h"
#include "dialog.h"
#include "game_assets.h"
#include "game_static.h"
#include "icn.h"
#include "localevent.h"
#include "m82.h"
#include "maps_fileinfo.h"
#include "monster.h"
#include "pal.h"
#include "payment.h"
#include "profit.h"
#include "race.h"
#include "resource.h"
#include "screen.h"
#include "settings.h"
#include "statusbar.h"
#include "tools.h"
#include "translations.h"
#include "ui_button.h"
#include "ui_constants.h"
#include "ui_dialog.h"
#include "ui_text.h"
#if defined( TARGET_NINTENDO_3DS )
#define MapEvent CtrSvcMapEvent
#include <3ds.h>
#undef MapEvent
#include <cmath>
#include <cstdlib>

#include <vector>

#include "kingdom.h"
#include "timing.h"
#include "ui_3ds.h"
#endif

namespace
{
    fheroes2::Point GetFlagOffset( int race )
    {
        switch ( race ) {
        case Race::KNGT:
            return { 36, 10 };
        case Race::BARB:
            return { 35, 9 };
        case Race::SORC:
            return { 36, 10 };
        case Race::WRLK:
            return { 34, 10 };
        case Race::WZRD:
            return { 35, 9 };
        case Race::NECR:
            return { 35, 10 };
        default:
            // Did you add a new race?
            assert( 0 );
            return {};
        }
    }

    const char * GetBuildConditionDescription( const BuildingStatus status )
    {
        switch ( status ) {
        case BuildingStatus::NOT_TODAY:
            return _( "Cannot build. You have already built here today." );

        case BuildingStatus::NEED_CASTLE:
            return _( "For this action it is necessary to build a castle first." );

        default:
            break;
        }

        return nullptr;
    }

    struct BuildingStats final
    {
        uint32_t type{ BUILD_NOTHING };
        uint8_t allowedRaces{ Race::NONE };
        Cost cost{};
    };

    const std::array<BuildingStats, 86> buildingStats = { { { BUILD_THIEVESGUILD, Race::ALL, { 750, 5, 0, 0, 0, 0, 0 } },
                                                            { BUILD_TAVERN, Race::ALL, { 500, 5, 0, 0, 0, 0, 0 } },
                                                            { BUILD_SHIPYARD, Race::ALL, { 2000, 20, 0, 0, 0, 0, 0 } },
                                                            { BUILD_WELL, Race::ALL, { 500, 0, 0, 0, 0, 0, 0 } },
                                                            { BUILD_STATUE, Race::ALL, { 1250, 0, 0, 5, 0, 0, 0 } },
                                                            { BUILD_LEFTTURRET, Race::ALL, { 1500, 0, 0, 5, 0, 0, 0 } },
                                                            { BUILD_RIGHTTURRET, Race::ALL, { 1500, 0, 0, 5, 0, 0, 0 } },
                                                            { BUILD_MARKETPLACE, Race::ALL, { 500, 5, 0, 0, 0, 0, 0 } },
                                                            { BUILD_MOAT, Race::ALL, { 750, 0, 0, 0, 0, 0, 0 } },
                                                            { BUILD_CASTLE, Race::ALL, { 5000, 20, 0, 20, 0, 0, 0 } },
                                                            { BUILD_CAPTAIN, Race::ALL, { 500, 0, 0, 0, 0, 0, 0 } },
                                                            { BUILD_MAGEGUILD1, Race::ALL, { 2000, 5, 0, 5, 0, 0, 0 } },
                                                            { BUILD_MAGEGUILD2, Race::ALL, { 1000, 5, 4, 5, 4, 4, 4 } },
                                                            { BUILD_MAGEGUILD3, Race::ALL, { 1000, 5, 6, 5, 6, 6, 6 } },
                                                            { BUILD_MAGEGUILD4, Race::ALL, { 1000, 5, 8, 5, 8, 8, 8 } },
                                                            { BUILD_MAGEGUILD5, Race::ALL, { 1000, 5, 10, 5, 10, 10, 10 } },

                                                            { BUILD_WEL2, Race::KNGT, { 1000, 0, 0, 0, 0, 0, 0 } },
                                                            { BUILD_WEL2, Race::BARB, { 1000, 0, 0, 0, 0, 0, 0 } },
                                                            { BUILD_WEL2, Race::SORC, { 1000, 0, 0, 0, 0, 0, 0 } },
                                                            { BUILD_WEL2, Race::WRLK, { 1000, 0, 0, 0, 0, 0, 0 } },
                                                            { BUILD_WEL2, Race::WZRD, { 1000, 0, 0, 0, 0, 0, 0 } },
                                                            { BUILD_WEL2, Race::NECR, { 1000, 0, 0, 0, 0, 0, 0 } },

                                                            { BUILD_SPEC, Race::KNGT, { 1500, 5, 0, 15, 0, 0, 0 } },
                                                            { BUILD_SPEC, Race::BARB, { 2000, 10, 0, 10, 0, 0, 0 } },
                                                            { BUILD_SPEC, Race::SORC, { 1500, 0, 0, 0, 0, 10, 0 } },
                                                            { BUILD_SPEC, Race::WRLK, { 3000, 5, 0, 10, 0, 0, 0 } },
                                                            { BUILD_SPEC, Race::WZRD, { 1500, 5, 5, 5, 5, 5, 5 } },
                                                            { BUILD_SPEC, Race::NECR, { 1000, 0, 10, 0, 10, 0, 0 } },

                                                            { BUILD_SHRINE, Race::NECR, { 4000, 10, 0, 0, 0, 10, 0 } },

                                                            { DWELLING_MONSTER1, Race::KNGT, { 200, 0, 0, 0, 0, 0, 0 } },
                                                            { DWELLING_MONSTER2, Race::KNGT, { 1000, 0, 0, 0, 0, 0, 0 } },
                                                            { DWELLING_UPGRADE2, Race::KNGT, { 1500, 5, 0, 0, 0, 0, 0 } },
                                                            { DWELLING_MONSTER3, Race::KNGT, { 1000, 0, 0, 5, 0, 0, 0 } },
                                                            { DWELLING_UPGRADE3, Race::KNGT, { 1500, 0, 0, 5, 0, 0, 0 } },
                                                            { DWELLING_MONSTER4, Race::KNGT, { 2000, 10, 0, 10, 0, 0, 0 } },
                                                            { DWELLING_UPGRADE4, Race::KNGT, { 2000, 5, 0, 5, 0, 0, 0 } },
                                                            { DWELLING_MONSTER5, Race::KNGT, { 3000, 20, 0, 0, 0, 0, 0 } },
                                                            { DWELLING_UPGRADE5, Race::KNGT, { 3000, 10, 0, 0, 0, 0, 0 } },
                                                            { DWELLING_MONSTER6, Race::KNGT, { 5000, 20, 0, 0, 0, 20, 0 } },
                                                            { DWELLING_UPGRADE6, Race::KNGT, { 5000, 10, 0, 0, 0, 10, 0 } },

                                                            { DWELLING_MONSTER1, Race::BARB, { 300, 0, 0, 0, 0, 0, 0 } },
                                                            { DWELLING_MONSTER2, Race::BARB, { 800, 5, 0, 0, 0, 0, 0 } },
                                                            { DWELLING_UPGRADE2, Race::BARB, { 1200, 5, 0, 0, 0, 0, 0 } },
                                                            { DWELLING_MONSTER3, Race::BARB, { 1000, 0, 0, 0, 0, 0, 0 } },
                                                            { DWELLING_MONSTER4, Race::BARB, { 2000, 10, 0, 10, 0, 0, 0 } },
                                                            { DWELLING_UPGRADE4, Race::BARB, { 3000, 5, 0, 5, 0, 0, 0 } },
                                                            { DWELLING_MONSTER5, Race::BARB, { 4000, 0, 0, 20, 0, 0, 0 } },
                                                            { DWELLING_UPGRADE5, Race::BARB, { 2000, 0, 0, 10, 0, 0, 0 } },
                                                            { DWELLING_MONSTER6, Race::BARB, { 6000, 0, 0, 20, 0, 20, 0 } },

                                                            { DWELLING_MONSTER1, Race::SORC, { 500, 5, 0, 0, 0, 0, 0 } },
                                                            { DWELLING_MONSTER2, Race::SORC, { 1000, 5, 0, 0, 0, 0, 0 } },
                                                            { DWELLING_UPGRADE2, Race::SORC, { 1500, 5, 0, 0, 0, 0, 0 } },
                                                            { DWELLING_MONSTER3, Race::SORC, { 1500, 0, 0, 0, 0, 0, 0 } },
                                                            { DWELLING_UPGRADE3, Race::SORC, { 1500, 5, 0, 0, 0, 0, 0 } },
                                                            { DWELLING_MONSTER4, Race::SORC, { 2500, 0, 0, 10, 0, 0, 0 } },
                                                            { DWELLING_UPGRADE4, Race::SORC, { 1500, 0, 5, 0, 0, 0, 0 } },
                                                            { DWELLING_MONSTER5, Race::SORC, { 3000, 10, 0, 0, 0, 0, 10 } },
                                                            { DWELLING_MONSTER6, Race::SORC, { 10000, 0, 20, 30, 0, 0, 0 } },

                                                            { DWELLING_MONSTER1, Race::WRLK, { 500, 0, 0, 0, 0, 0, 0 } },
                                                            { DWELLING_MONSTER2, Race::WRLK, { 1000, 0, 0, 10, 0, 0, 0 } },
                                                            { DWELLING_MONSTER3, Race::WRLK, { 2000, 0, 0, 0, 0, 0, 0 } },
                                                            { DWELLING_MONSTER4, Race::WRLK, { 3000, 0, 0, 0, 0, 0, 10 } },
                                                            { DWELLING_UPGRADE4, Race::WRLK, { 2000, 0, 0, 0, 0, 0, 5 } },
                                                            { DWELLING_MONSTER5, Race::WRLK, { 4000, 0, 0, 0, 10, 0, 0 } },
                                                            { DWELLING_MONSTER6, Race::WRLK, { 15000, 0, 0, 30, 20, 0, 0 } },
                                                            { DWELLING_UPGRADE6, Race::WRLK, { 5000, 0, 0, 5, 10, 0, 0 } },
                                                            { DWELLING_UPGRADE7, Race::WRLK, { 5000, 0, 0, 5, 10, 0, 0 } },

                                                            { DWELLING_MONSTER1, Race::WZRD, { 400, 0, 0, 0, 0, 0, 0 } },
                                                            { DWELLING_MONSTER2, Race::WZRD, { 800, 0, 0, 0, 0, 0, 0 } },
                                                            { DWELLING_MONSTER3, Race::WZRD, { 1500, 5, 0, 5, 0, 0, 0 } },
                                                            { DWELLING_UPGRADE3, Race::WZRD, { 1500, 0, 5, 0, 0, 0, 0 } },
                                                            { DWELLING_MONSTER4, Race::WZRD, { 3000, 5, 0, 0, 0, 0, 0 } },
                                                            { DWELLING_MONSTER5, Race::WZRD, { 3500, 5, 5, 5, 5, 5, 5 } },
                                                            { DWELLING_UPGRADE5, Race::WZRD, { 4000, 5, 0, 5, 0, 0, 0 } },
                                                            { DWELLING_MONSTER6, Race::WZRD, { 12500, 5, 0, 5, 0, 0, 20 } },
                                                            { DWELLING_UPGRADE6, Race::WZRD, { 12500, 5, 0, 5, 0, 0, 20 } },

                                                            { DWELLING_MONSTER1, Race::NECR, { 400, 0, 0, 0, 0, 0, 0 } },
                                                            { DWELLING_MONSTER2, Race::NECR, { 1000, 0, 0, 0, 0, 0, 0 } },
                                                            { DWELLING_UPGRADE2, Race::NECR, { 1000, 0, 0, 0, 0, 0, 0 } },
                                                            { DWELLING_MONSTER3, Race::NECR, { 1500, 0, 0, 10, 0, 0, 0 } },
                                                            { DWELLING_UPGRADE3, Race::NECR, { 1500, 0, 0, 5, 0, 0, 0 } },
                                                            { DWELLING_MONSTER4, Race::NECR, { 3000, 10, 0, 0, 0, 0, 0 } },
                                                            { DWELLING_UPGRADE4, Race::NECR, { 4000, 5, 0, 0, 0, 10, 10 } },
                                                            { DWELLING_MONSTER5, Race::NECR, { 4000, 10, 0, 0, 10, 0, 0 } },
                                                            { DWELLING_UPGRADE5, Race::NECR, { 3000, 0, 0, 5, 0, 5, 0 } },
                                                            { DWELLING_MONSTER6, Race::NECR, { 10000, 10, 5, 10, 5, 5, 5 } } } };
}

Funds BuildingInfo::GetCost( const uint32_t buildingType, const int race )
{
    for ( const auto & info : buildingStats ) {
        if ( buildingType == info.type && ( ( info.allowedRaces & race ) != 0 ) ) {
            return Funds{ info.cost };
        }
    }

    return {};
}

BuildingInfo::BuildingInfo( const Castle & c, const BuildingType b )
    : castle( c )
    , _buildingType( b )
    , area( 0, 0, 135, 70 )
    , _status( BuildingStatus::ALLOW_BUILD )
{
    if ( isDwelling( _buildingType ) )
        _buildingType = castle.GetActualDwelling( b );

    _buildingType = castle.isBuild( b ) ? castle.GetUpgradeBuilding( b ) : b;

    if ( BUILD_TAVERN == _buildingType && Race::NECR == castle.GetRace() ) {
        const GameVersion version = Settings::Get().getCurrentMapInfo().version;
        _buildingType = ( version == GameVersion::PRICE_OF_LOYALTY || version == GameVersion::RESURRECTION ) ? BUILD_SHRINE : BUILD_NOTHING;
    }

    _status = castle.CheckBuyBuilding( _buildingType );

    // generate description
    if ( _status == BuildingStatus::BUILD_DISABLE || _status == BuildingStatus::SHIPYARD_NOT_ALLOWED )
        description = GetConditionDescription();
    else {
        description = getBuildingDescription( castle.GetRace(), _buildingType );
    }

    // fix area for captain
    if ( b == BUILD_CAPTAIN ) {
        const fheroes2::Sprite & sprite = Assets::getImage( ICN::getCaptainIcnId( castle.GetRace() ), ( _buildingType & BUILD_CAPTAIN ? 1 : 0 ) );
        area.width = sprite.width();
        area.height = sprite.height();
    }
}

void BuildingInfo::SetPos( int32_t x, int32_t y )
{
    area.x = x;
    area.y = y;
}

bool BuildingInfo::isDwelling( const uint32_t building )
{
    switch ( building ) {
    case DWELLING_MONSTER1:
    case DWELLING_MONSTER2:
    case DWELLING_MONSTER3:
    case DWELLING_MONSTER4:
    case DWELLING_MONSTER5:
    case DWELLING_MONSTER6:
    case DWELLING_UPGRADE2:
    case DWELLING_UPGRADE3:
    case DWELLING_UPGRADE4:
    case DWELLING_UPGRADE5:
    case DWELLING_UPGRADE6:
    case DWELLING_UPGRADE7:
        return true;
    default:
        break;
    }
    return false;
}

std::string BuildingInfo::getBuildingDescription( const int race, const uint32_t buildingId )
{
    std::string description;

    if ( isDwelling( buildingId ) ) {
        description = _( "The %{building} produces %{monster}." );
        StringReplace( description, "%{building}", Castle::GetStringBuilding( buildingId, race ) );
        if ( race == Race::RAND ) {
            StringReplace( description, "%{monster}", Monster::getRandomRaceMonstersName( buildingId ) );
        }
        else {
            StringReplaceWithLowercase( description, "%{monster}", Monster( race, buildingId ).GetMultiName() );
        }
    }
    else {
        description = fheroes2::getBuildingDescription( race, static_cast<BuildingType>( buildingId ) );

        switch ( buildingId ) {
        case BUILD_WELL:
            StringReplace( description, "%{count}", Castle::GetGrownWell() );
            break;
        case BUILD_WEL2:
            StringReplace( description, "%{count}", Castle::GetGrownWel2() );
            break;
        case BUILD_MOAT:
            StringReplace( description, "%{count}", GameStatic::GetBattleMoatReduceDefense() );
            break;
        case BUILD_CASTLE:
        case BUILD_STATUE:
        case BUILD_SPEC: {
            const Funds profit = ProfitConditions::FromBuilding( buildingId, race );
            StringReplace( description, "%{count}", profit.gold );
            break;
        }
        default:
            break;
        }
    }

    return description;
}

void BuildingInfo::RedrawCaptain() const
{
    fheroes2::Display & display = fheroes2::Display::instance();
    if ( _status == BuildingStatus::ALREADY_BUILT ) {
        const fheroes2::Sprite & captainSprite = Assets::getImage( ICN::getCaptainIcnId( castle.GetRace() ), 1 );
        const fheroes2::Sprite & flag = Assets::getImage( ICN::getFlagIcnId( castle.GetColor() ), 0 );

        fheroes2::Blit( captainSprite, display, area.x, area.y );
        const fheroes2::Point flagOffset = GetFlagOffset( castle.GetRace() );
        fheroes2::Blit( flag, display, area.x + flagOffset.x, area.y + flagOffset.y );
    }
    else {
        fheroes2::Blit( Assets::getImage( ICN::getCaptainIcnId( castle.GetRace() ), 0 ), display, area.x, area.y );
    }

    // indicator
    if ( _status == BuildingStatus::ALREADY_BUILT ) {
        const fheroes2::Sprite & spriteAllow = Assets::getImage( ICN::TOWNWIND, 11 );
        fheroes2::Blit( spriteAllow, display, area.x + 83 - 4 - spriteAllow.width(), area.y + 79 - 2 - spriteAllow.height() );
    }
    else if ( _status != BuildingStatus::ALLOW_BUILD ) {
        if ( BuildingStatus::LACK_RESOURCES == _status ) {
            const fheroes2::Sprite & spriteMoney = Assets::getImage( ICN::TOWNWIND, 13 );
            fheroes2::Blit( spriteMoney, display, area.x + 83 - 4 + 1 - spriteMoney.width(), area.y + 79 - 3 - spriteMoney.height() );
        }
        else {
            const fheroes2::Sprite & spriteDeny = Assets::getImage( ICN::TOWNWIND, 12 );
            fheroes2::Blit( spriteDeny, display, area.x + 83 - 4 + 1 - spriteDeny.width(), area.y + 79 - 2 - spriteDeny.height() );
        }
    }
}

void BuildingInfo::Redraw() const
{
    if ( BUILD_CAPTAIN == _buildingType ) {
        RedrawCaptain();
        return;
    }

    fheroes2::Display & display = fheroes2::Display::instance();
    const int index = fheroes2::getIndexBuildingSprite( static_cast<BuildingType>( _buildingType ) );

    const fheroes2::Sprite & buildingFrame = Assets::getImage( ICN::BLDGXTRA, 0 );
    fheroes2::Blit( buildingFrame, display, area.x, area.y );
    if ( _status == BuildingStatus::BUILD_DISABLE || _status == BuildingStatus::SHIPYARD_NOT_ALLOWED ) {
        const fheroes2::Point offset( 6, 59 );
        fheroes2::Sprite grayedOut = fheroes2::Crop( buildingFrame, offset.x, offset.y, 125, 12 );
        fheroes2::ApplyPalette( grayedOut, PAL::GetPalette( PAL::PaletteType::GRAY ) );
        fheroes2::ApplyPalette( grayedOut, PAL::GetPalette( PAL::PaletteType::DARKENING ) );
        fheroes2::Copy( grayedOut, 0, 0, display, area.x + offset.x, area.y + offset.y, 125, 12 );
    }

    // build image
    if ( BUILD_NOTHING == _buildingType ) {
        const bool isEvilInterface = Settings::Get().isEvilInterfaceEnabled();
        const fheroes2::Sprite & buildBackground = Assets::getImage( isEvilInterface ? ICN::CASLXTRA_EVIL : ICN::CASLXTRA, 0 );
        fheroes2::Copy( buildBackground, 0, 0, display, area.x, area.y, buildBackground.width(), buildBackground.height() );
        return;
    }

    fheroes2::Blit( Assets::getImage( ICN::getBuildingIcnId( castle.GetRace() ), index ), display, area.x + 1, area.y + 1 );

    // indicator
    if ( _status == BuildingStatus::ALREADY_BUILT ) {
        const fheroes2::Sprite & spriteAllow = Assets::getImage( ICN::TOWNWIND, 11 );
        fheroes2::Blit( spriteAllow, display, area.x + buildingFrame.width() - 5 - spriteAllow.width(), area.y + 58 - 2 - spriteAllow.height() );
    }
    else if ( _status == BuildingStatus::BUILD_DISABLE || _status == BuildingStatus::SHIPYARD_NOT_ALLOWED ) {
        const fheroes2::Sprite & spriteDeny = Assets::getImage( ICN::TOWNWIND, 12 );
        fheroes2::Sprite disabledSprite( spriteDeny );
        fheroes2::ApplyPalette( disabledSprite, PAL::GetPalette( PAL::PaletteType::GRAY ) );
        fheroes2::ApplyPalette( disabledSprite, PAL::GetPalette( PAL::PaletteType::DARKENING ) );
        fheroes2::Blit( disabledSprite, display, area.x + buildingFrame.width() - 5 + 1 - spriteDeny.width(), area.y + 58 - 2 - spriteDeny.height() );
    }
    else if ( _status != BuildingStatus::ALLOW_BUILD ) {
        if ( BuildingStatus::LACK_RESOURCES == _status ) {
            const fheroes2::Sprite & spriteMoney = Assets::getImage( ICN::TOWNWIND, 13 );
            fheroes2::Blit( spriteMoney, display, area.x + buildingFrame.width() - 5 + 1 - spriteMoney.width(), area.y + 58 - 3 - spriteMoney.height() );
        }
        else {
            const fheroes2::Sprite & spriteDeny = Assets::getImage( ICN::TOWNWIND, 12 );
            fheroes2::Blit( spriteDeny, display, area.x + buildingFrame.width() - 5 + 1 - spriteDeny.width(), area.y + 58 - 2 - spriteDeny.height() );
        }

        const fheroes2::Sprite & textBackground = Assets::getImage( ICN::CASLXTRA, 2 );
        fheroes2::Copy( textBackground, 0, 0, display, area.x, area.y + 58, textBackground.width(), textBackground.height() );
    }
    else {
        const fheroes2::Sprite & textBackground = Assets::getImage( ICN::CASLXTRA, 1 );
        fheroes2::Copy( textBackground, 0, 0, display, area.x, area.y + 58, textBackground.width(), textBackground.height() );
    }

    fheroes2::Text buildingName( Castle::GetStringBuilding( _buildingType, castle.GetRace() ), fheroes2::FontType::smallWhite() );
    buildingName.fitToOneRow( 125 );
    buildingName.draw( area.x + 68 - buildingName.width() / 2, area.y + 61, display );
}

const char * BuildingInfo::GetName() const
{
    return Castle::GetStringBuilding( _buildingType, castle.GetRace() );
}

bool BuildingInfo::QueueEventProcessing( fheroes2::ButtonBase & exitButton ) const
{
    LocalEvent & le = LocalEvent::Get();

    if ( le.MouseClickLeft( area ) ) {
        if ( _status == BuildingStatus::LACK_RESOURCES || _status == BuildingStatus::ALLOW_BUILD ) {
            const fheroes2::ButtonRestorer exitRestorer( exitButton );
            return DialogBuyBuilding( true );
        }
    }
    else if ( le.isMouseRightButtonPressedInArea( area ) ) {
        DialogBuyBuilding( false );
    }
    return false;
}

bool BuildingInfo::DialogBuyBuilding( bool buttons ) const
{
    if ( _buildingType == BUILD_NOTHING ) {
        return false;
    }

    const CursorRestorer cursorRestorer( buttons, Cursor::POINTER );

#if defined( TARGET_NINTENDO_3DS )
    fheroes2::Display & display = fheroes2::Display::instance();
    fheroes2::ImageRestorer screenRestorer( display, 0, 0, display.width(), display.height() );
    const fheroes2::Scope3DSNativeDialog nativeScope( true );
    fheroes2::set3DSDialogDimBackground( false );
    fheroes2::set3DSDialogCancelable( true );
    fheroes2::set3DSDialogCustomNav( true );
    fheroes2::set3DSDialogFocus( nullptr );

    const uint8_t colorCardBg = fheroes2::GetColorId( 0x24, 0x14, 0x0A );
    const uint8_t colorGold = fheroes2::GetColorId( 0xE8, 0xC4, 0x58 );
    const uint8_t colorBronze = fheroes2::GetColorId( 0x8C, 0x62, 0x28 );

    std::string extendedDescription = description;
    if ( BuildingStatus::ALLOW_BUILD != _status ) {
        const std::string & ext = GetConditionDescription();
        if ( !ext.empty() && ext != description ) {
            extendedDescription.append( "\n\n" );
            extendedDescription.append( ext );
        }
    }

    std::string requirement;
    if ( _status != BuildingStatus::BUILD_DISABLE ) {
        requirement = fheroes2::getBuildingRequirementString( castle.GetRace(), static_cast<BuildingType>( _buildingType ) );
    }
    if ( !requirement.empty() ) {
        extendedDescription.append( "\n\n" );
        extendedDescription.append( _( "Requires:" ) );
        extendedDescription.append( "\n" );
        extendedDescription.append( requirement );
    }

    const fheroes2::Rect textArea{ 22, 114, 344, 108 };
    fheroes2::Text descText( extendedDescription, fheroes2::FontType::smallWhite() );
    const int32_t totalTextH = descText.height( textArea.width );
    const int32_t maxScroll = std::max<int32_t>( 0, totalTextH - textArea.height );
    double scroll = 0.0;

    const Funds cost = PaymentConditions::BuyBuilding( castle.GetRace(), _buildingType );
    const Funds & kingdomFunds = castle.GetKingdom().GetFunds();
    const bool canBuild = ( BuildingStatus::ALLOW_BUILD == castle.CheckBuyBuilding( _buildingType ) );

    struct CostEntry
    {
        int iconIdx;
        int32_t amount;
        bool enough;
    };
    std::vector<CostEntry> costEntries;
    const std::array<std::pair<int, int32_t>, 7> allRes{ {
        { 0, cost.wood },
        { 2, cost.ore },
        { 1, cost.mercury },
        { 3, cost.sulfur },
        { 4, cost.crystal },
        { 5, cost.gems },
        { 6, cost.gold },
    } };
    const std::array<int32_t, 7> haveRes{ kingdomFunds.wood, kingdomFunds.mercury, kingdomFunds.ore, kingdomFunds.sulfur, kingdomFunds.crystal, kingdomFunds.gems, kingdomFunds.gold };
    for ( const auto & [iconIdx, amt] : allRes ) {
        if ( amt > 0 ) {
            costEntries.push_back( { iconIdx, amt, haveRes[iconIdx] >= amt } );
        }
    }

    const fheroes2::Rect btnBuildRect{ 18, 240 + 188, 136, 32 };
    const fheroes2::Rect btnCancelRect{ 166, 240 + 188, 136, 32 };
    const fheroes2::Rect btnOkRect{ 60, 240 + 188, 200, 32 };

    fheroes2::Sprite buildDef, buildFoc, buildPrs, buildDis;
    fheroes2::Sprite cancelDef, cancelFoc, cancelPrs, cancelDis;
    fheroes2::Sprite okDef, okFoc, okPrs, okDis;
    if ( buttons ) {
        fheroes2::make3DSButtonSprites( _( "Build" ), btnBuildRect.width, btnBuildRect.height, buildDef, buildFoc, buildPrs, buildDis );
        fheroes2::make3DSButtonSprites( _( "Cancel" ), btnCancelRect.width, btnCancelRect.height, cancelDef, cancelFoc, cancelPrs, cancelDis );
    }
    else {
        fheroes2::make3DSButtonSprites( _( "Okay" ), btnOkRect.width, btnOkRect.height, okDef, okFoc, okPrs, okDis );
    }

    int focusIdx = canBuild ? 0 : 1;
    int pressedBtn = -1;

    const auto drawTop = [&]() {
        fheroes2::draw3DSPanel( { 0, 0, 400, 240 }, GetName() );

        const fheroes2::Sprite & buildingImage
            = Assets::getImage( ICN::getBuildingIcnId( castle.GetRace() ), fheroes2::getIndexBuildingSprite( static_cast<BuildingType>( _buildingType ) ) );
        const int32_t frameW = std::max<int32_t>( 135, buildingImage.width() + 4 );
        const int32_t frameH = std::max<int32_t>( 57, buildingImage.height() + 4 );
        const fheroes2::Rect imgFrame{ ( 400 - frameW ) / 2, 42, frameW, frameH };
        fheroes2::Fill( display, imgFrame.x, imgFrame.y, imgFrame.width, imgFrame.height, colorCardBg );
        fheroes2::Blit( buildingImage, display, imgFrame.x + ( imgFrame.width - buildingImage.width() ) / 2,
                        imgFrame.y + ( imgFrame.height - buildingImage.height() ) / 2 );
        fheroes2::DrawRect( display, imgFrame, colorGold );

        const fheroes2::Rect cardRect{ 16, 108, 356, 118 };
        fheroes2::Fill( display, cardRect.x, cardRect.y, cardRect.width, cardRect.height, colorCardBg );
        fheroes2::DrawRect( display, cardRect, colorBronze );

        const int32_t scrollPx = static_cast<int32_t>( std::lround( scroll ) );
        descText.drawInRoi( textArea.x, textArea.y - scrollPx, textArea.width, display, textArea );
        if ( maxScroll > 0 ) {
            fheroes2::draw3DSScrollbar( display, { 378, 108, 10, 118 }, scrollPx, maxScroll, textArea.height, totalTextH );
        }
    };

    const auto drawBottom = [&]() {
        fheroes2::draw3DSPanel( { 0, 240, 320, 240 }, buttons ? _( "Build" ) : _( "Building Info" ) );

        const fheroes2::Rect costBox{ 16, 240 + 44, 288, 130 };
        fheroes2::Fill( display, costBox.x, costBox.y, costBox.width, costBox.height, colorCardBg );
        fheroes2::DrawRect( display, costBox, colorBronze );

        const fheroes2::Text costTitle( _( "Cost" ), fheroes2::FontType::normalYellow() );
        costTitle.draw( ( 320 - costTitle.width() ) / 2, costBox.y + 8, display );

        if ( costEntries.empty() ) {
            const fheroes2::Text freeTxt( _( "None" ), fheroes2::FontType::normalWhite() );
            freeTxt.draw( ( 320 - freeTxt.width() ) / 2, costBox.y + 56, display );
        }
        else {
            const int32_t cols = std::min<int32_t>( 3, static_cast<int32_t>( costEntries.size() ) );
            const int32_t rows = ( static_cast<int32_t>( costEntries.size() ) + cols - 1 ) / cols;
            const int32_t cellW = costBox.width / cols;
            const int32_t cellH = std::min<int32_t>( 46, ( costBox.height - 34 ) / std::max<int32_t>( 1, rows ) );
            for ( size_t i = 0; i < costEntries.size(); ++i ) {
                const int32_t r = static_cast<int32_t>( i ) / cols;
                const int32_t c = static_cast<int32_t>( i ) % cols;
                const int32_t cx = costBox.x + c * cellW + cellW / 2;
                const int32_t cy = costBox.y + 30 + r * cellH;
                const fheroes2::Sprite & icon = Assets::getImage( ICN::RESOURCE, costEntries[i].iconIdx );
                fheroes2::Blit( icon, display, cx - icon.width() / 2, cy + std::max<int32_t>( 0, ( 24 - icon.height() ) / 2 ) );
                const fheroes2::Text amtTxt( std::to_string( costEntries[i].amount ),
                                             costEntries[i].enough ? fheroes2::FontType::smallWhite() : fheroes2::FontType::smallYellow() );
                amtTxt.draw( cx - amtTxt.width() / 2, cy + 25, display );
            }
        }

        if ( buttons ) {
            const fheroes2::Sprite & bSpr = !canBuild ? buildDis : ( pressedBtn == 0 ? buildPrs : ( focusIdx == 0 ? buildFoc : buildDef ) );
            const fheroes2::Sprite & cSpr = ( pressedBtn == 1 ? cancelPrs : ( focusIdx == 1 ? cancelFoc : cancelDef ) );
            fheroes2::Copy( bSpr, 0, 0, display, btnBuildRect.x, btnBuildRect.y, btnBuildRect.width, btnBuildRect.height );
            fheroes2::Copy( cSpr, 0, 0, display, btnCancelRect.x, btnCancelRect.y, btnCancelRect.width, btnCancelRect.height );
        }
        else {
            const fheroes2::Sprite & oSpr = ( pressedBtn == 0 ? okPrs : okFoc );
            fheroes2::Copy( oSpr, 0, 0, display, btnOkRect.x, btnOkRect.y, btnOkRect.width, btnOkRect.height );
        }
    };

    drawTop();
    drawBottom();
    display.render();

    bool result = false;
    LocalEvent & le = LocalEvent::Get();
    le.reset();
    fheroes2::Time frameTimer;
    int32_t lastScrollPx = 0;

    while ( le.HandleEvents() ) {
        const double dt = std::clamp( frameTimer.getS(), 0.001, 0.05 );
        frameTimer.reset();

        const uint32_t down = hidKeysDown();
        const uint32_t held = hidKeysHeld();
        circlePosition cpad{};
        hidCircleRead( &cpad );

        bool topDirty = false;
        bool bottomDirty = false;
        int activate = -1;

        if ( maxScroll > 0 ) {
            if ( std::abs( cpad.dy ) > 18 ) {
                scroll = std::clamp( scroll - ( cpad.dy / 156.0 ) * 160.0 * dt, 0.0, static_cast<double>( maxScroll ) );
            }
            if ( held & KEY_DUP ) {
                scroll = std::clamp( scroll - 120.0 * dt, 0.0, static_cast<double>( maxScroll ) );
            }
            else if ( held & KEY_DDOWN ) {
                scroll = std::clamp( scroll + 120.0 * dt, 0.0, static_cast<double>( maxScroll ) );
            }
        }

        if ( down & KEY_B ) {
            break;
        }

        if ( buttons ) {
            if ( ( down & ( KEY_DLEFT | KEY_DRIGHT ) ) && canBuild ) {
                focusIdx = 1 - focusIdx;
                bottomDirty = true;
            }
            else if ( down & ( KEY_A | KEY_START ) ) {
                activate = focusIdx;
            }

            if ( down & KEY_TOUCH ) {
                touchPosition tp{};
                hidTouchRead( &tp );
                const fheroes2::Point pt( tp.px, tp.py + 240 );
                if ( canBuild && ( btnBuildRect & pt ) ) {
                    focusIdx = 0;
                    pressedBtn = 0;
                    bottomDirty = true;
                }
                else if ( btnCancelRect & pt ) {
                    focusIdx = 1;
                    pressedBtn = 1;
                    bottomDirty = true;
                }
            }
            else if ( !( held & KEY_TOUCH ) && pressedBtn >= 0 ) {
                activate = pressedBtn;
                pressedBtn = -1;
                bottomDirty = true;
            }

            if ( activate == 0 && canBuild ) {
                result = true;
                break;
            }
            if ( activate == 1 ) {
                break;
            }
        }
        else {
            if ( down & ( KEY_A | KEY_START | KEY_SELECT ) ) {
                break;
            }
            if ( down & KEY_TOUCH ) {
                touchPosition tp{};
                hidTouchRead( &tp );
                const fheroes2::Point pt( tp.px, tp.py + 240 );
                if ( btnOkRect & pt ) {
                    pressedBtn = 0;
                    bottomDirty = true;
                }
            }
            else if ( !( held & KEY_TOUCH ) && pressedBtn >= 0 ) {
                break;
            }
        }

        const int32_t curScrollPx = static_cast<int32_t>( std::lround( scroll ) );
        if ( curScrollPx != lastScrollPx ) {
            lastScrollPx = curScrollPx;
            topDirty = true;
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
    return result;
#else

    std::string extendedDescription = description;

    if ( BuildingStatus::ALLOW_BUILD != _status ) {
        const std::string & ext = GetConditionDescription();
        if ( !ext.empty() && ext != description ) {
            extendedDescription.append( "\n\n" );
            extendedDescription.append( ext );
        }
    }

    const fheroes2::Text descriptionText( std::move( extendedDescription ), fheroes2::FontType::normalWhite() );

    // prepare requirement build string
    std::string requirement;

    if ( _status != BuildingStatus::BUILD_DISABLE ) {
        requirement = fheroes2::getBuildingRequirementString( castle.GetRace(), static_cast<BuildingType>( _buildingType ) );
    }

    const bool requirementsPresent = !requirement.empty();

    const fheroes2::Text requirementTitle( _( "Requires:" ), fheroes2::FontType::normalWhite() );
    const fheroes2::Text requirementText( std::move( requirement ), fheroes2::FontType::normalWhite() );

    const int elementOffset = 10;

    int32_t requirementHeight = 0;
    if ( requirementsPresent ) {
        requirementHeight = requirementTitle.height() + requirementText.height( fheroes2::boxAreaWidthPx ) + elementOffset;
    }

    Resource::BoxSprite rbs( PaymentConditions::BuyBuilding( castle.GetRace(), _buildingType ), fheroes2::boxAreaWidthPx );

    const fheroes2::Sprite & buildingFrame = Assets::getImage( ICN::BLDGXTRA, 0 );

    const int32_t totalDialogHeight = elementOffset + buildingFrame.height() + elementOffset + descriptionText.height( fheroes2::boxAreaWidthPx ) + elementOffset
                                      + requirementHeight + rbs.GetArea().height;

    const Dialog::FrameBox dialogFrame( totalDialogHeight, buttons );
    const fheroes2::Rect & dialogRoi = dialogFrame.GetArea();

    fheroes2::Point pos{ dialogRoi.x + ( dialogRoi.width - buildingFrame.width() ) / 2, pos.y = dialogRoi.y + elementOffset };

    fheroes2::Display & display = fheroes2::Display::instance();
    fheroes2::Blit( buildingFrame, display, pos.x, pos.y );

    const fheroes2::Sprite & buildingImage
        = Assets::getImage( ICN::getBuildingIcnId( castle.GetRace() ), fheroes2::getIndexBuildingSprite( static_cast<BuildingType>( _buildingType ) ) );
    pos.x = dialogRoi.x + ( dialogRoi.width - buildingImage.width() ) / 2;
    pos.y += 1;
    fheroes2::Blit( buildingImage, display, pos.x, pos.y );

    fheroes2::Text buildingName( GetName(), fheroes2::FontType::smallWhite() );
    buildingName.fitToOneRow( 125 );
    pos.x = dialogRoi.x + ( dialogRoi.width - buildingName.width() ) / 2;
    pos.y += 58;
    buildingName.draw( pos.x, pos.y + 2, display );

    pos.x = dialogRoi.x;
    pos.y = dialogRoi.y + elementOffset + buildingFrame.height() + elementOffset;
    descriptionText.draw( pos.x, pos.y + 2, fheroes2::boxAreaWidthPx, display );

    pos.y += descriptionText.height( fheroes2::boxAreaWidthPx ) + elementOffset;
    if ( requirementsPresent ) {
        pos.x = dialogRoi.x + ( dialogRoi.width - requirementTitle.width() ) / 2;
        requirementTitle.draw( pos.x, pos.y + 2, display );

        pos.x = dialogRoi.x;
        pos.y += requirementTitle.height();
        requirementText.draw( pos.x, pos.y + 2, fheroes2::boxAreaWidthPx, display );

        pos.y += requirementText.height( fheroes2::boxAreaWidthPx ) + elementOffset;
    }

    rbs.SetPos( pos.x, pos.y );
    rbs.Redraw();

    LocalEvent & le = LocalEvent::Get();

    if ( !buttons ) {
        // This is a case when this dialog was called by the right mouse button press.

        display.render();

        while ( le.HandleEvents() ) {
            if ( !le.isMouseRightButtonPressed() ) {
                break;
            }
        }

        return false;
    }

    fheroes2::ButtonGroup buttonGroup( dialogRoi, Dialog::OK | Dialog::CANCEL );
    fheroes2::ButtonBase & buttonOkay = buttonGroup.button( 0 );
    const fheroes2::ButtonBase & buttonCancel = buttonGroup.button( 1 );

    if ( BuildingStatus::ALLOW_BUILD != castle.CheckBuyBuilding( _buildingType ) ) {
        buttonOkay.disable();
    }

    buttonGroup.draw();
    display.render();

    while ( le.HandleEvents() ) {
        const int result = buttonGroup.processEvents();
        if ( result != Dialog::ZERO ) {
            return result == Dialog::OK;
        }

        if ( le.isMouseRightButtonPressedInArea( buttonOkay.area() ) ) {
            fheroes2::showStandardTextMessage( _( "Okay" ), GetConditionDescription(), Dialog::ZERO );
        }
        else if ( le.isMouseRightButtonPressedInArea( buttonCancel.area() ) ) {
            fheroes2::showStandardTextMessage( _( "Cancel" ), _( "Exit this menu without doing anything." ), Dialog::ZERO );
        }
    }

    return false;
#endif
}

std::string BuildingInfo::GetConditionDescription() const
{
    switch ( _status ) {
    case BuildingStatus::NOT_TODAY:
    case BuildingStatus::NEED_CASTLE:
        return GetBuildConditionDescription( _status );

    case BuildingStatus::SHIPYARD_NOT_ALLOWED: {
        assert( _buildingType == BUILD_SHIPYARD );
        std::string res = _( "Cannot build %{name}. The castle is too far away from an ocean." );
        StringReplace( res, "%{name}", Castle::GetStringBuilding( BUILD_SHIPYARD, castle.GetRace() ) );
        return res;
    }

    case BuildingStatus::BUILD_DISABLE:
        return _( "This building has been disabled." );

    case BuildingStatus::LACK_RESOURCES: {
        std::string res = _( "Cannot afford the %{name}." );
        StringReplace( res, "%{name}", GetName() );
        return res;
    }

    case BuildingStatus::ALREADY_BUILT: {
        std::string res = _( "The %{name} is already built." );
        StringReplace( res, "%{name}", GetName() );
        return res;
    }

    case BuildingStatus::REQUIRES_BUILD: {
        std::string res = _( "Cannot build the %{name}." );
        StringReplace( res, "%{name}", GetName() );
        return res;
    }

    case BuildingStatus::ALLOW_BUILD: {
        std::string res = _( "Build %{name}." );
        StringReplace( res, "%{name}", GetName() );
        return res;
    }

    default:
        break;
    }

    return {};
}

void BuildingInfo::SetStatusMessage( StatusBar & bar ) const
{
    if ( _buildingType == BUILD_NOTHING ) {
        return;
    }

    switch ( _status ) {
    case BuildingStatus::NOT_TODAY:
    case BuildingStatus::ALREADY_BUILT:
    case BuildingStatus::NEED_CASTLE:
    case BuildingStatus::BUILD_DISABLE:
    case BuildingStatus::SHIPYARD_NOT_ALLOWED:
    case BuildingStatus::LACK_RESOURCES:
    case BuildingStatus::REQUIRES_BUILD:
    case BuildingStatus::ALLOW_BUILD:
        bar.ShowMessage( GetConditionDescription() );
        break;

    default:
        break;
    }
}

DwellingsBar::DwellingsBar( Castle & cstl, const fheroes2::Size & sz )
    : castle( cstl )
    , backsf( sz.width, sz.height )
{
    backsf.reset();

    content.reserve( CountBits( DWELLING_MONSTERS ) );

    for ( uint32_t dw = DWELLING_MONSTER1; dw <= DWELLING_MONSTER6; dw <<= 1 ) {
        content.emplace_back( dw );
    }

    SetContent( content );

    fheroes2::DrawBorder( backsf, fheroes2::GetColorId( 0xd0, 0xc0, 0x48 ) );
    setSingleItemSize( sz );
}

void DwellingsBar::RedrawBackground( const fheroes2::Rect & pos, fheroes2::Image & dstsf )
{
    fheroes2::Blit( backsf, dstsf, pos.x, pos.y );
}

void DwellingsBar::RedrawItem( DwellingItem & dwl, const fheroes2::Rect & pos, fheroes2::Image & dstsf )
{
    const uint32_t dwType = castle.GetActualDwelling( dwl.dwType );
    const Monster mons{ castle.GetRace(), dwType };

    const fheroes2::Sprite & mons32 = Assets::getImage( ICN::MONS32, mons.GetSpriteIndex() );
    fheroes2::Blit( mons32, dstsf, pos.x + ( pos.width - mons32.width() ) / 2, pos.y + ( pos.height - 3 - mons32.height() ) );

    if ( !castle.isBuild( dwType ) ) {
        fheroes2::Blit( Assets::getImage( ICN::CSLMARKER, 0 ), dstsf, pos.x + pos.width - 10, pos.y + 4 );

        return;
    }

    // Units available for hire.
    fheroes2::Text text( std::to_string( castle.getMonstersInDwelling( dwType ) ), fheroes2::FontType::smallWhite() );
    text.draw( pos.x + pos.width - text.width() - 3, pos.y + pos.height - text.height() + 1, dstsf );

    uint32_t grown = mons.GetGrown();
    if ( castle.isBuild( BUILD_WELL ) ) {
        grown += Castle::GetGrownWell();
    }
    if ( castle.isBuild( BUILD_WEL2 ) && DWELLING_MONSTER1 == dwType ) {
        grown += Castle::GetGrownWel2();
    }

    // Dwelling's growth.
    text.set( "+" + std::to_string( grown ), fheroes2::FontType::smallYellow() );
    text.draw( pos.x + pos.width - text.width() - 3, pos.y + 4, dstsf );
}

bool DwellingsBar::ActionBarLeftMouseSingleClick( DwellingItem & dwl )
{
    const uint32_t dwType = castle.GetActualDwelling( dwl.dwType );

    if ( castle.isBuild( dwType ) ) {
        castle.RecruitMonster( Dialog::RecruitMonster( { castle.GetRace(), dwType }, castle.getMonstersInDwelling( dwType ), true, -60 ) );
    }
    else if ( !castle.isBuild( BUILD_CASTLE ) )
        fheroes2::showStandardTextMessage( "", GetBuildConditionDescription( BuildingStatus::NEED_CASTLE ), Dialog::OK );
    else {
        const BuildingInfo _dwelling( castle, static_cast<BuildingType>( dwType ) );

        if ( _dwelling.DialogBuyBuilding( true ) ) {
            AudioManager::PlaySound( M82::BUILDTWN );
            castle.BuyBuilding( dwType );
        }
    }

    return true;
}

bool DwellingsBar::ActionBarRightMouseHold( DwellingItem & dwl )
{
    const uint32_t dwType = castle.GetActualDwelling( dwl.dwType );

    Dialog::DwellingInfo( { castle.GetRace(), dwType }, castle.getMonstersInDwelling( dwType ) );

    return true;
}
