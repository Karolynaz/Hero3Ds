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
#include "ui_3ds.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <memory>
#include <vector>
#if defined( TARGET_NINTENDO_3DS )
#include <3ds.h>
#endif

#include "audio.h"
#include "audio_manager.h"
#include "dialog.h"
#include "game.h"
#include "game_delays.h"
#include "image.h"
#include "localevent.h"
#include "pal.h"
#include "screen.h"
#include "settings.h"
#include "timing.h"
#include "translations.h"
#include "ui_3ds_assets.h"
#include "ui_dialog.h"
#include "ui_language.h"
#include "ui_text.h"
#include "zzlib.h"

namespace
{
    const fheroes2::Image & decodeAsset( const fheroes2::threeDSUIAssets::Asset & asset )
    {
        struct CachedSource
        {
            const uint8_t * data{ nullptr };
            fheroes2::Image image;
        };

        static std::deque<CachedSource> cache;
        for ( const auto & entry : cache ) {
            if ( entry.data == asset.data ) {
                return entry.image;
            }
        }

        CachedSource decoded;
        decoded.data = asset.data;
        decoded.image.resize( asset.width, asset.height );
        decoded.image._disableTransformLayer();
        const auto pixels = Compression::unzipData( asset.data, asset.size, static_cast<size_t>( asset.width ) * asset.height );
        if ( pixels.size() == static_cast<size_t>( asset.width ) * asset.height ) {
            std::copy( pixels.begin(), pixels.end(), decoded.image.image() );
        }
        else {
            decoded.image.fill( fheroes2::GetColorId( 70, 40, 20 ) );
        }

        cache.push_back( std::move( decoded ) );
        return cache.back().image;
    }

    fheroes2::Sprite resize9Slice( const fheroes2::Image & src, const int width, const int height, const int border )
    {
        fheroes2::Sprite result( width, height, 0, 0 );
        result._disableTransformLayer();
        if ( width <= 0 || height <= 0 ) {
            return result;
        }

        if ( src.width() == width && src.height() == height ) {
            fheroes2::Copy( src, result );
            return result;
        }

        const int bx = std::min<int>( { border, src.width() / 2 - 1, width / 2 } );
        const int by = std::min<int>( { border, src.height() / 2 - 1, height / 2 } );
        if ( bx <= 0 || by <= 0 ) {
            result.reset();
            fheroes2::Resize( src, result );
            return result;
        }

        const std::array<int, 4> sxBounds{ 0, bx, src.width() - bx, src.width() };
        const std::array<int, 4> syBounds{ 0, by, src.height() - by, src.height() };
        const std::array<int, 4> dxBounds{ 0, bx, width - bx, width };
        const std::array<int, 4> dyBounds{ 0, by, height - by, height };

        const uint8_t * srcPixels = src.image();
        uint8_t * dstPixels = result.image();
        const int srcW = src.width();

        for ( size_t r = 0; r < 3; ++r ) {
            const int dy0 = dyBounds[r];
            const int dh = dyBounds[r + 1] - dy0;
            const int sy0 = syBounds[r];
            const int sh = syBounds[r + 1] - sy0;
            if ( dh <= 0 || sh <= 0 ) {
                continue;
            }
            for ( size_t c = 0; c < 3; ++c ) {
                const int dx0 = dxBounds[c];
                const int dw = dxBounds[c + 1] - dx0;
                const int sx0 = sxBounds[c];
                const int sw = sxBounds[c + 1] - sx0;
                if ( dw <= 0 || sw <= 0 ) {
                    continue;
                }
                for ( int y = 0; y < dh; ++y ) {
                    const int sy = sy0 + ( y * sh ) / dh;
                    const uint8_t * srcRow = srcPixels + static_cast<size_t>( sy ) * srcW + sx0;
                    uint8_t * dstRow = dstPixels + static_cast<size_t>( dy0 + y ) * width + dx0;
                    for ( int x = 0; x < dw; ++x ) {
                        dstRow[x] = srcRow[( x * sw ) / dw];
                    }
                }
            }
        }
        return result;
    }

    const fheroes2::Sprite & artwork( const fheroes2::threeDSUIAssets::Asset & asset, const int width, const int height, const int border )
    {
        struct CachedScaled
        {
            const uint8_t * data{ nullptr };
            int width{ 0 };
            int height{ 0 };
            int border{ 0 };
            fheroes2::Sprite sprite;
        };

        static std::deque<CachedScaled> cache;
        for ( const auto & entry : cache ) {
            if ( entry.data == asset.data && entry.width == width && entry.height == height && entry.border == border ) {
                return entry.sprite;
            }
        }

        auto sprite = resize9Slice( decodeAsset( asset ), width, height, border );
        if ( cache.size() >= 48 ) {
            cache.pop_front();
        }
        cache.push_back( { asset.data, width, height, border, std::move( sprite ) } );
        return cache.back().sprite;
    }
}

