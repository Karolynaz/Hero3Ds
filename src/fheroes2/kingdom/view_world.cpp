/***************************************************************************
 *   fheroes2: https://github.com/ihhub/fheroes2                           *
 *   Copyright (C) 2021 - 2026                                             *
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

#include "view_world.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <utility>

#include "castle.h"
#include "color.h"
#include "cursor.h"
#include "dialog.h"
#include "game_assets.h"
#include "game_hotkeys.h"
#include "heroes.h"
#include "icn.h"
#include "image.h"
#include "interface_base.h"
#include "interface_border.h"
#include "interface_gamearea.h"
#include "interface_radar.h"
#include "localevent.h"
#include "maps_tiles.h"
#include "maps_tiles_helper.h"
#include "mp2.h"
#include "render_processor.h"
#include "resource.h"
#include "screen.h"
#include "settings.h"
#include "translations.h"
#include "ui_button.h"
#include "ui_constants.h"
#include "ui_dialog.h"
#include "ui_tool.h"
#include "world.h"
#if defined( TARGET_NINTENDO_3DS )
#define MapEvent CtrSvcMapEvent
#include <3ds.h>
#undef MapEvent
#include <cmath>
#include <cstdlib>
#include <string>

#include "timing.h"
#include "ui_3ds.h"
#include "ui_text.h"
#endif

// #define VIEWWORLD_DEBUG_ZOOM_LEVEL // Activate this when you want to debug this window. It will provide an extra zoom level at 1:1 scale

#if defined( VIEWWORLD_DEBUG_ZOOM_LEVEL )
#define SAVE_WORLD_MAP
#include "image_tool.h"

namespace
{
    const std::string saveFilePrefix = "_old";
}

#endif

namespace
{
    // This constant is used to mark the unknown color or resource index.
    const uint32_t unknownIndex = UINT32_MAX;

    constexpr size_t totalZoomLevels{ 4 };

    const std::array<int32_t, totalZoomLevels> tileSizePerZoomLevel{ 4, 6, 12, 32 };
    const std::array<int32_t, totalZoomLevels> icnPerZoomLevel{ ICN::MISC4, ICN::MISC6, ICN::MISC12, ICN::MISC12 };
    const std::array<int32_t, totalZoomLevels> icnLetterPerZoomLevel{ ICN::LETTER4, ICN::LETTER6, ICN::LETTER12, ICN::LETTER12 };
    const std::array<int32_t, totalZoomLevels> icnPerZoomLevelFlags{ ICN::VWFLAG4, ICN::VWFLAG6, ICN::VWFLAG12, ICN::VWFLAG12 };

    // Compute a rectangle that defines which world pixels we can see in the "view world" window,
    // based on given zoom level and initial center
    fheroes2::Rect computeROI( const fheroes2::Point & centerInPixel, const ZoomLevel zoomLevel, const fheroes2::Rect & visibleROI )
    {
        // how many pixels from "world map" we can see in "view world" window, given current zoom
        const int32_t pixelsW = visibleROI.width * fheroes2::tileWidthPx / tileSizePerZoomLevel[static_cast<uint8_t>( zoomLevel )];
        const int32_t pixelsH = visibleROI.height * fheroes2::tileWidthPx / tileSizePerZoomLevel[static_cast<uint8_t>( zoomLevel )];

        const int32_t x = centerInPixel.x - pixelsW / 2;
        const int32_t y = centerInPixel.y - pixelsH / 2;

        return { x, y, pixelsW, pixelsH };
    }

    ZoomLevel GetNextZoomLevel( const ZoomLevel level, const bool cycle, const size_t zoomLevels )
    {
        assert( zoomLevels == 3 || zoomLevels == 4 );

        if ( level == ZoomLevel::ZoomLevel0 ) {
            return ZoomLevel::ZoomLevel1;
        }

        if ( level == ZoomLevel::ZoomLevel1 ) {
            return ZoomLevel::ZoomLevel2;
        }

        if ( zoomLevels == 3 ) {
            return cycle ? ZoomLevel::ZoomLevel0 : ZoomLevel::ZoomLevel2;
        }

        if ( level == ZoomLevel::ZoomLevel2 ) {
            return ZoomLevel::ZoomLevel3;
        }

        return cycle ? ZoomLevel::ZoomLevel0 : ZoomLevel::ZoomLevel3;
    }

    ZoomLevel GetPreviousZoomLevel( const ZoomLevel level, const bool cycle, const size_t zoomLevels )
    {
        if ( level == ZoomLevel::ZoomLevel1 ) {
            return ZoomLevel::ZoomLevel0;
        }

        if ( level == ZoomLevel::ZoomLevel2 ) {
            return ZoomLevel::ZoomLevel1;
        }

        if ( level == ZoomLevel::ZoomLevel0 ) {
            if ( zoomLevels == 3 ) {
                return cycle ? ZoomLevel::ZoomLevel2 : ZoomLevel::ZoomLevel0;
            }

            return cycle ? ZoomLevel::ZoomLevel3 : ZoomLevel::ZoomLevel0;
        }

        return ZoomLevel::ZoomLevel2;
    }

    // Convert the color to 'ICN::VWFLAG*' or 'ICN::MISC*' index, returns 'unknownIndex' for unknown color.
    uint32_t colorToOffsetICN( const PlayerColor color )
    {
        switch ( color ) {
        case PlayerColor::BLUE:
            return 0;
        case PlayerColor::GREEN:
            return 1;
        case PlayerColor::RED:
            return 2;
        case PlayerColor::YELLOW:
            return 3;
        case PlayerColor::ORANGE:
            return 4;
        case PlayerColor::PURPLE:
            return 5;
        case PlayerColor::NONE:
        case PlayerColor::UNUSED:
            return 6;
        default:
            return unknownIndex;
        }
    }

    // Convert the resource type to 'ICN::LETTER*' index, returns 'unknownIndex' for unknown resource.
    uint32_t resourceToOffsetICN( const uint32_t resource )
    {
        switch ( resource ) {
        case Resource::WOOD:
            return 0;
        case Resource::MERCURY:
            return 1;
        case Resource::ORE:
            return 2;
        case Resource::SULFUR:
            return 3;
        case Resource::CRYSTAL:
            return 4;
        case Resource::GEMS:
            return 5;
        case Resource::GOLD:
            return 6;
        default:
            return unknownIndex;
        }
    }

    struct CacheForMapWithResources
    {
        std::vector<fheroes2::Image> cachedImages; // One image per zoom Level

        CacheForMapWithResources() = delete;

        // Compute complete world map, and save it for all zoom levels
        explicit CacheForMapWithResources( const ViewWorldMode viewMode, Interface::GameArea & gameArea, const size_t zoomLevels )
        {
            cachedImages.resize( zoomLevels );

            for ( size_t i = 0; i < zoomLevels; ++i ) {
                cachedImages[i]._disableTransformLayer();
                cachedImages[i].resize( world.w() * tileSizePerZoomLevel[i], world.h() * tileSizePerZoomLevel[i] );
            }

            const int32_t blockSizeX = 18;
            const int32_t blockSizeY = 18;

            const int32_t worldWidth = world.w();
            const int32_t worldHeight = world.h();

            // Assert will fail in case we add non-standard map sizes, otherwise standard map sizes are multiples of 18 tiles
            assert( worldWidth % blockSizeX == 0 );
            assert( worldHeight % blockSizeY == 0 );

            const int32_t redrawAreaWidth = blockSizeX * fheroes2::tileWidthPx;
            const int32_t redrawAreaHeight = blockSizeY * fheroes2::tileWidthPx;
            const int32_t redrawAreaCenterX = blockSizeX * fheroes2::tileWidthPx / 2;
            const int32_t redrawAreaCenterY = blockSizeY * fheroes2::tileWidthPx / 2;

            // Create temporary image where we will draw blocks of the main map on
            fheroes2::Image temporaryImg;
            temporaryImg._disableTransformLayer();
            temporaryImg.resize( redrawAreaWidth, redrawAreaHeight );

            // Remember the original game area ROI and center of the view.
            const fheroes2::Rect gameAreaRoi( gameArea.GetROI() );
            const fheroes2::Point gameAreaCenter( gameArea.getCurrentCenterInPixels() );

            gameArea.SetAreaPosition( 0, 0, redrawAreaWidth, redrawAreaHeight );
            int32_t drawingFlags = Interface::RedrawLevelType::LEVEL_ALL & ~Interface::RedrawLevelType::LEVEL_ROUTES;
            if ( viewMode == ViewWorldMode::ViewAll ) {
                drawingFlags &= ~Interface::RedrawLevelType::LEVEL_FOG;
            }
            else if ( viewMode == ViewWorldMode::ViewTowns ) {
                drawingFlags |= Interface::RedrawLevelType::LEVEL_TOWNS;
            }

#if !defined( SAVE_WORLD_MAP )
            drawingFlags ^= Interface::RedrawLevelType::LEVEL_HEROES;
#endif

            // Draw sub-blocks of the main map, and resize them to draw them on lower-res cached versions:
            for ( int32_t x = 0; x < worldWidth; x += blockSizeX ) {
                for ( int32_t y = 0; y < worldHeight; y += blockSizeY ) {
                    gameArea.SetCenterInPixels( { x * fheroes2::tileWidthPx + redrawAreaCenterX, y * fheroes2::tileWidthPx + redrawAreaCenterY } );
                    gameArea.Redraw( temporaryImg, drawingFlags );

                    for ( size_t i = 0; i < zoomLevels; ++i ) {
                        fheroes2::Resize( temporaryImg, 0, 0, temporaryImg.width(), temporaryImg.height(), cachedImages[i], x * tileSizePerZoomLevel[i],
                                          y * tileSizePerZoomLevel[i], blockSizeX * tileSizePerZoomLevel[i], blockSizeY * tileSizePerZoomLevel[i] );
                    }
                }
            }

            // Restore the original game area ROI and center of the view.
            gameArea.SetAreaPosition( gameAreaRoi.x, gameAreaRoi.y, gameAreaRoi.width, gameAreaRoi.height );
            gameArea.SetCenterInPixels( gameAreaCenter );

#if defined( SAVE_WORLD_MAP )
            fheroes2::Save( cachedImages[3], Settings::Get().getCurrentMapInfo().name + saveFilePrefix + ".bmp" );
#endif
        }

        size_t getZoomLevels() const
        {
            return cachedImages.size();
        }
    };

    void DrawWorld( const ViewWorld::ZoomROIs & ROI, CacheForMapWithResources & cache, const fheroes2::Rect & roiScreen )
    {
        fheroes2::Display & display = fheroes2::Display::instance();
        const uint8_t zoomLevelId = static_cast<uint8_t>( ROI.getZoomLevel() );
        const fheroes2::Image & image = cache.cachedImages[zoomLevelId];

        const int32_t offsetPixelsX = tileSizePerZoomLevel[zoomLevelId] * ROI.GetROIinPixels().x / fheroes2::tileWidthPx;
        const int32_t offsetPixelsY = tileSizePerZoomLevel[zoomLevelId] * ROI.GetROIinPixels().y / fheroes2::tileWidthPx;

        const fheroes2::Point inPos( offsetPixelsX < 0 ? 0 : offsetPixelsX, offsetPixelsY < 0 ? 0 : offsetPixelsY );
        const fheroes2::Point outPos( fheroes2::borderWidthPx + ( offsetPixelsX < 0 ? -offsetPixelsX : 0 ),
                                      fheroes2::borderWidthPx + ( offsetPixelsY < 0 ? -offsetPixelsY : 0 ) );

        fheroes2::Copy( image, inPos.x, inPos.y, display, outPos.x, outPos.y, roiScreen.width, roiScreen.height );

        // Fill black pixels outside of the main view.
        const auto fillBlack = [&display]( const int32_t x, const int32_t y, const int32_t width, const int32_t height ) {
            const int32_t displayWidth = display.width();

            assert( ( width > 0 ) && ( height > 0 ) && ( x >= 0 ) && ( y >= 0 ) && ( ( x + width ) < displayWidth ) && ( ( y + height ) < display.height() ) );

            uint8_t * imageY = display.image() + static_cast<ptrdiff_t>( y ) * displayWidth + x;
            const uint8_t * imageYEnd = imageY + static_cast<ptrdiff_t>( height ) * displayWidth;

            for ( ; imageY != imageYEnd; imageY += displayWidth ) {
                memset( imageY, static_cast<uint8_t>( 0 ), width );
            }
        };

        if ( image.width() < roiScreen.width ) {
            // Left black bar.
            fillBlack( fheroes2::borderWidthPx, fheroes2::borderWidthPx, outPos.x - fheroes2::borderWidthPx, roiScreen.height );
            // Right black bar.
            fillBlack( fheroes2::borderWidthPx - offsetPixelsX + image.width(), fheroes2::borderWidthPx,
                       display.width() - 3 * fheroes2::borderWidthPx - fheroes2::radarWidthPx + offsetPixelsX - image.width(), roiScreen.height );
        }

        if ( image.height() < roiScreen.height ) {
            // Top black bar.
            fillBlack( fheroes2::borderWidthPx, fheroes2::borderWidthPx, display.width() - 3 * fheroes2::borderWidthPx - fheroes2::radarWidthPx,
                       outPos.y - fheroes2::borderWidthPx );
            // Bottom black bar.
            fillBlack( fheroes2::borderWidthPx, fheroes2::borderWidthPx - offsetPixelsY + image.height(), roiScreen.width,
                       display.height() - 2 * fheroes2::borderWidthPx + offsetPixelsY - image.height() );
        }
    }

    void DrawObjectsIcons( const PlayerColor color, const ViewWorldMode mode, CacheForMapWithResources & cache )
    {
        const bool revealAll = mode == ViewWorldMode::ViewAll;
        const bool revealMines = revealAll || ( mode == ViewWorldMode::ViewMines );
        const bool revealHeroes = revealAll || ( mode == ViewWorldMode::ViewHeroes );
        const bool revealTowns = revealAll || ( mode == ViewWorldMode::ViewTowns );
        const bool revealArtifacts = revealAll || ( mode == ViewWorldMode::ViewArtifacts );
        const bool revealResources = revealAll || ( mode == ViewWorldMode::ViewResources );

        const int32_t worldWidth = world.w();
        const int32_t worldHeight = world.h();
        assert( worldWidth >= 0 && worldHeight >= 0 );

        // Render two flags to the left and to the right of Castle/Town entrance.
        const auto renderCastleFlags = [&cache]( const uint32_t icnIndex, const int32_t posX, const int32_t posY ) {
            for ( size_t zoomLevelId = 0; zoomLevelId < cache.getZoomLevels(); ++zoomLevelId ) {
                const int32_t tileSize = tileSizePerZoomLevel[zoomLevelId];

                const int32_t icnFlagsBase = icnPerZoomLevelFlags[zoomLevelId];
                const uint32_t flagIndex = ( icnFlagsBase == ICN::FLAG32 ) ? ( 2 * icnIndex + 1 ) : icnIndex;
                const fheroes2::Sprite & sprite = Assets::getImage( icnFlagsBase, flagIndex );

                const int32_t dstx = posX * tileSize + ( tileSize - sprite.width() ) / 2;
                const int32_t dsty = posY * tileSize + ( tileSize - sprite.height() ) / 2 + 1;

                fheroes2::Blit( sprite, cache.cachedImages[zoomLevelId], dstx + tileSize, dsty, false );
                // We place a second flag, flipped horizontally.
                fheroes2::Blit( sprite, cache.cachedImages[zoomLevelId], dstx - tileSize, dsty, true );
            }
        };

        // Render hero/artifact icon.
        const auto renderIcon = [&cache]( const uint32_t icnIndex, const int32_t posX, const int32_t posY ) {
            for ( size_t zoomLevelId = 0; zoomLevelId < cache.getZoomLevels(); ++zoomLevelId ) {
                const int32_t tileSize = tileSizePerZoomLevel[zoomLevelId];
                const int32_t dstx = posX * tileSize + tileSize / 2;
                const int32_t dsty = posY * tileSize + tileSize / 2;

                const fheroes2::Sprite & sprite = Assets::getImage( icnPerZoomLevel[zoomLevelId], icnIndex );
                fheroes2::Blit( sprite, cache.cachedImages[zoomLevelId], dstx - sprite.width() / 2, dsty - sprite.height() / 2 );
            }
        };

        // Render resource/mine icon with letter inside.
        const auto renderResourceIcon = [&cache]( const uint32_t icnIndex, const uint32_t resource, const int32_t posX, const int32_t posY ) {
            const uint32_t letterIndex = resourceToOffsetICN( resource );

            if ( letterIndex == unknownIndex ) {
                // This is an unknown resource.
                return;
            }

            for ( size_t zoomLevelId = 0; zoomLevelId < cache.getZoomLevels(); ++zoomLevelId ) {
                const int32_t tileSize = tileSizePerZoomLevel[zoomLevelId];
                const int32_t dstx = posX * tileSize + tileSize / 2;
                const int32_t dsty = posY * tileSize + tileSize / 2;

                const fheroes2::Sprite & sprite = Assets::getImage( icnPerZoomLevel[zoomLevelId], icnIndex );
                fheroes2::Blit( sprite, cache.cachedImages[zoomLevelId], dstx - sprite.width() / 2, dsty - sprite.height() / 2 );
                const fheroes2::Sprite & letter = Assets::getImage( icnLetterPerZoomLevel[zoomLevelId], letterIndex );
                fheroes2::Blit( letter, cache.cachedImages[zoomLevelId], dstx - letter.width() / 2, dsty - letter.height() / 2 );
            }
        };

        // There could be maximum 2 objects on the tile to analyze (in example: a Hero and a Castle).
        std::array<MP2::MapObjectType, 2> objectTypes{};
        uint32_t objectCount{ 0 };

        for ( int32_t posY = 0; posY < worldWidth; ++posY ) {
            for ( int32_t posX = 0; posX < worldHeight; ++posX ) {
                const Maps::Tile & tile = world.getTile( posX, posY );

                objectTypes[0] = tile.getMainObjectType( false );
                objectTypes[1] = tile.getMainObjectType( true );
                objectCount = ( objectTypes[0] == objectTypes[1] ) ? 1 : 2;

                for ( uint32_t i = 0; i < objectCount; ++i ) {
                    switch ( objectTypes[i] ) {
                    case MP2::OBJ_HERO: {
                        if ( revealHeroes || !tile.isFog( color ) ) {
                            const Heroes * hero = world.GetHeroes( tile.GetCenter() );
                            if ( hero ) {
                                const uint32_t colorOffset = colorToOffsetICN( hero->GetColor() );
                                // Do not render an unknown color.
                                if ( colorOffset != unknownIndex ) {
                                    renderIcon( 7 + colorOffset, posX, posY );
                                }
                            }
                        }
                        break;
                    }

                    case MP2::OBJ_CASTLE: {
                        const bool isFog = tile.isFog( color );
                        if ( revealTowns || !isFog ) {
                            const Castle * castle = world.getCastleEntrance( tile.GetCenter() );
                            if ( castle ) {
                                const uint32_t colorOffset = colorToOffsetICN( castle->GetColor() );
                                // Do not render an unknown color.
                                if ( colorOffset != unknownIndex ) {
                                    renderCastleFlags( colorOffset, posX, posY );
                                }
                            }
                        }
                        break;
                    }

                    case MP2::OBJ_ALCHEMIST_LAB:
                    case MP2::OBJ_MINE:
                    case MP2::OBJ_SAWMILL:
                        if ( revealMines || !tile.isFog( color ) ) {
                            const uint32_t colorOffset = colorToOffsetICN( getColorFromTile( tile ) );
                            // Do not render an unknown color.
                            if ( colorOffset != unknownIndex ) {
                                const Funds funds = getDailyIncomeObjectResources( tile );
                                assert( funds.GetValidItemsCount() == 1 );

                                renderResourceIcon( colorOffset, funds.getFirstValidResource().first, posX, posY );
                            }
                        }
                        break;

                    case MP2::OBJ_ARTIFACT:
                        if ( revealArtifacts || !tile.isFog( color ) ) {
                            renderIcon( 14, posX, posY );
                        }
                        break;

                    case MP2::OBJ_RESOURCE:
                        if ( revealResources || !tile.isFog( color ) ) {
                            const Funds funds = getFundsFromTile( tile );
                            assert( funds.GetValidItemsCount() == 1 );

                            renderResourceIcon( 13, funds.getFirstValidResource().first, posX, posY );
                        }
                        break;

                    default:
                        break;
                    }
                }
            }
        }
    }

    int32_t GetSpriteResource( const ViewWorldMode mode, const bool evil )
    {
        switch ( mode ) {
        case ViewWorldMode::ViewAll:
            return evil ? ICN::EVIW_ALL : ICN::VIEW_ALL;
        case ViewWorldMode::ViewArtifacts:
            return evil ? ICN::EVIWRTFX : ICN::VIEWRTFX;
        case ViewWorldMode::ViewMines:
            return evil ? ICN::EVIWMINE : ICN::VIEWMINE;
        case ViewWorldMode::ViewResources:
            return evil ? ICN::EVIWRSRC : ICN::VIEWRSRC;
        case ViewWorldMode::ViewHeroes:
            return evil ? ICN::EVIWHROS : ICN::VIEWHROS;
        case ViewWorldMode::ViewTowns:
            return evil ? ICN::EVIWTWNS : ICN::VIEWTWNS;
        default: // "View World"
            return evil ? ICN::EVIWWRLD : ICN::VIEWWRLD;
        }
    }

    void drawViewWorldSprite( const fheroes2::Sprite & viewWorldSprite, fheroes2::Display & display, const bool isEvilInterface )
    {
        const int32_t dstX = display.width() - viewWorldSprite.width() - fheroes2::borderWidthPx;
        int32_t dstY = 2 * fheroes2::borderWidthPx + fheroes2::radarWidthPx;
        const int32_t cutHeight = 275;
        fheroes2::Copy( viewWorldSprite, 0, 0, display, dstX, dstY, viewWorldSprite.width(), cutHeight );
        dstY += cutHeight;

        if ( display.height() > fheroes2::Display::DEFAULT_HEIGHT ) {
            const fheroes2::Sprite & icnston = Assets::getImage( isEvilInterface ? ICN::STONBAKE : ICN::STONBACK, 0 );
            const int32_t startY = 11;
            const int32_t copyHeight = 46;
            const int32_t repeatHeight = display.height() - fheroes2::borderWidthPx - dstY - ( viewWorldSprite.height() - cutHeight );
            const int32_t repeatCount = repeatHeight / copyHeight;
            for ( int32_t i = 0; i < repeatCount; ++i ) {
                fheroes2::Copy( icnston, 0, startY, display, dstX, dstY, icnston.width(), copyHeight );
                dstY += copyHeight;
            }
            fheroes2::Copy( icnston, 0, startY, display, dstX, dstY, icnston.width(), repeatHeight % copyHeight );
            dstY += repeatHeight % copyHeight;
        }

        fheroes2::Copy( viewWorldSprite, 0, cutHeight, display, dstX, dstY, viewWorldSprite.width(), viewWorldSprite.height() - cutHeight );
    }
}

ViewWorld::ZoomROIs::ZoomROIs( const ZoomLevel zoomLevel, const fheroes2::Point & centerInPixels, const fheroes2::Rect & visibleScreenInPixels, const size_t zoomLevels )
    : _zoomLevel( zoomLevel )
    , _center( centerInPixels )
    , _visibleROI( visibleScreenInPixels )
{
    _roiForZoomLevels.resize( zoomLevels );

    _updateZoomLevels();
    _updateCenter();
}

void ViewWorld::ZoomROIs::_updateZoomLevels()
{
    for ( size_t i = 0; i < _roiForZoomLevels.size(); ++i ) {
        _roiForZoomLevels[i] = computeROI( _center, static_cast<ZoomLevel>( i ), _visibleROI );
    }
}

bool ViewWorld::ZoomROIs::_updateCenter()
{
    return ChangeCenter( _center );
}

bool ViewWorld::ZoomROIs::ChangeCenter( const fheroes2::Point & centerInPixels )
{
    const fheroes2::Rect & currentRect = GetROIinPixels();
    const fheroes2::Size worldSize( world.w() * fheroes2::tileWidthPx, world.h() * fheroes2::tileWidthPx );
    fheroes2::Point newCenter;

    if ( worldSize.width <= currentRect.width ) {
        newCenter.x = ( worldSize.width - 1 ) / 2;
    }
    else {
        newCenter.x = std::clamp( centerInPixels.x, currentRect.width / 2, worldSize.width - currentRect.width / 2 );
    }

    if ( worldSize.height <= currentRect.height ) {
        newCenter.y = ( worldSize.height - 1 ) / 2;
    }
    else {
        newCenter.y = std::clamp( centerInPixels.y, currentRect.height / 2, worldSize.height - currentRect.height / 2 );
    }

    if ( newCenter == _center ) {
        return false;
    }
    _center = newCenter;
    _updateZoomLevels();
    return true;
}

bool ViewWorld::ZoomROIs::_changeZoom( const ZoomLevel newLevel )
{
    const bool changed = ( newLevel != _zoomLevel );
    _zoomLevel = newLevel;
    _updateCenter();
    return changed;
}

bool ViewWorld::ZoomROIs::zoomIn( const bool cycle )
{
    const ZoomLevel newLevel = GetNextZoomLevel( _zoomLevel, cycle, _roiForZoomLevels.size() );
    return _changeZoom( newLevel );
}

bool ViewWorld::ZoomROIs::zoomOut( const bool cycle )
{
    const ZoomLevel newLevel = GetPreviousZoomLevel( _zoomLevel, cycle, _roiForZoomLevels.size() );
    return _changeZoom( newLevel );
}

fheroes2::Rect ViewWorld::ZoomROIs::GetROIinTiles() const
{
    fheroes2::Rect result = GetROIinPixels();
    result.x = ( result.x + fheroes2::tileWidthPx / 2 ) / fheroes2::tileWidthPx;
    result.y = ( result.y + fheroes2::tileWidthPx / 2 ) / fheroes2::tileWidthPx;
    result.width = ( result.width + fheroes2::tileWidthPx / 2 ) / fheroes2::tileWidthPx;
    result.height = ( result.height + fheroes2::tileWidthPx / 2 ) / fheroes2::tileWidthPx;
    return result;
}

void ViewWorld::ViewWorldWindow( const PlayerColor color, const ViewWorldMode mode, Interface::BaseInterface & interface )
{
    fheroes2::Display & display = fheroes2::Display::instance();
#if defined( TARGET_NINTENDO_3DS )
    {
        fheroes2::ImageRestorer restorer( display, 0, 0, display.width(), display.height() );
        const fheroes2::Scope3DSNativeDialog nativeScope( true );
        fheroes2::set3DSDialogDimBackground( false );
        fheroes2::set3DSDialogCancelable( true );
        fheroes2::set3DSDialogCustomNav( true );

        Settings & conf = Settings::Get();
        const bool isHideInterface = conf.isHideInterfaceEnabled();
        const ZoomLevel zoomLevel = conf.ViewWorldZoomLevel();

        if ( isHideInterface ) {
            conf.setHideInterface( false );
            interface.reset();
        }

        const CursorRestorer cursorRestorer( true, Cursor::POINTER );
        fheroes2::RenderProcessor & renderProcessor = fheroes2::RenderProcessor::instance();
        renderProcessor.stopColorCycling();

        Interface::GameArea & gameArea = interface.getGameArea();
        const fheroes2::Rect & worldMapROI = gameArea.GetVisibleTileROI();
        const fheroes2::Rect & gameAreaROI = gameArea.GetROI();

        fheroes2::Point viewCenterInPixels( worldMapROI.x * fheroes2::tileWidthPx + ( gameAreaROI.width + fheroes2::tileWidthPx ) / 2,
                                            worldMapROI.y * fheroes2::tileWidthPx + ( gameAreaROI.height + fheroes2::tileWidthPx ) / 2 );

        const fheroes2::Rect topViewport( 0, 0, 400, 240 );
        if ( world.w() * tileSizePerZoomLevel[static_cast<uint8_t>( zoomLevel )] <= topViewport.width
             && world.h() * tileSizePerZoomLevel[static_cast<uint8_t>( zoomLevel )] <= topViewport.height ) {
            viewCenterInPixels.x = world.w() * fheroes2::tileWidthPx / 2;
            viewCenterInPixels.y = world.h() * fheroes2::tileWidthPx / 2;
        }

#if defined( VIEWWORLD_DEBUG_ZOOM_LEVEL )
        const size_t zoomLevels = 4;
#else
        const size_t zoomLevels = interface.isEditor() ? 4 : 3;
#endif

        ZoomROIs currentROI( zoomLevel, viewCenterInPixels, topViewport, zoomLevels );
        const fheroes2::Point initialCenter = currentROI.getCenter();

        CacheForMapWithResources cache( mode, gameArea, zoomLevels );
        if ( !interface.isEditor() ) {
            DrawObjectsIcons( color, mode, cache );
        }

        const auto modeTitle = []( const ViewWorldMode m ) -> std::string {
            switch ( m ) {
            case ViewWorldMode::ViewMines:
                return _( "View Mines" );
            case ViewWorldMode::ViewResources:
                return _( "View Resources" );
            case ViewWorldMode::ViewArtifacts:
                return _( "View Artifacts" );
            case ViewWorldMode::ViewTowns:
                return _( "View Towns" );
            case ViewWorldMode::ViewHeroes:
                return _( "View Heroes" );
            case ViewWorldMode::ViewAll:
                return _( "View All" );
            default:
                return _( "View World" );
            }
        };

        const auto zoomLabelText = []( const ZoomLevel z ) -> std::string {
            switch ( z ) {
            case ZoomLevel::ZoomLevel0:
                return _( "Zoom: Far" );
            case ZoomLevel::ZoomLevel1:
                return _( "Zoom: Medium" );
            case ZoomLevel::ZoomLevel2:
                return _( "Zoom: Close" );
            case ZoomLevel::ZoomLevel3:
                return _( "Zoom: Detail" );
            default:
                return _( "Zoom: Far" );
            }
        };

        const auto drawWorldTop3DS = [&display, &currentROI, &cache]() {
            fheroes2::Fill( display, 0, 0, 400, 240, 0 );
            const uint8_t zoomLevelId = static_cast<uint8_t>( currentROI.getZoomLevel() );
            const fheroes2::Image & image = cache.cachedImages[zoomLevelId];
            const int32_t offsetPixelsX = tileSizePerZoomLevel[zoomLevelId] * currentROI.GetROIinPixels().x / fheroes2::tileWidthPx;
            const int32_t offsetPixelsY = tileSizePerZoomLevel[zoomLevelId] * currentROI.GetROIinPixels().y / fheroes2::tileWidthPx;
            const int32_t srcX = std::max<int32_t>( 0, offsetPixelsX );
            const int32_t srcY = std::max<int32_t>( 0, offsetPixelsY );
            const int32_t dstX = ( offsetPixelsX < 0 ) ? -offsetPixelsX : 0;
            const int32_t dstY = ( offsetPixelsY < 0 ) ? -offsetPixelsY : 0;
            const int32_t copyW = std::min<int32_t>( 400 - dstX, image.width() - srcX );
            const int32_t copyH = std::min<int32_t>( 240 - dstY, image.height() - srcY );
            if ( copyW > 0 && copyH > 0 ) {
                fheroes2::Copy( image, srcX, srcY, display, dstX, dstY, copyW, copyH );
            }
        };

        fheroes2::draw3DSPanel( { 0, 240, 320, 240 }, modeTitle( mode ) );

        Interface::Radar radar( interface.getRadar(), display );
        radar.SetPos( 14, 240 + 46 );
        const fheroes2::Rect & radarRect = radar.GetArea();
        fheroes2::DrawRect( display, { radarRect.x - 1, radarRect.y - 1, radarRect.width + 2, radarRect.height + 2 }, fheroes2::GetColorId( 0x8C, 0x62, 0x28 ) );
        radar.RedrawForViewWorld( currentROI, mode, true );

        fheroes2::ImageRestorer zoomTextBg( display, 168, 240 + 38, 140, 18 );
        fheroes2::ButtonSprite btnZoomIn = fheroes2::make3DSButton( _( "Zoom In" ), { 170, 240 + 58, 136, 28 } );
        fheroes2::ButtonSprite btnZoomOut = fheroes2::make3DSButton( _( "Zoom Out" ), { 170, 240 + 92, 136, 28 } );
        fheroes2::ButtonSprite btnCenter = fheroes2::make3DSButton( _( "Center" ), { 170, 240 + 126, 136, 28 } );
        fheroes2::ButtonSprite btnExit = fheroes2::make3DSButton( _( "Exit" ), { 170, 240 + 160, 136, 28 } );
        fheroes2::set3DSDialogFocus( nullptr );

        const auto drawZoomLabel = [&]() {
            zoomTextBg.restore();
            const fheroes2::Text zTxt( zoomLabelText( currentROI.getZoomLevel() ), fheroes2::FontType::smallYellow() );
            zTxt.draw( 170 + ( 136 - zTxt.width() ) / 2, 240 + 41, display );
        };

        const auto drawControls = [&]() {
            drawZoomLabel();
            btnZoomIn.draw();
            btnZoomOut.draw();
            btnCenter.draw();
            btnExit.draw();
        };

        drawWorldTop3DS();
        drawControls();
        const fheroes2::Text hint( _( "Pad: Pan  L/R: Zoom  B: Exit" ), fheroes2::FontType::smallWhite() );
        hint.draw( ( 320 - hint.width() ) / 2, 240 + 206, display );
        display.render();

        fheroes2::Time frameTimer;
        int pressedBtn = -1;
        bool draggingRadar = false;
        LocalEvent & le = LocalEvent::Get();
        le.reset();

        const auto setCenterFromTouch = [&]( const int32_t tx, const int32_t ty ) -> bool {
            const int32_t worldPxW = world.w() * fheroes2::tileWidthPx;
            const int32_t worldPxH = world.h() * fheroes2::tileWidthPx;
            const int32_t cx = std::clamp<int32_t>( tx - radarRect.x, 0, radarRect.width ) * worldPxW / radarRect.width;
            const int32_t cy = std::clamp<int32_t>( ty - radarRect.y, 0, radarRect.height ) * worldPxH / radarRect.height;
            return currentROI.ChangeCenter( { cx, cy } );
        };

        while ( le.HandleEvents() ) {
            const double dt = std::clamp( frameTimer.getS(), 0.001, 0.05 );
            frameTimer.reset();

            const uint32_t down = hidKeysDown();
            const uint32_t held = hidKeysHeld();
            circlePosition cpad{};
            hidCircleRead( &cpad );

            bool changed = false;
            bool exitNow = false;

            if ( down & ( KEY_B | KEY_SELECT ) ) {
                exitNow = true;
            }
            else if ( down & ( KEY_R | KEY_X ) ) {
                changed = currentROI.zoomIn( false );
            }
            else if ( down & ( KEY_L | KEY_Y ) ) {
                changed = currentROI.zoomOut( false );
            }

            if ( !exitNow ) {
                const int32_t tileSize = tileSizePerZoomLevel[static_cast<uint8_t>( currentROI.getZoomLevel() )];
                const double pxPerSec = 260.0 * static_cast<double>( fheroes2::tileWidthPx ) / std::max<int32_t>( 1, tileSize );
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
                    const int32_t moveX = static_cast<int32_t>( std::lround( dx * pxPerSec * dt ) );
                    const int32_t moveY = static_cast<int32_t>( std::lround( dy * pxPerSec * dt ) );
                    if ( moveX != 0 || moveY != 0 ) {
                        changed = currentROI.ChangeCenter( currentROI.getCenter() + fheroes2::Point( moveX, moveY ) ) || changed;
                    }
                }
            }

            if ( !exitNow ) {
                if ( down & KEY_TOUCH ) {
                    touchPosition tp{};
                    hidTouchRead( &tp );
                    const fheroes2::Point pt( tp.px, tp.py + 240 );
                    if ( radarRect & pt ) {
                        draggingRadar = true;
                        changed = setCenterFromTouch( pt.x, pt.y ) || changed;
                    }
                    else if ( btnZoomIn.area() & pt ) {
                        pressedBtn = 0;
                    }
                    else if ( btnZoomOut.area() & pt ) {
                        pressedBtn = 1;
                    }
                    else if ( btnCenter.area() & pt ) {
                        pressedBtn = 2;
                    }
                    else if ( btnExit.area() & pt ) {
                        pressedBtn = 3;
                    }
                }
                else if ( held & KEY_TOUCH ) {
                    if ( draggingRadar ) {
                        touchPosition tp{};
                        hidTouchRead( &tp );
                        changed = setCenterFromTouch( tp.px, tp.py + 240 ) || changed;
                    }
                }
                else {
                    draggingRadar = false;
                    if ( pressedBtn >= 0 ) {
                        const int action = pressedBtn;
                        pressedBtn = -1;
                        if ( action == 0 ) {
                            changed = currentROI.zoomIn( false ) || changed;
                        }
                        else if ( action == 1 ) {
                            changed = currentROI.zoomOut( false ) || changed;
                        }
                        else if ( action == 2 ) {
                            changed = currentROI.ChangeCenter( initialCenter ) || changed;
                        }
                        else if ( action == 3 ) {
                            exitNow = true;
                        }
                    }
                }

                btnZoomIn.drawOnState( pressedBtn == 0 );
                btnZoomOut.drawOnState( pressedBtn == 1 );
                btnCenter.drawOnState( pressedBtn == 2 );
                btnExit.drawOnState( pressedBtn == 3 );
            }

            if ( exitNow ) {
                break;
            }

            if ( changed ) {
                drawWorldTop3DS();
                drawZoomLabel();
                radar.RedrawForViewWorld( currentROI, mode, false );
                display.render();
            }
        }

        conf.SetViewWorldZoomLevel( currentROI.getZoomLevel() );
        renderProcessor.startColorCycling();
        restorer.restore();
        display.render();
        gameArea.SetUpdateCursor();

        if ( isHideInterface ) {
            conf.setHideInterface( true );
            interface.reset();
        }
        else {
            interface.getRadar().SetRedraw( Interface::REDRAW_RADAR_CURSOR );
        }
        return;
    }
#endif

    fheroes2::ImageRestorer restorer( display );

    Settings & conf = Settings::Get();
    const bool isEvilInterface = conf.isEvilInterfaceEnabled();
    const bool isHideInterface = conf.isHideInterfaceEnabled();
    const ZoomLevel zoomLevel = conf.ViewWorldZoomLevel();

    fheroes2::Rect fadeRoi( 0, 0, display.width(), display.height() );

    if ( !isHideInterface ) {
        // If interface is on there is no need to fade the whole screen, just only map area.
        fadeRoi.x += fheroes2::borderWidthPx;
        fadeRoi.y += fheroes2::borderWidthPx;
        fadeRoi.width -= 3 * fheroes2::borderWidthPx + fheroes2::radarWidthPx;
        fadeRoi.height -= 2 * fheroes2::borderWidthPx;
    }

    // Fade-out Adventure map screen.
    fheroes2::fadeOutDisplay( fadeRoi, false );

    // If the interface is currently hidden, we have to temporarily bring it back, because
    // the map generation in the World View mode heavily depends on the existing game area
    if ( isHideInterface ) {
        conf.setHideInterface( false );
        interface.reset();
    }

    // Set the cursor image. After this dialog the Game Area will be shown, so it does not require a cursor restorer.
    Cursor::Get().SetThemes( Cursor::POINTER );

    fheroes2::RenderProcessor & renderProcessor = fheroes2::RenderProcessor::instance();
    renderProcessor.stopColorCycling();

    // Creates fixed radar on top-right, suitable for the View World window
    Interface::Radar radar( interface.getRadar(), display );

    Interface::GameArea & gameArea = interface.getGameArea();
    const fheroes2::Rect & worldMapROI = gameArea.GetVisibleTileROI();
    const fheroes2::Rect & visibleScreenInPixels = gameArea.GetROI();

    // Initial view is centered on where the player is centered
    fheroes2::Point viewCenterInPixels( worldMapROI.x * fheroes2::tileWidthPx + ( visibleScreenInPixels.width + fheroes2::tileWidthPx ) / 2,
                                        worldMapROI.y * fheroes2::tileWidthPx + ( visibleScreenInPixels.height + fheroes2::tileWidthPx ) / 2 );

    // Special case: full map picture can be contained within the window -> center view on center of the map
    if ( world.w() * tileSizePerZoomLevel[static_cast<uint8_t>( zoomLevel )] <= visibleScreenInPixels.width
         && world.h() * tileSizePerZoomLevel[static_cast<uint8_t>( zoomLevel )] <= visibleScreenInPixels.height ) {
        viewCenterInPixels.x = world.w() * fheroes2::tileWidthPx / 2;
        viewCenterInPixels.y = world.h() * fheroes2::tileWidthPx / 2;
    }

#if defined( VIEWWORLD_DEBUG_ZOOM_LEVEL )
    const size_t zoomLevels = 4;
#else
    const size_t zoomLevels = interface.isEditor() ? 4 : 3;
#endif

    ZoomROIs currentROI( zoomLevel, viewCenterInPixels, visibleScreenInPixels, zoomLevels );

    CacheForMapWithResources cache( mode, gameArea, zoomLevels );

    if ( !interface.isEditor() ) {
        DrawObjectsIcons( color, mode, cache );
    }
    else if ( display.height() == fheroes2::Display::DEFAULT_HEIGHT ) {
        // Fix borders for Editor if screen height is 480 pixels.
        const fheroes2::Sprite & borderSprite = Assets::getImage( isEvilInterface ? ICN::ADVBORDE : ICN::ADVBORD, 0 );

        const int32_t offsetX = 480;
        const int32_t stepY = 304;
        fheroes2::Rect borderRoi( display.width() - borderSprite.width() + offsetX, 160, 144, 17 );

        fheroes2::Copy( borderSprite, offsetX, borderRoi.y, display, borderRoi );
        borderRoi.y += stepY;
        fheroes2::Copy( borderSprite, offsetX, borderRoi.y, display, borderRoi );

        borderRoi.y -= stepY;
        borderRoi.height += stepY;
        display.updateNextRenderRoi( borderRoi );
    }

    // We need to draw interface borders only if game interface is turned off on Adventure map.
    if ( isHideInterface ) {
        Interface::GameBorderRedraw( true );
    }

    // Draw radar
    radar.RedrawForViewWorld( currentROI, mode, true );

    // "View world" sprite
    const fheroes2::Sprite & viewWorldSprite = Assets::getImage( GetSpriteResource( mode, isEvilInterface ), 0 );
    drawViewWorldSprite( viewWorldSprite, display, isEvilInterface );

    // Zoom button
    const fheroes2::Point buttonZoomPosition( display.width() - fheroes2::radarWidthPx + 16, 2 * fheroes2::borderWidthPx + fheroes2::radarWidthPx + 128 );
    fheroes2::Button buttonZoom( buttonZoomPosition.x, buttonZoomPosition.y, ( isEvilInterface ? ICN::LGNDXTRE : ICN::LGNDXTRA ), 0, 1 );

    buttonZoom.draw();

    // Exit button
    const fheroes2::Point buttonExitPosition( display.width() - fheroes2::radarWidthPx + 16, 2 * fheroes2::borderWidthPx + fheroes2::radarWidthPx + 236 );
    fheroes2::Button buttonExit( buttonExitPosition.x, buttonExitPosition.y, ( isEvilInterface ? ICN::BUTTON_VIEWWORLD_EXIT_EVIL : ICN::BUTTON_VIEWWORLD_EXIT_GOOD ), 0,
                                 1 );

    buttonExit.draw();

    // Fade-in View World screen.
    if ( !isHideInterface ) {
        display.render( { display.width() - fheroes2::radarWidthPx + fheroes2::borderWidthPx, fheroes2::borderWidthPx, display.height() - 2 * fheroes2::borderWidthPx,
                          fheroes2::radarWidthPx } );
    }

    // Render the View World map image.
    DrawWorld( currentROI, cache, visibleScreenInPixels );

    fheroes2::fadeInDisplay( fadeRoi, false );

    // Use for dragging the map from main window
    bool isDrag = false;
    fheroes2::Point initMousePos;
    fheroes2::Point initRoiCenter;

    // message loop
    LocalEvent & le = LocalEvent::Get();
    while ( le.HandleEvents() ) {
        buttonExit.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonExit.area() ) );
        buttonZoom.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonZoom.area() ) );

        bool changed = false;

        if ( le.MouseClickLeft( buttonExit.area() ) || Game::HotKeyCloseWindow() ) {
            break;
        }

        if ( le.MouseClickLeft( buttonZoom.area() ) ) {
            changed = currentROI.zoomOut( true );
        }
#if defined( TARGET_NINTENDO_3DS )
        else if ( le.isKeyPressed( fheroes2::Key::KEY_E ) ) {
            changed = currentROI.zoomOut( true );
        }
        else if ( le.isKeyPressed( fheroes2::Key::KEY_LEFT ) || le.isKeyPressed( fheroes2::Key::KEY_RIGHT ) || le.isKeyPressed( fheroes2::Key::KEY_UP )
                  || le.isKeyPressed( fheroes2::Key::KEY_DOWN ) ) {
            const int32_t panStep = fheroes2::tileWidthPx / 2;
            fheroes2::Point panDelta;
            if ( le.isKeyPressed( fheroes2::Key::KEY_LEFT ) ) {
                panDelta.x -= panStep;
            }
            if ( le.isKeyPressed( fheroes2::Key::KEY_RIGHT ) ) {
                panDelta.x += panStep;
            }
            if ( le.isKeyPressed( fheroes2::Key::KEY_UP ) ) {
                panDelta.y -= panStep;
            }
            if ( le.isKeyPressed( fheroes2::Key::KEY_DOWN ) ) {
                panDelta.y += panStep;
            }
            changed = currentROI.ChangeCenter( currentROI.getCenter() + panDelta );
        }
#endif
        else if ( le.isMouseCursorPosInArea( radar.GetRect() ) ) {
            changed = radar.QueueEventProcessingForWorldView( currentROI );
        }
        else if ( le.isMouseLeftButtonPressedInArea( visibleScreenInPixels ) ) {
            if ( isDrag ) {
                const fheroes2::Point & newMousePos = le.getMouseCursorPos();
                const int32_t tileSize = tileSizePerZoomLevel[static_cast<uint8_t>( currentROI.getZoomLevel() )];
                const fheroes2::Point newRoiCenter( initRoiCenter.x - ( newMousePos.x - initMousePos.x ) * fheroes2::tileWidthPx / tileSize,
                                                    initRoiCenter.y - ( newMousePos.y - initMousePos.y ) * fheroes2::tileWidthPx / tileSize );
                changed = currentROI.ChangeCenter( newRoiCenter );
            }
            else {
                isDrag = true;
                initMousePos = le.getMouseCursorPos();
                initRoiCenter = currentROI.getCenter();
            }
        }
        else if ( le.isMouseWheelUp() ) {
            changed = currentROI.zoomIn( false );
        }
        else if ( le.isMouseWheelDown() ) {
            changed = currentROI.zoomOut( false );
        }
        else if ( le.isMouseRightButtonPressedInArea( buttonExit.area() ) ) {
            fheroes2::showStandardTextMessage( _( "Exit" ), _( "Exit this menu." ), Dialog::ZERO );
        }
        else if ( le.isMouseRightButtonPressedInArea( buttonZoom.area() ) ) {
            fheroes2::showStandardTextMessage( _( "Zoom" ), _( "Click this button to adjust the level of zoom." ), Dialog::ZERO );
        }

        if ( !le.isMouseLeftButtonPressedInArea( visibleScreenInPixels ) || !le.isMouseCursorPosInArea( visibleScreenInPixels ) ) {
            isDrag = false;
        }

        if ( changed ) {
            DrawWorld( currentROI, cache, visibleScreenInPixels );
            radar.RedrawForViewWorld( currentROI, mode, false );
            display.render();
        }
    }

    // Memorize the last zoom level value.
    conf.SetViewWorldZoomLevel( currentROI.getZoomLevel() );

    renderProcessor.startColorCycling();

    // Fade-out View World screen and fade-in the Adventure map screen.
    fheroes2::fadeOutDisplay( fadeRoi, false );

    restorer.restore();

    display.updateNextRenderRoi( restorer.rect() );

    fheroes2::fadeInDisplay( fadeRoi, false );

    gameArea.SetUpdateCursor();

    // Don't forget to reset the interface settings back if necessary
    if ( isHideInterface ) {
        conf.setHideInterface( true );
        interface.reset();
    }
    else {
        radar.SetRedraw( Interface::REDRAW_RADAR_CURSOR );
    }
}
