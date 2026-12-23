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
#include <cstring>

namespace fheroes2::threeDS
{
    constexpr size_t topFramebufferPixels = 400 * 240;
    constexpr size_t bottomFramebufferPixels = 320 * 240;
    constexpr size_t topFramebufferBytes = topFramebufferPixels * 3;
    constexpr size_t bottomFramebufferBytes = bottomFramebufferPixels * 3;
    constexpr size_t topFramebuffer565Bytes = topFramebufferPixels * sizeof( uint16_t );
    constexpr size_t bottomFramebuffer565Bytes = bottomFramebufferPixels * sizeof( uint16_t );

    inline constexpr uint16_t packRgb565( const uint8_t r, const uint8_t g, const uint8_t b )
    {
        return static_cast<uint16_t>( ( ( static_cast<uint32_t>( r ) & 0xF8u ) << 8 ) | ( ( static_cast<uint32_t>( g ) & 0xFCu ) << 3 )
                                      | ( static_cast<uint32_t>( b ) >> 3 ) );
    }

    inline constexpr uint16_t avgRgb565( const uint16_t a, const uint16_t b )
    {
        return static_cast<uint16_t>( ( a & b ) + ( ( ( a ^ b ) & 0xF7DEu ) >> 1 ) );
    }

    inline constexpr uint16_t halfRgb565( const uint16_t c )
    {
        return static_cast<uint16_t>( ( c & 0xF7DEu ) >> 1 );
    }

    struct Palette565
    {
        std::array<uint16_t, 256> normal{};
        std::array<uint16_t, 256> dim55{};
        std::array<uint16_t, 256> dim42{};
        std::array<uint16_t, 256> dim32{};
    };

    inline Palette565 makePalette565( const std::array<uint32_t, 256> & paletteRgb )
    {
        Palette565 out;
        for ( size_t i = 0; i < 256; ++i ) {
            const uint32_t c = paletteRgb[i];
            const uint8_t r = static_cast<uint8_t>( c >> 16 );
            const uint8_t g = static_cast<uint8_t>( c >> 8 );
            const uint8_t b = static_cast<uint8_t>( c );
            out.normal[i] = packRgb565( r, g, b );
            out.dim55[i] = packRgb565( static_cast<uint8_t>( static_cast<unsigned>( r ) * 55 / 100 ),
                                       static_cast<uint8_t>( static_cast<unsigned>( g ) * 55 / 100 ),
                                       static_cast<uint8_t>( static_cast<unsigned>( b ) * 55 / 100 ) );
            out.dim42[i] = packRgb565( static_cast<uint8_t>( static_cast<unsigned>( r ) * 42 / 100 ),
                                       static_cast<uint8_t>( static_cast<unsigned>( g ) * 42 / 100 ),
                                       static_cast<uint8_t>( static_cast<unsigned>( b ) * 42 / 100 ) );
            out.dim32[i] = packRgb565( static_cast<uint8_t>( static_cast<unsigned>( r ) * 32 / 100 ),
                                       static_cast<uint8_t>( static_cast<unsigned>( g ) * 32 / 100 ),
                                       static_cast<uint8_t>( static_cast<unsigned>( b ) * 32 / 100 ) );
        }
        return out;
    }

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