namespace fheroes2
{
    void draw3DSPanelTo( Image & dst, const Rect & area, const std::string & title )
    {
        const auto & asset = area.width > 320 ? threeDSUIAssets::panel_top : threeDSUIAssets::panel_bottom;
        const auto & panel = artwork( asset, area.width, area.height, 24 );
        Copy( panel, 0, 0, dst, area.x, area.y, area.width, area.height );
        if ( !title.empty() ) {
            Text text( title, FontType::normalYellow() );
            text.fitToOneRow( std::max<int32_t>( 16, area.width - 36 ) );
            text.draw( area.x + 18, area.y + 15, area.width - 36, dst );
        }
    }

    void draw3DSPanel( const Rect & area, const std::string & title )
    {
        draw3DSPanelTo( Display::instance(), area, title );
    }

    void draw3DSScrollbar( Image & dst, const Rect & track, const int32_t scrollPos, const int32_t maxScroll, const int32_t viewSize, const int32_t contentSize )
    {
        if ( maxScroll <= 0 || track.width < 3 || track.height < 12 || contentSize <= 0 ) {
            return;
        }

        static const uint8_t trackBg = GetColorId( 36, 20, 10 );
        static const uint8_t trackBorder = GetColorId( 118, 82, 42 );
        static const uint8_t thumbFill = GetColorId( 224, 184, 96 );
        static const uint8_t thumbHighlight = GetColorId( 252, 236, 176 );

        Fill( dst, track.x, track.y, track.width, track.height, trackBg );
        DrawRect( dst, track, trackBorder );

        const int32_t innerH = track.height - 2;
        const int32_t thumbH = std::clamp<int32_t>( innerH * viewSize / contentSize, 14, innerH );
        const int32_t travel = std::max<int32_t>( 0, innerH - thumbH );
        const int32_t clampedScroll = std::clamp<int32_t>( scrollPos, 0, maxScroll );
        const int32_t thumbY = track.y + 1 + ( travel * clampedScroll ) / maxScroll;

        Fill( dst, track.x + 1, thumbY, track.width - 2, thumbH, thumbFill );
        DrawLine( dst, { track.x + 1, thumbY }, { track.x + track.width - 2, thumbY }, thumbHighlight );
    }

    void draw3DSButtonText( const std::string & label, Image & dst, const int32_t padX, const int32_t offsetY, const uint8_t inkColor, const uint8_t embossColor,
                            const bool emboss )
    {
        if ( label.empty() || dst.empty() || dst.width() <= padX * 2 || dst.height() <= 4 ) {
            return;
        }

        const int32_t textW = std::max<int32_t>( 1, dst.width() - padX * 2 );
        const int32_t maxH = std::max<int32_t>( 1, dst.height() - 4 );
        Text text( label, FontType::normalWhite() );
        if ( text.height( textW ) > maxH ) {
            text.set( label, FontType::smallWhite() );
        }
        if ( text.height( textW ) > maxH ) {
            text.fitToArea( textW, maxH );
        }

        const int32_t textH = std::max<int32_t>( 1, text.height( textW ) );
        Image mask( textW, textH );
        mask.reset();
        text.draw( 0, 0, textW, mask );

        const int32_t baseX = padX;
        const int32_t baseY = std::max<int32_t>( 1, ( dst.height() - textH ) / 2 + offsetY );
        const uint8_t * maskTr = mask.transform();
        uint8_t * dstPixels = dst.image();
        const int32_t dstW = dst.width();
        const int32_t dstH = dst.height();

        if ( emboss ) {
            for ( int32_t y = 0; y < textH; ++y ) {
                const int32_t dy = baseY + y + 1;
                if ( dy < 0 || dy >= dstH ) {
                    continue;
                }
                for ( int32_t x = 0; x < textW; ++x ) {
                    if ( maskTr[static_cast<size_t>( y ) * textW + x] == 0 ) {
                        const int32_t dx = baseX + x + 1;
                        if ( dx >= 0 && dx < dstW ) {
                            dstPixels[static_cast<size_t>( dy ) * dstW + dx] = embossColor;
                        }
                    }
                }
            }
        }

        for ( int32_t y = 0; y < textH; ++y ) {
            const int32_t dy = baseY + y;
            if ( dy < 0 || dy >= dstH ) {
                continue;
            }
            for ( int32_t x = 0; x < textW; ++x ) {
                if ( maskTr[static_cast<size_t>( y ) * textW + x] == 0 ) {
                    const int32_t dx = baseX + x;
                    if ( dx >= 0 && dx < dstW ) {
                        dstPixels[static_cast<size_t>( dy ) * dstW + dx] = inkColor;
                    }
                }
            }
        }
    }

