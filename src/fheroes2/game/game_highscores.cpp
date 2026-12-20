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

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "campaign_savedata.h"
#include "campaign_scenariodata.h"
#include "cursor.h"
#include "dialog.h"
#include "game.h" // IWYU pragma: associated
#include "game_assets.h"
#include "game_delays.h"
#include "game_hotkeys.h"
#include "game_io.h"
#include "game_mode.h"
#include "game_over.h"
#include "highscores.h"
#include "icn.h"
#include "image.h"
#include "localevent.h"
#include "maps_fileinfo.h"
#include "math_base.h"
#include "monster.h"
#include "monster_anim.h"
#include "screen.h"
#include "settings.h"
#include "system.h"
#include "translations.h"
#include "ui_button.h"
#include "ui_dialog.h"
#include "ui_language.h"
#include "ui_text.h"
#include "ui_tool.h"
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

#ifdef WITH_DEBUG
#include "logging.h"
#endif

namespace fheroes2
{
    enum class SupportedLanguage : uint8_t;
}

namespace
{
#if defined( TARGET_NINTENDO_3DS )
    const std::string highScoreFileName = "Heroes3ds.hgs";
#else
    const std::string highScoreFileName = "fheroes2.hgs";
#endif
    fheroes2::HighScoreDataContainer highScoreDataContainer;
    const int32_t initialHighScoreEntryOffsetY = 72;
    const int32_t highScoreEntryStepY = 40;

    const int32_t playerNameOffset = 88;
    const int32_t scenarioNameOffset = 244;
    const int32_t dayCountOffset = 403;
    const int32_t ratingOffset = 484;
    const int32_t monsterOffsetX = 554;
    const int32_t monsterOffsetY = 91;

    // Calculate the mini monster sprites ROI.
    fheroes2::Rect getAnimationRoi( const fheroes2::Point & position, const bool isCampaign )
    {
        fheroes2::Rect roi;
        std::vector<uint32_t> animationIndex;

        if ( isCampaign ) {
            const std::vector<fheroes2::HighscoreData> & highScoreData = highScoreDataContainer.getHighScoresCampaign();

            animationIndex.reserve( highScoreData.size() );

            for ( const fheroes2::HighscoreData & data : highScoreData ) {
                animationIndex.push_back( fheroes2::HighScoreDataContainer::getMonsterByDay( data.rating ).GetSpriteIndex() * 9 );
            }
        }
        else {
            const std::vector<fheroes2::HighscoreData> & highScoreData = highScoreDataContainer.getHighScoresStandard();

            animationIndex.reserve( highScoreData.size() );

            for ( const fheroes2::HighscoreData & data : highScoreData ) {
                animationIndex.push_back( fheroes2::HighScoreDataContainer::getMonsterByRating( data.rating ).GetSpriteIndex() * 9 );
            }
        }

        // Animation frames: 0 - static part, 1-6 - animation, 7 and 8 - attacking sprite. We analyze and render here only 0-6 frames.
        for ( uint32_t i = 0; i < 7; ++i ) {
            const fheroes2::Sprite & topMonsterSprite = Assets::getImage( ICN::MINIMON, animationIndex.front() + i );
            const fheroes2::Sprite & bottomMonsterSprite = Assets::getImage( ICN::MINIMON, animationIndex.back() + i );

            // We search for the most top sprite offset of the top monster sprite, the most bottom offset of the bottom monster.
            int32_t offset = topMonsterSprite.y();
            if ( offset < roi.y ) {
                roi.y = offset;
            }

            // The offset of the sprite right border from the render point.
            offset = bottomMonsterSprite.y() + bottomMonsterSprite.height();
            if ( offset > roi.height ) {
                roi.height = offset;
            }

            for ( const uint32_t index : animationIndex ) {
                const fheroes2::Sprite & monsterSprite = Assets::getImage( ICN::MINIMON, index + i );

                offset = monsterSprite.x();
                if ( offset < roi.x ) {
                    roi.x = offset;
                }

                offset += monsterSprite.width();
                if ( offset > roi.width ) {
                    roi.width = offset;
                }
            }
        }

        // We have 10 high score records and should take into account 9 intervals between each record.
        roi.height += highScoreEntryStepY * 9 - roi.y;
        roi.width -= roi.x;

        // We take into account the High Scores windows position and first monster sprite offset.
        roi.x += position.x + monsterOffsetX;
        roi.y += position.y + monsterOffsetY;

        return roi;
    }