    // Fast 16-bit RGB565 presenter using cache-friendly 8x8 tiled transpose,
    // aligned paired uint32_t writes, precomputed dimmed LUTs, and zero-waste clearing.
    inline void renderFramebuffers565( const uint8_t * image, const int imageWidth, const int imageHeight, const Palette565 & pal, uint16_t * top,
                                       uint16_t * bottom, const bool adventure, const uint8_t * adventureSnapshot = nullptr, const BattleFrame * battle = nullptr,
                                       const DialogFrame * dialog = nullptr, const CastleFrame * castle = nullptr, const VideoFrame * video = nullptr,
                                       const AdventureOverlay * adventureOverlay = nullptr, const NativeCursor * nativeCursor = nullptr )
    {
        const auto clearColumns565 = []( uint16_t * dst, const int x0, const int count ) {
            if ( count <= 0 )
                return;
            std::fill_n( dst + static_cast<size_t>( x0 ) * 240, static_cast<size_t>( count ) * 240, uint16_t{ 0 } );
        };
        const auto clearTop565 = [&]() { std::fill_n( top, topFramebufferPixels, uint16_t{ 0 } ); };
        const auto clearBottom565 = [&]() { std::fill_n( bottom, bottomFramebufferPixels, uint16_t{ 0 } ); };

        if ( !image || imageWidth <= 0 || imageHeight <= 0 ) {
            clearTop565();
            clearBottom565();
            return;
        }

        const auto copyNative565 = [&]( uint16_t * output, const int dstLimitX, int sourceX, int sourceY, int width, int height, int destinationX,
                                        int destinationY, const uint8_t * source, const int sourceStride, const int sourceHeight,
                                        const std::array<uint16_t, 256> & lut ) {
            if ( !source || sourceStride <= 0 || sourceHeight <= 0 )
                return;
            if ( sourceX < 0 ) {
                destinationX -= sourceX;
                width += sourceX;
                sourceX = 0;
            }
            if ( sourceY < 0 ) {
                destinationY -= sourceY;
                height += sourceY;
                sourceY = 0;
            }
            if ( destinationX < 0 ) {
                sourceX -= destinationX;
                width += destinationX;
                destinationX = 0;
            }
            if ( destinationY < 0 ) {
                sourceY -= destinationY;
                height += destinationY;
                destinationY = 0;
            }
            width = std::min( { width, sourceStride - sourceX, dstLimitX - destinationX } );
            height = std::min( { height, sourceHeight - sourceY, 240 - destinationY } );
            if ( width <= 0 || height <= 0 )
                return;

            uint16_t tile[8][8];
            const int fullW = width & ~7;
            const int fullH = height & ~7;

            for ( int by = 0; by < fullH; by += 8 ) {
                const int syBase = sourceY + by;
                const int colBottomY = 239 - ( destinationY + by + 7 );
                for ( int bx = 0; bx < fullW; bx += 8 ) {
                    const uint8_t * srcPtr = source + static_cast<size_t>( syBase ) * sourceStride + sourceX + bx;
                    for ( int r = 0; r < 8; ++r, srcPtr += sourceStride ) {
                        tile[r][0] = lut[srcPtr[0]];
                        tile[r][1] = lut[srcPtr[1]];
                        tile[r][2] = lut[srcPtr[2]];
                        tile[r][3] = lut[srcPtr[3]];
                        tile[r][4] = lut[srcPtr[4]];
                        tile[r][5] = lut[srcPtr[5]];
                        tile[r][6] = lut[srcPtr[6]];
                        tile[r][7] = lut[srcPtr[7]];
                    }
                    uint16_t * colDst = output + static_cast<size_t>( destinationX + bx ) * 240 + colBottomY;
                    if ( ( reinterpret_cast<uintptr_t>( colDst ) & 3u ) == 0 ) {
                        // Every column is 240 uint16_t elements (480 bytes), so all 8 columns preserve 4-byte alignment.
                        for ( int c = 0; c < 8; ++c, colDst += 240 ) {
                            uint32_t packed[4];
                            packed[0] = static_cast<uint32_t>( tile[7][c] ) | ( static_cast<uint32_t>( tile[6][c] ) << 16 );
                            packed[1] = static_cast<uint32_t>( tile[5][c] ) | ( static_cast<uint32_t>( tile[4][c] ) << 16 );
                            packed[2] = static_cast<uint32_t>( tile[3][c] ) | ( static_cast<uint32_t>( tile[2][c] ) << 16 );
                            packed[3] = static_cast<uint32_t>( tile[1][c] ) | ( static_cast<uint32_t>( tile[0][c] ) << 16 );
                            std::memcpy( colDst, packed, sizeof( packed ) );
                        }
                    }
                    else {
                        for ( int c = 0; c < 8; ++c, colDst += 240 ) {
                            colDst[0] = tile[7][c];
                            colDst[1] = tile[6][c];
                            colDst[2] = tile[5][c];
                            colDst[3] = tile[4][c];
                            colDst[4] = tile[3][c];
                            colDst[5] = tile[2][c];
                            colDst[6] = tile[1][c];
                            colDst[7] = tile[0][c];
                        }
                    }
                }
                for ( int x = fullW; x < width; ++x ) {
                    const int sx = sourceX + x;
                    uint16_t * dstCol = output + static_cast<size_t>( destinationX + x ) * 240 + ( 239 - ( destinationY + by ) );
                    const uint8_t * srcCol = source + static_cast<size_t>( syBase ) * sourceStride + sx;
                    for ( int r = 0; r < 8; ++r, srcCol += sourceStride, --dstCol )
                        *dstCol = lut[*srcCol];
                }
            }
            for ( int y = fullH; y < height; ++y ) {
                const uint8_t * srcRow = source + static_cast<size_t>( sourceY + y ) * sourceStride + sourceX;
                const int dstRowOffset = 239 - ( destinationY + y );
                for ( int x = 0; x < width; ++x )
                    output[static_cast<size_t>( destinationX + x ) * 240 + dstRowOffset] = lut[srcRow[x]];
            }
        };

        const auto copyScale2Top565 = [&]( const uint8_t * source ) {
            clearColumns565( top, 0, 40 );
            clearColumns565( top, 360, 40 );
            const bool full = ( imageWidth >= 640 && imageHeight >= 480 );
            if ( !full ) {
                clearColumns565( top, 40, 320 );
            }
            const int maxX = full ? 320 : std::min( 320, ( imageWidth + 1 ) / 2 );
            const int maxY = full ? 240 : std::min( 240, ( imageHeight + 1 ) / 2 );
            uint16_t tile[8][8];
            const int fullW = maxX & ~7;
            const int fullH = maxY & ~7;
            const int stride2 = imageWidth * 2;
            const auto & lut = pal.normal;
            for ( int by = 0; by < fullH; by += 8 ) {
                const int colBottomY = 239 - ( by + 7 );
                for ( int bx = 0; bx < fullW; bx += 8 ) {
                    const uint8_t * srcPtr = source + static_cast<size_t>( by * 2 ) * imageWidth + bx * 2;
                    for ( int r = 0; r < 8; ++r, srcPtr += stride2 ) {
                        tile[r][0] = lut[srcPtr[0]];
                        tile[r][1] = lut[srcPtr[2]];
                        tile[r][2] = lut[srcPtr[4]];
                        tile[r][3] = lut[srcPtr[6]];
                        tile[r][4] = lut[srcPtr[8]];
                        tile[r][5] = lut[srcPtr[10]];
                        tile[r][6] = lut[srcPtr[12]];
                        tile[r][7] = lut[srcPtr[14]];
                    }
                    uint16_t * colDst = top + static_cast<size_t>( 40 + bx ) * 240 + colBottomY;
                    if ( ( reinterpret_cast<uintptr_t>( colDst ) & 3u ) == 0 ) {
                        for ( int c = 0; c < 8; ++c, colDst += 240 ) {
                            uint32_t packed[4];
                            packed[0] = static_cast<uint32_t>( tile[7][c] ) | ( static_cast<uint32_t>( tile[6][c] ) << 16 );
                            packed[1] = static_cast<uint32_t>( tile[5][c] ) | ( static_cast<uint32_t>( tile[4][c] ) << 16 );
                            packed[2] = static_cast<uint32_t>( tile[3][c] ) | ( static_cast<uint32_t>( tile[2][c] ) << 16 );
                            packed[3] = static_cast<uint32_t>( tile[1][c] ) | ( static_cast<uint32_t>( tile[0][c] ) << 16 );
                            std::memcpy( colDst, packed, sizeof( packed ) );
                        }
                    }
                    else {
                        for ( int c = 0; c < 8; ++c, colDst += 240 ) {
                            colDst[0] = tile[7][c];
                            colDst[1] = tile[6][c];
                            colDst[2] = tile[5][c];
                            colDst[3] = tile[4][c];
                            colDst[4] = tile[3][c];
                            colDst[5] = tile[2][c];
                            colDst[6] = tile[1][c];
                            colDst[7] = tile[0][c];
                        }
                    }
                }
                for ( int x = fullW; x < maxX; ++x ) {
                    const uint8_t * srcCol = source + static_cast<size_t>( by * 2 ) * imageWidth + x * 2;
                    uint16_t * dstCol = top + static_cast<size_t>( 40 + x ) * 240 + ( 239 - by );
                    for ( int r = 0; r < 8; ++r, srcCol += stride2, --dstCol )
                        *dstCol = lut[*srcCol];
                }
            }
            for ( int y = fullH; y < maxY; ++y ) {
                const uint8_t * srcRow = source + static_cast<size_t>( y * 2 ) * imageWidth;
                const int dstRowOffset = 239 - y;
                for ( int x = 0; x < maxX; ++x )
                    top[static_cast<size_t>( 40 + x ) * 240 + dstRowOffset] = lut[srcRow[x * 2]];
            }
        };

        const auto copyScaledFast565 = [&]( uint16_t * output, const int dstWidth, const int dstHeight, const int dstY, const int srcX, const int srcY,
                                            const int srcWidth, const int srcHeight ) {
            if ( srcWidth <= 0 || srcHeight <= 0 || dstWidth <= 0 || dstHeight <= 0 )
                return;
            const int maxDstW = std::min( dstWidth, 400 );
            const int maxDstH = std::min( dstHeight, 240 - dstY );
            if ( maxDstW <= 0 || maxDstH <= 0 )
                return;
            std::array<int, 400> sx{};
            std::array<const uint8_t *, 240> rows{};
            for ( int x = 0; x < maxDstW; ++x )
                sx[x] = std::clamp( srcX + ( 2 * x + 1 ) * srcWidth / ( 2 * dstWidth ), 0, imageWidth - 1 );
            for ( int y = 0; y < maxDstH; ++y ) {
                const int sy = std::clamp( srcY + ( 2 * y + 1 ) * srcHeight / ( 2 * dstHeight ), 0, imageHeight - 1 );
                rows[y] = image + static_cast<size_t>( sy ) * imageWidth;
            }
            const auto & lut = pal.normal;
            uint16_t tile[8][8];
            const int fullW = maxDstW & ~7;
            const int fullH = maxDstH & ~7;
            for ( int by = 0; by < fullH; by += 8 ) {
                const int colBottomY = 239 - ( dstY + by + 7 );
                for ( int bx = 0; bx < fullW; bx += 8 ) {
                    for ( int r = 0; r < 8; ++r ) {
                        const uint8_t * rowPtr = rows[by + r];
                        tile[r][0] = lut[rowPtr[sx[bx + 0]]];
                        tile[r][1] = lut[rowPtr[sx[bx + 1]]];
                        tile[r][2] = lut[rowPtr[sx[bx + 2]]];
                        tile[r][3] = lut[rowPtr[sx[bx + 3]]];
                        tile[r][4] = lut[rowPtr[sx[bx + 4]]];
                        tile[r][5] = lut[rowPtr[sx[bx + 5]]];
                        tile[r][6] = lut[rowPtr[sx[bx + 6]]];
                        tile[r][7] = lut[rowPtr[sx[bx + 7]]];
                    }
                    uint16_t * colDst = output + static_cast<size_t>( bx ) * 240 + colBottomY;
                    if ( ( reinterpret_cast<uintptr_t>( colDst ) & 3u ) == 0 ) {
                        for ( int c = 0; c < 8; ++c, colDst += 240 ) {
                            uint32_t packed[4];
                            packed[0] = static_cast<uint32_t>( tile[7][c] ) | ( static_cast<uint32_t>( tile[6][c] ) << 16 );
                            packed[1] = static_cast<uint32_t>( tile[5][c] ) | ( static_cast<uint32_t>( tile[4][c] ) << 16 );
                            packed[2] = static_cast<uint32_t>( tile[3][c] ) | ( static_cast<uint32_t>( tile[2][c] ) << 16 );
                            packed[3] = static_cast<uint32_t>( tile[1][c] ) | ( static_cast<uint32_t>( tile[0][c] ) << 16 );
                            std::memcpy( colDst, packed, sizeof( packed ) );
                        }
                    }
                    else {
                        for ( int c = 0; c < 8; ++c, colDst += 240 ) {
                            colDst[0] = tile[7][c];
                            colDst[1] = tile[6][c];
                            colDst[2] = tile[5][c];
                            colDst[3] = tile[4][c];
                            colDst[4] = tile[3][c];
                            colDst[5] = tile[2][c];
                            colDst[6] = tile[1][c];
                            colDst[7] = tile[0][c];
                        }
                    }
                }
                for ( int x = fullW; x < maxDstW; ++x ) {
                    const int col = sx[x];
                    uint16_t * dst = output + static_cast<size_t>( x ) * 240 + ( 239 - ( dstY + by ) );
                    for ( int r = 0; r < 8; ++r, --dst )
                        *dst = lut[rows[by + r][col]];
                }
            }
            for ( int y = fullH; y < maxDstH; ++y ) {
                const uint8_t * rowPtr = rows[y];
                const int dstRowOffset = 239 - ( dstY + y );
                for ( int x = 0; x < maxDstW; ++x )
                    output[static_cast<size_t>( x ) * 240 + dstRowOffset] = lut[rowPtr[sx[x]]];
            }
        };

        const auto copyScaledAvgX565 = [&]( uint16_t * output, const int dstWidth, const int dstHeight, const int dstY, const int srcX, const int srcY,
                                            const int srcWidth, const int srcHeight ) {
            if ( srcWidth <= 0 || srcHeight <= 0 || dstWidth <= 0 || dstHeight <= 0 )
                return;
            const int maxDstW = std::min( dstWidth, 320 );
            const int maxDstH = std::min( dstHeight, 240 - dstY );
            if ( maxDstW <= 0 || maxDstH <= 0 )
                return;
            std::array<int, 320> x0{};
            std::array<int, 320> x1{};
            std::array<const uint8_t *, 240> rows{};
            for ( int x = 0; x < maxDstW; ++x ) {
                const int p0 = std::clamp( ( 2 * x * srcWidth ) / ( 2 * dstWidth ), 0, srcWidth - 1 );
                const int p1 = std::clamp( ( ( 2 * x + 1 ) * srcWidth ) / ( 2 * dstWidth ), 0, srcWidth - 1 );
                x0[x] = std::clamp( srcX + p0, 0, imageWidth - 1 );
                x1[x] = std::clamp( srcX + p1, 0, imageWidth - 1 );
            }
            for ( int y = 0; y < maxDstH; ++y ) {
                const int sy = std::clamp( srcY + ( 2 * y + 1 ) * srcHeight / ( 2 * dstHeight ), 0, imageHeight - 1 );
                rows[y] = image + static_cast<size_t>( sy ) * imageWidth;
            }
            const auto & lut = pal.normal;
            uint16_t tile[8][8];
            const int fullW = maxDstW & ~7;
            const int fullH = maxDstH & ~7;
            for ( int by = 0; by < fullH; by += 8 ) {
                const int colBottomY = 239 - ( dstY + by + 7 );
                for ( int bx = 0; bx < fullW; bx += 8 ) {
                    for ( int r = 0; r < 8; ++r ) {
                        const uint8_t * rowPtr = rows[by + r];
                        for ( int c = 0; c < 8; ++c )
                            tile[r][c] = avgRgb565( lut[rowPtr[x0[bx + c]]], lut[rowPtr[x1[bx + c]]] );
                    }
                    uint16_t * colDst = output + static_cast<size_t>( bx ) * 240 + colBottomY;
                    if ( ( reinterpret_cast<uintptr_t>( colDst ) & 3u ) == 0 ) {
                        for ( int c = 0; c < 8; ++c, colDst += 240 ) {
                            uint32_t packed[4];
                            packed[0] = static_cast<uint32_t>( tile[7][c] ) | ( static_cast<uint32_t>( tile[6][c] ) << 16 );
                            packed[1] = static_cast<uint32_t>( tile[5][c] ) | ( static_cast<uint32_t>( tile[4][c] ) << 16 );
                            packed[2] = static_cast<uint32_t>( tile[3][c] ) | ( static_cast<uint32_t>( tile[2][c] ) << 16 );
                            packed[3] = static_cast<uint32_t>( tile[1][c] ) | ( static_cast<uint32_t>( tile[0][c] ) << 16 );
                            std::memcpy( colDst, packed, sizeof( packed ) );
                        }
                    }
                    else {
                        for ( int c = 0; c < 8; ++c, colDst += 240 ) {
                            colDst[0] = tile[7][c];
                            colDst[1] = tile[6][c];
                            colDst[2] = tile[5][c];
                            colDst[3] = tile[4][c];
                            colDst[4] = tile[3][c];
                            colDst[5] = tile[2][c];
                            colDst[6] = tile[1][c];
                            colDst[7] = tile[0][c];
                        }
                    }
                }
                for ( int x = fullW; x < maxDstW; ++x ) {
                    const int col0 = x0[x];
                    const int col1 = x1[x];
                    uint16_t * dst = output + static_cast<size_t>( x ) * 240 + ( 239 - ( dstY + by ) );
                    for ( int r = 0; r < 8; ++r, --dst )
                        *dst = avgRgb565( lut[rows[by + r][col0]], lut[rows[by + r][col1]] );
                }
            }
            for ( int y = fullH; y < maxDstH; ++y ) {
                const uint8_t * rowPtr = rows[y];
                const int dstRowOffset = 239 - ( dstY + y );
                for ( int x = 0; x < maxDstW; ++x )
                    output[static_cast<size_t>( x ) * 240 + dstRowOffset] = avgRgb565( lut[rowPtr[x0[x]]], lut[rowPtr[x1[x]]] );
            }
        };

        const auto copyScaledRect565 = [&]( uint16_t * output, const int dstX, const int dstY, const int dstWidth, const int dstHeight, const int srcX,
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
            const auto & lut = pal.normal;
            uint16_t tile[8][8];
            const int fullW = maxDstW & ~7;
            const int fullH = maxDstH & ~7;
            for ( int by = 0; by < fullH; by += 8 ) {
                const int colBottomY = 239 - ( dstY + by + 7 );
                for ( int bx = 0; bx < fullW; bx += 8 ) {
                    for ( int r = 0; r < 8; ++r ) {
                        const uint8_t * r0 = rows0[by + r];
                        const uint8_t * r1 = rows1[by + r];
                        for ( int c = 0; c < 8; ++c ) {
                            const int col0 = x0[bx + c];
                            const int col1 = x1[bx + c];
                            const uint16_t topAvg = avgRgb565( lut[r0[col0]], lut[r0[col1]] );
                            const uint16_t botAvg = avgRgb565( lut[r1[col0]], lut[r1[col1]] );
                            tile[r][c] = avgRgb565( topAvg, botAvg );
                        }
                    }
                    uint16_t * colDst = output + static_cast<size_t>( dstX + bx ) * 240 + colBottomY;
                    if ( ( reinterpret_cast<uintptr_t>( colDst ) & 3u ) == 0 ) {
                        for ( int c = 0; c < 8; ++c, colDst += 240 ) {
                            uint32_t packed[4];
                            packed[0] = static_cast<uint32_t>( tile[7][c] ) | ( static_cast<uint32_t>( tile[6][c] ) << 16 );
                            packed[1] = static_cast<uint32_t>( tile[5][c] ) | ( static_cast<uint32_t>( tile[4][c] ) << 16 );
                            packed[2] = static_cast<uint32_t>( tile[3][c] ) | ( static_cast<uint32_t>( tile[2][c] ) << 16 );
                            packed[3] = static_cast<uint32_t>( tile[1][c] ) | ( static_cast<uint32_t>( tile[0][c] ) << 16 );
                            std::memcpy( colDst, packed, sizeof( packed ) );
                        }
                    }
                    else {
                        for ( int c = 0; c < 8; ++c, colDst += 240 ) {
                            colDst[0] = tile[7][c];
                            colDst[1] = tile[6][c];
                            colDst[2] = tile[5][c];
                            colDst[3] = tile[4][c];
                            colDst[4] = tile[3][c];
                            colDst[5] = tile[2][c];
                            colDst[6] = tile[1][c];
                            colDst[7] = tile[0][c];
                        }
                    }
                }
                for ( int x = fullW; x < maxDstW; ++x ) {
                    const int col0 = x0[x];
                    const int col1 = x1[x];
                    uint16_t * dst = output + static_cast<size_t>( dstX + x ) * 240 + ( 239 - ( dstY + by ) );
                    for ( int r = 0; r < 8; ++r, --dst ) {
                        const uint16_t topAvg = avgRgb565( lut[rows0[by + r][col0]], lut[rows0[by + r][col1]] );
                        const uint16_t botAvg = avgRgb565( lut[rows1[by + r][col0]], lut[rows1[by + r][col1]] );
                        *dst = avgRgb565( topAvg, botAvg );
                    }
                }
            }
            for ( int y = fullH; y < maxDstH; ++y ) {
                const uint8_t * r0 = rows0[y];
                const uint8_t * r1 = rows1[y];
                const int dstRowOffset = 239 - ( dstY + y );
                for ( int x = 0; x < maxDstW; ++x ) {
                    const int col0 = x0[x];
                    const int col1 = x1[x];
                    const uint16_t topAvg = avgRgb565( lut[r0[col0]], lut[r0[col1]] );
                    const uint16_t botAvg = avgRgb565( lut[r1[col0]], lut[r1[col1]] );
                    output[static_cast<size_t>( dstX + x ) * 240 + dstRowOffset] = avgRgb565( topAvg, botAvg );
                }
            }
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
                if ( dstX > 0 ) {
                    clearColumns565( top, 0, dstX );
                    clearColumns565( top, dstX + dstW, 400 - ( dstX + dstW ) );
                }
                if ( dstY > 0 ) {
                    const int botBar = 240 - ( dstY + dstH );
                    for ( int x = dstX; x < dstX + dstW; ++x ) {
                        uint16_t * col = top + static_cast<size_t>( x ) * 240;
                        std::fill_n( col, botBar, uint16_t{ 0 } );
                        std::fill_n( col + 240 - dstY, dstY, uint16_t{ 0 } );
                    }
                }
                copyScaledRect565( top, dstX, dstY, dstW, dstH, video->srcX, video->srcY, video->srcW, video->srcH );
            }
            else {
                clearTop565();
            }
            if ( video->subtitleMask ) {
                constexpr uint16_t colWhite = packRgb565( 0xFF, 0xFF, 0xFF );
                constexpr uint16_t colGold = packRgb565( 0xFF, 0xD9, 0x66 );
                constexpr uint16_t colDark = packRgb565( 0x14, 0x14, 0x14 );
                for ( int y = 0; y < 240; ++y ) {
                    const uint8_t * maskRow = video->subtitleMask + static_cast<size_t>( y ) * 320;
                    const int dstRowOffset = 239 - y;
                    for ( int x = 0; x < 320; ++x ) {
                        const uint8_t mask = maskRow[x];
                        bottom[static_cast<size_t>( x ) * 240 + dstRowOffset] = ( mask == 0 ) ? uint16_t{ 0 }
                                                                                : ( mask == 1 ) ? colWhite
                                                                                : ( mask == 3 ) ? colGold
                                                                                                : colDark;
                    }
                }
            }
            else {
                clearBottom565();
            }
        }
        else if ( dialog && dialog->frozenTop ) {
            if ( dialog->topOverlay ) {
                if ( imageWidth < 400 || imageHeight < 240 )
                    clearTop565();
                if ( dialog->dimBackground ) {
                    copyNative565( top, 400, 0, 0, 400, 10, 0, 0, image, imageWidth, imageHeight, pal.dim55 );
                    copyNative565( top, 400, 0, 230, 400, 10, 0, 230, image, imageWidth, imageHeight, pal.dim55 );
                    copyNative565( top, 400, 0, 10, 10, 220, 0, 10, image, imageWidth, imageHeight, pal.dim55 );
                    copyNative565( top, 400, 390, 10, 10, 220, 390, 10, image, imageWidth, imageHeight, pal.dim55 );
                    copyNative565( top, 400, 10, 10, 380, 220, 10, 10, image, imageWidth, imageHeight, pal.normal );
                }
                else {
                    copyNative565( top, 400, 0, 0, 400, 240, 0, 0, image, imageWidth, imageHeight, pal.normal );
                }
            }
            else {
                copyNative565( top, 400, 0, 0, 400, 240, 0, 0, dialog->frozenTop, 400, 240, dialog->dimBackground ? pal.dim55 : pal.normal );
            }
            if ( dialog->cropX < 0 || dialog->cropY < 0 || dialog->cropX + 320 > imageWidth || dialog->cropY + 240 > imageHeight )
                clearBottom565();
            copyNative565( bottom, 320, dialog->cropX, dialog->cropY, 320, 240, 0, 0, image, imageWidth, imageHeight, pal.normal );
        }
        else if ( battle && ( battle->nativeView || battle->modalSnapshot ) ) {
            if ( battle->nativeView ) {
                int vx = 0;
                int vy = 0;
                int vw = 400;
                int vh = 240;
                computeBattleViewport( battle->cameraX, battle->cameraY, battle->footerY, battle->zoom, vx, vy, vw, vh );
                if ( vw == 400 && vh == 240 ) {
                    const int maxH = std::min( imageHeight, std::max( 0, battle->footerY ) );
                    if ( vx < 0 || vy < 0 || vx + 400 > imageWidth || vy + 240 > maxH )
                        clearTop565();
                    copyNative565( top, 400, vx, vy, 400, 240, 0, 0, image, imageWidth, maxH, pal.normal );
                }
                else {
                    copyScaledRect565( top, 0, 0, 400, 240, vx, vy, vw, std::min( vh, std::max( 1, battle->footerY - vy ) ) );
                }
            }
            else {
                copyScale2Top565( image );
            }
            if ( battle->bottomPanel ) {
                copyNative565( bottom, 320, 0, 0, 320, 240, 0, 0, battle->bottomPanel, 320, 240, pal.normal );
            }
            else {
                clearBottom565();
            }
        }
        else if ( castle && castle->mainView ) {
            copyScaledFast565( top, 400, 240, 0, 0, 0, std::min( imageWidth, 640 ), std::min( imageHeight, 256 ) );
            if ( castle->topBanner && castle->topBannerW > 0 && castle->topBannerH > 0 ) {
                copyNative565( top, 400, 0, 0, castle->topBannerW, castle->topBannerH, castle->topBannerX, castle->topBannerY, castle->topBanner,
                               castle->topBannerW, castle->topBannerH, pal.normal );
            }
            if ( imageHeight > 256 ) {
                const int armyWidth = std::min( imageWidth, 552 );
                const int armyHeight = std::min( imageHeight - 256, 204 );
                if ( castle->footer && castle->footerWidth == 320 && castle->footerHeight > 0 && castle->footerHeight < 240 ) {
                    const int splitY = 240 - castle->footerHeight;
                    copyScaledAvgX565( bottom, 320, splitY, 0, 0, 256, armyWidth, armyHeight );
                    copyNative565( bottom, 320, 0, 0, 320, castle->footerHeight, 0, splitY, castle->footer, castle->footerWidth, castle->footerHeight,
                                   pal.normal );
                }
                else {
                    copyScaledAvgX565( bottom, 320, 240, 0, 0, 256, armyWidth, armyHeight );
                }
            }
            else {
                clearBottom565();
            }
        }
        else if ( castle && castle->fullTop ) {
            copyScaledRect565( top, 0, 0, 400, 240, 0, 0, std::min( imageWidth, 640 ), std::min( imageHeight, 480 ) );
            clearBottom565();
        }
        else if ( castle && castle->nativeDual ) {
            if ( imageWidth < 400 || imageHeight < 240 )
                clearTop565();
            if ( imageWidth < 320 || imageHeight < 480 )
                clearBottom565();
            copyNative565( top, 400, 0, 0, 400, 240, 0, 0, image, imageWidth, imageHeight, pal.normal );
            copyNative565( bottom, 320, 0, 240, 320, 240, 0, 0, image, imageWidth, imageHeight, pal.normal );
        }
        else if ( adventure ) {
            if ( imageWidth < 400 || imageHeight < 240 )
                clearTop565();
            if ( imageWidth < 320 || imageHeight < 480 )
                clearBottom565();
            copyNative565( bottom, 320, 0, 240, 320, 240, 0, 0, image, imageWidth, imageHeight, pal.normal );
            if ( adventureOverlay && adventureOverlay->pixels && adventureOverlay->transform && adventureOverlay->width > 0 && adventureOverlay->height > 0 ) {
                const int ovW = std::min( { 400, adventureOverlay->width, imageWidth } );
                const int ovH = std::min( { 240, adventureOverlay->height, imageHeight } );
                for ( int y = 0; y < ovH; ++y ) {
                    const uint8_t * imgRow = image + static_cast<size_t>( y ) * imageWidth;
                    const uint8_t * ovPix = adventureOverlay->pixels + static_cast<size_t>( y ) * adventureOverlay->width;
                    const uint8_t * ovTr = adventureOverlay->transform + static_cast<size_t>( y ) * adventureOverlay->width;
                    const int dstRowOffset = 239 - y;
                    for ( int x = 0; x < ovW; ++x ) {
                        top[static_cast<size_t>( x ) * 240 + dstRowOffset] = ( ovTr[x] == 0 ) ? pal.normal[ovPix[x]] : pal.dim42[imgRow[x]];
                    }
                }
                if ( ovH < 240 && ovH < imageHeight ) {
                    const uint8_t * imgRow = image + static_cast<size_t>( ovH ) * imageWidth;
                    const int dstRowOffset = 239 - ovH;
                    for ( int x = 0; x < ovW; ++x ) {
                        top[static_cast<size_t>( x ) * 240 + dstRowOffset] = pal.dim32[imgRow[x]];
                    }
                    if ( ovH + 1 < 240 ) {
                        copyNative565( top, 400, 0, ovH + 1, ovW, 240 - ( ovH + 1 ), 0, ovH + 1, image, imageWidth, imageHeight, pal.normal );
                    }
                }
                if ( ovW < 400 ) {
                    copyNative565( top, 400, ovW, 0, 400 - ovW, 240, ovW, 0, image, imageWidth, imageHeight, pal.normal );
                }
            }
            else {
                copyNative565( top, 400, 0, 0, 400, 240, 0, 0, image, imageWidth, imageHeight, pal.normal );
            }
        }
        else {
            copyScale2Top565( image );
            if ( adventureSnapshot ) {
                if ( imageWidth < 320 || imageHeight < 480 )
                    clearBottom565();
                copyNative565( bottom, 320, 0, 240, 320, 240, 0, 0, adventureSnapshot, imageWidth, imageHeight, pal.normal );
            }
            else {
                clearBottom565();
            }
        }