    void make3DSButtonSprites( const std::string & label, const int32_t width, const int32_t height, Sprite & outDefault, Sprite & outFocused, Sprite & outPressed,
                               Sprite & outDisabled )
    {
        outDefault = artwork( threeDSUIAssets::button_default, width, height, 8 );
        outFocused = artwork( threeDSUIAssets::button_focused, width, height, 8 );
        outPressed = artwork( threeDSUIAssets::button_pressed, width, height, 8 );
        outDisabled = artwork( threeDSUIAssets::button_disabled, width, height, 8 );

        static const uint8_t inkColor = GetColorId( 42, 22, 10 );
        static const uint8_t focusInk = GetColorId( 32, 16, 6 );
        static const uint8_t embossColor = GetColorId( 248, 238, 220 );
        static const uint8_t disabledInk = GetColorId( 82, 76, 70 );

        const int32_t pad = ( width < 60 ) ? 2 : ( width < 90 ? 4 : 8 );
        const int32_t focusPad = ( width < 60 ) ? 3 : ( width < 90 ? 5 : 10 );
        draw3DSButtonText( label, outDefault, pad, 0, inkColor, embossColor, true );
        draw3DSButtonText( label, outFocused, focusPad, 0, focusInk, embossColor, true );
        draw3DSButtonText( label, outPressed, pad, 1, inkColor, embossColor, false );
        draw3DSButtonText( label, outDisabled, pad, 0, disabledInk, embossColor, false );
    }

    ButtonSprite make3DSButton( const std::string & label, const Rect & area )
    {
        Sprite released;
        Sprite focused;
        Sprite pressed;
        Sprite disabled;
        make3DSButtonSprites( label, area.width, area.height, released, focused, pressed, disabled );
        ButtonSprite button( area.x, area.y, std::move( released ), std::move( pressed ), std::move( disabled ) );
        button.setFocusedSprite( std::move( focused ) );
        return button;
    }

    void drawFittedSprite3DS( const Image & src, Image & dst, const Rect & area )
    {
        if ( src.empty() || src.width() <= 0 || src.height() <= 0 || area.width <= 0 || area.height <= 0 ) {
            return;
        }

        int32_t cropX = 0;
        int32_t cropY = 0;
        int32_t cropW = src.width();
        int32_t cropH = src.height();

        // Trim transparent padding and discard isolated stray 1-2px ICN artifacts (e.g. ranged projectile dots)
        // separated from the dense main creature body by a >= 6px empty gap.
        if ( !src.singleLayer() ) {
            const uint8_t * tr = src.transform();
            const int32_t w = src.width();
            const int32_t h = src.height();
            std::vector<int32_t> colCounts( w, 0 );
            std::vector<int32_t> rowCounts( h, 0 );
            for ( int32_t y = 0; y < h; ++y ) {
                const uint8_t * row = tr + static_cast<size_t>( y ) * w;
                for ( int32_t x = 0; x < w; ++x ) {
                    if ( row[x] != 1 ) {
                        ++colCounts[x];
                        ++rowCounts[y];
                    }
                }
            }
            const auto findCoreSpan = []( const std::vector<int32_t> & counts ) -> std::pair<int32_t, int32_t> {
                const int32_t n = static_cast<int32_t>( counts.size() );
                int32_t peakIdx = 0;
                for ( int32_t i = 1; i < n; ++i ) {
                    if ( counts[i] > counts[peakIdx] ) {
                        peakIdx = i;
                    }
                }
                if ( counts[peakIdx] == 0 ) {
                    return { 0, n - 1 };
                }
                int32_t lo = peakIdx;
                int32_t gap = 0;
                for ( int32_t i = peakIdx - 1; i >= 0; --i ) {
                    if ( counts[i] > 0 ) {
                        if ( gap >= 6 && counts[i] <= 3 ) {
                            break;
                        }
                        lo = i;
                        gap = 0;
                    }
                    else {
                        ++gap;
                    }
                }
                int32_t hi = peakIdx;
                gap = 0;
                for ( int32_t i = peakIdx + 1; i < n; ++i ) {
                    if ( counts[i] > 0 ) {
                        if ( gap >= 6 && counts[i] <= 3 ) {
                            break;
                        }
                        hi = i;
                        gap = 0;
                    }
                    else {
                        ++gap;
                    }
                }
                return { lo, hi };
            };

            const auto [minX, maxX] = findCoreSpan( colCounts );
            const auto [minY, maxY] = findCoreSpan( rowCounts );
            cropX = minX;
            cropY = minY;
            cropW = std::max<int32_t>( 1, maxX - minX + 1 );
            cropH = std::max<int32_t>( 1, maxY - minY + 1 );
        }

        const Sprite cropped = ( cropX == 0 && cropY == 0 && cropW == src.width() && cropH == src.height() ) ? Sprite() : Crop( src, cropX, cropY, cropW, cropH );
        const Image & drawSrc = cropped.empty() ? src : static_cast<const Image &>( cropped );

        if ( drawSrc.width() <= area.width && drawSrc.height() <= area.height ) {
            Blit( drawSrc, dst, area.x + ( area.width - drawSrc.width() ) / 2, area.y + ( area.height - drawSrc.height() ) / 2 );
            return;
        }

        const double scale = std::min( static_cast<double>( area.width ) / drawSrc.width(), static_cast<double>( area.height ) / drawSrc.height() );
        const int32_t dw = std::max<int32_t>( 1, static_cast<int32_t>( drawSrc.width() * scale ) );
        const int32_t dh = std::max<int32_t>( 1, static_cast<int32_t>( drawSrc.height() * scale ) );
        Image scaled( dw, dh );
        scaled.reset();
        Resize( drawSrc, scaled );
        Blit( scaled, dst, area.x + ( area.width - dw ) / 2, area.y + ( area.height - dh ) / 2 );
    }

