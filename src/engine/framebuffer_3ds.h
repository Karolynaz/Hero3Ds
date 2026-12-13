/***************************************************************************
 *   fheroes2: https://github.com/ihhub/fheroes2                           *
 *   Copyright (C) 2026                                                    *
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

// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace fheroes2::threeDS
{
    constexpr size_t topFramebufferBytes = 400 * 240 * 3;
    constexpr size_t bottomFramebufferBytes = 320 * 240 * 3;

    // Native 400x240 battle viewport, shared with frozen modal backgrounds.
    inline void copyBattleTopIndexed( const uint8_t * source, const int width, const int height, const int footerY, uint8_t * output, const int cameraX = 0,
                                      const int cameraY = 0 )
    {
        std::fill( output, output + 400 * 240, 0 );
        for ( int y = 0; y < 240; ++y )
            for ( int x = 0; x < 400; ++x ) {
                const int sx = cameraX + x, sy = cameraY + y;
                if ( sx >= 0 && sy >= 0 && sx < width && sy < height && sy < footerY )
                    output[y * 400 + x] = source[sy * width + sx];
            }
    }

    struct BattleFrame
    {
        bool nativeView{ false };
        int cameraX{ 0 };
        int cameraY{ 0 };
        int footerY{ 430 };
        int footerHeight{ 50 };
        const uint8_t * modalSnapshot{ nullptr };
        float zoom{ 0.0f };
        const uint8_t * bottomPanel{ nullptr };
    };

    inline void computeBattleViewport( const int cameraX, const int cameraY, const int footerY, const float zoom, int & outX, int & outY, int & outW, int & outH )
    {
        const int battleH = std::max( 240, std::min( footerY, 480 ) );
        const float t = std::clamp( zoom, 0.0f, 1.0f );
        outW = std::clamp( static_cast<int>( 400.0f + ( 640.0f - 400.0f ) * t + 0.5f ), 400, 640 );
        outH = std::clamp( static_cast<int>( 240.0f + ( static_cast<float>( battleH ) - 240.0f ) * t + 0.5f ), 240, battleH );
        const int cx = cameraX + 200;
        const int cy = cameraY + 120;
        outX = std::clamp( cx - outW / 2, 0, std::max( 0, 640 - outW ) );
        outY = std::clamp( cy - outH / 2, 0, std::max( 0, battleH - outH ) );
    }

    struct CastleFrame
    {
        bool mainView{ false };
        bool fullTop{ false };
        bool nativeDual{ false };
        const uint8_t * footer{ nullptr };
        int footerWidth{ 0 };
        int footerHeight{ 0 };
        const uint8_t * topBanner{ nullptr };
        int topBannerW{ 0 };
        int topBannerH{ 0 };
        int topBannerX{ 0 };
        int topBannerY{ 0 };
    };

    struct VideoFrame
    {
        bool active{ false };
        int srcX{ 0 };
        int srcY{ 0 };
        int srcW{ 0 };
        int srcH{ 0 };
        const uint8_t * subtitleMask{ nullptr }; // 320x240: 0=bg, 1=white, 2=dark outline, 3=gold
    };

    struct AdventureOverlay
    {
        const uint8_t * pixels{ nullptr };
        const uint8_t * transform{ nullptr };
        int width{ 0 };
        int height{ 0 };
    };

    struct NativeCursor
    {
        bool visible{ false };
        bool onBottom{ false };
        int x{ 0 };
        int y{ 0 };
        const uint8_t * spritePixels{ nullptr };
        const uint8_t * spriteTransform{ nullptr };
        int spriteW{ 0 };
        int spriteH{ 0 };
        int hotX{ 0 };
        int hotY{ 0 };
    };

    struct DialogFrame
    {
        const uint8_t * frozenTop{ nullptr }; // Packed 400x240 indexed pixels.
        bool topOverlay{ false };
        int cropX{ 0 }, cropY{ 240 };
        int focusX{ 0 }, focusY{ 0 }, focusWidth{ 0 }, focusHeight{ 0 };
        bool dimBackground{ true };
    };

    inline void copyScaledIndexed( const uint8_t * source, const int width, const int height, const int srcX, const int srcY, const int srcWidth,
                                   const int srcHeight, uint8_t * output )
    {
        if ( !source || !output || width <= 0 || height <= 0 || srcWidth <= 0 || srcHeight <= 0 ) {
            std::fill( output, output + 400 * 240, 0 );
            return;
        }
        for ( int y = 0; y < 240; ++y ) {
            const int sy = std::clamp( srcY + ( y * 2 + 1 ) * srcHeight / 480, 0, height - 1 );
            for ( int x = 0; x < 400; ++x ) {
                const int sx = std::clamp( srcX + ( x * 2 + 1 ) * srcWidth / 800, 0, width - 1 );
                output[y * 400 + x] = source[static_cast<size_t>( sy ) * width + sx];
            }
        }
    }

    // Prepare a coherent full-size modal background from the visible upper
    // adventure screen. Never sample hidden canvas pixels left by the menu.
    inline void prepareModalCanvas( const uint8_t * snapshot, uint8_t * output, const int width, const int height )
    {
        if ( !snapshot || !output || width <= 0 || height <= 0 )
            return;
        const int visibleWidth = std::min( width, 400 );
        const int visibleHeight = std::min( height, 240 );
        for ( int y = 0; y < height; ++y ) {
            for ( int x = 0; x < width; ++x ) {
                output[static_cast<size_t>( y ) * width + x] = snapshot[static_cast<size_t>( y * visibleHeight / height ) * width + x * visibleWidth / width];
            }
        }
    }

    // The palette is already remapped for color cycling, in packed 0xRRGGBB.
    // Output uses libctru's rotated, column-major BGR8 framebuffer format.
    inline void renderFramebuffers( const uint8_t * image, const int imageWidth, const int imageHeight, const std::array<uint32_t, 256> & palette, uint8_t * top,
                                    uint8_t * bottom, const bool adventure, const uint8_t * adventureSnapshot = nullptr, const BattleFrame * battle = nullptr,
                                    const DialogFrame * dialog = nullptr, const CastleFrame * castle = nullptr, const VideoFrame * video = nullptr,
                                    const AdventureOverlay * adventureOverlay = nullptr, const NativeCursor * nativeCursor = nullptr )
    {
        std::fill( top, top + topFramebufferBytes, 0 );
        std::fill( bottom, bottom + bottomFramebufferBytes, 0 );
        if ( !image || imageWidth <= 0 || imageHeight <= 0 )
            return;
        const auto copy = [&]( uint8_t * output, const int width, const int sourceY, const int scale, const int destinationX, const uint8_t * source ) {
            for ( int x = 0; x < width; ++x ) {
                for ( int y = 0; y < 240; ++y ) {
                    const int sx = x * scale;
                    const int sy = sourceY + y * scale;
                    if ( sx >= imageWidth || sy >= imageHeight )
                        continue;
                    const uint32_t color = palette[source[static_cast<size_t>( sy ) * imageWidth + sx]];
                    const size_t offset = static_cast<size_t>( ( x + destinationX ) * 240 + 239 - y ) * 3;
                    output[offset] = static_cast<uint8_t>( color );
                    output[offset + 1] = static_cast<uint8_t>( color >> 8 );
                    output[offset + 2] = static_cast<uint8_t>( color >> 16 );
                }
            }
        };
        const auto copyNative = [&]( uint8_t * output, const int sourceX, const int sourceY, const int width, const int height, const int destinationX,
                                     const int destinationY, const uint8_t * source, const int sourceStride, const int sourceHeight ) {
            const int dstLimitX = ( output == bottom ) ? 320 : 400;
            for ( int x = 0; x < width && x + destinationX < dstLimitX; ++x ) {
                const int sx = sourceX + x;
                if ( sx < 0 || sx >= sourceStride )
                    continue;
                for ( int y = 0; y < height && y + destinationY < 240; ++y ) {
                    const int sy = sourceY + y;
                    if ( sy < 0 || sy >= sourceHeight )
                        continue;
                    const auto color = palette[source[static_cast<size_t>( sy ) * sourceStride + sx]];
                    const size_t offset = static_cast<size_t>( ( x + destinationX ) * 240 + 239 - y - destinationY ) * 3;
                    output[offset] = static_cast<uint8_t>( color );
                    output[offset + 1] = static_cast<uint8_t>( color >> 8 );
                    output[offset + 2] = static_cast<uint8_t>( color >> 16 );
                }
            }
        };
        const auto copyScaledFast = [&]( uint8_t * output, const int dstWidth, const int dstHeight, const int dstY, const int srcX, const int srcY,
                                         const int srcWidth, const int srcHeight ) {
            if ( srcWidth <= 0 || srcHeight <= 0 || dstWidth <= 0 || dstHeight <= 0 )
                return;
            std::array<int, 400> sx{};
            std::array<const uint8_t *, 240> rows{};
            for ( int x = 0; x < dstWidth; ++x )
                sx[x] = std::clamp( srcX + ( 2 * x + 1 ) * srcWidth / ( 2 * dstWidth ), 0, imageWidth - 1 );
            for ( int y = 0; y < dstHeight; ++y ) {
                const int sy = std::clamp( srcY + ( 2 * y + 1 ) * srcHeight / ( 2 * dstHeight ), 0, imageHeight - 1 );
                rows[y] = image + static_cast<size_t>( sy ) * imageWidth;
            }
            for ( int x = 0; x < dstWidth; ++x ) {
                const int col = sx[x];
                uint8_t * dst = output + static_cast<size_t>( x * 240 + 239 - dstY ) * 3;
                for ( int y = 0; y < dstHeight && y + dstY < 240; ++y, dst -= 3 ) {
                    const uint32_t color = palette[rows[y][col]];
                    dst[0] = static_cast<uint8_t>( color );
                    dst[1] = static_cast<uint8_t>( color >> 8 );
                    dst[2] = static_cast<uint8_t>( color >> 16 );
                }
            }
        };
        const auto copyScaledAvgX = [&]( uint8_t * output, const int dstWidth, const int dstHeight, const int dstY, const int srcX, const int srcY,
                                         const int srcWidth, const int srcHeight ) {
            if ( srcWidth <= 0 || srcHeight <= 0 || dstWidth <= 0 || dstHeight <= 0 )
                return;
            std::array<int, 400> x0{};
            std::array<int, 400> x1{};
            std::array<const uint8_t *, 240> rows{};
            for ( int x = 0; x < dstWidth; ++x ) {
                const int p0 = std::clamp( ( 2 * x * srcWidth ) / ( 2 * dstWidth ), 0, srcWidth - 1 );
                const int p1 = std::clamp( ( ( 2 * x + 1 ) * srcWidth ) / ( 2 * dstWidth ), 0, srcWidth - 1 );
                x0[x] = std::clamp( srcX + p0, 0, imageWidth - 1 );
                x1[x] = std::clamp( srcX + p1, 0, imageWidth - 1 );
            }
            for ( int y = 0; y < dstHeight; ++y ) {
                const int sy = std::clamp( srcY + ( 2 * y + 1 ) * srcHeight / ( 2 * dstHeight ), 0, imageHeight - 1 );
                rows[y] = image + static_cast<size_t>( sy ) * imageWidth;
            }
            for ( int x = 0; x < dstWidth; ++x ) {
                const int col0 = x0[x];
                const int col1 = x1[x];
                uint8_t * dst = output + static_cast<size_t>( x * 240 + 239 - dstY ) * 3;
                for ( int y = 0; y < dstHeight && y + dstY < 240; ++y, dst -= 3 ) {
                    const uint32_t c0 = palette[rows[y][col0]];
                    const uint32_t c1 = palette[rows[y][col1]];
                    const uint32_t avg = ( c0 & c1 ) + ( ( ( c0 ^ c1 ) & 0xFEFEFEu ) >> 1 );
                    dst[0] = static_cast<uint8_t>( avg );
                    dst[1] = static_cast<uint8_t>( avg >> 8 );
                    dst[2] = static_cast<uint8_t>( avg >> 16 );
                }
            }
        };
        const auto copyScaledRect = [&]( uint8_t * output, const int dstX, const int dstY, const int dstWidth, const int dstHeight, const int srcX,
                                         const int srcY, const int srcWidth, const int srcHeight ) {
            if ( srcWidth <= 0 || srcHeight <= 0 || dstWidth <= 0 || dstHeight <= 0 )
                return;
            const int maxDstW = std::min( dstWidth, 400 - dstX );
            const int maxDstH = std::min( dstHeight, 240 - dstY );
            if ( maxDstW <= 0 || maxDstH <= 0 )
                return;
            std::array<int, 400> x0{};
            std::array<int, 400> x1{};
            std::array<const uint8_t *, 240> rows0{};
            std::array<const uint8_t *, 240> rows1{};
            for ( int x = 0; x < maxDstW; ++x ) {
                x0[x] = std::clamp( srcX + ( 2 * x * srcWidth ) / ( 2 * dstWidth ), 0, imageWidth - 1 );
                x1[x] = std::clamp( srcX + ( ( 2 * x + 1 ) * srcWidth ) / ( 2 * dstWidth ), 0, imageWidth - 1 );
            }
            for ( int y = 0; y < maxDstH; ++y ) {
                const int sy0 = std::clamp( srcY + ( 2 * y * srcHeight ) / ( 2 * dstHeight ), 0, imageHeight - 1 );
                const int sy1 = std::clamp( srcY + ( ( 2 * y + 1 ) * srcHeight ) / ( 2 * dstHeight ), 0, imageHeight - 1 );
                rows0[y] = image + static_cast<size_t>( sy0 ) * imageWidth;
                rows1[y] = image + static_cast<size_t>( sy1 ) * imageWidth;
            }
            for ( int x = 0; x < maxDstW; ++x ) {
                const int col0 = x0[x];
                const int col1 = x1[x];
                uint8_t * dst = output + static_cast<size_t>( ( dstX + x ) * 240 + 239 - dstY ) * 3;
                for ( int y = 0; y < maxDstH; ++y, dst -= 3 ) {
                    const uint32_t topAvg = ( palette[rows0[y][col0]] & palette[rows0[y][col1]] )
                                            + ( ( ( palette[rows0[y][col0]] ^ palette[rows0[y][col1]] ) & 0xFEFEFEu ) >> 1 );
                    const uint32_t botAvg = ( palette[rows1[y][col0]] & palette[rows1[y][col1]] )
                                            + ( ( ( palette[rows1[y][col0]] ^ palette[rows1[y][col1]] ) & 0xFEFEFEu ) >> 1 );
                    const uint32_t avg = ( topAvg & botAvg ) + ( ( ( topAvg ^ botAvg ) & 0xFEFEFEu ) >> 1 );
                    dst[0] = static_cast<uint8_t>( avg );
                    dst[1] = static_cast<uint8_t>( avg >> 8 );
                    dst[2] = static_cast<uint8_t>( avg >> 16 );
                }
            }
        };
        const auto copyScaledFull = [&]( uint8_t * output, const int dstWidth, const int dstHeight, const int srcWidth, const int srcHeight ) {
            copyScaledRect( output, 0, 0, dstWidth, dstHeight, 0, 0, srcWidth, srcHeight );
        };
        if ( video && video->active ) {
            if ( video->srcW > 0 && video->srcH > 0 ) {
                int dstW = 400;
                int dstH = 240;
                if ( video->srcW * 240 >= video->srcH * 400 ) {
                    dstH = std::clamp( video->srcH * 400 / video->srcW, 1, 240 );
                }
                else {
                    dstW = std::clamp( video->srcW * 240 / video->srcH, 1, 400 );
                }
                const int dstX = ( 400 - dstW ) / 2;
                const int dstY = ( 240 - dstH ) / 2;
                copyScaledRect( top, dstX, dstY, dstW, dstH, video->srcX, video->srcY, video->srcW, video->srcH );
            }
            if ( video->subtitleMask ) {
                for ( int x = 0; x < 320; ++x ) {
                    for ( int y = 0; y < 240; ++y ) {
                        const uint8_t mask = video->subtitleMask[y * 320 + x];
                        if ( mask == 0 )
                            continue;
                        const uint32_t rgb = ( mask == 1 ) ? 0xFFFFFFu : ( ( mask == 3 ) ? 0xFFD966u : 0x141414u );
                        const size_t offset = static_cast<size_t>( x * 240 + 239 - y ) * 3;
                        bottom[offset] = static_cast<uint8_t>( rgb );
                        bottom[offset + 1] = static_cast<uint8_t>( rgb >> 8 );
                        bottom[offset + 2] = static_cast<uint8_t>( rgb >> 16 );
                    }
                }
            }
        }
        else if ( dialog && dialog->frozenTop ) {
            if ( dialog->topOverlay )
                copyNative( top, 0, 0, 400, 240, 0, 0, image, imageWidth, imageHeight );
            else
                for ( int x = 0; x < 400; ++x )
                    for ( int y = 0; y < 240; ++y ) {
                        const auto color = palette[dialog->frozenTop[y * 400 + x]];
                        const size_t offset = static_cast<size_t>( x * 240 + 239 - y ) * 3;
                        top[offset] = static_cast<uint8_t>( color );
                        top[offset + 1] = static_cast<uint8_t>( color >> 8 );
                        top[offset + 2] = static_cast<uint8_t>( color >> 16 );
                    }
            if ( dialog->dimBackground ) {
                for ( int x = 0; x < 400; ++x )
                    for ( int y = 0; y < 240; ++y ) {
                        // An authored top panel is foreground; only its backdrop
                        // is darkened. Indexed canvas and shared palette stay intact.
                        if ( dialog->topOverlay && x >= 10 && x < 390 && y >= 10 && y < 230 )
                            continue;
                        const size_t offset = static_cast<size_t>( x * 240 + 239 - y ) * 3;
                        for ( size_t channel = 0; channel < 3; ++channel )
                            top[offset + channel] = static_cast<uint8_t>( static_cast<unsigned>( top[offset + channel] ) * 55 / 100 );
                    }
            }
            copyNative( bottom, dialog->cropX, dialog->cropY, 320, 240, 0, 0, image, imageWidth, imageHeight );
        }
        else if ( battle && ( battle->nativeView || battle->modalSnapshot ) ) {
            if ( battle->nativeView ) {
                int vx = 0;
                int vy = 0;
                int vw = 400;
                int vh = 240;
                computeBattleViewport( battle->cameraX, battle->cameraY, battle->footerY, battle->zoom, vx, vy, vw, vh );
                if ( vw == 400 && vh == 240 ) {
                    for ( int y = 0; y < 240; ++y )
                        for ( int x = 0; x < 400; ++x ) {
                            const int sx = vx + x, sy = vy + y;
                            if ( sx < 0 || sy < 0 || sx >= imageWidth || sy >= imageHeight || sy >= battle->footerY )
                                continue;
                            const auto color = palette[image[static_cast<size_t>( sy ) * imageWidth + sx]];
                            const size_t offset = static_cast<size_t>( x * 240 + 239 - y ) * 3;
                            top[offset] = static_cast<uint8_t>( color );
                            top[offset + 1] = static_cast<uint8_t>( color >> 8 );
                            top[offset + 2] = static_cast<uint8_t>( color >> 16 );
                        }
                }
                else {
                    copyScaledRect( top, 0, 0, 400, 240, vx, vy, vw, std::min( vh, std::max( 1, battle->footerY - vy ) ) );
                }
            }
            else {
                copy( top, 320, 0, 2, 40, image );
            }
            if ( battle->bottomPanel ) {
                copyNative( bottom, 0, 0, 320, 240, 0, 0, battle->bottomPanel, 320, 240 );
            }
        }
        else if ( castle && castle->mainView ) {
            copyScaledFast( top, 400, 240, 0, 0, 0, std::min( imageWidth, 640 ), std::min( imageHeight, 256 ) );
            if ( castle->topBanner && castle->topBannerW > 0 && castle->topBannerH > 0 ) {
                copyNative( top, 0, 0, castle->topBannerW, castle->topBannerH, castle->topBannerX, castle->topBannerY, castle->topBanner, castle->topBannerW,
                            castle->topBannerH );
            }
            if ( imageHeight > 256 ) {
                const int armyWidth = std::min( imageWidth, 552 );
                const int armyHeight = std::min( imageHeight - 256, 204 );
                if ( castle->footer && castle->footerWidth == 320 && castle->footerHeight > 0 && castle->footerHeight < 240 ) {
                    const int splitY = 240 - castle->footerHeight;
                    copyScaledAvgX( bottom, 320, splitY, 0, 0, 256, armyWidth, armyHeight );
                    copyNative( bottom, 0, 0, 320, castle->footerHeight, 0, splitY, castle->footer, castle->footerWidth, castle->footerHeight );
                }
                else {
                    copyScaledAvgX( bottom, 320, 240, 0, 0, 256, armyWidth, armyHeight );
                }
            }
        }
        else if ( castle && castle->fullTop ) {
            copyScaledFull( top, 400, 240, std::min( imageWidth, 640 ), std::min( imageHeight, 480 ) );
        }
        else if ( castle && castle->nativeDual ) {
            copy( top, 400, 0, 1, 0, image );
            copy( bottom, 320, 240, 1, 0, image );
        }
        else if ( adventure ) {
            copy( top, 400, 0, 1, 0, image );
            copy( bottom, 320, 240, 1, 0, image );
            if ( adventureOverlay && adventureOverlay->pixels && adventureOverlay->transform && adventureOverlay->width > 0 && adventureOverlay->height > 0 ) {
                const int ovW = std::min( 400, adventureOverlay->width );
                const int ovH = std::min( 240, adventureOverlay->height );
                for ( int x = 0; x < ovW; ++x ) {
                    for ( int y = 0; y < ovH; ++y ) {
                        const size_t offset = static_cast<size_t>( x * 240 + 239 - y ) * 3;
                        for ( size_t channel = 0; channel < 3; ++channel )
                            top[offset + channel] = static_cast<uint8_t>( static_cast<unsigned>( top[offset + channel] ) * 42 / 100 );
                        const size_t idx = static_cast<size_t>( y ) * adventureOverlay->width + x;
                        if ( adventureOverlay->transform[idx] == 0 ) {
                            const uint32_t color = palette[adventureOverlay->pixels[idx]];
                            top[offset] = static_cast<uint8_t>( color );
                            top[offset + 1] = static_cast<uint8_t>( color >> 8 );
                            top[offset + 2] = static_cast<uint8_t>( color >> 16 );
                        }
                    }
                    if ( ovH < 240 ) {
                        const size_t edgeOffset = static_cast<size_t>( x * 240 + 239 - ovH ) * 3;
                        for ( size_t channel = 0; channel < 3; ++channel )
                            top[edgeOffset + channel] = static_cast<uint8_t>( static_cast<unsigned>( top[edgeOffset + channel] ) * 32 / 100 );
                    }
                }
            }
        }
        else {
            copy( top, 320, 0, 2, 40, image );
            // Modal content belongs to the top screen. Keep the dashboard below
            // when the modal came from adventure, rather than duplicating it.
            if ( adventureSnapshot )
                copy( bottom, 320, 240, 1, 0, adventureSnapshot );
        }

        if ( nativeCursor && nativeCursor->visible && !( video && video->active ) ) {
            uint8_t * dst = nativeCursor->onBottom ? bottom : top;
            const int dstW = nativeCursor->onBottom ? 320 : 400;
            if ( nativeCursor->spritePixels && nativeCursor->spriteTransform && nativeCursor->spriteW > 0 && nativeCursor->spriteH > 0 ) {
                const int ox = nativeCursor->x - nativeCursor->hotX;
                const int oy = nativeCursor->y - nativeCursor->hotY;
                for ( int cy = 0; cy < nativeCursor->spriteH; ++cy ) {
                    const int dy = oy + cy;
                    if ( dy < 0 || dy >= 240 )
                        continue;
                    for ( int cx = 0; cx < nativeCursor->spriteW; ++cx ) {
                        const int dx = ox + cx;
                        if ( dx < 0 || dx >= dstW )
                            continue;
                        const size_t idx = static_cast<size_t>( cy ) * nativeCursor->spriteW + cx;
                        const uint8_t tr = nativeCursor->spriteTransform[idx];
                        if ( tr == 1 )
                            continue;
                        const size_t offset = static_cast<size_t>( dx * 240 + 239 - dy ) * 3;
                        if ( tr == 0 ) {
                            const uint32_t color = palette[nativeCursor->spritePixels[idx]];
                            dst[offset] = static_cast<uint8_t>( color );
                            dst[offset + 1] = static_cast<uint8_t>( color >> 8 );
                            dst[offset + 2] = static_cast<uint8_t>( color >> 16 );
                        }
                        else {
                            for ( size_t channel = 0; channel < 3; ++channel )
                                dst[offset + channel] = static_cast<uint8_t>( dst[offset + channel] / 2 );
                        }
                    }
                }
            }
            else {
                static constexpr const char * arrowRows[15] = {
                    "1..............",
                    "11.............",
                    "121............",
                    "1231...........",
                    "12231..........",
                    "122231.........",
                    "1222231........",
                    "12222231.......",
                    "122222231......",
                    "12223441.......",
                    "121231.........",
                    "11.1231........",
                    "1..1231........",
                    "....141........",
                    "....111........",
                };
                for ( int cy = 0; cy < 15; ++cy ) {
                    const int dy = nativeCursor->y + cy;
                    if ( dy < 0 || dy >= 240 )
                        continue;
                    for ( int cx = 0; cx < 15; ++cx ) {
                        const char code = arrowRows[cy][cx];
                        if ( code == '.' )
                            continue;
                        const int dx = nativeCursor->x + cx;
                        if ( dx < 0 || dx >= dstW )
                            continue;
                        const uint32_t rgb = ( code == '1' ) ? 0x000000u : ( ( code == '2' ) ? 0xFFFDF2u : ( ( code == '3' ) ? 0xFFD040u : 0xA06814u ) );
                        const size_t offset = static_cast<size_t>( dx * 240 + 239 - dy ) * 3;
                        dst[offset] = static_cast<uint8_t>( rgb );
                        dst[offset + 1] = static_cast<uint8_t>( rgb >> 8 );
                        dst[offset + 2] = static_cast<uint8_t>( rgb >> 16 );
                    }
                }
            }
        }
    }
}