    void redrawMonstersAnimation( const fheroes2::Point & position, uint32_t & monsterAnimationFrameId, const std::vector<fheroes2::HighscoreData> & highScores,
                                  const std::function<Monster( size_t )> & getMonster )
    {
        ++monsterAnimationFrameId;

        fheroes2::Display & display = fheroes2::Display::instance();

        const std::array<uint8_t, 15> & monsterAnimationSequence = fheroes2::getMonsterAnimationSequence();
        int32_t offsetY = position.y;

        for ( const fheroes2::HighscoreData & data : highScores ) {
            // Animation frame of a creature is based on its position on screen and common animation frame ID.
            const uint32_t monsterAnimationId
                = monsterAnimationSequence[( position.x + offsetY + data.dayCount + monsterAnimationFrameId ) % monsterAnimationSequence.size()];
            const uint32_t secondaryMonsterAnimationIndex = getMonster( data.rating ).GetSpriteIndex() * 9 + 1 + monsterAnimationId;
            const fheroes2::Sprite & secondaryMonsterSprite = Assets::getImage( ICN::MINIMON, secondaryMonsterAnimationIndex );
            fheroes2::Blit( secondaryMonsterSprite, display, secondaryMonsterSprite.x() + position.x + monsterOffsetX,
                            secondaryMonsterSprite.y() + offsetY + monsterOffsetY );

            offsetY += highScoreEntryStepY;
        }
    }

    void redrawHighScoreAnimation( const fheroes2::Point & position, uint32_t & monsterAnimationFrameId, const bool isCampaign )
    {
        if ( isCampaign ) {
            redrawMonstersAnimation( position, monsterAnimationFrameId, highScoreDataContainer.getHighScoresCampaign(),
                                     fheroes2::HighScoreDataContainer::getMonsterByDay );
        }
        else {
            redrawMonstersAnimation( position, monsterAnimationFrameId, highScoreDataContainer.getHighScoresStandard(),
                                     fheroes2::HighScoreDataContainer::getMonsterByRating );
        }
    }