    int show3DSMenu( const std::string & title, const std::vector<std::string> & labels, const std::vector<bool> & enabled, const bool cancel,
                     const std::string & information, const int initialSelection, const std::function<std::string( int )> & infoForIndex,
                     const bool allowXAction, int * outSelectedIndex )
    {
        const bool hasTopInfo = !information.empty() || static_cast<bool>( infoForIndex );
        const Scope3DSNativeDialog scope( hasTopInfo );
        set3DSDialogDimBackground( false );
        set3DSDialogCancelable( cancel );
        set3DSDialogCustomNav( true );

        auto & display = Display::instance();
        const Rect infoRoi{ 28, 54, 336, 152 };
        std::string activeInfo;
        Text infoText( {}, FontType::normalWhite() );
        int32_t infoTotalH = 0;
        int32_t maximumInfoScroll = 0;
        double infoScroll = 0.0;
        if ( hasTopInfo ) {
            draw3DSPanel( { 10, 10, 380, 220 }, title );
        }
        ImageRestorer infoBackground( display, 26, 52, 352, 156 );
        const auto drawInformation = [&]() {
            if ( !hasTopInfo ) {
                return;
            }
            infoBackground.restore();
            if ( activeInfo.empty() ) {
                return;
            }
            const int32_t scrollPx = static_cast<int32_t>( std::lround( infoScroll ) );
            infoText.drawInRoi( infoRoi.x, infoRoi.y - scrollPx, infoRoi.width, display, infoRoi );
            if ( maximumInfoScroll > 0 ) {
                draw3DSScrollbar( display, { 370, infoRoi.y, 6, infoRoi.height }, scrollPx, maximumInfoScroll, infoRoi.height, infoTotalH );
            }
        };

        draw3DSPanel( { 0, 240, 320, 240 }, title );

        const bool scrollable = labels.size() > 5;
        const int32_t listX = 18;
        const int32_t listY = 276;
        const int32_t listW = scrollable ? 274 : 284;
        const int32_t listH = 186;
        const int32_t btnH = labels.size() <= 4 ? 38 : 32;
        const int32_t gap = labels.size() <= 4 ? 6 : 5;
        const int32_t pitch = btnH + gap;
        const int32_t totalContentH = labels.empty() ? 0 : static_cast<int32_t>( labels.size() ) * btnH + static_cast<int32_t>( labels.size() - 1 ) * gap;
        const int32_t topPad = scrollable ? 0 : std::max<int32_t>( 0, ( listH - totalContentH ) / 2 );
        const int32_t maxScroll = std::max<int32_t>( 0, totalContentH - listH );

        struct MenuItem
        {
            std::string label;
            bool isEnabled{ true };
            bool built{ false };
            Sprite def;
            Sprite foc;
            Sprite prs;
            Sprite dis;
        };
        std::vector<MenuItem> items( labels.size() );
        for ( size_t i = 0; i < labels.size(); ++i ) {
            items[i].label = labels[i];
            items[i].isEnabled = ( i >= enabled.size() ) || enabled[i];
        }
        const auto ensureSprites = [&]( const size_t idx ) {
            auto & item = items[idx];
            if ( !item.built ) {
                make3DSButtonSprites( item.label, listW, btnH, item.def, item.foc, item.prs, item.dis );
                item.built = true;
            }
        };

        int selectedIndex = -1;
        if ( !items.empty() ) {
            const int start = std::clamp<int>( initialSelection, 0, static_cast<int>( items.size() ) - 1 );
            if ( items[start].isEnabled ) {
                selectedIndex = start;
            }
            else {
                for ( size_t i = 0; i < items.size(); ++i ) {
                    if ( items[i].isEnabled ) {
                        selectedIndex = static_cast<int>( i );
                        break;
                    }
                }
            }
        }

        double targetScroll = 0.0;
        const auto ensureSelectedVisible = [&]( const int idx ) {
            if ( idx < 0 || maxScroll <= 0 ) {
                return;
            }
            const int32_t itemTop = topPad + idx * pitch;
            const int32_t itemBottom = itemTop + btnH;
            const int32_t pad = 10;
            if ( itemTop - pad < targetScroll ) {
                targetScroll = std::max<double>( 0.0, static_cast<double>( itemTop - pad ) );
            }
            else if ( itemBottom + pad > targetScroll + listH ) {
                targetScroll = std::min<double>( static_cast<double>( maxScroll ), static_cast<double>( itemBottom + pad - listH ) );
            }
        };
        ensureSelectedVisible( selectedIndex );
        double currentScroll = targetScroll;
        int lastDrawnInfoScroll = -1;
        const auto updateTopInfo = [&]() {
            if ( !hasTopInfo ) {
                return;
            }
            activeInfo = ( infoForIndex && selectedIndex >= 0 ) ? infoForIndex( selectedIndex ) : information;
            infoText.set( activeInfo, FontType::normalWhite() );
            infoTotalH = activeInfo.empty() ? 0 : infoText.height( infoRoi.width );
            maximumInfoScroll = activeInfo.empty() ? 0 : std::max<int32_t>( 0, infoTotalH - infoRoi.height );
            infoScroll = 0.0;
            lastDrawnInfoScroll = -1;
        };
        updateTopInfo();
        drawInformation();
        lastDrawnInfoScroll = 0;

        ImageRestorer listBackground( display, listX, listY, 286, listH );
        Image listBuffer( listW, listH );
        listBuffer._disableTransformLayer();

        int pressedIndex = -1;
        const auto redrawList = [&]() {
            listBackground.restore();
            if ( items.empty() ) {
                return;
            }
            Copy( display, listX, listY, listBuffer, 0, 0, listW, listH );
            const int32_t scrollPx = static_cast<int32_t>( std::lround( currentScroll ) );
            for ( size_t i = 0; i < items.size(); ++i ) {
                const int32_t iy = topPad + static_cast<int32_t>( i ) * pitch - scrollPx;
                if ( iy + btnH <= 0 || iy >= listH ) {
                    continue;
                }
                ensureSprites( i );
                const Sprite & spr = !items[i].isEnabled                         ? items[i].dis
                                     : ( static_cast<int>( i ) == pressedIndex )  ? items[i].prs
                                     : ( static_cast<int>( i ) == selectedIndex ) ? items[i].foc
                                                                                  : items[i].def;
                const int32_t srcY = iy < 0 ? -iy : 0;
                const int32_t dstY = std::max<int32_t>( 0, iy );
                const int32_t drawH = std::min<int32_t>( btnH - srcY, listH - dstY );
                if ( drawH > 0 ) {
                    Copy( spr, 0, srcY, listBuffer, 0, dstY, listW, drawH );
                }
            }
            Copy( listBuffer, 0, 0, display, listX, listY, listW, listH );
            if ( maxScroll > 0 ) {
                draw3DSScrollbar( display, { 296, listY, 6, listH }, scrollPx, maxScroll, listH, totalContentH );
            }
        };
        redrawList();
        display.render();

        const auto findNextEnabled = [&]( const int from, const int step ) -> int {
            if ( items.empty() || from < 0 ) {
                return from;
            }
            const int count = static_cast<int>( items.size() );
            int idx = from;
            for ( int k = 0; k < count; ++k ) {
                idx = ( idx + step + count ) % count;
                if ( items[idx].isEnabled ) {
                    return idx;
                }
            }
            return from;
        };

        const auto hitTestItem = [&]( const Point & p ) -> int {
            if ( p.x < listX || p.x >= listX + listW || p.y < listY || p.y >= listY + listH ) {
                return -1;
            }
            const int32_t scrollPx = static_cast<int32_t>( std::lround( currentScroll ) );
            const int32_t localY = p.y - listY + scrollPx - topPad;
            if ( localY < 0 ) {
                return -1;
            }
            const int idx = localY / pitch;
            if ( idx < 0 || static_cast<size_t>( idx ) >= items.size() ) {
                return -1;
            }
            if ( localY - idx * pitch >= btnH ) {
                return -1;
            }
            return idx;
        };

        Time frameTimer;
        int prevDir = 0;
        double dirRepeat = 0.0;
        bool touchTracking = false;
        bool touchMoved = false;
        bool tappedAlreadySelected = false;
        int32_t touchStartY = 0;
        int32_t touchLastY = 0;
        int lastDrawnScroll = static_cast<int>( std::lround( currentScroll ) );

        auto & events = LocalEvent::Get();
        while ( events.HandleEvents() ) {
            const double dt = std::clamp( frameTimer.getS(), 0.001, 0.05 );
            frameTimer.reset();
            bool listDirty = false;
            bool infoDirty = false;

#if defined( TARGET_NINTENDO_3DS )
            const uint32_t down = hidKeysDown();
            const uint32_t held = hidKeysHeld();
            circlePosition circle{};
            hidCircleRead( &circle );

            if ( cancel && ( down & ( KEY_B | KEY_SELECT ) ) ) {
                return -1;
            }
            if ( allowXAction && ( down & KEY_X ) ) {
                if ( outSelectedIndex ) {
                    *outSelectedIndex = selectedIndex;
                }
                return -2;
            }
            if ( ( down & ( KEY_A | KEY_START ) ) && selectedIndex >= 0 && items[selectedIndex].isEnabled ) {
                if ( outSelectedIndex ) {
                    *outSelectedIndex = selectedIndex;
                }
                return selectedIndex;
            }

            if ( labels.size() <= 1 && maximumInfoScroll > 0 ) {
                int axis = 0;
                if ( std::abs( circle.dy ) > 20 ) {
                    axis = -circle.dy;
                }
                else if ( held & KEY_DUP ) {
                    axis = -156;
                }
                else if ( held & KEY_DDOWN ) {
                    axis = 156;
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
                    infoScroll = std::clamp<double>( infoScroll + ( axis < 0 ? -speed : speed ) * dt, 0.0, static_cast<double>( maximumInfoScroll ) );
                }
            }
            else {
                if ( maximumInfoScroll > 0 ) {
                    const int lr = static_cast<int>( ( held & KEY_R ) != 0 ) - static_cast<int>( ( held & KEY_L ) != 0 );
                    if ( lr != 0 ) {
                        infoScroll = std::clamp<double>( infoScroll + lr * 180.0 * dt, 0.0, static_cast<double>( maximumInfoScroll ) );
                    }
                }

                const int dpadDir = static_cast<int>( ( held & KEY_DDOWN ) != 0 ) - static_cast<int>( ( held & KEY_DUP ) != 0 );
                const int stickDir = ( circle.dy > 60 ) ? -1 : ( ( circle.dy < -60 ) ? 1 : 0 );
                const int dir = dpadDir ? dpadDir : stickDir;
                if ( dir != 0 ) {
                    dirRepeat += dt;
                    if ( dir != prevDir || dirRepeat >= 0.24 ) {
                        const int nextIdx = findNextEnabled( selectedIndex, dir );
                        if ( nextIdx != selectedIndex ) {
                            selectedIndex = nextIdx;
                            ensureSelectedVisible( selectedIndex );
                            if ( infoForIndex ) {
                                updateTopInfo();
                                infoDirty = true;
                            }
                            listDirty = true;
                        }
                        dirRepeat = ( dir == prevDir ) ? 0.13 : 0.0;
                    }
                }
                else {
                    dirRepeat = 0.0;
                }
                prevDir = dir;
            }
#endif
            if ( cancel && events.isKeyPressed( Key::KEY_ESCAPE ) ) {
                return -1;
            }

#if defined( TARGET_NINTENDO_3DS )
            if ( !touchTracking && ( down & KEY_TOUCH ) ) {
                touchPosition tp{};
                hidTouchRead( &tp );
                const Point touchPt( tp.px, tp.py + 240 );
                if ( touchPt.x >= listX && touchPt.x < listX + listW && touchPt.y >= listY && touchPt.y < listY + listH ) {
                    touchTracking = true;
                    touchMoved = false;
                    tappedAlreadySelected = false;
                    touchStartY = touchPt.y;
                    touchLastY = touchPt.y;
                    const int hit = hitTestItem( touchPt );
                    if ( hit >= 0 && items[hit].isEnabled ) {
                        pressedIndex = hit;
                        tappedAlreadySelected = !infoForIndex || ( hit == selectedIndex );
                        if ( selectedIndex != hit ) {
                            selectedIndex = hit;
                            if ( infoForIndex ) {
                                updateTopInfo();
                                infoDirty = true;
                            }
                        }
                        listDirty = true;
                    }
                }
            }
            else if ( touchTracking ) {
                if ( held & KEY_TOUCH ) {
                    touchPosition tp{};
                    hidTouchRead( &tp );
                    const int32_t touchY = tp.py + 240;
                    if ( std::abs( touchY - touchStartY ) >= 6 ) {
                        touchMoved = true;
                        if ( pressedIndex != -1 ) {
                            pressedIndex = -1;
                            listDirty = true;
                        }
                    }
                    if ( touchMoved && maxScroll > 0 ) {
                        const int32_t dy = touchY - touchLastY;
                        if ( dy != 0 ) {
                            currentScroll = std::clamp<double>( currentScroll - dy, 0.0, static_cast<double>( maxScroll ) );
                            targetScroll = currentScroll;
                            listDirty = true;
                        }
                    }
                    touchLastY = touchY;
                }
                else {
                    const int releaseIdx = ( !touchMoved && tappedAlreadySelected ) ? pressedIndex : -1;
                    touchTracking = false;
                    tappedAlreadySelected = false;
                    if ( pressedIndex != -1 ) {
                        pressedIndex = -1;
                        listDirty = true;
                    }
                    if ( releaseIdx >= 0 && items[releaseIdx].isEnabled ) {
                        if ( outSelectedIndex ) {
                            *outSelectedIndex = releaseIdx;
                        }
                        return releaseIdx;
                    }
                }
            }
#else
            const Point cursorPos = events.getMouseCursorPos();
            if ( events.isMouseLeftButtonPressedInArea( { listX, listY, listW, listH } ) ) {
                touchTracking = true;
                touchMoved = false;
                tappedAlreadySelected = false;
                touchStartY = cursorPos.y;
                touchLastY = cursorPos.y;
                const int hit = hitTestItem( cursorPos );
                if ( hit >= 0 && items[hit].isEnabled ) {
                    pressedIndex = hit;
                    tappedAlreadySelected = !infoForIndex || ( hit == selectedIndex );
                    if ( selectedIndex != hit ) {
                        selectedIndex = hit;
                        if ( infoForIndex ) {
                            updateTopInfo();
                            infoDirty = true;
                        }
                    }
                    listDirty = true;
                }
            }
            else if ( touchTracking ) {
                if ( events.isMouseLeftButtonPressed() ) {
                    if ( std::abs( cursorPos.y - touchStartY ) >= 6 ) {
                        touchMoved = true;
                        if ( pressedIndex != -1 ) {
                            pressedIndex = -1;
                            listDirty = true;
                        }
                    }
                    if ( touchMoved && maxScroll > 0 ) {
                        const int32_t dy = cursorPos.y - touchLastY;
                        if ( dy != 0 ) {
                            currentScroll = std::clamp<double>( currentScroll - dy, 0.0, static_cast<double>( maxScroll ) );
                            targetScroll = currentScroll;
                            listDirty = true;
                        }
                    }
                    touchLastY = cursorPos.y;
                }
                else {
                    const int releaseIdx = ( !touchMoved && tappedAlreadySelected ) ? pressedIndex : -1;
                    touchTracking = false;
                    tappedAlreadySelected = false;
                    if ( pressedIndex != -1 ) {
                        pressedIndex = -1;
                        listDirty = true;
                    }
                    if ( releaseIdx >= 0 && items[releaseIdx].isEnabled ) {
                        if ( outSelectedIndex ) {
                            *outSelectedIndex = releaseIdx;
                        }
                        return releaseIdx;
                    }
                }
            }
#endif

            if ( !touchTracking && std::abs( targetScroll - currentScroll ) > 0.4 ) {
                currentScroll += ( targetScroll - currentScroll ) * std::min( 1.0, dt * 15.0 );
                if ( std::abs( targetScroll - currentScroll ) <= 0.4 ) {
                    currentScroll = targetScroll;
                }
            }

            const int curScrollInt = static_cast<int>( std::lround( currentScroll ) );
            if ( curScrollInt != lastDrawnScroll ) {
                lastDrawnScroll = curScrollInt;
                listDirty = true;
            }
            const int curInfoInt = static_cast<int>( std::lround( infoScroll ) );
            if ( curInfoInt != lastDrawnInfoScroll ) {
                lastDrawnInfoScroll = curInfoInt;
                infoDirty = true;
            }

            if ( infoDirty ) {
                drawInformation();
            }
            if ( listDirty ) {
                redrawList();
            }
            if ( infoDirty || listDirty ) {
                display.render();
            }
        }
        return -1;
    }

