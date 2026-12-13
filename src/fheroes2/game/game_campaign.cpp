/***************************************************************************
 *   fheroes2: https://github.com/ihhub/fheroes2                           *
 *   Copyright (C) 2020 - 2026                                             *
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
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>
#if defined( TARGET_NINTENDO_3DS )
// libctru/3ds/svc.h declares typedef enum MapEvent which clashes with fheroes2's struct MapEvent.
#define MapEvent CtrSvcMapEvent
#include <3ds.h>
#undef MapEvent
#endif

#include "army.h"
#include "army_troop.h"
#include "artifact.h"
#include "audio.h"
#include "audio_manager.h"
#include "battle.h"
#include "campaign_data.h"
#include "campaign_savedata.h"
#include "campaign_scenariodata.h"
#include "color.h"
#include "cursor.h"
#include "dialog.h"
#include "game.h" // IWYU pragma: associated
#include "game_assets.h"
#include "game_credits.h"
#include "game_hotkeys.h"
#include "game_io.h"
#include "game_language.h"
#include "game_mainmenu_ui.h"
#include "game_mode.h"
#include "game_over.h"
#include "game_video.h"
#include "game_video_type.h"
#include "heroes.h"
#include "highscores.h"
#include "icn.h"
#include "image.h"
#include "kingdom.h"
#include "localevent.h"
#include "logging.h"
#include "maps_fileinfo.h"
#include "math_base.h"
#include "monster.h"
#include "mus.h"
#include "players.h"
#include "race.h"
#include "resource.h"
#include "screen.h"
#include "settings.h"
#include "skill.h"
#include "timing.h"
#include "tools.h"
#include "translations.h"
#include "ui_3ds.h"
#include "ui_button.h"
#include "ui_campaign.h"
#include "ui_dialog.h"
#include "ui_font.h"
#include "ui_language.h"
#include "ui_text.h"
#include "ui_tool.h"
#include "ui_window.h"
#include "world.h"

namespace
{
    enum ScenarioIcon : uint32_t
    {
        SCENARIO_ICON_CLEARED = 0,
        SCENARIO_ICON_AVAILABLE = 1,
        SCENARIO_ICON_UNAVAILABLE = 2,
    };

    const int betrayalScenarioId = 4;

    std::vector<fheroes2::Point> getCampaignIconOffsets( const int campaignId, const bool archibaldLowerBetrayalBranch = false )
    {
        switch ( campaignId ) {
        case Campaign::ROLAND_CAMPAIGN:
            return { { 0, 1 }, { 2, 1 }, { 3, 0 }, { 4, 1 }, { 6, 1 }, { 8, 1 }, { 10, 2 }, { 10, 0 }, { 12, 1 }, { 14, 1 }, { 6, 2 } };
        case Campaign::ARCHIBALD_CAMPAIGN:
            if ( archibaldLowerBetrayalBranch ) {
                return { { 0, 1 }, { 2, 1 }, { 4, 0 }, { 4, 2 }, { 6, 1 }, { 8, 1 }, { 9, 0 }, { 10, 1 }, { 12, 0 }, { 12, 2 }, { 14, 1 }, { 6, 2 } };
            }
            else {
                return { { 0, 1 }, { 2, 1 }, { 4, 0 }, { 4, 2 }, { 6, 1 }, { 8, 1 }, { 9, 0 }, { 10, 1 }, { 12, 0 }, { 12, 2 }, { 14, 1 }, { 6, 0 } };
            }
        case Campaign::PRICE_OF_LOYALTY_CAMPAIGN:
            return { { 0, 0 }, { 2, 0 }, { 4, 1 }, { 4, 0 }, { 6, 1 }, { 7, 0 }, { 9, 1 }, { 10, 0 } };
        case Campaign::DESCENDANTS_CAMPAIGN:
            return { { 0, 1 }, { 2, 1 }, { 4, 0 }, { 4, 2 }, { 6, 1 }, { 8, 2 }, { 8, 0 }, { 10, 1 } };
        case Campaign::WIZARDS_ISLE_CAMPAIGN:
            return { { 0, 0 }, { 2, 0 }, { 4, 1 }, { 6, 0 } };
        case Campaign::VOYAGE_HOME_CAMPAIGN:
            return { { 0, 0 }, { 2, 0 }, { 4, 0 }, { 4, 1 } };
        default:
            // Implementing a new campaign? Add a new case!
            assert( 0 );
            return {};
        }
    }

    bool isBetrayalScenario( const Campaign::ScenarioInfoId & scenarioInfoId )
    {
        // Betrayal scenario is a special scenario of switching between campaigns. Next scenarios after this must have different campaign ID.
        for ( const Campaign::ScenarioInfoId & nextScenario : Campaign::CampaignData::getScenariosAfter( scenarioInfoId ) ) {
            if ( nextScenario.campaignId != scenarioInfoId.campaignId ) {
                return true;
            }
        }

        return false;
    }

    void getScenarioIconId( const Campaign::ScenarioInfoId & scenarioInfoId, int & iconsId, uint32_t & iconStatusOffset, uint32_t & selectedIconIdx )
    {
        iconsId = ICN::UNKNOWN;
        iconStatusOffset = 0;
        selectedIconIdx = 0;

        switch ( scenarioInfoId.campaignId ) {
        case Campaign::ROLAND_CAMPAIGN:
            iconsId = ICN::CAMPXTRG;
            iconStatusOffset = 10;
            selectedIconIdx = isBetrayalScenario( scenarioInfoId ) ? 17 : 14;
            return;
        case Campaign::ARCHIBALD_CAMPAIGN:
            iconsId = ICN::CAMPXTRE;
            iconStatusOffset = 10;
            selectedIconIdx = isBetrayalScenario( scenarioInfoId ) ? 14 : 17;
            return;
        case Campaign::PRICE_OF_LOYALTY_CAMPAIGN:
            iconsId = ICN::X_CMPEXT;
            iconStatusOffset = 0;
            selectedIconIdx = 4;
            return;
        case Campaign::DESCENDANTS_CAMPAIGN:
            iconsId = ICN::X_CMPEXT;
            iconStatusOffset = 0;
            selectedIconIdx = 7;
            return;
        case Campaign::WIZARDS_ISLE_CAMPAIGN:
            iconsId = ICN::X_CMPEXT;
            iconStatusOffset = 0;
            selectedIconIdx = 10;
            return;
        case Campaign::VOYAGE_HOME_CAMPAIGN:
            iconsId = ICN::X_CMPEXT;
            iconStatusOffset = 0;
            selectedIconIdx = 13;
            return;
        default:
            // Implementing a new campaign? Add a new case!
            assert( 0 );
            return;
        }
    }

    void DrawCampaignScenarioIcon( const int icnId, const uint32_t iconIdx, const fheroes2::Point & offset, const int posX, const int posY )
    {
        const fheroes2::Sprite & icon = Assets::getImage( icnId, iconIdx );
        fheroes2::Blit( icon, fheroes2::Display::instance(), offset.x + posX, offset.y + posY );
    }

    void addScenarioButton( fheroes2::ButtonGroup & buttonGroup, const int buttonId, const Campaign::ScenarioInfoId & scenarioInfo,
                            const std::vector<Campaign::ScenarioInfoId> & availableMaps, const std::vector<Campaign::ScenarioInfoId> & clearedMaps,
                            const fheroes2::Point & trackOffset, const bool archibaldLowerBetrayalBranch )
    {
        const int deltaY = 42;
        const int deltaX = 37;

        const std::vector<fheroes2::Point> & iconOffsets = getCampaignIconOffsets( scenarioInfo.campaignId, archibaldLowerBetrayalBranch );

        assert( scenarioInfo.scenarioId >= 0 && static_cast<size_t>( scenarioInfo.scenarioId ) < iconOffsets.size() );
        if ( scenarioInfo.scenarioId < 0 || static_cast<size_t>( scenarioInfo.scenarioId ) >= iconOffsets.size() ) {
            return;
        }

        fheroes2::Point offset = iconOffsets[scenarioInfo.scenarioId];
        offset.x *= deltaX;
        offset.y *= deltaY;

        // Price of loyalty's track doesn't respect the standard offset between icons.
        if ( scenarioInfo.campaignId == Campaign::CampaignID::PRICE_OF_LOYALTY_CAMPAIGN && scenarioInfo.scenarioId >= 5 ) {
            switch ( scenarioInfo.scenarioId ) {
            case 5:
                offset.x -= 2;
                break;
            case 6:
                offset.x -= 1;
                break;
            case 7:
                offset.x -= 4;
                break;
            default:
                break;
            }
        }

        offset.x -= 2;
        offset.y -= 2;

        int iconsId = -1;
        uint32_t iconStatusOffset = 0;
        uint32_t selectedIconIdx = 0;

        getScenarioIconId( scenarioInfo, iconsId, iconStatusOffset, selectedIconIdx );

        // available scenario (one of which should be selected)
        if ( std::find( availableMaps.begin(), availableMaps.end(), scenarioInfo ) != availableMaps.end() ) {
            const fheroes2::Sprite & availableIcon = Assets::getImage( iconsId, iconStatusOffset + SCENARIO_ICON_AVAILABLE );
            const fheroes2::Sprite & selectedIcon = Assets::getImage( iconsId, selectedIconIdx );
            buttonGroup.createButton( trackOffset.x + offset.x, trackOffset.y + offset.y, availableIcon, selectedIcon, buttonId );
        }
        // cleared scenario
        else if ( std::find( clearedMaps.begin(), clearedMaps.end(), scenarioInfo ) != clearedMaps.end() ) {
            if ( isBetrayalScenario( scenarioInfo ) ) {
                assert( static_cast<size_t>( betrayalScenarioId ) < iconOffsets.size() );
                offset = iconOffsets[betrayalScenarioId];
                offset.x *= deltaX;
                offset.y *= deltaY;

                offset.x -= 2;
                offset.y -= 2;
            }

            DrawCampaignScenarioIcon( iconsId, iconStatusOffset + SCENARIO_ICON_CLEARED, trackOffset, offset.x, offset.y );
        }
        else if ( !isBetrayalScenario( scenarioInfo ) ) {
            DrawCampaignScenarioIcon( iconsId, iconStatusOffset + SCENARIO_ICON_UNAVAILABLE, trackOffset, offset.x, offset.y );
        }
    }

    void DrawCampaignScenarioIcons( fheroes2::ButtonGroup & buttonGroup, const Campaign::CampaignData & campaignData, const fheroes2::Point & top,
                                    const int chosenScenarioId )
    {
        std::vector<int> prevScenarioNextMaps;
        const Campaign::CampaignSaveData & saveData = Campaign::CampaignSaveData::Get();
        const std::vector<Campaign::ScenarioInfoId> & clearedMaps = saveData.getFinishedMaps();

        std::vector<Campaign::ScenarioInfoId> availableMaps;
        if ( chosenScenarioId >= 0 ) {
            availableMaps.emplace_back( saveData.getCampaignID(), chosenScenarioId );
        }
        else {
            availableMaps
                = saveData.isStarting() ? campaignData.getStartingScenarios() : Campaign::CampaignData::getScenariosAfter( saveData.getLastCompletedScenarioInfoID() );
        }

        bool isBetrayalScenarioNext = false;
        for ( const Campaign::ScenarioInfoId & scenarioInfo : availableMaps ) {
            if ( isBetrayalScenario( scenarioInfo ) ) {
                isBetrayalScenarioNext = true;
                break;
            }
        }

        bool isBetrayalScenarioCompleted = false;
        if ( !isBetrayalScenarioNext ) {
            for ( const Campaign::ScenarioInfoId & scenarioInfo : clearedMaps ) {
                if ( isBetrayalScenario( scenarioInfo ) ) {
                    isBetrayalScenarioCompleted = true;
                    break;
                }
            }
        }

        int campaignTrack = ICN::UNKNOWN;

        bool archibaldLowerBetrayalBranch = false;

        switch ( campaignData.getCampaignID() ) {
        case Campaign::ROLAND_CAMPAIGN:
            if ( isBetrayalScenarioNext ) {
                campaignTrack = ICN::CTRACK04;
            }
            else if ( isBetrayalScenarioCompleted ) {
                campaignTrack = ICN::CTRACK02;
            }
            else {
                campaignTrack = ICN::CTRACK00;
            }
            break;
        case Campaign::ARCHIBALD_CAMPAIGN:
            if ( isBetrayalScenarioNext ) {
                // Archibald campaign is unique in terms of scenario branching so this is the only way to make it work.
                assert( !clearedMaps.empty() );
                if ( clearedMaps.back().scenarioId == 2 ) {
                    campaignTrack = ICN::CTRACK05;
                }
                else {
                    assert( clearedMaps.back().scenarioId == 3 );
                    campaignTrack = ICN::CTRACK06;
                    archibaldLowerBetrayalBranch = true;
                }
            }
            else if ( isBetrayalScenarioCompleted ) {
                campaignTrack = ICN::CTRACK01;
            }
            else {
                campaignTrack = ICN::CTRACK03;
            }
            break;
        case Campaign::PRICE_OF_LOYALTY_CAMPAIGN:
            campaignTrack = ICN::X_TRACK1;
            break;
        case Campaign::DESCENDANTS_CAMPAIGN:
            campaignTrack = ICN::X_TRACK2;
            break;
        case Campaign::WIZARDS_ISLE_CAMPAIGN:
            campaignTrack = ICN::X_TRACK3;
            break;
        case Campaign::VOYAGE_HOME_CAMPAIGN:
            campaignTrack = ICN::X_TRACK4;
            break;
        default:
            // Implementing a new campaign? Add a new case!
            assert( 0 );
            return;
        }

        const fheroes2::Sprite & track = Assets::getImage( campaignTrack, 0 );
        const fheroes2::Point trackOffset( top.x + track.x(), top.y + track.y() );
        fheroes2::Blit( track, fheroes2::Display::instance(), trackOffset.x, trackOffset.y );

        if ( isBetrayalScenarioCompleted ) {
            assert( campaignData.getCampaignID() == Campaign::ROLAND_CAMPAIGN || campaignData.getCampaignID() == Campaign::ARCHIBALD_CAMPAIGN );

            const bool isRolandCurrentCampaign = ( campaignData.getCampaignID() == Campaign::ROLAND_CAMPAIGN );

            const Campaign::CampaignData & beforeCampaignData
                = Campaign::CampaignData::getCampaignData( isRolandCurrentCampaign ? Campaign::ARCHIBALD_CAMPAIGN : Campaign::ROLAND_CAMPAIGN );
            const Campaign::CampaignData & currentCampaignData
                = Campaign::CampaignData::getCampaignData( isRolandCurrentCampaign ? Campaign::ROLAND_CAMPAIGN : Campaign::ARCHIBALD_CAMPAIGN );

            int scenarioCounter = 0;

            for ( const Campaign::ScenarioData & scenarioData : beforeCampaignData.getAllScenarios() ) {
                if ( scenarioData.getScenarioID() <= betrayalScenarioId || isBetrayalScenario( scenarioData.getScenarioInfoId() ) ) {
                    const Campaign::ScenarioInfoId scenarioInfo{ scenarioData.getCampaignId(), scenarioData.getScenarioID() };
                    addScenarioButton( buttonGroup, scenarioCounter, scenarioInfo, availableMaps, clearedMaps, trackOffset, archibaldLowerBetrayalBranch );
                    ++scenarioCounter;
                }
            }

            for ( const Campaign::ScenarioData & scenarioData : currentCampaignData.getAllScenarios() ) {
                if ( scenarioData.getScenarioID() > betrayalScenarioId ) {
                    const Campaign::ScenarioInfoId scenarioInfo{ scenarioData.getCampaignId(), scenarioData.getScenarioID() };
                    addScenarioButton( buttonGroup, scenarioCounter, scenarioInfo, availableMaps, clearedMaps, trackOffset, archibaldLowerBetrayalBranch );
                    ++scenarioCounter;
                }
            }
        }
        else {
            const std::vector<Campaign::ScenarioData> & scenarios = campaignData.getAllScenarios();
            for ( size_t i = 0; i < scenarios.size(); ++i ) {
                const Campaign::ScenarioInfoId scenarioInfo{ scenarios[i].getCampaignId(), scenarios[i].getScenarioID() };
                addScenarioButton( buttonGroup, static_cast<int>( i ), scenarioInfo, availableMaps, clearedMaps, trackOffset, archibaldLowerBetrayalBranch );
            }
        }
    }

    void DrawCampaignScenarioDescription( const Campaign::ScenarioData & scenario, const fheroes2::Point & top )
    {
        fheroes2::Display & display = fheroes2::Display::instance();

        const std::vector<Campaign::ScenarioBonusData> & bonuses = scenario.getBonuses();
        fheroes2::Text mapName( scenario.getScenarioName(), fheroes2::FontType::normalWhite() );
        mapName.fitToOneRow( 200 );
        mapName.draw( top.x + 197 + ( 200 - mapName.width() ) / 2, top.y + 99 - mapName.height() / 2, display );

        int scenarioId = scenario.getScenarioID() + 1;
        if ( isBetrayalScenario( scenario.getScenarioInfoId() ) ) {
            assert( scenario.getCampaignId() == Campaign::ARCHIBALD_CAMPAIGN || scenario.getCampaignId() == Campaign::ROLAND_CAMPAIGN );
            scenarioId = betrayalScenarioId + 1;
        }

        const fheroes2::Text campaignMapId( std::to_string( scenarioId ), fheroes2::FontType::normalWhite() );
        campaignMapId.draw( top.x + 172 - campaignMapId.width() / 2, top.y + 99 - campaignMapId.height() / 2, display );

        fheroes2::Text mapDescription( scenario.getDescription(), fheroes2::FontType::normalWhite() );
        mapDescription.setUniformVerticalAlignment( false );
        mapDescription.draw( top.x + 34, top.y + 134, 356, display );

        const int textChoiceWidth = 160;
        const fheroes2::Point initialOffset{ top.x + 425, top.y + 211 };

        for ( size_t i = 0; i < bonuses.size(); ++i ) {
            fheroes2::Text choice( bonuses[i].getName(), fheroes2::FontType::normalWhite() );
            choice.fitToOneRow( textChoiceWidth );

            choice.draw( initialOffset.x, initialOffset.y + 22 * static_cast<int>( i ) - choice.height() / 2, display );
        }
    }

    bool displayScenarioBonusPopupWindow( const Campaign::ScenarioData & scenario, const fheroes2::Point & top )
    {
        const std::vector<Campaign::ScenarioBonusData> & bonuses = scenario.getBonuses();
        if ( bonuses.empty() ) {
            // Nothing to process.
            return false;
        }

        const LocalEvent & le = LocalEvent::Get();

        for ( size_t i = 0; i < bonuses.size(); ++i ) {
            if ( le.isMouseRightButtonPressedInArea( { top.x + 414, top.y + 198 + 22 * static_cast<int>( i ), 200, 22 } ) ) {
                fheroes2::showScenarioBonusDataPopupWindow( bonuses[i] );
                return true;
            }
        }

        return false;
    }

    void drawObtainedCampaignAwards( const Campaign::CampaignSaveData & campaignSaveData, const fheroes2::Point & top )
    {
        if ( isBetrayalScenario( campaignSaveData.getCurrentScenarioInfoId() ) ) {
            return;
        }

        const int textAwardWidth = 180;

        // if there are more than 3 awards, we need to reduce the offset between text so that it doesn't overflow out of the text box
        const std::vector<Campaign::CampaignAwardData> obtainedAwards = campaignSaveData.getObtainedCampaignAwards();
        const size_t awardCount = obtainedAwards.size();
        const size_t indexEnd = awardCount <= 4 ? awardCount : 4;
        const int yOffset = awardCount > 3 ? 16 : 22;
        const int initialOffsetY = 102;

        fheroes2::Display & display = fheroes2::Display::instance();

        if ( awardCount == 0 ) {
            const fheroes2::Text text( _( "None" ), fheroes2::FontType::normalWhite() );
            text.draw( top.x + 425, top.y + initialOffsetY - text.height() / 2, textAwardWidth, display );
            return;
        }

        fheroes2::Text award;
        for ( size_t i = 0; i < indexEnd; ++i ) {
            if ( i < 3 ) {
                award.set( obtainedAwards[i].getName(), fheroes2::FontType::normalWhite() );
            }
            else {
                // if we have exactly 4 obtained awards, display the fourth award, otherwise show "and more..."
                award.set( awardCount == 4 ? obtainedAwards[i].getName() : std::string( _( "and more..." ) ), fheroes2::FontType::normalWhite() );
            }

            award.fitToOneRow( textAwardWidth );
            award.draw( top.x + 425 + ( textAwardWidth - award.width() ) / 2, top.y + initialOffsetY + yOffset * static_cast<int>( i ) - award.height() / 2, display );
        }
    }

    bool displayScenarioAwardsPopupWindow( const Campaign::CampaignSaveData & campaignSaveData, const fheroes2::Point & top )
    {
        if ( isBetrayalScenario( campaignSaveData.getCurrentScenarioInfoId() ) ) {
            return false;
        }

        const std::vector<Campaign::CampaignAwardData> obtainedAwards = campaignSaveData.getObtainedCampaignAwards();
        if ( obtainedAwards.empty() ) {
            // Nothing to process.
            return false;
        }

        const size_t awardCount = obtainedAwards.size();
        const size_t indexEnd = awardCount <= 4 ? awardCount : 4;
        const int yOffset = awardCount > 3 ? 16 : 22;

        const LocalEvent & le = LocalEvent::Get();

        for ( size_t i = 0; i < indexEnd; ++i ) {
            if ( le.isMouseRightButtonPressedInArea( { top.x + 414, top.y + 100 - yOffset / 2 + yOffset * static_cast<int>( i ), 200, yOffset } ) ) {
                fheroes2::showAwardDataPopupWindow( obtainedAwards[i] );
                return true;
            }
        }

        return false;
    }

    void replaceArmy( Army & army, const std::vector<Troop> & troops )
    {
        army.Clean();

        const size_t size = std::min( army.Size(), troops.size() );

        for ( size_t i = 0; i < size; ++i ) {
            Troop * troop = army.GetTroop( i );
            assert( troop != nullptr );

            troop->Set( troops[i] );
        }

        assert( army.isValid() );
    }

    void setHeroAndArmyBonus( Heroes * hero, const Campaign::ScenarioInfoId & scenarioInfoId )
    {
        switch ( scenarioInfoId.campaignId ) {
        case Campaign::ARCHIBALD_CAMPAIGN: {
            if ( scenarioInfoId.scenarioId != 6 ) {
                assert( 0 ); // no other scenario has this bonus
                return;
            }
            switch ( hero->GetRace() ) {
            case Race::NECR:
                replaceArmy( hero->GetArmy(), { { Monster::SKELETON, 50 }, { Monster::ROYAL_MUMMY, 18 }, { Monster::VAMPIRE_LORD, 8 } } );
                break;
            case Race::WRLK:
                replaceArmy( hero->GetArmy(), { { Monster::CENTAUR, 40 }, { Monster::GARGOYLE, 24 }, { Monster::GRIFFIN, 18 } } );
                break;
            case Race::BARB:
                replaceArmy( hero->GetArmy(), { { Monster::ORC_CHIEF, 12 }, { Monster::OGRE, 18 }, { Monster::GOBLIN, 40 } } );
                break;
            default:
                assert( 0 ); // bonus changed?
            }
            const uint32_t exp = hero->GetExperience();
            if ( exp < 5000 ) {
                hero->IncreaseExperience( 5000 - exp, true );
            }
            break;
        }
        default:
            assert( 0 ); // some new campaign that uses this bonus?
        }
    }

    Heroes * getHeroToApplyBonusOrAwards( const Campaign::ScenarioInfoId & scenarioInfoId, const Kingdom & kingdom )
    {
        {
            static const std::map<std::pair<int, int>, int> targetHeroes = { // Final Justice
                                                                             { { Campaign::ROLAND_CAMPAIGN, 9 }, Heroes::ROLAND },
                                                                             // Apocalypse
                                                                             { { Campaign::ARCHIBALD_CAMPAIGN, 10 }, Heroes::ARCHIBALD },
                                                                             // Blood is Thicker
                                                                             { { Campaign::VOYAGE_HOME_CAMPAIGN, 3 }, Heroes::GALLAVANT } };

            const auto iter = targetHeroes.find( { scenarioInfoId.campaignId, scenarioInfoId.scenarioId } );
            if ( iter != targetHeroes.end() ) {
                // The "special" kingdom heroes may have the ID of another hero, but a custom name and portrait,
                // so the search should be performed by the portrait ID
                for ( Heroes * hero : kingdom.GetHeroes() ) {
                    assert( hero != nullptr );

                    if ( hero->getPortraitId() == iter->second ) {
                        return hero;
                    }
                }

                DEBUG_LOG( DBG_GAME, DBG_WARN,
                           "the hero to whom bonuses or awards should be applied has not been found"
                               << ", campaign id: " << scenarioInfoId.campaignId << ", scenario id: " << scenarioInfoId.scenarioId )
            }
        }

        {
            static const std::map<std::pair<int, int>, int> targetRaces = { // Defender
                                                                            { { Campaign::ROLAND_CAMPAIGN, 5 }, Race::SORC },
                                                                            // The Wayward Son
                                                                            { { Campaign::DESCENDANTS_CAMPAIGN, 2 }, Race::SORC },
                                                                            // The Epic Battle
                                                                            { { Campaign::DESCENDANTS_CAMPAIGN, 7 }, Race::SORC } };

            const auto iter = targetRaces.find( { scenarioInfoId.campaignId, scenarioInfoId.scenarioId } );
            if ( iter != targetRaces.end() ) {
                for ( Heroes * hero : kingdom.GetHeroes() ) {
                    assert( hero != nullptr );

                    if ( hero->GetRace() == iter->second ) {
                        return hero;
                    }
                }

                DEBUG_LOG( DBG_GAME, DBG_WARN,
                           "the hero to whom bonuses or awards should be applied has not been found"
                               << ", campaign id: " << scenarioInfoId.campaignId << ", scenario id: " << scenarioInfoId.scenarioId )
            }
        }

        // By default, bonuses and awards are applied to the best hero of the kingdom
        return kingdom.GetBestHero();
    }

    void SetScenarioBonus( const Campaign::ScenarioInfoId & scenarioInfoId, const Campaign::ScenarioBonusData & scenarioBonus )
    {
        const Players & sortedPlayers = Settings::Get().GetPlayers();
        for ( const Player * player : sortedPlayers ) {
            if ( player == nullptr ) {
                continue;
            }

            if ( !player->isControlHuman() ) {
                continue;
            }

            Kingdom & kingdom = world.GetKingdom( player->GetColor() );

            switch ( scenarioBonus._type ) {
            case Campaign::ScenarioBonusData::RESOURCES:
                kingdom.AddFundsResource( Funds( scenarioBonus._subType, scenarioBonus._amount ) );

                break;
            case Campaign::ScenarioBonusData::ARTIFACT: {
                Heroes * hero = getHeroToApplyBonusOrAwards( scenarioInfoId, kingdom );
                assert( hero != nullptr );

                if ( hero != nullptr ) {
                    Artifact artifact( scenarioBonus._subType );

                    if ( artifact == Artifact::SPELL_SCROLL ) {
                        artifact.SetSpell( scenarioBonus._artifactSpellId );
                    }

                    hero->PickupArtifact( artifact );
                }

                break;
            }
            case Campaign::ScenarioBonusData::TROOP: {
                Heroes * hero = getHeroToApplyBonusOrAwards( scenarioInfoId, kingdom );
                assert( hero != nullptr );

                if ( hero != nullptr ) {
                    hero->GetArmy().JoinTroop( Troop( Monster( scenarioBonus._subType ), scenarioBonus._amount ) );
                }

                break;
            }
            case Campaign::ScenarioBonusData::SPELL: {
                Heroes * hero = getHeroToApplyBonusOrAwards( scenarioInfoId, kingdom );
                assert( hero != nullptr );

                if ( hero != nullptr ) {
                    hero->AppendSpellToBook( scenarioBonus._subType, true );
                }

                break;
            }
            case Campaign::ScenarioBonusData::STARTING_RACE:
                Players::SetPlayerRace( player->GetColor(), scenarioBonus._subType );

                break;
            case Campaign::ScenarioBonusData::STARTING_RACE_AND_ARMY: {
                Heroes * hero = getHeroToApplyBonusOrAwards( scenarioInfoId, kingdom );
                assert( hero != nullptr );

                if ( hero != nullptr ) {
                    setHeroAndArmyBonus( hero, scenarioInfoId );
                }

                break;
            }
            case Campaign::ScenarioBonusData::SKILL_PRIMARY: {
                Heroes * hero = getHeroToApplyBonusOrAwards( scenarioInfoId, kingdom );
                assert( hero != nullptr );

                if ( hero != nullptr ) {
                    for ( int32_t i = 0; i < scenarioBonus._amount; ++i ) {
                        hero->IncreasePrimarySkill( scenarioBonus._subType );
                    }
                }

                break;
            }
            case Campaign::ScenarioBonusData::SKILL_SECONDARY: {
                Heroes * hero = getHeroToApplyBonusOrAwards( scenarioInfoId, kingdom );
                assert( hero != nullptr );

                if ( hero != nullptr ) {
                    hero->LearnSkill( Skill::Secondary( scenarioBonus._subType, scenarioBonus._amount ) );
                }

                break;
            }
            default:
                assert( 0 );
            }
        }
    }

    // apply only the ones that are applied at the start (artifact, spell, carry-over troops)
    // the rest will be applied based on the situation required
    void applyObtainedCampaignAwards( const Campaign::ScenarioInfoId & currentScenarioInfoId, const std::vector<Campaign::CampaignAwardData> & awards )
    {
        const PlayerColorsSet humanColor = Players::HumanColors();
        assert( Color::Count( humanColor ) == 1 );

        const Players & sortedPlayers = Settings::Get().GetPlayers();
        const Kingdom & humanKingdom = world.GetKingdom( static_cast<PlayerColor>( humanColor ) );

        for ( size_t i = 0; i < awards.size(); ++i ) {
            if ( currentScenarioInfoId.scenarioId < awards[i]._startScenarioID ) {
                continue;
            }

            switch ( awards[i]._type ) {
            case Campaign::CampaignAwardData::TYPE_GET_ARTIFACT: {
                Heroes * hero = getHeroToApplyBonusOrAwards( currentScenarioInfoId, humanKingdom );
                assert( hero != nullptr );

                if ( hero != nullptr ) {
                    hero->PickupArtifact( Artifact( awards[i]._subType ) );

                    // Some artifacts increase the Spell Power of the hero we have to set spell points to maximum.
                    hero->SetSpellPoints( std::max( hero->GetSpellPoints(), hero->GetMaxSpellPoints() ) );
                }

                break;
            }
            case Campaign::CampaignAwardData::TYPE_GET_SPELL: {
                Heroes * hero = getHeroToApplyBonusOrAwards( currentScenarioInfoId, humanKingdom );
                assert( hero != nullptr );

                if ( hero != nullptr ) {
                    hero->AppendSpellToBook( awards[i]._subType, true );
                }

                break;
            }
            case Campaign::CampaignAwardData::TYPE_DEFEAT_ENEMY_HERO:
                for ( const Player * player : sortedPlayers ) {
                    const Kingdom & kingdom = world.GetKingdom( player->GetColor() );
                    const VecHeroes & heroes = kingdom.GetHeroes();

                    for ( size_t j = 0; j < heroes.size(); ++j ) {
                        assert( heroes[j] != nullptr );

                        if ( heroes[j]->GetID() == awards[i]._subType ) {
                            heroes[j]->Dismiss( Battle::RESULT_LOSS );
                            break;
                        }
                    }
                }

                break;
            case Campaign::CampaignAwardData::TYPE_CARRY_OVER_FORCES: {
                Heroes * hero = getHeroToApplyBonusOrAwards( currentScenarioInfoId, humanKingdom );
                assert( hero != nullptr );

                if ( hero != nullptr ) {
                    Army & heroArmy = hero->GetArmy();
                    const std::vector<Troop> & carryOverTroops = Campaign::CampaignSaveData::Get().getCarryOverTroops();

                    if ( std::any_of( carryOverTroops.begin(), carryOverTroops.end(), []( const Troop & troop ) { return troop.isValid(); } ) ) {
                        replaceArmy( heroArmy, carryOverTroops );
                    }
                    else {
                        heroArmy.Reset();
                    }
                }

                break;
            }
            default:
                break;
            }
        }
    }

    void playPreviousScenarioVideo()
    {
        const Campaign::CampaignSaveData & saveData = Campaign::CampaignSaveData::Get();
        if ( saveData.isStarting() ) {
            return;
        }

        const Campaign::ScenarioInfoId & lastCompletedScenarioInfoId = saveData.getLastCompletedScenarioInfoID();

        const Campaign::CampaignData & campaignData = Campaign::CampaignData::getCampaignData( lastCompletedScenarioInfoId.campaignId );

        const std::vector<Campaign::ScenarioData> & scenarios = campaignData.getAllScenarios();
        assert( lastCompletedScenarioInfoId.scenarioId >= 0 && static_cast<size_t>( lastCompletedScenarioInfoId.scenarioId ) < scenarios.size() );
        const Campaign::ScenarioData & completedScenario = scenarios[lastCompletedScenarioInfoId.scenarioId];

        if ( !completedScenario.getEndScenarioVideoPlayback().empty() ) {
            AudioManager::ResetAudio();

            for ( const auto & item : completedScenario.getEndScenarioVideoPlayback() ) {
                Video::ShowVideo( item );
            }

            AudioManager::ResetAudio();
        }
    }

    void playCurrentScenarioVideo()
    {
        const Campaign::CampaignSaveData & saveData = Campaign::CampaignSaveData::Get();

        const Campaign::ScenarioInfoId & currentScenarioInfoId = saveData.getCurrentScenarioInfoId();

        const Campaign::CampaignData & campaignData = Campaign::CampaignData::getCampaignData( currentScenarioInfoId.campaignId );

        const std::vector<Campaign::ScenarioData> & scenarios = campaignData.getAllScenarios();
        assert( currentScenarioInfoId.scenarioId >= 0 && static_cast<size_t>( currentScenarioInfoId.scenarioId ) < scenarios.size() );
        const Campaign::ScenarioData & scenario = scenarios[currentScenarioInfoId.scenarioId];

        if ( !scenario.getStartScenarioVideoPlayback().empty() ) {
            AudioManager::ResetAudio();

            for ( const auto & item : scenario.getStartScenarioVideoPlayback() ) {
                Video::ShowVideo( item );
            }

            AudioManager::ResetAudio();
        }
    }

    int getCampaignButtonId( const int campaignId )
    {
        switch ( campaignId ) {
        case Campaign::ROLAND_CAMPAIGN:
            return ICN::GOOD_CAMPAIGN_BUTTONS;
        case Campaign::ARCHIBALD_CAMPAIGN:
            return ICN::EVIL_CAMPAIGN_BUTTONS;
        case Campaign::PRICE_OF_LOYALTY_CAMPAIGN:
        case Campaign::DESCENDANTS_CAMPAIGN:
        case Campaign::WIZARDS_ISLE_CAMPAIGN:
        case Campaign::VOYAGE_HOME_CAMPAIGN:
            return ICN::POL_CAMPAIGN_BUTTONS;
        default:
            // Implementing a new campaign? Add a new case!
            assert( 0 );
            return ICN::UNKNOWN;
        }
    }

    void drawCampaignNameHeader( const int campaignId, fheroes2::Image & output, const fheroes2::Point & offset )
    {
        // Add extra image header if supported
        uint32_t campaignNameHeader = ICN::UNKNOWN;

        switch ( campaignId ) {
        case Campaign::PRICE_OF_LOYALTY_CAMPAIGN:
            campaignNameHeader = 15;
            break;
        case Campaign::DESCENDANTS_CAMPAIGN:
            campaignNameHeader = 16;
            break;
        case Campaign::WIZARDS_ISLE_CAMPAIGN:
            campaignNameHeader = 17;
            break;
        case Campaign::VOYAGE_HOME_CAMPAIGN:
            campaignNameHeader = 18;
            break;
        default:
            return;
        }

        const fheroes2::Sprite & header = Assets::getImage( ICN::X_CMPEXT, campaignNameHeader );
        fheroes2::Blit( header, output, offset.x + 24, offset.y + 25 );
    }

    void playCampaignMusic( const int campaignId )
    {
        switch ( campaignId ) {
        case Campaign::ROLAND_CAMPAIGN:
        case Campaign::PRICE_OF_LOYALTY_CAMPAIGN:
        case Campaign::DESCENDANTS_CAMPAIGN:
        case Campaign::WIZARDS_ISLE_CAMPAIGN:
        case Campaign::VOYAGE_HOME_CAMPAIGN:
            AudioManager::PlayMusicAsync( MUS::ROLAND_CAMPAIGN_SCREEN, Music::PlaybackMode::REWIND_AND_PLAY_INFINITE );
            break;
        case Campaign::ARCHIBALD_CAMPAIGN:
            AudioManager::PlayMusicAsync( MUS::ARCHIBALD_CAMPAIGN_SCREEN, Music::PlaybackMode::REWIND_AND_PLAY_INFINITE );
            break;
        default:
            // Implementing a new campaign? Add a new case!
            assert( 0 );
            break;
        }
    }

    std::string getCampaignDifficultyText( const int32_t difficulty )
    {
        switch ( difficulty ) {
        case Campaign::CampaignDifficulty::Decreased:
            return { _( "campaignDifficulty|Decreased" ) };
        case Campaign::CampaignDifficulty::Default:
            // Original campaign difficulty.
            return { _( "campaignDifficulty|Default" ) };
        case Campaign::CampaignDifficulty::Increased:
            return { _( "campaignDifficulty|Increased" ) };
        default:
            // Did you add a new campaign difficulty? Add the logic above!
            assert( 0 );
            return {};
        }
    }

    int32_t setCampaignDifficulty( int32_t currentDifficulty )
    {
        // Adapt dialog width to translation.
        const fheroes2::Text decreasedDifficultyName( getCampaignDifficultyText( Campaign::CampaignDifficulty::Decreased ), fheroes2::FontType::normalWhite() );
        const fheroes2::Text defaultDifficultyName( getCampaignDifficultyText( Campaign::CampaignDifficulty::Default ), fheroes2::FontType::normalWhite() );
        const fheroes2::Text increasedDifficultyName( getCampaignDifficultyText( Campaign::CampaignDifficulty::Increased ), fheroes2::FontType::normalWhite() );

        const int32_t widestWordWidth = std::max( { decreasedDifficultyName.width(), defaultDifficultyName.width(), increasedDifficultyName.width() } );
        const int32_t iconSize = 65;
        const int32_t iconLateralMarginWidth = 10;
        const int32_t iconAndBordersWidth = iconSize + iconLateralMarginWidth * 2;

        int32_t compensationForWideWord = 0;
        if ( widestWordWidth > iconAndBordersWidth ) {
            compensationForWideWord = widestWordWidth - iconAndBordersWidth;
        }

        const int32_t dialogWidth = 300 + compensationForWideWord * 3;

        // Adapt dialog height to translation.
        const char * decreasedDifficultyDescription
            = _( "Choose this difficulty to experience the game's story with decreased challenge. The AI will be weaker than at the default difficulty." );
        const char * defaultDifficultyDescription
            = _( "Choose this difficulty to experience the campaign as close to the original design as possible with the fheroes2 AI." );
        const char * increasedDifficultyDescription
            = _( "Choose this difficulty if you want more of a challenge. The AI will be stronger than at the default difficulty." );

        fheroes2::Text descriptionDecreased( decreasedDifficultyDescription, fheroes2::FontType::normalWhite() );
        fheroes2::Text descriptionDefault( defaultDifficultyDescription, fheroes2::FontType::normalWhite() );
        fheroes2::Text descriptionIncreased( increasedDifficultyDescription, fheroes2::FontType::normalWhite() );

        descriptionDecreased.setUniformVerticalAlignment( false );
        descriptionDefault.setUniformVerticalAlignment( false );
        descriptionIncreased.setUniformVerticalAlignment( false );

        const int32_t descriptionOffsetX = 8;
        const int32_t descriptionAreaWidth = dialogWidth - descriptionOffsetX * 2;
        const int32_t tallestDescriptionHeight = std::max( { descriptionDecreased.height( descriptionAreaWidth ), descriptionDefault.height( descriptionAreaWidth ),
                                                             descriptionIncreased.height( descriptionAreaWidth ) } );

        const int32_t descriptionOffsetY = 140;
        const int32_t areaAboveAndBelowDescription = descriptionOffsetY + 40;

        fheroes2::StandardWindow frameborder( dialogWidth, tallestDescriptionHeight + areaAboveAndBelowDescription, true );
        const fheroes2::Rect & windowRoi = frameborder.activeArea();

        const bool isEvilInterface = Settings::Get().isEvilInterfaceEnabled();
        const int buttonIcnId = isEvilInterface ? ICN::BUTTON_SMALL_OKAY_EVIL : ICN::BUTTON_SMALL_OKAY_GOOD;
        fheroes2::Button buttonOk;
        frameborder.renderButton( buttonOk, buttonIcnId, 0, 1, { 0, 5 }, fheroes2::StandardWindow::Padding::BOTTOM_CENTER );

        fheroes2::Display & display = fheroes2::Display::instance();

        const fheroes2::Text caption( _( "Campaign Difficulty" ), fheroes2::FontType::normalYellow() );
        caption.draw( windowRoi.x + ( windowRoi.width - caption.width() ) / 2, windowRoi.y + 10, display );

        const int32_t pawnIconOffsetX = windowRoi.x + ( windowRoi.width - iconSize ) / 2 - windowRoi.width / 3;
        const int32_t horseIconOffsetX = windowRoi.x + ( windowRoi.width - iconSize ) / 2;
        const int32_t rookIconOffsetX = windowRoi.x + ( windowRoi.width - iconSize ) / 2 + windowRoi.width / 3;

        const std::array<fheroes2::Point, 3> difficultyIconOffsets{ fheroes2::Point{ pawnIconOffsetX, windowRoi.y + 40 },
                                                                    fheroes2::Point{ horseIconOffsetX, windowRoi.y + 40 },
                                                                    fheroes2::Point{ rookIconOffsetX, windowRoi.y + 40 } };

        const int icnIndex = isEvilInterface ? 1 : 0;

        for ( int i = 0; i < 3; ++i ) {
            const fheroes2::Sprite & icon = Assets::getImage( ICN::DIFFICULTY_ICON_EASY + i, icnIndex );
            fheroes2::Copy( icon, 0, 0, display, difficultyIconOffsets[i].x, difficultyIconOffsets[i].y, iconSize, iconSize );
            fheroes2::addGradientShadow( icon, display, { difficultyIconOffsets[i].x, difficultyIconOffsets[i].y }, { -5, 5 } );
        }

        const fheroes2::Sprite & selectionImage = Assets::getImage( ICN::NGEXTRA, 62 );

        fheroes2::MovableSprite selection( selectionImage );

        const std::array<fheroes2::Rect, 3> difficultyArea{ fheroes2::Rect( difficultyIconOffsets[0].x - 3, difficultyIconOffsets[0].y - 3, selectionImage.width(),
                                                                            selectionImage.height() ),
                                                            fheroes2::Rect( difficultyIconOffsets[1].x - 3, difficultyIconOffsets[1].y - 3, selectionImage.width(),
                                                                            selectionImage.height() ),
                                                            fheroes2::Rect( difficultyIconOffsets[2].x - 3, difficultyIconOffsets[2].y - 3, selectionImage.width(),
                                                                            selectionImage.height() ) };

        const fheroes2::Point textOffset{ windowRoi.x + descriptionOffsetX, windowRoi.y + descriptionOffsetY };
        fheroes2::ImageRestorer restorer( display, textOffset.x, textOffset.y, descriptionAreaWidth, tallestDescriptionHeight );

        auto redrawDifficultyElements = [&]() {
            switch ( currentDifficulty ) {
            case Campaign::CampaignDifficulty::Decreased:
                descriptionDecreased.draw( textOffset.x, textOffset.y, descriptionAreaWidth, display );
                selection.setPosition( difficultyArea[0].x, difficultyArea[0].y );
                break;
            case Campaign::CampaignDifficulty::Default:
                descriptionDefault.draw( textOffset.x, textOffset.y, descriptionAreaWidth, display );
                selection.setPosition( difficultyArea[1].x, difficultyArea[1].y );
                break;
            case Campaign::CampaignDifficulty::Increased:
                descriptionIncreased.draw( textOffset.x, textOffset.y, descriptionAreaWidth, display );
                selection.setPosition( difficultyArea[2].x, difficultyArea[2].y );
                break;
            default:
                // Did you add a new difficulty level for campaigns? Add the logic above!
                assert( 0 );
                break;
            }
        };

        redrawDifficultyElements();

        decreasedDifficultyName.draw( difficultyArea[0].x + ( difficultyArea[0].width - decreasedDifficultyName.width() ) / 2,
                                      difficultyArea[0].y + difficultyArea[0].height + 5, display );
        defaultDifficultyName.draw( difficultyArea[1].x + ( difficultyArea[1].width - defaultDifficultyName.width() ) / 2,
                                    difficultyArea[1].y + difficultyArea[1].height + 5, display );
        increasedDifficultyName.draw( difficultyArea[2].x + ( difficultyArea[2].width - increasedDifficultyName.width() ) / 2,
                                      difficultyArea[2].y + difficultyArea[2].height + 5, display );

        display.render();

        LocalEvent & le = LocalEvent::Get();
        while ( le.HandleEvents() ) {
            buttonOk.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonOk.area() ) );

            if ( le.MouseClickLeft( buttonOk.area() ) || Game::HotKeyCloseWindow() ) {
                break;
            }

            bool updateInfo = false;

            if ( le.isMouseRightButtonPressedInArea( buttonOk.area() ) ) {
                fheroes2::showStandardTextMessage( _( "Okay" ), _( "Exit this menu." ), Dialog::ZERO );
                updateInfo = true;
            }
            else if ( le.isMouseRightButtonPressedInArea( difficultyArea[0] ) ) {
                fheroes2::showStandardTextMessage( getCampaignDifficultyText( Campaign::CampaignDifficulty::Decreased ), decreasedDifficultyDescription, Dialog::ZERO );
                updateInfo = true;
            }
            else if ( le.isMouseRightButtonPressedInArea( difficultyArea[1] ) ) {
                fheroes2::showStandardTextMessage( getCampaignDifficultyText( Campaign::CampaignDifficulty::Default ), defaultDifficultyDescription, Dialog::ZERO );
                updateInfo = true;
            }
            else if ( le.isMouseRightButtonPressedInArea( difficultyArea[2] ) ) {
                fheroes2::showStandardTextMessage( getCampaignDifficultyText( Campaign::CampaignDifficulty::Increased ), increasedDifficultyDescription, Dialog::ZERO );
                updateInfo = true;
            }

            if ( le.MouseClickLeft( difficultyArea[0] ) ) {
                selection.setPosition( difficultyArea[0].x, difficultyArea[0].y );
                currentDifficulty = Campaign::CampaignDifficulty::Decreased;
                updateInfo = true;
            }
            else if ( le.MouseClickLeft( difficultyArea[1] ) ) {
                selection.setPosition( difficultyArea[1].x, difficultyArea[1].y );
                currentDifficulty = Campaign::CampaignDifficulty::Default;
                updateInfo = true;
            }
            else if ( le.MouseClickLeft( difficultyArea[2] ) ) {
                selection.setPosition( difficultyArea[2].x, difficultyArea[2].y );
                currentDifficulty = Campaign::CampaignDifficulty::Increased;
                updateInfo = true;
            }

            if ( updateInfo ) {
                restorer.restore();
                redrawDifficultyElements();

                display.render();
            }
        }

        return currentDifficulty;
    }

    void outputCampaignScenarioInfoInTextSupportMode( const bool allowToRestart )
    {
        START_TEXT_SUPPORT_MODE

        const Campaign::CampaignSaveData & campaignSaveData = Campaign::CampaignSaveData::Get();
        const int chosenCampaignID = campaignSaveData.getCampaignID();
        const Campaign::CampaignData & campaignData = Campaign::CampaignData::getCampaignData( chosenCampaignID );
        const int scenarioId = campaignSaveData.getCurrentScenarioID();
        const std::vector<Campaign::ScenarioData> & scenarios = campaignData.getAllScenarios();
        const Campaign::ScenarioData & scenario = scenarios[scenarioId];

        COUT( "Scenario Information\n" )
        COUT( "'" << Campaign::getCampaignName( chosenCampaignID ) << "' campaign, scenario " << scenarioId + 1 << ": " << scenario.getScenarioName() )
        COUT( "Description: " << scenario.getDescription() << '\n' )

        const std::vector<Campaign::CampaignAwardData> obtainedAwards = campaignSaveData.getObtainedCampaignAwards();
        if ( obtainedAwards.empty() ) {
            COUT( "Awards: None" )
        }
        else {
            COUT( "Awards:" )
            for ( const Campaign::CampaignAwardData & award : obtainedAwards ) {
                COUT( "- " << award.getName() << " : " << award.getDescription() )
            }
        }

        COUT( "Bonuses:" )
        const std::vector<Campaign::ScenarioBonusData> & bonusChoices = scenario.getBonuses();
        for ( const Campaign::ScenarioBonusData & bonus : bonusChoices ) {
            COUT( "- " << bonus.getName() << " : " << bonus.getDescription() )
        }

        if ( !bonusChoices.empty() ) {
            COUT( "-  Press " << Game::getHotKeyNameByEventId( Game::HotKeyEvent::CAMPAIGN_SELECT_FIRST_BONUS ) << " to select the first bonus." )
        }
        if ( bonusChoices.size() > 1 ) {
            COUT( "-  Press " << Game::getHotKeyNameByEventId( Game::HotKeyEvent::CAMPAIGN_SELECT_SECOND_BONUS ) << " to select the second bonus." )
        }
        if ( bonusChoices.size() > 2 ) {
            COUT( "-  Press " << Game::getHotKeyNameByEventId( Game::HotKeyEvent::CAMPAIGN_SELECT_THIRD_BONUS ) << " to select the third bonus." )
        }

        if ( allowToRestart ) {
            COUT( "Press " << Game::getHotKeyNameByEventId( Game::HotKeyEvent::CAMPAIGN_RESTART_SCENARIO ) << " to Restart scenario." )
        }
        else {
            COUT( "Press " << Game::getHotKeyNameByEventId( Game::HotKeyEvent::DEFAULT_OKAY ) << " to Start scenario." )
        }

        COUT( "Press " << Game::getHotKeyNameByEventId( Game::HotKeyEvent::CAMPAIGN_VIEW_INTRO ) << " to View Intro Video." )

        COUT( "Press " << Game::getHotKeyNameByEventId( Game::HotKeyEvent::CAMPAIGN_SELECT_DIFFICULTY ) << " to Select / View Campaign Difficulty." )

        COUT( "Press " << Game::getHotKeyNameByEventId( Game::HotKeyEvent::DEFAULT_CANCEL ) << " to Exit this dialog." )
    }
}

bool Game::isSuccessionWarsCampaignPresent()
{
    return Campaign::CampaignData::getCampaignData( Campaign::ROLAND_CAMPAIGN ).isAllCampaignMapsPresent()
           && Campaign::CampaignData::getCampaignData( Campaign::ARCHIBALD_CAMPAIGN ).isAllCampaignMapsPresent();
}

bool Game::isPriceOfLoyaltyCampaignPresent()
{
    // We need to check game resources as well.
    if ( Assets::getImage( ICN::X_LOADCM, 0 ).empty() || Assets::getImage( ICN::X_IVY, 0 ).empty() ) {
        return false;
    }

    return Campaign::CampaignData::getCampaignData( Campaign::PRICE_OF_LOYALTY_CAMPAIGN ).isAllCampaignMapsPresent()
           && Campaign::CampaignData::getCampaignData( Campaign::VOYAGE_HOME_CAMPAIGN ).isAllCampaignMapsPresent()
           && Campaign::CampaignData::getCampaignData( Campaign::WIZARDS_ISLE_CAMPAIGN ).isAllCampaignMapsPresent()
           && Campaign::CampaignData::getCampaignData( Campaign::DESCENDANTS_CAMPAIGN ).isAllCampaignMapsPresent();
}

fheroes2::GameMode Game::CompleteCampaignScenario( const bool isLoadingSaveFile )
{
    Campaign::CampaignSaveData & saveData = Campaign::CampaignSaveData::Get();
    const Campaign::CampaignData & campaignData = Campaign::CampaignData::getCampaignData( saveData.getCampaignID() );

    if ( !isLoadingSaveFile ) {
        saveData.addCurrentMapToFinished();
        saveData.addDaysPassed( world.CountDay() );

        if ( !campaignData.isLastScenario( saveData.getLastCompletedScenarioInfoID() ) ) {
            Game::SaveCompletedCampaignScenario();
        }
    }

    const Campaign::ScenarioInfoId & lastCompletedScenarioInfo = saveData.getLastCompletedScenarioInfoID();
    const std::vector<Campaign::CampaignAwardData> obtainableAwards = Campaign::CampaignAwardData::getCampaignAwardData( lastCompletedScenarioInfo );

    // TODO: Check for awards that have to be obtained with 'freak' conditions
    for ( const auto & obtainableAward : obtainableAwards ) {
        const int32_t awardType = obtainableAward._type;

        if ( awardType == Campaign::CampaignAwardData::AwardType::TYPE_DEFEAT_ENEMY_HERO ) {
            // This award must be granted only after defeating a hero in a battle.
            continue;
        }

        if ( awardType == Campaign::CampaignAwardData::AwardType::TYPE_CARRY_OVER_FORCES ) {
            const PlayerColorsSet humanColor = Players::HumanColors();
            assert( Color::Count( humanColor ) == 1 );

            const VecHeroes & humanKingdomHeroes = world.GetKingdom( static_cast<PlayerColor>( humanColor ) ).GetHeroes();

            // In the original game, carry-over troops are taken from a hero who was hired least recently and who is still in the kingdom (I.E. still "alive"). A starting
            // hero will count as first if they are still alive since the beginning, but if they are rehired then they take a new place in the queue of heroes.
            if ( !humanKingdomHeroes.empty() ) {
                const Heroes * hero = humanKingdomHeroes.front();
                assert( hero != nullptr );

                saveData.setCarryOverTroops( hero->GetArmy() );
            }
        }

        saveData.addCampaignAward( obtainableAward._id );

        // after adding an artifact award, check whether the artifacts can be assembled into something else
        if ( awardType == Campaign::CampaignAwardData::AwardType::TYPE_GET_ARTIFACT ) {
            const std::vector<Campaign::CampaignAwardData> obtainedAwards = saveData.getObtainedCampaignAwards();
            std::map<uint32_t, int> artifactAwardIDs;
            BagArtifacts bagArtifacts;

            for ( const Campaign::CampaignAwardData & awardData : obtainedAwards ) {
                if ( awardData._type != Campaign::CampaignAwardData::AwardType::TYPE_GET_ARTIFACT )
                    continue;

                artifactAwardIDs.emplace( awardData._subType, awardData._id );
                bagArtifacts.PushArtifact( awardData._subType );
                saveData.removeCampaignAward( awardData._id );
            }

            // add the assembled artifact's campaign award to artifactAwards
            for ( const Campaign::CampaignAwardData & awardData : Campaign::CampaignAwardData::getExtraCampaignAwardData( saveData.getCampaignID() ) ) {
                if ( awardData._type != Campaign::CampaignAwardData::AwardType::TYPE_GET_ARTIFACT )
                    continue;

                artifactAwardIDs.emplace( awardData._subType, awardData._id );
            }

            bagArtifacts.assembleArtifactSetIfPossible();

            for ( const Artifact & artifact : bagArtifacts ) {
                if ( !artifact.isValid() )
                    continue;

                const auto foundArtifact = artifactAwardIDs.find( artifact.GetID() );
                if ( foundArtifact != artifactAwardIDs.end() )
                    saveData.addCampaignAward( foundArtifact->second );
            }
        }
    }

    playPreviousScenarioVideo();

    if ( campaignData.isLastScenario( lastCompletedScenarioInfo ) ) {
        Game::ShowCredits( false );

        // Get data for ratings text.
        const Campaign::CampaignSaveData & campaignSaveData = Campaign::CampaignSaveData::Get();
        const int32_t daysPassed = static_cast<int32_t>( campaignSaveData.getDaysPassed() );
        // Rating is calculated based on difficulty of campaign.
        const int32_t score = daysPassed * static_cast<int32_t>( campaignSaveData.getCampaignDifficultyPercent() ) / 100;

        // Make ratings text as a subtitle for WIN.SMK.
        fheroes2::MultiFontText ratingText;

        std::string textBody = _( "Congratulations!\n\nDays: %{days}\n" );
        StringReplace( textBody, "%{days}", daysPassed );
        ratingText.add( { textBody, fheroes2::FontType::normalWhite() } );

        textBody = _( "\nDifficulty: %{difficulty}\n\n" );
        StringReplace( textBody, "%{difficulty}", getCampaignDifficultyText( campaignSaveData.getMinDifficulty() ) );
        ratingText.add( { textBody, fheroes2::FontType::smallWhite() } );

        textBody = _( "Score: %{score}\n\nRating:\n%{rating}" );
        StringReplace( textBody, "%{score}", score );
        StringReplace( textBody, "%{rating}", fheroes2::HighScoreDataContainer::getMonsterByDay( score ).GetName() );
        ratingText.add( { textBody, fheroes2::FontType::normalWhite() } );

        // Show results from the 5th second until end (forever) and set maximum width to 140 to fit the black area.
        // Set subtitles top-center position (475,110) to render results over the black rectangle of burned picture in WIN.SMK video.
        Video::Subtitle ratingSubtitle( ratingText, 5000, UINT32_MAX, { 475, 110 }, 140 );

        AudioManager::ResetAudio();
        Video::ShowVideo( { { "WIN.SMK", Video::VideoControl::PLAY_CUTSCENE_WAIT } }, { std::move( ratingSubtitle ) }, true );

        // fheroes2::PlayMusic is run here in order to start playing before displaying the high score.
        AudioManager::PlayMusicAsync( MUS::VICTORY, Music::PlaybackMode::REWIND_AND_PLAY_INFINITE );
        return fheroes2::GameMode::HIGHSCORES_CAMPAIGN;
    }

    const Campaign::ScenarioInfoId firstNextMap = Campaign::CampaignData::getScenariosAfter( lastCompletedScenarioInfo ).front();
    saveData.setCurrentScenarioInfo( firstNextMap );
    return fheroes2::GameMode::SELECT_CAMPAIGN_SCENARIO;
}

fheroes2::GameMode Game::SelectCampaignScenario( const fheroes2::GameMode prevMode, const bool allowToRestart )
{
    fheroes2::Display & display = fheroes2::Display::instance();
    display.fill( 0 );
    Settings & conf = Settings::Get();

    // setup cursor
    const CursorRestorer cursorRestorer( true, Cursor::POINTER );

    Campaign::CampaignSaveData & campaignSaveData = Campaign::CampaignSaveData::Get();
    const int chosenCampaignID = campaignSaveData.getCampaignID();

    const Campaign::CampaignData & campaignData = Campaign::CampaignData::getCampaignData( chosenCampaignID );

    const Campaign::ScenarioInfoId & currentScenarioInfoId = campaignSaveData.getCurrentScenarioInfoId();

    const std::vector<Campaign::ScenarioData> & scenarios = campaignData.getAllScenarios();
    const Campaign::ScenarioData & scenario = scenarios[currentScenarioInfoId.scenarioId];

    const fheroes2::GameInterfaceTypeRestorer gameInterfaceRestorer( chosenCampaignID == Campaign::ROLAND_CAMPAIGN ? InterfaceType::GOOD : InterfaceType::EVIL );

    if ( !allowToRestart ) {
        playCurrentScenarioVideo();
    }

    outputCampaignScenarioInfoInTextSupportMode( allowToRestart );

    playCampaignMusic( chosenCampaignID );

#if defined( TARGET_NINTENDO_3DS )
    const fheroes2::Scope3DSCastleBuildView campaignDual3DS;
    const std::vector<Campaign::ScenarioBonusData> & bonusChoices = scenario.getBonuses();
    const uint32_t bonusChoiceCount = static_cast<uint32_t>( bonusChoices.size() );
    std::optional<int32_t> scenarioBonusId;
    {
        const int32_t saveDataBonusId = campaignSaveData.getCurrentScenarioBonusId();
        if ( bonusChoiceCount > 0 ) {
            if ( allowToRestart && saveDataBonusId >= 0 && static_cast<uint32_t>( saveDataBonusId ) < bonusChoiceCount ) {
                scenarioBonusId = saveDataBonusId;
            }
            else if ( !allowToRestart ) {
                scenarioBonusId = 0;
            }
        }
    }

    std::vector<Campaign::ScenarioInfoId> selectableScenarios;
    if ( allowToRestart ) {
        selectableScenarios.emplace_back( currentScenarioInfoId );
    }
    else {
        selectableScenarios = campaignSaveData.isStarting() ? campaignData.getStartingScenarios()
                                                            : Campaign::CampaignData::getScenariosAfter( campaignSaveData.getLastCompletedScenarioInfoID() );
    }

    int32_t currentDifficulty = campaignSaveData.getDifficulty();
    const bool isMapPresent = scenario.isMapFilePresent();
    const std::vector<Campaign::CampaignAwardData> obtainedAwards = campaignSaveData.getObtainedCampaignAwards();

    int scenarioNum = scenario.getScenarioID() + 1;
    if ( isBetrayalScenario( scenario.getScenarioInfoId() ) ) {
        scenarioNum = betrayalScenarioId + 1;
    }

    std::string awardsLine = std::string( _( "Awards" ) ) + ": ";
    if ( obtainedAwards.empty() ) {
        awardsLine += _( "None" );
    }
    else {
        for ( size_t i = 0; i < obtainedAwards.size(); ++i ) {
            if ( i > 0 ) {
                awardsLine += ", ";
            }
            awardsLine += obtainedAwards[i].getName();
        }
    }

    const fheroes2::Rect descBox{ 14, 68, 372, 94 };
    const fheroes2::Rect descTextRoi{ 20, 72, 352, 86 };
    const fheroes2::Text descText( scenario.getDescription(), fheroes2::FontType::normalWhite() );
    const int32_t descTotalH = descText.height( descTextRoi.width );
    const int32_t maxDescScroll = std::max<int32_t>( 0, descTotalH - descTextRoi.height );
    double descScrollY = 0.0;

    // Pre-render the campaign progress track diagram into a compact image for the top screen.
    fheroes2::Image trackDiagram( 368, 56 );
    trackDiagram._disableTransformLayer();
    {
        const std::vector<Campaign::ScenarioInfoId> & clearedMaps = campaignSaveData.getFinishedMaps();
        std::vector<Campaign::ScenarioInfoId> availableMaps;
        if ( allowToRestart ) {
            availableMaps.emplace_back( currentScenarioInfoId );
        }
        else {
            availableMaps = selectableScenarios;
        }
        bool isBetrayalNext = false;
        for ( const auto & s : availableMaps ) {
            if ( isBetrayalScenario( s ) ) {
                isBetrayalNext = true;
                break;
            }
        }
        bool isBetrayalDone = false;
        if ( !isBetrayalNext ) {
            for ( const auto & s : clearedMaps ) {
                if ( isBetrayalScenario( s ) ) {
                    isBetrayalDone = true;
                    break;
                }
            }
        }
        int campaignTrack = ICN::UNKNOWN;
        bool archLower = false;
        switch ( chosenCampaignID ) {
        case Campaign::ROLAND_CAMPAIGN:
            campaignTrack = isBetrayalNext ? ICN::CTRACK04 : ( isBetrayalDone ? ICN::CTRACK02 : ICN::CTRACK00 );
            break;
        case Campaign::ARCHIBALD_CAMPAIGN:
            if ( isBetrayalNext ) {
                if ( !clearedMaps.empty() && clearedMaps.back().scenarioId == 2 ) {
                    campaignTrack = ICN::CTRACK05;
                }
                else {
                    campaignTrack = ICN::CTRACK06;
                    archLower = true;
                }
            }
            else {
                campaignTrack = isBetrayalDone ? ICN::CTRACK01 : ICN::CTRACK03;
            }
            break;
        case Campaign::PRICE_OF_LOYALTY_CAMPAIGN:
            campaignTrack = ICN::X_TRACK1;
            break;
        case Campaign::DESCENDANTS_CAMPAIGN:
            campaignTrack = ICN::X_TRACK2;
            break;
        case Campaign::WIZARDS_ISLE_CAMPAIGN:
            campaignTrack = ICN::X_TRACK3;
            break;
        case Campaign::VOYAGE_HOME_CAMPAIGN:
            campaignTrack = ICN::X_TRACK4;
            break;
        default:
            break;
        }

        fheroes2::Image srcTrack( 580, 132 );
        srcTrack._disableTransformLayer();
        srcTrack.fill( fheroes2::GetColorId( 48, 28, 16 ) );
        const fheroes2::Sprite & trackSpr = Assets::getImage( campaignTrack, 0 );
        fheroes2::Blit( trackSpr, srcTrack, 12, 8 );

        const auto drawTrackNode = [&]( const Campaign::ScenarioInfoId & info ) {
            const auto & offsets = getCampaignIconOffsets( info.campaignId, archLower );
            if ( info.scenarioId < 0 || static_cast<size_t>( info.scenarioId ) >= offsets.size() ) {
                return;
            }
            fheroes2::Point off = offsets[info.scenarioId];
            off.x *= 37;
            off.y *= 42;
            if ( info.campaignId == Campaign::CampaignID::PRICE_OF_LOYALTY_CAMPAIGN && info.scenarioId >= 5 ) {
                if ( info.scenarioId == 5 )
                    off.x -= 2;
                else if ( info.scenarioId == 6 )
                    off.x -= 1;
                else if ( info.scenarioId == 7 )
                    off.x -= 4;
            }
            off.x += 10;
            off.y += 6;
            int iconsId = -1;
            uint32_t statusOffset = 0;
            uint32_t selectedIdx = 0;
            getScenarioIconId( info, iconsId, statusOffset, selectedIdx );
            if ( std::find( availableMaps.begin(), availableMaps.end(), info ) != availableMaps.end() ) {
                const uint32_t idx = ( info == currentScenarioInfoId ) ? selectedIdx : ( statusOffset + SCENARIO_ICON_AVAILABLE );
                fheroes2::Blit( Assets::getImage( iconsId, idx ), srcTrack, off.x, off.y );
            }
            else if ( std::find( clearedMaps.begin(), clearedMaps.end(), info ) != clearedMaps.end() ) {
                if ( isBetrayalScenario( info ) && static_cast<size_t>( betrayalScenarioId ) < offsets.size() ) {
                    off = offsets[betrayalScenarioId];
                    off.x = off.x * 37 + 10;
                    off.y = off.y * 42 + 6;
                }
                fheroes2::Blit( Assets::getImage( iconsId, statusOffset + SCENARIO_ICON_CLEARED ), srcTrack, off.x, off.y );
            }
            else if ( !isBetrayalScenario( info ) ) {
                fheroes2::Blit( Assets::getImage( iconsId, statusOffset + SCENARIO_ICON_UNAVAILABLE ), srcTrack, off.x, off.y );
            }
        };

        if ( isBetrayalDone ) {
            const bool isRoland = ( chosenCampaignID == Campaign::ROLAND_CAMPAIGN );
            const auto & beforeData = Campaign::CampaignData::getCampaignData( isRoland ? Campaign::ARCHIBALD_CAMPAIGN : Campaign::ROLAND_CAMPAIGN );
            const auto & currData = Campaign::CampaignData::getCampaignData( isRoland ? Campaign::ROLAND_CAMPAIGN : Campaign::ARCHIBALD_CAMPAIGN );
            for ( const auto & s : beforeData.getAllScenarios() ) {
                if ( s.getScenarioID() <= betrayalScenarioId || isBetrayalScenario( s.getScenarioInfoId() ) ) {
                    drawTrackNode( { s.getCampaignId(), s.getScenarioID() } );
                }
            }
            for ( const auto & s : currData.getAllScenarios() ) {
                if ( s.getScenarioID() > betrayalScenarioId ) {
                    drawTrackNode( { s.getCampaignId(), s.getScenarioID() } );
                }
            }
        }
        else {
            for ( const auto & s : scenarios ) {
                drawTrackNode( { s.getCampaignId(), s.getScenarioID() } );
            }
        }
        fheroes2::Resize( srcTrack, trackDiagram );
    }

    const auto drawTopScreen = [&]() {
        fheroes2::draw3DSPanel( { 0, 0, 400, 240 } );
        fheroes2::Text titleText( Campaign::getCampaignName( chosenCampaignID ), fheroes2::FontType::normalYellow() );
        titleText.fitToOneRow( 260 );
        titleText.draw( 16, 14, display );

        std::string daysStr = std::string( _( "Days" ) ) + ": " + std::to_string( campaignSaveData.getDaysPassed() );
        const fheroes2::Text daysText( daysStr, fheroes2::FontType::smallWhite() );
        daysText.draw( 384 - daysText.width(), 16, display );

        std::string scenStr = std::string( _( "Scenario" ) ) + " " + std::to_string( scenarioNum ) + ": " + scenario.getScenarioName();
        fheroes2::Text scenText( scenStr, fheroes2::FontType::smallYellow() );
        scenText.fitToOneRow( 368 );
        scenText.draw( 16, 36, display );

        fheroes2::Text awText( awardsLine, fheroes2::FontType::smallWhite() );
        awText.fitToOneRow( 368 );
        awText.draw( 16, 51, display );

        fheroes2::Fill( display, descBox.x, descBox.y, descBox.width, descBox.height, fheroes2::GetColorId( 44, 26, 14 ) );
        fheroes2::DrawRect( display, descBox, fheroes2::GetColorId( 142, 102, 54 ) );

        const int32_t scrollPx = static_cast<int32_t>( std::lround( descScrollY ) );
        descText.drawInRoi( descTextRoi.x, descTextRoi.y - scrollPx, descTextRoi.width, display, descTextRoi );
        if ( maxDescScroll > 0 ) {
            fheroes2::draw3DSScrollbar( display, { 378, descTextRoi.y, 6, descTextRoi.height }, scrollPx, maxDescScroll, descTextRoi.height, descTotalH );
        }

        const fheroes2::Rect trackBox{ 14, 166, 372, 60 };
        fheroes2::DrawRect( display, trackBox, fheroes2::GetColorId( 142, 102, 54 ) );
        fheroes2::Copy( trackDiagram, 0, 0, display, 16, 168, 368, 56 );
    };

    const auto drawDescAreaOnly = [&]() {
        fheroes2::Fill( display, descBox.x + 1, descBox.y + 1, descBox.width - 2, descBox.height - 2, fheroes2::GetColorId( 44, 26, 14 ) );
        const int32_t scrollPx = static_cast<int32_t>( std::lround( descScrollY ) );
        descText.drawInRoi( descTextRoi.x, descTextRoi.y - scrollPx, descTextRoi.width, display, descTextRoi );
        if ( maxDescScroll > 0 ) {
            fheroes2::draw3DSScrollbar( display, { 378, descTextRoi.y, 6, descTextRoi.height }, scrollPx, maxDescScroll, descTextRoi.height, descTotalH );
        }
    };

    enum class CampBtnKind
    {
        Branch,
        Bonus,
        Difficulty,
        ViewIntro,
        StartOrRestart,
        Cancel
    };
    struct CampBtn
    {
        CampBtnKind kind{ CampBtnKind::Cancel };
        int32_t arg{ 0 };
        fheroes2::Rect rect;
        bool enabled{ true };
        fheroes2::Sprite def;
        fheroes2::Sprite foc;
        fheroes2::Sprite prs;
        fheroes2::Sprite dis;
    };
    std::vector<CampBtn> btns;
    const auto rebuildBottomButtons = [&]() {
        btns.clear();
        int32_t y = 254;
        if ( selectableScenarios.size() > 1 ) {
            size_t branchIdx = 0;
            for ( size_t i = 0; i < selectableScenarios.size(); ++i ) {
                if ( selectableScenarios[i] == currentScenarioInfoId ) {
                    branchIdx = i;
                    break;
                }
            }
            CampBtn b;
            b.kind = CampBtnKind::Branch;
            b.rect = { 16, y, 288, 26 };
            const std::string lbl = std::string( _( "Scenario" ) ) + " (" + std::to_string( branchIdx + 1 ) + "/" + std::to_string( selectableScenarios.size() ) + "): "
                                    + scenario.getScenarioName();
            fheroes2::make3DSButtonSprites( lbl, b.rect.width, b.rect.height, b.def, b.foc, b.prs, b.dis );
            btns.push_back( std::move( b ) );
            y += 30;
        }
        y += 14;
        for ( uint32_t i = 0; i < bonusChoiceCount; ++i ) {
            CampBtn b;
            b.kind = CampBtnKind::Bonus;
            b.arg = static_cast<int32_t>( i );
            b.rect = { 16, y, 288, 28 };
            const bool isSelected = scenarioBonusId.has_value() && *scenarioBonusId == static_cast<int32_t>( i );
            const std::string lbl = ( isSelected ? "[*] " : "[ ] " ) + bonusChoices[i].getName();
            fheroes2::make3DSButtonSprites( lbl, b.rect.width, b.rect.height, b.def, b.foc, b.prs, b.dis );
            btns.push_back( std::move( b ) );
            y += 32;
        }
        {
            CampBtn bDiff;
            bDiff.kind = CampBtnKind::Difficulty;
            bDiff.rect = { 16, 398, 140, 28 };
            const std::string lbl = std::string( _( "Diff" ) ) + ": " + getCampaignDifficultyText( currentDifficulty );
            fheroes2::make3DSButtonSprites( lbl, bDiff.rect.width, bDiff.rect.height, bDiff.def, bDiff.foc, bDiff.prs, bDiff.dis );
            btns.push_back( std::move( bDiff ) );

            CampBtn bIntro;
            bIntro.kind = CampBtnKind::ViewIntro;
            bIntro.rect = { 164, 398, 140, 28 };
            fheroes2::make3DSButtonSprites( _( "View Intro" ), bIntro.rect.width, bIntro.rect.height, bIntro.def, bIntro.foc, bIntro.prs, bIntro.dis );
            btns.push_back( std::move( bIntro ) );

            CampBtn bStart;
            bStart.kind = CampBtnKind::StartOrRestart;
            bStart.rect = { 16, 432, 140, 32 };
            bStart.enabled = isMapPresent;
            fheroes2::make3DSButtonSprites( allowToRestart ? _( "Restart" ) : _( "Start" ), bStart.rect.width, bStart.rect.height, bStart.def, bStart.foc, bStart.prs,
                                            bStart.dis );
            btns.push_back( std::move( bStart ) );

            CampBtn bCancel;
            bCancel.kind = CampBtnKind::Cancel;
            bCancel.rect = { 164, 432, 140, 32 };
            fheroes2::make3DSButtonSprites( _( "Cancel" ), bCancel.rect.width, bCancel.rect.height, bCancel.def, bCancel.foc, bCancel.prs, bCancel.dis );
            btns.push_back( std::move( bCancel ) );
        }
    };

    int focusIdx = 0;
    int pressedIdx = -1;
    const auto drawBottomScreen = [&]() {
        fheroes2::draw3DSPanel( { 0, 240, 320, 240 } );
        const int32_t bonusHeaderY = selectableScenarios.size() > 1 ? 284 : 254;
        if ( bonusChoiceCount > 0 ) {
            fheroes2::Text( _( "Starting Bonus:" ), fheroes2::FontType::smallYellow() ).draw( 18, bonusHeaderY, display );
        }
        for ( size_t i = 0; i < btns.size(); ++i ) {
            const auto & b = btns[i];
            const auto & spr = !b.enabled                        ? b.dis
                               : ( static_cast<int>( i ) == pressedIdx ) ? b.prs
                               : ( static_cast<int>( i ) == focusIdx )   ? b.foc
                                                                         : b.def;
            fheroes2::Copy( spr, 0, 0, display, b.rect.x, b.rect.y, b.rect.width, b.rect.height );
        }
    };

    rebuildBottomButtons();
    for ( size_t i = 0; i < btns.size(); ++i ) {
        if ( btns[i].kind == CampBtnKind::StartOrRestart && btns[i].enabled ) {
            focusIdx = static_cast<int>( i );
            break;
        }
    }
    drawTopScreen();
    drawBottomScreen();
    fheroes2::validateFadeInAndRender();

    fheroes2::Time frameTimer;
    int prevDirX = 0;
    int prevDirY = 0;
    double repeatTimer = 0.0;
    int32_t lastDescScroll = 0;
    bool readyToLaunch = false;
    LocalEvent & le = LocalEvent::Get();

    while ( le.HandleEvents() ) {
        const double dt = std::clamp( frameTimer.getS(), 0.001, 0.05 );
        frameTimer.reset();
        bool topDirty = false;
        bool bottomDirty = false;

        const uint32_t down = hidKeysDown();
        const uint32_t held = hidKeysHeld();
        circlePosition circle{};
        hidCircleRead( &circle );

        if ( maxDescScroll > 0 ) {
            int axis = 0;
            if ( std::abs( circle.dy ) > 20 ) {
                axis = -circle.dy;
            }
            else if ( held & KEY_L ) {
                axis = -156;
            }
            else if ( held & KEY_R ) {
                axis = 156;
            }
            if ( axis != 0 ) {
                const int mag = std::min( std::abs( axis ), 156 );
                const double speed = ( mag - 20 ) * 190.0 / 136.0;
                descScrollY = std::clamp<double>( descScrollY + ( axis < 0 ? -speed : speed ) * dt, 0.0, static_cast<double>( maxDescScroll ) );
            }
        }

        const int dirX = static_cast<int>( ( held & KEY_DRIGHT ) != 0 ) - static_cast<int>( ( held & KEY_DLEFT ) != 0 );
        const int dirY = static_cast<int>( ( held & KEY_DDOWN ) != 0 ) - static_cast<int>( ( held & KEY_DUP ) != 0 );
        if ( dirX != 0 || dirY != 0 ) {
            repeatTimer += dt;
            if ( dirX != prevDirX || dirY != prevDirY || repeatTimer >= 0.24 ) {
                const int step = ( dirY != 0 ) ? dirY : dirX;
                const int count = static_cast<int>( btns.size() );
                for ( int k = 0; k < count; ++k ) {
                    focusIdx = ( focusIdx + step + count ) % count;
                    if ( btns[focusIdx].enabled ) {
                        break;
                    }
                }
                bottomDirty = true;
                repeatTimer = ( dirX == prevDirX && dirY == prevDirY ) ? 0.13 : 0.0;
            }
        }
        else {
            repeatTimer = 0.0;
        }
        prevDirX = dirX;
        prevDirY = dirY;

        int activatedIdx = -1;
        for ( size_t i = 0; i < btns.size(); ++i ) {
            const bool isPressed = le.isMouseLeftButtonPressedAndHeldInArea( btns[i].rect );
            if ( isPressed && pressedIdx != static_cast<int>( i ) ) {
                pressedIdx = static_cast<int>( i );
                focusIdx = static_cast<int>( i );
                bottomDirty = true;
            }
            if ( btns[i].enabled && le.MouseClickLeft( btns[i].rect ) ) {
                activatedIdx = static_cast<int>( i );
                pressedIdx = -1;
                focusIdx = static_cast<int>( i );
                bottomDirty = true;
                break;
            }
        }
        if ( pressedIdx >= 0 && !le.isMouseLeftButtonPressed() ) {
            pressedIdx = -1;
            bottomDirty = true;
        }

        if ( activatedIdx < 0 && ( down & ( KEY_A | KEY_START ) ) && focusIdx >= 0 && static_cast<size_t>( focusIdx ) < btns.size() && btns[focusIdx].enabled ) {
            activatedIdx = focusIdx;
        }
        if ( down & ( KEY_B | KEY_SELECT ) ) {
            if ( !allowToRestart ) {
                GameOver::Result::Get().Reset();
            }
            if ( prevMode == fheroes2::GameMode::LOAD_CAMPAIGN || prevMode == fheroes2::GameMode::MAIN_MENU ) {
                setDisplayFadeIn();
            }
            return prevMode;
        }
        if ( ( down & KEY_R ) && maxDescScroll == 0 && focusIdx >= 0 && static_cast<size_t>( focusIdx ) < btns.size() ) {
            const auto & fb = btns[focusIdx];
            if ( fb.kind == CampBtnKind::Bonus ) {
                fheroes2::showStandardTextMessage( bonusChoices[fb.arg].getName(), bonusChoices[fb.arg].getDescription(), Dialog::ZERO );
                drawTopScreen();
                drawBottomScreen();
                display.render();
                continue;
            }
        }

        if ( activatedIdx >= 0 ) {
            const auto & act = btns[activatedIdx];
            if ( act.kind == CampBtnKind::Branch ) {
                size_t curIdx = 0;
                for ( size_t i = 0; i < selectableScenarios.size(); ++i ) {
                    if ( selectableScenarios[i] == currentScenarioInfoId ) {
                        curIdx = i;
                        break;
                    }
                }
                campaignSaveData.setCurrentScenarioInfo( selectableScenarios[( curIdx + 1 ) % selectableScenarios.size()] );
                return fheroes2::GameMode::SELECT_CAMPAIGN_SCENARIO;
            }
            if ( act.kind == CampBtnKind::Bonus ) {
                scenarioBonusId = act.arg;
                rebuildBottomButtons();
                bottomDirty = true;
            }
            else if ( act.kind == CampBtnKind::Difficulty ) {
                const int initDiff = ( currentDifficulty == Campaign::CampaignDifficulty::Decreased ) ? 0
                                     : ( currentDifficulty == Campaign::CampaignDifficulty::Increased ) ? 2
                                                                                                        : 1;
                const std::string diffInfo
                    = std::string( getCampaignDifficultyText( Campaign::CampaignDifficulty::Decreased ) ) + ": "
                      + _( "Choose this difficulty to experience the game's story with decreased challenge. The AI will be weaker than at the default difficulty." )
                      + "\n\n" + getCampaignDifficultyText( Campaign::CampaignDifficulty::Default ) + ": "
                      + _( "Choose this difficulty to experience the campaign as close to the original design as possible with the fheroes2 AI." ) + "\n\n"
                      + getCampaignDifficultyText( Campaign::CampaignDifficulty::Increased ) + ": "
                      + _( "Choose this difficulty if you want more of a challenge. The AI will be stronger than at the default difficulty." );
                const int sel = fheroes2::show3DSMenu( _( "Campaign Difficulty" ),
                                                       { getCampaignDifficultyText( Campaign::CampaignDifficulty::Decreased ),
                                                         getCampaignDifficultyText( Campaign::CampaignDifficulty::Default ),
                                                         getCampaignDifficultyText( Campaign::CampaignDifficulty::Increased ) },
                                                       {}, true, diffInfo, initDiff );
                if ( sel >= 0 ) {
                    currentDifficulty = ( sel == 0 ) ? Campaign::CampaignDifficulty::Decreased
                                        : ( sel == 2 ) ? Campaign::CampaignDifficulty::Increased
                                                       : Campaign::CampaignDifficulty::Default;
                    rebuildBottomButtons();
                }
                drawTopScreen();
                drawBottomScreen();
                display.render();
                continue;
            }
            else if ( act.kind == CampBtnKind::ViewIntro ) {
                AudioManager::ResetAudio();
                playPreviousScenarioVideo();
                playCurrentScenarioVideo();
                playCampaignMusic( chosenCampaignID );
                drawTopScreen();
                drawBottomScreen();
                display.render();
                continue;
            }
            else if ( act.kind == CampBtnKind::StartOrRestart ) {
                if ( ( !campaignSaveData.isStarting() || allowToRestart ) && currentDifficulty != campaignSaveData.getDifficulty()
                     && fheroes2::showStandardTextMessage( _( "Difficulty" ),
                                                           _( "You have changed the campaign difficulty. The final high score will be calculated based solely on "
                                                              "the lowest difficulty level for a completed scenario during the campaign. Do you want to proceed?" ),
                                                           Dialog::YES | Dialog::NO )
                            == Dialog::NO ) {
                    drawTopScreen();
                    drawBottomScreen();
                    display.render();
                    continue;
                }
                if ( allowToRestart
                     && fheroes2::showStandardTextMessage( _( "Restart" ), _( "Are you sure you want to restart this scenario?" ), Dialog::YES | Dialog::NO )
                            == Dialog::NO ) {
                    drawTopScreen();
                    drawBottomScreen();
                    display.render();
                    continue;
                }
                readyToLaunch = true;
                break;
            }
            else if ( act.kind == CampBtnKind::Cancel ) {
                if ( !allowToRestart ) {
                    GameOver::Result::Get().Reset();
                }
                if ( prevMode == fheroes2::GameMode::LOAD_CAMPAIGN || prevMode == fheroes2::GameMode::MAIN_MENU ) {
                    setDisplayFadeIn();
                }
                return prevMode;
            }
        }

        const int32_t curScrollPx = static_cast<int32_t>( std::lround( descScrollY ) );
        if ( curScrollPx != lastDescScroll ) {
            lastDescScroll = curScrollPx;
            topDirty = true;
        }
        if ( topDirty ) {
            drawDescAreaOnly();
        }
        if ( bottomDirty ) {
            drawBottomScreen();
        }
        if ( topDirty || bottomDirty ) {
            display.render();
        }
    }

    if ( !readyToLaunch ) {
        return prevMode;
    }

    Maps::FileInfo mapInfo = scenario.loadMap();
    if ( mapInfo.version != GameVersion::RESURRECTION && fheroes2::getCurrentLanguage() == fheroes2::SupportedLanguage::French
         && fheroes2::getResourceLanguage() == fheroes2::SupportedLanguage::French ) {
        fheroes2::fixFrenchCharactersForMP2Map( mapInfo.name );
        fheroes2::fixFrenchCharactersForMP2Map( mapInfo.description );
    }
    Campaign::CampaignData::updateScenarioGameplayConditions( currentScenarioInfoId, mapInfo );
    conf.setCurrentMapInfo( mapInfo );
    const Campaign::ScenarioBonusData scenarioBonus = [scenarioBonusId, &bonusChoices = std::as_const( bonusChoices )]() -> Campaign::ScenarioBonusData {
        if ( !scenarioBonusId || scenarioBonusId < 0 || static_cast<size_t>( *scenarioBonusId ) >= bonusChoices.size() ) {
            return {};
        }
        return bonusChoices[*scenarioBonusId];
    }();
    if ( scenarioBonus._type == Campaign::ScenarioBonusData::STARTING_RACE || scenarioBonus._type == Campaign::ScenarioBonusData::STARTING_RACE_AND_ARMY ) {
        SetScenarioBonus( currentScenarioInfoId, { Campaign::ScenarioBonusData::STARTING_RACE, scenarioBonus._subType, scenarioBonus._amount } );
    }
    if ( isBetrayalScenario( currentScenarioInfoId ) ) {
        campaignSaveData.removeAllAwards();
    }
    campaignSaveData.setDifficulty( currentDifficulty, campaignSaveData.isStarting() && !allowToRestart );
    Players & players = conf.GetPlayers();
    players.SetStartGame();
    conf.SetGameType( Game::TYPE_CAMPAIGN );
    const bool isSWCampaign = ( chosenCampaignID == Campaign::ROLAND_CAMPAIGN ) || ( chosenCampaignID == Campaign::ARCHIBALD_CAMPAIGN );
    if ( !world.LoadMapMP2( mapInfo.filename, isSWCampaign ) ) {
        fheroes2::showStandardTextMessage( _( "Campaign Scenario loading failure" ), _( "Please make sure that campaign files are correct and present." ),
                                           Dialog::OK );
        conf.setCurrentMapInfo( {} );
        return fheroes2::GameMode::SELECT_CAMPAIGN_SCENARIO;
    }
    fheroes2::fadeOutDisplay();
    if ( scenarioBonus._type != Campaign::ScenarioBonusData::STARTING_RACE ) {
        SetScenarioBonus( currentScenarioInfoId, scenarioBonus );
    }
    applyObtainedCampaignAwards( currentScenarioInfoId, campaignSaveData.getObtainedCampaignAwards() );
    campaignSaveData.setCurrentScenarioInfo( currentScenarioInfoId, scenarioBonusId.value_or( -1 ) );
    return fheroes2::GameMode::START_GAME;
#else

    int backgroundIconID = ICN::UNKNOWN;

    switch ( chosenCampaignID ) {
    case Campaign::ROLAND_CAMPAIGN:
        backgroundIconID = ICN::CAMPBKGG;
        break;
    case Campaign::ARCHIBALD_CAMPAIGN:
        backgroundIconID = ICN::CAMPBKGE;
        break;
        // PoL campaigns use the same background, but different headers. TODO: Implement the headers
    case Campaign::PRICE_OF_LOYALTY_CAMPAIGN:
    case Campaign::DESCENDANTS_CAMPAIGN:
    case Campaign::WIZARDS_ISLE_CAMPAIGN:
    case Campaign::VOYAGE_HOME_CAMPAIGN:
        backgroundIconID = ICN::X_CMPBKG;
        break;
    default:
        // Implementing a new campaign? Add a new case!
        assert( 0 );
        break;
    }

    const fheroes2::Sprite & backgroundImage = Assets::getImage( backgroundIconID, 0 );
    const int32_t backgroundImageWidth = backgroundImage.width();
    const fheroes2::Point top( ( display.width() - backgroundImageWidth ) / 2, ( display.height() - backgroundImage.height() ) / 2 );

    fheroes2::Blit( backgroundImage, display, top.x, top.y );
    drawCampaignNameHeader( chosenCampaignID, display, top );

    const int buttonIconID = getCampaignButtonId( chosenCampaignID );

    // find the placements for the buttons by taking into account their widths. The space between VIEW INTRO and CANCEL is divided by 3
    // for the 3 interbutton spaces. The OKAY and RESTART buttons never appear together
    const int32_t backgroundMargin = 30;
    const int32_t viewIntroPlacement = top.x + backgroundMargin;
    const int32_t endOfViewIntroPlacement = viewIntroPlacement + Assets::getImage( buttonIconID, 0 ).width();
    const int32_t cancelPlacement = top.x + backgroundImageWidth - backgroundMargin - Assets::getImage( buttonIconID, 6 ).width();
    const int32_t spaceBetweenViewIntroAndCancel = cancelPlacement - endOfViewIntroPlacement;
    const int32_t difficultyButtonWidth = Assets::getImage( buttonIconID, 8 ).width();
    const uint32_t okayRestartIndex = allowToRestart ? 2 : 4;
    const int32_t middleButtonsMargin = ( spaceBetweenViewIntroAndCancel - difficultyButtonWidth - ( Assets::getImage( buttonIconID, okayRestartIndex ).width() ) ) / 3;
    const int32_t difficultyPlacement = endOfViewIntroPlacement + middleButtonsMargin;
    const int32_t okRestartPlacement = difficultyPlacement + difficultyButtonWidth + middleButtonsMargin;

    const int32_t buttonOffsetY = top.y + 431;

    fheroes2::Button buttonViewIntro( viewIntroPlacement, buttonOffsetY, buttonIconID, 0, 1 );
    fheroes2::Button buttonRestart( okRestartPlacement, buttonOffsetY, buttonIconID, 2, 3 );
    fheroes2::Button buttonOk( okRestartPlacement, buttonOffsetY, buttonIconID, 4, 5 );
    fheroes2::Button buttonCancel( cancelPlacement, buttonOffsetY, buttonIconID, 6, 7 );
    fheroes2::Button buttonDifficulty( difficultyPlacement, buttonOffsetY, buttonIconID, 8, 9 );

    fheroes2::addGradientShadow( Assets::getImage( buttonIconID, 0 ), display, { viewIntroPlacement, buttonOffsetY }, { -5, 5 } );
    fheroes2::addGradientShadow( Assets::getImage( buttonIconID, okayRestartIndex ), display, { okRestartPlacement, buttonOffsetY }, { -5, 5 } );
    fheroes2::addGradientShadow( Assets::getImage( buttonIconID, 6 ), display, { cancelPlacement, buttonOffsetY }, { -5, 5 } );
    fheroes2::addGradientShadow( Assets::getImage( buttonIconID, 8 ), display, { difficultyPlacement, buttonOffsetY }, { -5, 5 } );

    // create scenario bonus choice buttons
    fheroes2::ButtonGroup buttonChoices;
    fheroes2::OptionButtonGroup optionButtonGroup;

    std::optional<int32_t> scenarioBonusId;
    const std::vector<Campaign::ScenarioBonusData> & bonusChoices = scenario.getBonuses();

    const fheroes2::Point optionButtonOffset( 590, 199 );
    const int32_t optionButtonStep = 22;

    const fheroes2::Sprite & pressedButton = Assets::getImage( ICN::CAMPXTRG, 8 );
    fheroes2::Sprite releaseButton( pressedButton.width(), pressedButton.height(), pressedButton.x(), pressedButton.y() );
    fheroes2::Copy( backgroundImage, optionButtonOffset.x + pressedButton.x(), optionButtonOffset.y + pressedButton.y(), releaseButton, 0, 0, releaseButton.width(),
                    releaseButton.height() );

    const uint32_t bonusChoiceCount = static_cast<uint32_t>( bonusChoices.size() );

    {
        const int32_t saveDataBonusId = campaignSaveData.getCurrentScenarioBonusId();

        for ( uint32_t i = 0; i < bonusChoiceCount; ++i ) {
            buttonChoices.createButton( optionButtonOffset.x + top.x, optionButtonOffset.y + optionButtonStep * i + top.y, releaseButton, pressedButton, i );
            optionButtonGroup.addButton( &buttonChoices.button( i ) );

            if ( allowToRestart && saveDataBonusId >= 0 && static_cast<uint32_t>( saveDataBonusId ) == i ) {
                scenarioBonusId = saveDataBonusId;
                buttonChoices.button( i ).press();
            }
        }
    }

    if ( bonusChoiceCount > 0 ) {
        if ( allowToRestart ) {
            // If the campaign scenario is already in progress, then one of the bonuses should be selected
            assert( scenarioBonusId.has_value() );
        }
        else {
            // If this is the beginning of a new campaign scenario, then just select the first bonus
            scenarioBonusId = 0;
            buttonChoices.button( 0 ).press();
        }
    }

    optionButtonGroup.draw( display );

    buttonViewIntro.draw();
    buttonDifficulty.draw();

    const bool isMapPresent = scenario.isMapFilePresent();

    if ( allowToRestart ) {
        buttonOk.disable();
        buttonOk.hide();

        if ( !isMapPresent ) {
            buttonRestart.disable();
        }

        buttonRestart.draw();
    }
    else {
        buttonRestart.disable();
        buttonRestart.hide();

        if ( !isMapPresent ) {
            buttonOk.disable();
        }

        buttonOk.draw();
    }

    // Only one button can be enabled at the time.
    assert( buttonRestart.isHidden() != buttonOk.isHidden() );

    buttonCancel.draw();

    const fheroes2::Text textDaysSpent( std::to_string( campaignSaveData.getDaysPassed() ), fheroes2::FontType::normalWhite() );
    textDaysSpent.draw( top.x + 582 - textDaysSpent.width() / 2, top.y + 33, display );

    DrawCampaignScenarioDescription( scenario, top );

    fheroes2::Rect scenarioTitleArea;
    switch ( chosenCampaignID ) {
    case Campaign::ARCHIBALD_CAMPAIGN:
    case Campaign::ROLAND_CAMPAIGN:
        scenarioTitleArea = { top.x + 198, top.y + 84, 200, 25 };
        break;
    case Campaign::DESCENDANTS_CAMPAIGN:
    case Campaign::PRICE_OF_LOYALTY_CAMPAIGN:
    case Campaign::VOYAGE_HOME_CAMPAIGN:
    case Campaign::WIZARDS_ISLE_CAMPAIGN:
        scenarioTitleArea = { top.x + 198, top.y + 84, 200, 22 };
        break;
    default:
        // Implementing a new campaign? Add a new case!
        assert( 0 );
        break;
    }

    drawObtainedCampaignAwards( campaignSaveData, top );

    std::vector<Campaign::ScenarioInfoId> selectableScenarios;
    if ( allowToRestart ) {
        selectableScenarios.emplace_back( currentScenarioInfoId );
    }
    else {
        selectableScenarios = campaignSaveData.isStarting() ? campaignData.getStartingScenarios()
                                                            : Campaign::CampaignData::getScenariosAfter( campaignSaveData.getLastCompletedScenarioInfoID() );
    }

    const uint32_t selectableScenariosCount = static_cast<uint32_t>( selectableScenarios.size() );

    fheroes2::ButtonGroup selectableScenarioButtons;

    const int highlightedScenarioId = allowToRestart ? currentScenarioInfoId.scenarioId : -1;
    DrawCampaignScenarioIcons( selectableScenarioButtons, campaignData, top, highlightedScenarioId );

    for ( uint32_t i = 0; i < selectableScenariosCount; ++i ) {
        if ( currentScenarioInfoId == selectableScenarios[i] )
            selectableScenarioButtons.button( i ).press();

        selectableScenarioButtons.button( i ).draw();
    }

    LocalEvent & le = LocalEvent::Get();

    // Fade-in campaign scenario info.
    if ( validateDisplayFadeIn() ) {
        fheroes2::fadeInDisplay( { top.x, top.y, backgroundImage.width(), backgroundImage.height() }, false );
    }

    std::vector<fheroes2::Rect> choiceArea( bonusChoiceCount );
    for ( uint32_t i = 0; i < bonusChoiceCount; ++i ) {
        choiceArea[i] = buttonChoices.button( i ).area();
        choiceArea[i].x -= 170;
        choiceArea[i].width += 170;
    }

    const fheroes2::Rect areaDaysSpent{ top.x + 413, top.y + 27, 201, 25 };

    const std::array<Game::HotKeyEvent, 3> hotKeyBonusChoice{ Game::HotKeyEvent::CAMPAIGN_SELECT_FIRST_BONUS, Game::HotKeyEvent::CAMPAIGN_SELECT_SECOND_BONUS,
                                                              Game::HotKeyEvent::CAMPAIGN_SELECT_THIRD_BONUS };

    int32_t currentDifficulty = campaignSaveData.getDifficulty();

    bool updateDisplay = false;

    while ( le.HandleEvents() ) {
        buttonCancel.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonCancel.area() ) );
        buttonOk.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonOk.area() ) );
        buttonViewIntro.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonViewIntro.area() ) );
        buttonDifficulty.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonDifficulty.area() ) );
        buttonRestart.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonRestart.area() ) );

        for ( uint32_t i = 0; i < bonusChoiceCount; ++i ) {
            if ( le.isMouseLeftButtonPressedInArea( choiceArea[i] ) || ( i < hotKeyBonusChoice.size() && HotKeyPressEvent( hotKeyBonusChoice[i] ) ) ) {
                scenarioBonusId = fheroes2::checkedCast<int32_t>( i );
                buttonChoices.button( i ).press();
                optionButtonGroup.draw( display );
                display.render();

                break;
            }
        }

        for ( uint32_t i = 0; i < selectableScenariosCount; ++i ) {
            if ( currentScenarioInfoId != selectableScenarios[i] && le.MouseClickLeft( selectableScenarioButtons.button( i ).area() ) ) {
                campaignSaveData.setCurrentScenarioInfo( selectableScenarios[i] );
                return fheroes2::GameMode::SELECT_CAMPAIGN_SCENARIO;
            }
        }

        if ( le.MouseClickLeft( buttonCancel.area() ) || HotKeyPressEvent( HotKeyEvent::DEFAULT_CANCEL ) ) {
            if ( !allowToRestart ) {
                // Make sure to reset a state of the game if a user does not want to load it.
                GameOver::Result::Get().Reset();
            }

            fheroes2::fadeOutDisplay( { top.x, top.y, backgroundImage.width(), backgroundImage.height() }, false );

            if ( prevMode == fheroes2::GameMode::LOAD_CAMPAIGN || prevMode == fheroes2::GameMode::MAIN_MENU ) {
                // We are going back to main menu.
                setDisplayFadeIn();
            }

            return prevMode;
        }

        if ( displayScenarioAwardsPopupWindow( campaignSaveData, top ) || displayScenarioBonusPopupWindow( scenario, top ) ) {
            updateDisplay = true;
        }

        const bool restartButtonClicked
            = ( buttonRestart.isEnabled() && ( le.MouseClickLeft( buttonRestart.area() ) || HotKeyPressEvent( HotKeyEvent::CAMPAIGN_RESTART_SCENARIO ) ) );

        if ( le.isMouseRightButtonPressedInArea( buttonCancel.area() ) ) {
            fheroes2::showStandardTextMessage( _( "Cancel" ), _( "Exit this menu without doing anything." ), Dialog::ZERO );
            updateDisplay = true;
        }
        else if ( buttonOk.isVisible() && le.isMouseRightButtonPressedInArea( buttonOk.area() ) ) {
            fheroes2::showStandardTextMessage( _( "Okay" ), _( "Start the selected scenario." ), Dialog::ZERO );
            updateDisplay = true;
        }
        else if ( le.isMouseRightButtonPressedInArea( buttonViewIntro.area() ) ) {
            fheroes2::showStandardTextMessage( _( "View Intro" ), _( "View the intro video for the current state of the campaign." ), Dialog::ZERO );
            updateDisplay = true;
        }
        else if ( le.isMouseRightButtonPressedInArea( buttonDifficulty.area() ) ) {
            fheroes2::showStandardTextMessage( _( "Campaign Difficulty" ),
                                               _( "Select the campaign difficulty. This can be changed at any point during the campaign. However, the final score "
                                                  "will be calculated based solely on the lowest difficulty of a completed scenario during the campaign." ),
                                               Dialog::ZERO );
            updateDisplay = true;
        }
        else if ( buttonRestart.isVisible() && le.isMouseRightButtonPressedInArea( buttonRestart.area() ) ) {
            fheroes2::showStandardTextMessage( _( "Restart" ), _( "Restart the current scenario." ), Dialog::ZERO );
            updateDisplay = true;
        }
        else if ( ( buttonOk.isEnabled() && ( le.MouseClickLeft( buttonOk.area() ) || HotKeyPressEvent( HotKeyEvent::DEFAULT_OKAY ) ) ) || restartButtonClicked ) {
            if ( ( !campaignSaveData.isStarting() || allowToRestart ) && currentDifficulty != campaignSaveData.getDifficulty()
                 && fheroes2::showStandardTextMessage( _( "Difficulty" ),
                                                       _( "You have changed the campaign difficulty. The final high score will be calculated based solely on "
                                                          "the lowest difficulty level for a completed scenario during the campaign. Do you want to proceed?" ),
                                                       Dialog::YES | Dialog::NO )
                        == Dialog::NO ) {
                continue;
            }

            if ( restartButtonClicked
                 && fheroes2::showStandardTextMessage( _( "Restart" ), _( "Are you sure you want to restart this scenario?" ), Dialog::YES | Dialog::NO )
                        == Dialog::NO ) {
                continue;
            }

            Maps::FileInfo mapInfo = scenario.loadMap();

            // Update French language-specific characters to match CP1252 only for French assets when French language is selected.
            if ( mapInfo.version != GameVersion::RESURRECTION && fheroes2::getCurrentLanguage() == fheroes2::SupportedLanguage::French
                 && fheroes2::getResourceLanguage() == fheroes2::SupportedLanguage::French ) {
                fheroes2::fixFrenchCharactersForMP2Map( mapInfo.name );
                fheroes2::fixFrenchCharactersForMP2Map( mapInfo.description );
            }

            Campaign::CampaignData::updateScenarioGameplayConditions( currentScenarioInfoId, mapInfo );

            conf.setCurrentMapInfo( mapInfo );

            assert( !scenarioBonusId || ( scenarioBonusId >= 0 && static_cast<size_t>( *scenarioBonusId ) < bonusChoices.size() ) );

            const Campaign::ScenarioBonusData scenarioBonus = [scenarioBonusId, &bonusChoices = std::as_const( bonusChoices )]() -> Campaign::ScenarioBonusData {
                if ( !scenarioBonusId ) {
                    return {};
                }

                if ( scenarioBonusId < 0 || static_cast<size_t>( *scenarioBonusId ) >= bonusChoices.size() ) {
                    return {};
                }

                return bonusChoices[*scenarioBonusId];
            }();

            // Scenario bonus related to the starting faction has to be set before calling players.SetStartGame(). If the scenario bonus includes the starting army, then
            // only the starting faction should still be set.
            if ( scenarioBonus._type == Campaign::ScenarioBonusData::STARTING_RACE || scenarioBonus._type == Campaign::ScenarioBonusData::STARTING_RACE_AND_ARMY ) {
                SetScenarioBonus( currentScenarioInfoId, { Campaign::ScenarioBonusData::STARTING_RACE, scenarioBonus._subType, scenarioBonus._amount } );
            }

            // Betrayal scenario eliminates all obtained awards.
            if ( isBetrayalScenario( currentScenarioInfoId ) ) {
                campaignSaveData.removeAllAwards();
            }

            // Scenario difficulty must be set before loading the map, because it is used during the map loading process.
            campaignSaveData.setDifficulty( currentDifficulty, campaignSaveData.isStarting() && !allowToRestart );

            Players & players = conf.GetPlayers();
            players.SetStartGame();

            conf.SetGameType( Game::TYPE_CAMPAIGN );

            const bool isSWCampaign = ( chosenCampaignID == Campaign::ROLAND_CAMPAIGN ) || ( chosenCampaignID == Campaign::ARCHIBALD_CAMPAIGN );

            if ( !world.LoadMapMP2( mapInfo.filename, isSWCampaign ) ) {
                fheroes2::showStandardTextMessage( _( "Campaign Scenario loading failure" ), _( "Please make sure that campaign files are correct and present." ),
                                                   Dialog::OK );

                // TODO: find a way to restore world for the current game after a failure.
                conf.setCurrentMapInfo( {} );
                continue;
            }

            // Fade-out screen before loading a scenario.
            fheroes2::fadeOutDisplay();

            // The rest of the scenario bonuses should be set after calling players.SetStartGame().
            if ( scenarioBonus._type != Campaign::ScenarioBonusData::STARTING_RACE ) {
                SetScenarioBonus( currentScenarioInfoId, scenarioBonus );
            }

            applyObtainedCampaignAwards( currentScenarioInfoId, campaignSaveData.getObtainedCampaignAwards() );

            campaignSaveData.setCurrentScenarioInfo( currentScenarioInfoId, scenarioBonusId.value_or( -1 ) );

            return fheroes2::GameMode::START_GAME;
        }
        else if ( le.MouseClickLeft( buttonViewIntro.area() ) || HotKeyPressEvent( HotKeyEvent::CAMPAIGN_VIEW_INTRO ) ) {
            AudioManager::ResetAudio();
            fheroes2::ImageRestorer restorer( display, top.x, top.y, backgroundImage.width(), backgroundImage.height() );

            fheroes2::fadeOutDisplay( restorer.rect(), false );

            playPreviousScenarioVideo();
            playCurrentScenarioVideo();

            playCampaignMusic( chosenCampaignID );

            restorer.restore();

            fheroes2::fadeInDisplay( restorer.rect(), false );
        }
        else if ( le.isMouseRightButtonPressedInArea( areaDaysSpent ) ) {
            fheroes2::showStandardTextMessage( _( "Days spent" ), _( "The number of days spent on this campaign." ), Dialog::ZERO );
            updateDisplay = true;
        }
        else if ( le.isMouseRightButtonPressedInArea( scenarioTitleArea ) ) {
            fheroes2::showStandardTextMessage( _( "Scenario Title" ), scenario.getScenarioName(), Dialog::ZERO );
            updateDisplay = true;
        }
        else if ( le.MouseClickLeft( buttonDifficulty.area() ) || HotKeyPressEvent( HotKeyEvent::CAMPAIGN_SELECT_DIFFICULTY ) ) {
            currentDifficulty = setCampaignDifficulty( currentDifficulty );
            updateDisplay = true;
        }

        if ( updateDisplay ) {
            updateDisplay = false;
            display.render();
        }
    }

    return prevMode;
#endif
}