        if ( nativeCursor && nativeCursor->visible && !( video && video->active ) ) {
            uint16_t * dst = nativeCursor->onBottom ? bottom : top;
            const int dstW = nativeCursor->onBottom ? 320 : 400;
            if ( nativeCursor->spritePixels && nativeCursor->spriteTransform && nativeCursor->spriteW > 0 && nativeCursor->spriteH > 0 ) {
                const int ox = nativeCursor->x - nativeCursor->hotX;
                const int oy = nativeCursor->y - nativeCursor->hotY;
                for ( int cy = 0; cy < nativeCursor->spriteH; ++cy ) {
                    const int dy = oy + cy;
                    if ( dy < 0 || dy >= 240 )
                        continue;
                    const int dstRowOffset = 239 - dy;
                    const size_t rowBase = static_cast<size_t>( cy ) * nativeCursor->spriteW;
                    for ( int cx = 0; cx < nativeCursor->spriteW; ++cx ) {
                        const int dx = ox + cx;
                        if ( dx < 0 || dx >= dstW )
                            continue;
                        const size_t idx = rowBase + cx;
                        const uint8_t tr = nativeCursor->spriteTransform[idx];
                        if ( tr == 1 )
                            continue;
                        const size_t offset = static_cast<size_t>( dx ) * 240 + dstRowOffset;
                        dst[offset] = ( tr == 0 ) ? pal.normal[nativeCursor->spritePixels[idx]] : halfRgb565( dst[offset] );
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
                constexpr uint16_t colBlack = packRgb565( 0x00, 0x00, 0x00 );
                constexpr uint16_t colCream = packRgb565( 0xFF, 0xFD, 0xF2 );
                constexpr uint16_t colGold = packRgb565( 0xFF, 0xD0, 0x40 );
                constexpr uint16_t colBronze = packRgb565( 0xA0, 0x68, 0x14 );
                for ( int cy = 0; cy < 15; ++cy ) {
                    const int dy = nativeCursor->y + cy;
                    if ( dy < 0 || dy >= 240 )
                        continue;
                    const int dstRowOffset = 239 - dy;
                    for ( int cx = 0; cx < 15; ++cx ) {
                        const char code = arrowRows[cy][cx];
                        if ( code == '.' )
                            continue;
                        const int dx = nativeCursor->x + cx;
                        if ( dx < 0 || dx >= dstW )
                            continue;
                        const uint16_t rgb = ( code == '1' ) ? colBlack : ( ( code == '2' ) ? colCream : ( ( code == '3' ) ? colGold : colBronze ) );
                        dst[static_cast<size_t>( dx ) * 240 + dstRowOffset] = rgb;
                    }
                }
            }
        }
    }
}