    bool show3DSAudioSettings( const bool fromAdventureMap )
    {
        auto & conf = Settings::Get();
        bool changed = false;
        int initialFocus = 0;
        while ( true ) {
            const std::string information = std::string( _( "Music" ) ) + ": " + std::to_string( conf.MusicVolume() ) + "/10\n" + _( "Effects" ) + ": "
                                            + std::to_string( conf.SoundVolume() ) + "/10\n\n" + _( "Select a setting to change it. Volume cycles from 0 (off) to 10." );
            const std::vector<std::string> labels{ _( "Music" ) + std::string( ": " ) + std::to_string( conf.MusicVolume() ),
                                                   _( "Effects" ) + std::string( ": " ) + std::to_string( conf.SoundVolume() ),
                                                   _( "Music Type" ) + std::string( ": " )
                                                       + ( conf.MusicType() == MUSIC_EXTERNAL ? _( "External" ) : _( "MIDI" ) ),
                                                   _( "3D Audio" ) + std::string( ": " ) + ( conf.is3DAudioEnabled() ? _( "On" ) : _( "Off" ) ) };
            const int choice = show3DSMenu( _( "Audio Settings" ), labels, {}, true, information, initialFocus );
            if ( choice < 0 ) {
                return changed;
            }
            initialFocus = choice;
            if ( choice == 0 ) {
                conf.SetMusicVolume( ( conf.MusicVolume() + 1 ) % 11 );
                Music::setVolume( 100 * conf.MusicVolume() / 10 );
            }
            else if ( choice == 1 ) {
                conf.SetSoundVolume( ( conf.SoundVolume() + 1 ) % 11 );
                Mixer::setVolume( 100 * conf.SoundVolume() / 10 );
            }
            else if ( choice == 2 ) {
                int type = conf.MusicType() + 1;
                if ( type == MUSIC_MIDI_EXPANSION && !conf.isPriceOfLoyaltySupported() ) {
                    ++type;
                }
                conf.SetMusicType( type > MUSIC_EXTERNAL ? 0 : type );
                AudioManager::PlayCurrentMusic();
            }
            else {
                conf.set3DAudio( !conf.is3DAudioEnabled() );
                if ( fromAdventureMap ) {
                    Game::EnvironmentSoundMixer();
                }
            }
            changed = true;
        }
    }