    void redrawHighScoreScreen( const fheroes2::Point & position, const int32_t selectedScoreIndex, const std::vector<fheroes2::HighscoreData> & highScores,
                                const uint32_t titleImageIndex, const std::function<Monster( size_t )> & getMonster )
    {
        fheroes2::Display & display = fheroes2::Display::instance();

        // Draw background.
        const fheroes2::Sprite & background = Assets::getImage( ICN::HSBKG, 0 );
        fheroes2::Copy( background, 0, 0, display, position.x, position.y, background.width(), background.height() );
        fheroes2::Blit( Assets::getImage( ICN::HISCORE, titleImageIndex ), display, position.x + 50, position.y + 31 );

        fheroes2::Text text( "", fheroes2::FontType::normalWhite() );

        int32_t scoreIndex = 0;
        int32_t offsetY = position.y;

        for ( const fheroes2::HighscoreData & data : highScores ) {
            const fheroes2::FontType font = ( scoreIndex == selectedScoreIndex ) ? fheroes2::FontType::normalYellow() : fheroes2::FontType::normalWhite();

            // TODO: scenario name can have its own independent language.
            const fheroes2::SupportedLanguage language = fheroes2::getLanguageFromAbbreviation( data.languageAbbreviation );

            text.set( data.playerName, font, language );
            text.fitToOneRow( scenarioNameOffset - playerNameOffset );
            text.draw( position.x + playerNameOffset, offsetY + initialHighScoreEntryOffsetY, display );

            text.set( data.scenarioName, font, language );
            text.fitToOneRow( dayCountOffset - scenarioNameOffset );
            text.draw( position.x + scenarioNameOffset, offsetY + initialHighScoreEntryOffsetY, display );

            text.set( std::to_string( data.dayCount ), font );
            text.draw( position.x + dayCountOffset, offsetY + initialHighScoreEntryOffsetY, display );

            text.set( std::to_string( data.rating ), font );
            text.draw( position.x + ratingOffset, offsetY + initialHighScoreEntryOffsetY, display );

            // Render static part of monster animation.
            const Monster monster = getMonster( data.rating );
            const uint32_t baseMonsterAnimationIndex = monster.GetSpriteIndex() * 9;
            const fheroes2::Sprite & baseMonsterSprite = Assets::getImage( ICN::MINIMON, baseMonsterAnimationIndex );
            fheroes2::Blit( baseMonsterSprite, display, baseMonsterSprite.x() + position.x + 554, baseMonsterSprite.y() + offsetY + 91 );

            offsetY += highScoreEntryStepY;
            ++scoreIndex;
        }
    }

#if defined( TARGET_NINTENDO_3DS )
    fheroes2::GameMode openHighScores( const bool isCampaign, const bool isInternalUpdate )
#else
    fheroes2::GameMode openHighScores( const bool isCampaign, const bool isInternalUpdate, const fheroes2::StandardWindow & window )
#endif
    {
        GameOver::Result & gameResult = GameOver::Result::Get();

#ifdef WITH_DEBUG
        if ( IS_DEVEL() && ( gameResult.GetResult() & GameOver::WINS ) ) {
            std::string msg = "Developer mode is active, the result will not be saved! \n\n Your result: ";
            if ( isCampaign ) {
                msg += std::to_string( Campaign::CampaignSaveData::Get().getDaysPassed() );
            }
            else {
                msg += std::to_string( Game::GetRating() * Game::getGameOverScoreFactor() / 100 );
            }

            fheroes2::showStandardTextMessage( _( "High Scores" ), std::move( msg ), Dialog::OK );

            gameResult.ResetResult();

            return fheroes2::GameMode::MAIN_MENU;
        }
#endif

        // Try to load High Scores only once. If a player switches between modes we shouldn't reload the game file again and again.
        if ( !isInternalUpdate ) {
            const std::string highScoreDataPath = System::concatPath( Game::GetSaveDir(), highScoreFileName );
            if ( !highScoreDataContainer.load( highScoreDataPath ) ) {
                // Unable to load the file. Let's populate with the default values.
                highScoreDataContainer.clear();
                highScoreDataContainer.populateStandardDefaultHighScores();
                highScoreDataContainer.populateCampaignDefaultHighScores();
            }
        }

        int32_t selectedEntryIndex = -1;
        const bool isAfterGameCompletion = ( ( gameResult.GetResult() & GameOver::WINS ) != 0 );

        fheroes2::Display & display = fheroes2::Display::instance();
        const bool isDefaultScreenSize = display.isDefaultSize();

        const auto & conf = Settings::Get();

        if ( isAfterGameCompletion ) {
            assert( !isInternalUpdate );

            const auto inputPlayerName = []( std::string & playerName ) {
                Dialog::inputString( fheroes2::Text{}, fheroes2::Text{ _( "Your Name" ), fheroes2::FontType::normalWhite() }, playerName, 15, false, {} );
                if ( playerName.empty() ) {
                    playerName = _( "Unknown Hero" );
                }
            };

            const uint32_t completionTime = fheroes2::HighscoreData::generateCompletionTime();
            std::string lang = fheroes2::getLanguageAbbreviation( fheroes2::getCurrentLanguage() );

            // Check whether the game result is good enough to be put on high score board. If not then just skip showing the player name dialog.
            if ( isCampaign ) {
                const Campaign::CampaignSaveData & campaignSaveData = Campaign::CampaignSaveData::Get();
                const uint32_t daysPassed = campaignSaveData.getDaysPassed();
                // Rating is calculated based on difficulty of campaign.
                const uint32_t rating = daysPassed * campaignSaveData.getCampaignDifficultyPercent() / 100;

                const auto & campaignHighscoreData = highScoreDataContainer.getHighScoresCampaign();
                assert( !campaignHighscoreData.empty() );

                if ( campaignHighscoreData.back().rating < rating ) {
                    gameResult.ResetResult();
                    return fheroes2::GameMode::MAIN_MENU;
                }

                std::string playerName;
                inputPlayerName( playerName );

                selectedEntryIndex
                    = highScoreDataContainer.registerScoreCampaign( { std::move( lang ), playerName, Campaign::getCampaignName( campaignSaveData.getCampaignID() ),
                                                                      completionTime, daysPassed, rating, world.GetMapSeed() } );
            }
            else {
                const uint32_t rating = Game::GetRating() * Game::getGameOverScoreFactor() / 100;

                const auto & standardHighscoreData = highScoreDataContainer.getHighScoresStandard();
                assert( !standardHighscoreData.empty() );

                if ( standardHighscoreData.back().rating > rating ) {
                    gameResult.ResetResult();
                    return fheroes2::GameMode::MAIN_MENU;
                }

                const uint32_t daysPassed = world.CountDay();
                std::string playerName;
                inputPlayerName( playerName );

                selectedEntryIndex = highScoreDataContainer.registerScoreStandard(
                    { std::move( lang ), playerName, conf.getCurrentMapInfo().name, completionTime, daysPassed, rating, world.GetMapSeed() } );
            }

            const std::string highScoreDataPath = System::concatPath( Game::GetSaveDir(), highScoreFileName );
            highScoreDataContainer.save( highScoreDataPath );

            gameResult.ResetResult();

            // Fade-out game screen.
            fheroes2::fadeOutDisplay();
        }
        else if ( isDefaultScreenSize && !isInternalUpdate ) {
            fheroes2::fadeOutDisplay();
        }

        const CursorRestorer cursorRestorer( true, Cursor::POINTER );

#if defined( TARGET_NINTENDO_3DS )
        {
            (void)isDefaultScreenSize;
            (void)isInternalUpdate;

            fheroes2::ImageRestorer screenRestorer( display, 0, 0, display.width(), display.height() );
            const fheroes2::Scope3DSNativeDialog nativeScope( true );
            fheroes2::set3DSDialogDimBackground( false );
            fheroes2::set3DSDialogCancelable( true );
            fheroes2::set3DSDialogCustomNav( true );

            const auto & scores = isCampaign ? highScoreDataContainer.getHighScoresCampaign() : highScoreDataContainer.getHighScoresStandard();
            const std::function<Monster( size_t )> getMonster
                = isCampaign ? fheroes2::HighScoreDataContainer::getMonsterByDay : fheroes2::HighScoreDataContainer::getMonsterByRating;

            const uint8_t colorCardBg = fheroes2::GetColorId( 0x24, 0x14, 0x0A );
            const uint8_t colorSelBg = fheroes2::GetColorId( 0x4E, 0x2F, 0x14 );
            const uint8_t colorGold = fheroes2::GetColorId( 0xE8, 0xC4, 0x58 );
            const uint8_t colorBronze = fheroes2::GetColorId( 0x8C, 0x62, 0x28 );

            const int32_t total = static_cast<int32_t>( scores.size() );
            int32_t sel = ( selectedEntryIndex >= 0 && selectedEntryIndex < total ) ? selectedEntryIndex : 0;
            int32_t scrollIdx = 0;
            constexpr int32_t visibleRows = 6;
            constexpr int32_t rowH = 24;
            constexpr int32_t listX = 16;
            constexpr int32_t listY = 240 + 36;
            constexpr int32_t listW = 272;
            constexpr int32_t listH = visibleRows * rowH;
            const int32_t maxScrollIdx = std::max<int32_t>( 0, total - visibleRows );

            const bool canSwitch = Game::isSuccessionWarsCampaignPresent();
            fheroes2::ButtonSprite btnSwitch = fheroes2::make3DSButton( isCampaign ? _( "Standard" ) : _( "Campaign" ), { 16, 240 + 194, 138, 28 } );
            fheroes2::ButtonSprite btnExit = fheroes2::make3DSButton( _( "Exit" ), { 166, 240 + 194, 138, 28 } );
            fheroes2::set3DSDialogFocus( nullptr );
            if ( !canSwitch ) {
                btnSwitch.disable();
            }

            uint32_t animFrame = 0;
            const fheroes2::Rect spotAnimArea{ 276, 42, 100, 80 };

            const auto ensureVisible = [&]() {
                if ( sel < scrollIdx ) {
                    scrollIdx = sel;
                }
                else if ( sel >= scrollIdx + visibleRows ) {
                    scrollIdx = sel - visibleRows + 1;
                }
                scrollIdx = std::clamp<int32_t>( scrollIdx, 0, maxScrollIdx );
            };

            const auto drawMonsterAnim = [&]() {
                if ( scores.empty() ) {
                    return;
                }
                fheroes2::Fill( display, spotAnimArea.x, spotAnimArea.y, spotAnimArea.width, spotAnimArea.height, fheroes2::GetColorId( 14, 9, 6 ) );
                fheroes2::DrawRect( display, spotAnimArea, colorBronze );
                const fheroes2::HighscoreData & data = scores[static_cast<size_t>( sel )];
                const Monster monster = getMonster( data.rating );
                const uint32_t baseIdx = monster.GetSpriteIndex() * 9;
                const auto & seq = fheroes2::getMonsterAnimationSequence();
                const uint32_t animIdx = seq[( animFrame + data.dayCount ) % seq.size()];
                const fheroes2::Sprite & baseSpr = Assets::getImage( ICN::MINIMON, baseIdx );
                const fheroes2::Sprite & secSpr = Assets::getImage( ICN::MINIMON, baseIdx + 1 + animIdx );
                const int32_t cx = spotAnimArea.x + spotAnimArea.width / 2;
                const int32_t cy = spotAnimArea.y + spotAnimArea.height / 2 + 10;
                fheroes2::Blit( baseSpr, display, cx + baseSpr.x(), cy + baseSpr.y() );
                fheroes2::Blit( secSpr, display, cx + secSpr.x(), cy + secSpr.y() );
                fheroes2::Text mName( monster.GetName(), fheroes2::FontType::smallYellow() );
                if ( mName.width() > spotAnimArea.width - 8 ) {
                    mName.fitToOneRow( spotAnimArea.width - 8 );
                }
                mName.draw( spotAnimArea.x + ( spotAnimArea.width - mName.width() ) / 2, spotAnimArea.y + 4, display );
            };

            const auto drawTop = [&]() {
                fheroes2::draw3DSPanel( { 0, 0, 400, 240 }, isCampaign ? _( "Campaign High Scores" ) : _( "Standard High Scores" ) );
                if ( scores.empty() ) {
                    const fheroes2::Text emptyTxt( _( "No high scores recorded yet." ), fheroes2::FontType::normalWhite() );
                    emptyTxt.draw( ( 400 - emptyTxt.width() ) / 2, 112, display );
                    return;
                }

                const fheroes2::Rect spot{ 16, 36, 368, 92 };
                fheroes2::Fill( display, spot.x, spot.y, spot.width, spot.height, colorCardBg );
                fheroes2::DrawRect( display, spot, colorGold );

                const fheroes2::HighscoreData & cur = scores[static_cast<size_t>( sel )];
                const fheroes2::SupportedLanguage lang = fheroes2::getLanguageFromAbbreviation( cur.languageAbbreviation );
                fheroes2::Text rankPlayer( std::to_string( sel + 1 ) + ".  " + cur.playerName, fheroes2::FontType::normalYellow(), lang );
                if ( rankPlayer.width() > 248 ) {
                    rankPlayer.fitToOneRow( 248 );
                }
                rankPlayer.draw( spot.x + 10, spot.y + 10, display );

                fheroes2::Text scenTxt( cur.scenarioName, fheroes2::FontType::normalWhite(), lang );
                if ( scenTxt.width() > 248 ) {
                    scenTxt.fitToOneRow( 248 );
                }
                scenTxt.draw( spot.x + 10, spot.y + 34, display );

                const std::string stats = std::string( _( "Days: " ) ) + std::to_string( cur.dayCount ) + "    " + _( "Rating: " ) + std::to_string( cur.rating );
                const fheroes2::Text sTxt( stats, fheroes2::FontType::smallYellow() );
                sTxt.draw( spot.x + 10, spot.y + 62, display );

                drawMonsterAnim();

                const fheroes2::Rect table{ 16, 134, 368, 92 };
                fheroes2::Fill( display, table.x, table.y, table.width, table.height, colorCardBg );
                fheroes2::DrawRect( display, table, colorBronze );

                int32_t start = std::clamp<int32_t>( sel - 1, 0, std::max<int32_t>( 0, total - 4 ) );
                for ( int32_t i = 0; i < 4 && start + i < total; ++i ) {
                    const int32_t idx = start + i;
                    const fheroes2::HighscoreData & d = scores[static_cast<size_t>( idx )];
                    const fheroes2::SupportedLanguage dLang = fheroes2::getLanguageFromAbbreviation( d.languageAbbreviation );
                    const fheroes2::Rect r{ table.x + 2, table.y + 4 + i * 21, table.width - 4, 19 };
                    if ( idx == sel ) {
                        fheroes2::Fill( display, r.x, r.y, r.width, r.height, colorSelBg );
                        fheroes2::DrawRect( display, r, colorGold );
                    }
                    const fheroes2::FontType fnt = ( idx == sel || idx == selectedEntryIndex ) ? fheroes2::FontType::smallYellow() : fheroes2::FontType::smallWhite();
                    fheroes2::Text c1( std::to_string( idx + 1 ) + ".", fnt );
                    c1.draw( r.x + 6, r.y + 4, display );
                    fheroes2::Text c2( d.playerName, fnt, dLang );
                    if ( c2.width() > 96 ) {
                        c2.fitToOneRow( 96 );
                    }
                    c2.draw( r.x + 32, r.y + 4, display );
                    fheroes2::Text c3( d.scenarioName, fnt, dLang );
                    if ( c3.width() > 130 ) {
                        c3.fitToOneRow( 130 );
                    }
                    c3.draw( r.x + 134, r.y + 4, display );
                    fheroes2::Text c4( std::to_string( d.dayCount ) + "d", fnt );
                    c4.draw( r.x + 280, r.y + 4, display );
                    fheroes2::Text c5( std::to_string( d.rating ), fnt );
                    c5.draw( r.x + r.width - 8 - c5.width(), r.y + 4, display );
                }
            };

            const auto drawBottom = [&]() {
                fheroes2::draw3DSPanel( { 0, 240, 320, 240 }, _( "Rankings" ) );
                fheroes2::Fill( display, listX - 1, listY - 1, listW + 2, listH + 2, colorCardBg );
                fheroes2::DrawRect( display, { listX - 1, listY - 1, listW + 2, listH + 2 }, colorBronze );

                for ( int32_t i = 0; i < visibleRows; ++i ) {
                    const int32_t idx = scrollIdx + i;
                    if ( idx >= total ) {
                        break;
                    }
                    const fheroes2::HighscoreData & d = scores[static_cast<size_t>( idx )];
                    const fheroes2::SupportedLanguage dLang = fheroes2::getLanguageFromAbbreviation( d.languageAbbreviation );
                    const fheroes2::Rect rowRect{ listX, listY + i * rowH, listW, rowH };
                    const bool isSel = ( idx == sel );
                    fheroes2::Fill( display, rowRect.x, rowRect.y, rowRect.width, rowRect.height, isSel ? colorSelBg : colorCardBg );
                    if ( isSel ) {
                        fheroes2::DrawRect( display, rowRect, colorGold );
                    }
                    const fheroes2::FontType fnt = ( isSel || idx == selectedEntryIndex ) ? fheroes2::FontType::normalYellow() : fheroes2::FontType::normalWhite();
                    fheroes2::Text leftTxt( std::to_string( idx + 1 ) + ".  " + d.playerName, fnt, dLang );
                    const fheroes2::Text rightTxt( std::to_string( d.rating ), fnt );
                    const int32_t maxLeftW = listW - rightTxt.width() - 20;
                    if ( leftTxt.width() > maxLeftW && maxLeftW > 20 ) {
                        leftTxt.fitToOneRow( maxLeftW );
                    }
                    leftTxt.draw( rowRect.x + 6, rowRect.y + ( rowH - leftTxt.height() ) / 2 + 1, display );
                    rightTxt.draw( rowRect.x + rowRect.width - 6 - rightTxt.width(), rowRect.y + ( rowH - rightTxt.height() ) / 2 + 1, display );
                }

                if ( maxScrollIdx > 0 ) {
                    fheroes2::draw3DSScrollbar( display, { 294, listY, 10, listH }, scrollIdx, maxScrollIdx, visibleRows, total );
                }
                btnSwitch.draw();
                btnExit.draw();
            };

            ensureVisible();
            drawTop();
            drawBottom();
            display.render();

            fheroes2::Time frameTimer;
            int prevDir = 0;
            double dirRepeat = 0.0;
            int pressedBtn = -1;
            LocalEvent & le = LocalEvent::Get();
            le.reset();

            fheroes2::GameMode nextMode = fheroes2::GameMode::MAIN_MENU;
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
                    nextMode = fheroes2::GameMode::MAIN_MENU;
                    exitNow = true;
                }
                else if ( canSwitch && ( down & ( KEY_L | KEY_R | KEY_X ) ) ) {
                    nextMode = isCampaign ? fheroes2::GameMode::HIGHSCORES_STANDARD : fheroes2::GameMode::HIGHSCORES_CAMPAIGN;
                    exitNow = true;
                }

                const int dpadDir = static_cast<int>( ( held & KEY_DDOWN ) != 0 ) - static_cast<int>( ( held & KEY_DUP ) != 0 );
                const int stickDir = ( cpad.dy > 60 ) ? -1 : ( ( cpad.dy < -60 ) ? 1 : 0 );
                const int dir = dpadDir ? dpadDir : stickDir;
                if ( dir != 0 && total > 0 ) {
                    dirRepeat += dt;
                    if ( dir != prevDir || dirRepeat >= 0.22 ) {
                        const int32_t next = std::clamp<int32_t>( sel + dir, 0, total - 1 );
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
                    if ( canSwitch && ( btnSwitch.area() & pt ) ) {
                        pressedBtn = 0;
                    }
                    else if ( btnExit.area() & pt ) {
                        pressedBtn = 1;
                    }
                    else if ( pt.x >= listX && pt.x < listX + listW && pt.y >= listY && pt.y < listY + listH ) {
                        const int32_t idx = scrollIdx + ( pt.y - listY ) / rowH;
                        if ( idx >= 0 && idx < total && idx != sel ) {
                            sel = idx;
                            ensureVisible();
                            dirty = true;
                        }
                    }
                }
                else if ( !( held & KEY_TOUCH ) && pressedBtn >= 0 ) {
                    const int action = pressedBtn;
                    pressedBtn = -1;
                    if ( action == 0 && canSwitch ) {
                        nextMode = isCampaign ? fheroes2::GameMode::HIGHSCORES_STANDARD : fheroes2::GameMode::HIGHSCORES_CAMPAIGN;
                        exitNow = true;
                    }
                    else if ( action == 1 ) {
                        nextMode = fheroes2::GameMode::MAIN_MENU;
                        exitNow = true;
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
                else if ( Game::validateAnimationDelay( Game::DelayType::MAPS_DELAY ) ) {
                    ++animFrame;
                    drawMonsterAnim();
                    display.render( spotAnimArea );
                }
            }

            screenRestorer.restore();
            display.render();
            return nextMode;
        }
#else
        const fheroes2::Sprite & back = Assets::getImage( ICN::HSBKG, 0 );

        const fheroes2::Point top{ ( display.width() - back.width() ) / 2, ( display.height() - back.height() ) / 2 };

        uint32_t monsterAnimationFrameId = 0;
        if ( isCampaign ) {
            redrawHighScoreScreen( top, selectedEntryIndex, highScoreDataContainer.getHighScoresCampaign(), 7, fheroes2::HighScoreDataContainer::getMonsterByDay );
        }
        else {
            redrawHighScoreScreen( top, selectedEntryIndex, highScoreDataContainer.getHighScoresStandard(), 6, fheroes2::HighScoreDataContainer::getMonsterByRating );
        }

        const fheroes2::Rect animationRoi = getAnimationRoi( top, isCampaign );

        // Make a copy of static monsters animation part with background to restore it during animations.
        fheroes2::ImageRestorer backgroundCopy( display, animationRoi.x, animationRoi.y, animationRoi.width, animationRoi.height );

        // Render first animation frame.
        redrawHighScoreAnimation( top, monsterAnimationFrameId, isCampaign );

        const bool isEvilInterface = conf.isEvilInterfaceEnabled();
        int buttonOtherIcnId = ICN::UNKNOWN;
        if ( isEvilInterface ) {
            buttonOtherIcnId = isCampaign ? ICN::BUTTON_HSCORES_VERTICAL_CAMPAIGN_EVIL : ICN::BUTTON_HSCORES_VERTICAL_STANDARD_EVIL;
        }
        else {
            buttonOtherIcnId = isCampaign ? ICN::BUTTON_HSCORES_VERTICAL_CAMPAIGN_GOOD : ICN::BUTTON_HSCORES_VERTICAL_STANDARD_GOOD;
        }

        fheroes2::Button buttonOtherHighScore( top.x + 8, top.y + 315, buttonOtherIcnId, 0, 1 );
        fheroes2::Button buttonExit( top.x + back.width() - 36, top.y + 315,
                                     isEvilInterface ? ICN::BUTTON_HSCORES_VERTICAL_EXIT_EVIL : ICN::BUTTON_HSCORES_VERTICAL_EXIT_GOOD, 0, 1 );

        if ( !Game::isSuccessionWarsCampaignPresent() ) {
            // Disable the game mode switch button if The Succession Wars campaign files are not present.
            buttonOtherHighScore.disable();
        }

        buttonOtherHighScore.draw();
        buttonExit.draw();

        // Fade-in High Scores screen.
        if ( isAfterGameCompletion ) {
            fheroes2::fadeInDisplay();
        }
        else {
            if ( !isDefaultScreenSize ) {
                // We need to expand the ROI for the next render to properly render window borders and shadow.
                display.updateNextRenderRoi( window.totalArea() );
            }

            if ( !isInternalUpdate ) {
                fheroes2::fadeInDisplay( window.activeArea(), !isDefaultScreenSize );
            }
        }

        LocalEvent & le = LocalEvent::Get();
        while ( le.HandleEvents() ) {
            if ( le.MouseClickLeft( buttonExit.area() ) || Game::HotKeyCloseWindow() ) {
                if ( isAfterGameCompletion || isDefaultScreenSize ) {
                    fheroes2::fadeOutDisplay();
                    Game::setDisplayFadeIn();
                }
                else {
                    fheroes2::fadeOutDisplay( window.activeArea(), true );
                }

                return fheroes2::GameMode::MAIN_MENU;
            }

            if ( buttonOtherHighScore.isEnabled() && le.MouseClickLeft( buttonOtherHighScore.area() ) ) {
                return isCampaign ? fheroes2::GameMode::HIGHSCORES_STANDARD : fheroes2::GameMode::HIGHSCORES_CAMPAIGN;
            }

            if ( buttonOtherHighScore.isEnabled() ) {
                buttonOtherHighScore.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonOtherHighScore.area() ) );
            }

            buttonExit.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonExit.area() ) );

            if ( le.isMouseRightButtonPressedInArea( buttonExit.area() ) ) {
                fheroes2::showStandardTextMessage( _( "Exit" ), _( "Exit this menu." ), Dialog::ZERO );
            }
            else if ( le.isMouseRightButtonPressedInArea( buttonOtherHighScore.area() ) ) {
                if ( isCampaign ) {
                    fheroes2::showStandardTextMessage( _( "Standard" ), _( "View High Scores for Standard Maps." ), Dialog::ZERO );
                }
                else {
                    fheroes2::showStandardTextMessage( _( "Campaign" ), _( "View High Scores for Campaigns." ), Dialog::ZERO );
                }
            }

            if ( Game::validateAnimationDelay( Game::DelayType::MAPS_DELAY ) ) {
                // Restore background with static monster animation part.
                backgroundCopy.restore();

                redrawHighScoreAnimation( top, monsterAnimationFrameId, isCampaign );

                buttonOtherHighScore.draw();
                buttonExit.draw();
                display.render( animationRoi );
            }
        }

        return fheroes2::GameMode::QUIT_GAME;
#endif
    }
}

fheroes2::GameMode Game::DisplayHighScores( bool isCampaign )
{
    fheroes2::GameMode returnValue{ fheroes2::GameMode::HIGHSCORES_STANDARD };
    bool isInternalUpdate{ false };

#if !defined( TARGET_NINTENDO_3DS )
    const fheroes2::StandardWindow window( fheroes2::Display::DEFAULT_WIDTH, fheroes2::Display::DEFAULT_HEIGHT, false );
#endif

    while ( returnValue == fheroes2::GameMode::HIGHSCORES_STANDARD || returnValue == fheroes2::GameMode::HIGHSCORES_CAMPAIGN ) {
#if defined( TARGET_NINTENDO_3DS )
        returnValue = openHighScores( isCampaign, isInternalUpdate );
#else
        returnValue = openHighScores( isCampaign, isInternalUpdate, window );
#endif
        isInternalUpdate = true;
        isCampaign = ( returnValue == fheroes2::GameMode::HIGHSCORES_CAMPAIGN );
    }

    return returnValue;
}