    void show3DSSettings( const bool fromAdventureMap )
    {
        auto & conf = Settings::Get();
        int initialFocus = 0;
        bool changed = false;
        while ( true ) {
            const std::string & lang = conf.getGameLanguage().empty() ? std::string( _( "English" ) ) : conf.getGameLanguage();
            const std::string battleState
                = conf.BattleAutoResolve() ? ( conf.BattleAutoSpellcast() ? _( "Auto" ) : _( "Auto (No Spells)" ) ) : _( "Manual" );
            const std::vector<std::string> labels{
                _( "Language" ) + std::string( ": " ) + lang,
                _( "Audio Settings" ),
                _( "Controls" ),
                _( "Interface" ) + std::string( ": " )
                    + ( conf.getInterfaceType() == InterfaceType::DYNAMIC ? _( "Auto" )
                        : conf.getInterfaceType() == InterfaceType::EVIL  ? _( "Evil" )
                                                                          : _( "Good" ) ),
                _( "Cursor" ) + std::string( ": " ) + ( conf.isMonochromeCursorEnabled() ? _( "Black & White" ) : _( "Color" ) ),
                _( "Text Support Mode" ) + std::string( ": " ) + ( conf.isTextSupportModeEnabled() ? _( "On" ) : _( "Off" ) ),
                _( "Hero Speed" ) + std::string( ": " ) + std::to_string( conf.HeroesMoveSpeed() ),
                _( "Enemy Speed" ) + std::string( ": " ) + std::to_string( conf.AIMoveSpeed() ),
                _( "Battles" ) + std::string( ": " ) + battleState,
                _( "Battle Speed" ) + std::string( ": " ) + std::to_string( conf.BattleSpeed() ),
                _( "Grid" ) + std::string( ": " ) + ( conf.BattleShowGrid() ? _( "On" ) : _( "Off" ) ),
                _( "Damage Info" ) + std::string( ": " ) + ( conf.isBattleShowDamageInfoEnabled() ? _( "On" ) : _( "Off" ) ),
            };
            const std::string information
                = std::string( _( "Choose a setting on the lower screen. Scroll smoothly with the Circle Pad or D-pad, press A to confirm, B to go back." ) )
                  + "\n\n" + _( "Language" ) + ": " + lang + " | " + _( "Hero Speed" ) + ": " + std::to_string( conf.HeroesMoveSpeed() ) + "/10 | "
                  + _( "Enemy Speed" ) + ": " + std::to_string( conf.AIMoveSpeed() ) + "/10\n" + _( "Battles" ) + ": " + battleState + " | " + _( "Battle Speed" )
                  + ": " + std::to_string( conf.BattleSpeed() );
            const int choice = show3DSMenu( _( "Settings" ), labels, {}, true, information, initialFocus );
            if ( choice < 0 ) {
                break;
            }
            initialFocus = choice;
            switch ( choice ) {
            case 0: {
                const auto languages = getSupportedLanguages();
                if ( !languages.empty() ) {
                    std::vector<std::string> languageLabels;
                    languageLabels.reserve( languages.size() );
                    int langInitial = 0;
                    for ( size_t i = 0; i < languages.size(); ++i ) {
                        const std::string abbr = getLanguageAbbreviation( languages[i] );
                        if ( abbr == conf.getGameLanguage() ) {
                            langInitial = static_cast<int>( i );
                        }
                        languageLabels.emplace_back( abbr.empty() ? std::string( _( "English" ) ) : abbr );
                    }
                    const int selection = show3DSMenu( _( "Language" ), languageLabels, {}, true, _( "Select the game language." ), langInitial );
                    if ( selection >= 0 ) {
                        conf.setGameLanguage( getLanguageAbbreviation( languages[selection] ) );
                        changed = true;
                    }
                }
                break;
            }
            case 1:
                changed |= show3DSAudioSettings( fromAdventureMap );
                break;
            case 2:
                show3DSMenu(
                    _( "Controls" ), { _( "Okay" ) }, {}, true,
                    _( "Circle Pad: pointer / scroll text; D-pad: pan / menu; A: confirm; B: back; R: inspect.\nWorld: Y Hero, L Town, X End Turn, Select File, ZL/L+A Move, ZR/L+Y Kingdom, L+X Spell, L+B Adventure, L+Select QuickSave.\nCastle: Circle Pad moves seamlessly between top buildings and bottom army slots; X Build, Y Well, L Town, Select Menu.\nBattle: 3D Depth Slider zooms view (1:1 to full field); Hold B Fine Aim; L Side, X Spell, Y Skip, Select Menu." ) );
                break;
            case 3:
                conf.switchToNextInterfaceType();
                changed = true;
                break;
            case 4:
                conf.setMonochromeCursor( !conf.isMonochromeCursorEnabled() );
                changed = true;
                break;
            case 5:
                conf.setTextSupportMode( !conf.isTextSupportModeEnabled() );
                changed = true;
                break;
            case 6:
                conf.SetHeroesMoveSpeed( ( conf.HeroesMoveSpeed() + 1 ) % 11 );
                Game::UpdateGameSpeed();
                changed = true;
                break;
            case 7:
                conf.SetAIMoveSpeed( ( conf.AIMoveSpeed() + 1 ) % 11 );
                Game::UpdateGameSpeed();
                changed = true;
                break;
            case 8:
                if ( !conf.BattleAutoResolve() ) {
                    conf.setBattleAutoResolve( true );
                    conf.setBattleAutoSpellcast( true );
                }
                else if ( conf.BattleAutoSpellcast() ) {
                    conf.setBattleAutoSpellcast( false );
                }
                else {
                    conf.setBattleAutoResolve( false );
                }
                Game::UpdateGameSpeed();
                changed = true;
                break;
            case 9:
                conf.SetBattleSpeed( conf.BattleSpeed() % 10 + 1 );
                Game::UpdateGameSpeed();
                changed = true;
                break;
            case 10:
                conf.SetBattleGrid( !conf.BattleShowGrid() );
                changed = true;
                break;
            case 11:
                conf.setBattleDamageInfo( !conf.isBattleShowDamageInfoEnabled() );
                changed = true;
                break;
            default:
                break;
            }
        }
        if ( changed ) {
            conf.Save( Settings::configFileName );
        }
    }
}
