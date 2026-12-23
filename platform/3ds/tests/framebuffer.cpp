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
#include <cassert>
#include <vector>

#include "../../../src/engine/framebuffer_3ds.h"

namespace
{
    uint32_t pixel( const std::vector<uint8_t> & buffer, int x, int y )
    {
        const size_t i = 1 + static_cast<size_t>( x * 240 + 239 - y ) * 3;
        return buffer[i] | ( uint32_t( buffer[i + 1] ) << 8 ) | ( uint32_t( buffer[i + 2] ) << 16 );
    }
    uint16_t pixel565( const std::vector<uint16_t> & buffer, int x, int y )
    {
        return buffer[1 + static_cast<size_t>( x * 240 + 239 - y )];
    }
}
int main()
{
    using namespace fheroes2::threeDS;
    std::vector<uint8_t> image( 640 * 480, 1 );
    for ( int y = 240; y < 480; ++y )
        std::fill( image.begin() + y * 640, image.begin() + ( y + 1 ) * 640, 2 );
    image[239 * 640 + 399] = 3;
    image[479 * 640 + 319] = 4;
    std::array<uint32_t, 256> palette{};
    palette[1] = 0x123456;
    palette[2] = 0xABCDEF;
    palette[3] = 0x010203;
    palette[4] = 0x987654;
    std::vector<uint8_t> top( topFramebufferBytes + 2, 0xA5 ), bottom( bottomFramebufferBytes + 2, 0xA5 );
    const auto render = [&]( const uint8_t * input, int width, int height, bool adventure ) {
        renderFramebuffers( input, width, height, palette, top.data() + 1, bottom.data() + 1, adventure );
        assert( top.front() == 0xA5 && top.back() == 0xA5 && bottom.front() == 0xA5 && bottom.back() == 0xA5 );
    };
    render( image.data(), 640, 480, true );
    assert( pixel( top, 0, 0 ) == 0x123456 && pixel( top, 399, 239 ) == 0x010203 );
    assert( pixel( bottom, 0, 0 ) == 0xABCDEF && pixel( bottom, 319, 239 ) == 0x987654 );
    // A cycling remap is applied by the engine before presentation.
    palette[1] = 0x112233;
    render( image.data(), 640, 480, false );
    assert( pixel( top, 39, 0 ) == 0 && pixel( top, 360, 239 ) == 0 );
    assert( pixel( top, 40, 0 ) == 0x112233 && pixel( top, 359, 239 ) == 0xABCDEF );
    // Menus and modal content must not be duplicated onto the lower display.
    assert( pixel( bottom, 0, 0 ) == 0 && pixel( bottom, 319, 239 ) == 0 );

    // Reproduce an adventure canvas whose hidden area retains a red main menu.
    // Opening a dialog must use only the visible map for its background and
    // preserve the native lower dashboard independently of dialog content.
    std::vector<uint8_t> adventureImage( 640 * 480, 5 );
    palette[5] = 0xFF0000;
    for ( int y = 0; y < 240; ++y )
        std::fill( adventureImage.begin() + y * 640, adventureImage.begin() + y * 640 + 400, 1 );
    for ( int y = 240; y < 480; ++y )
        std::fill( adventureImage.begin() + y * 640, adventureImage.begin() + y * 640 + 320, 2 );
    std::vector<uint8_t> modal( adventureImage.size() );
    prepareModalCanvas( adventureImage.data(), modal.data(), 640, 480 );
    assert( std::all_of( modal.begin(), modal.end(), []( uint8_t value ) { return value == 1; } ) );
    // Dialog pixels may overwrite the native dashboard coordinates on the
    // shared canvas; the snapshot must still be what the lower screen shows.
    modal[300 * 640 + 100] = 3;
    renderFramebuffers( modal.data(), 640, 480, palette, top.data() + 1, bottom.data() + 1, false, adventureImage.data() );
    assert( pixel( top, 90, 150 ) == 0x010203 );
    assert( pixel( bottom, 100, 60 ) == 0xABCDEF );
    assert( pixel( top, 359, 239 ) == 0x112233 );
    // Closing the dialog restores the original native split rather than
    // leaving the enlarged background or dialog pixels on either screen.
    render( adventureImage.data(), 640, 480, true );
    assert( pixel( top, 100, 60 ) == 0x112233 && pixel( bottom, 100, 60 ) == 0xABCDEF );
    const uint8_t tiny[] = { 3, 4, 2, 1 };
    render( tiny, 2, 2, true );
    assert( pixel( top, 1, 0 ) == 0x987654 && pixel( top, 2, 0 ) == 0 && pixel( bottom, 0, 0 ) == 0 );
    render( nullptr, 0, 0, false );
    assert( pixel( top, 40, 0 ) == 0 && pixel( bottom, 0, 0 ) == 0 );

    // Castle main split: 640x256 panorama stretches across the 400x240 top screen,
    // while 552x204 army/portraits strip maps above a 320x48 native footer.
    std::vector<uint8_t> footer( 320 * 48, 3 );
    const CastleFrame castleMain{ true, false, false, footer.data(), 320, 48 };
    renderFramebuffers( image.data(), 640, 480, palette, top.data() + 1, bottom.data() + 1, false, nullptr, nullptr, nullptr, &castleMain );
    assert( pixel( top, 0, 0 ) == 0x112233 && pixel( top, 399, 239 ) == 0xABCDEF );
    assert( pixel( bottom, 0, 0 ) == 0xABCDEF && pixel( bottom, 319, 191 ) == 0xABCDEF );
    assert( pixel( bottom, 0, 192 ) == 0x010203 && pixel( bottom, 319, 239 ) == 0x010203 );

    // Castle sub-screen: 640x480 canvas scales across top 400x240 without duplicating onto bottom.
    const CastleFrame castleSub{ false, true, false, nullptr, 0, 0 };
    renderFramebuffers( image.data(), 640, 480, palette, top.data() + 1, bottom.data() + 1, false, nullptr, nullptr, nullptr, &castleSub );
    assert( pixel( top, 0, 0 ) == 0x112233 && pixel( top, 399, 239 ) == 0xABCDEF );
    assert( pixel( bottom, 0, 0 ) == 0 && pixel( bottom, 319, 239 ) == 0 );

    // Castle main banner stamps crisp 1:1 pixels onto top screen after panorama scaling.
    std::vector<uint8_t> banner( 10 * 4, 3 );
    const CastleFrame castleBanner{ true, false, false, footer.data(), 320, 48, banner.data(), 10, 4, 195, 218 };
    renderFramebuffers( image.data(), 640, 480, palette, top.data() + 1, bottom.data() + 1, false, nullptr, nullptr, nullptr, &castleBanner );
    assert( pixel( top, 195, 218 ) == 0x010203 && pixel( top, 204, 221 ) == 0x010203 );

    // Castle native dual (Build Pen): 400x240 top 1:1 from y=[0..239] and 320x240 bottom 1:1 from y=[240..479].
    std::vector<uint8_t> dualImage( 640 * 480, 1 );
    dualImage[239 * 640 + 399] = 3;
    dualImage[240 * 640 + 0] = 2;
    dualImage[479 * 640 + 319] = 3;
    const CastleFrame castleDual{ false, false, true, nullptr, 0, 0 };
    renderFramebuffers( dualImage.data(), 640, 480, palette, top.data() + 1, bottom.data() + 1, false, nullptr, nullptr, nullptr, &castleDual );
    assert( pixel( top, 0, 0 ) == 0x112233 && pixel( top, 399, 239 ) == 0x010203 );
    assert( pixel( bottom, 0, 0 ) == 0xABCDEF && pixel( bottom, 319, 239 ) == 0x010203 );

    // Scaled indexed snapshot captures the 400x240 region cleanly.
    std::vector<uint8_t> scaled( 400 * 240, 0 );
    copyScaledIndexed( image.data(), 640, 480, 0, 0, 640, 256, scaled.data() );
    assert( scaled.front() == 1 && scaled[239 * 400 + 399] == 2 );

    // Battle split: top-only battlefield with 3D slider zoom + dedicated 320x240 bottom panel (no duplication).
    std::vector<uint8_t> battleImage( 640 * 480, 1 );
    battleImage[40 * 640 + 120] = 3;
    battleImage[434 * 640 + 638] = 2;
    battleImage[434 * 640 + 639] = 2;
    battleImage[435 * 640 + 638] = 2;
    battleImage[435 * 640 + 639] = 2;
    std::vector<uint8_t> battleBottom( 320 * 240, 2 );
    battleBottom[120 * 320 + 160] = 3;

    const BattleFrame battle1x{ true, 120, 40, 436, 44, nullptr, 0.0f, battleBottom.data() };
    renderFramebuffers( battleImage.data(), 640, 480, palette, top.data() + 1, bottom.data() + 1, false, nullptr, &battle1x );
    assert( pixel( top, 0, 0 ) == 0x010203 && pixel( bottom, 0, 0 ) == 0xABCDEF && pixel( bottom, 160, 120 ) == 0x010203 );

    const BattleFrame battleFull{ true, 120, 40, 436, 44, nullptr, 1.0f, nullptr };
    renderFramebuffers( battleImage.data(), 640, 480, palette, top.data() + 1, bottom.data() + 1, false, nullptr, &battleFull );
    assert( pixel( top, 399, 239 ) == 0xABCDEF && pixel( bottom, 0, 0 ) == 0 && pixel( bottom, 10, 10 ) == 0 );

    int vx = 0, vy = 0, vw = 0, vh = 0;
    computeBattleViewport( 120, 40, 436, 0.5f, vx, vy, vw, vh );
    assert( vw > 400 && vw < 640 && vh > 240 && vh < 436 );

    // Video mode: top shows cropped video and bottom renders fixed-RGB subtitles (never video duplication).
    std::vector<uint8_t> videoMask( 320 * 240, 0 );
    videoMask[200 * 320 + 160] = 1;
    videoMask[201 * 320 + 160] = 3;
    const VideoFrame videoFrame{ true, 0, 0, 640, 480, videoMask.data() };
    renderFramebuffers( image.data(), 640, 480, palette, top.data() + 1, bottom.data() + 1, false, nullptr, nullptr, nullptr, nullptr, &videoFrame );
    assert( pixel( top, 39, 0 ) == 0 && pixel( top, 40, 0 ) == 0x112233 && pixel( bottom, 10, 10 ) == 0 );
    assert( pixel( bottom, 160, 200 ) == 0xFFFFFF && pixel( bottom, 160, 201 ) == 0xFFD966 );

    // Adventure mode: semi-transparent black strip dims pixels behind resource icons and preserves crisp icon pixels.
    std::vector<uint8_t> overlayPixels( 400 * 18, 3 );
    std::vector<uint8_t> overlayTr( 400 * 18, 1 );
    overlayTr[5] = 0;
    const AdventureOverlay advOverlay{ overlayPixels.data(), overlayTr.data(), 400, 18 };
    renderFramebuffers( adventureImage.data(), 640, 480, palette, top.data() + 1, bottom.data() + 1, true, nullptr, nullptr, nullptr, nullptr, nullptr, &advOverlay );
    assert( pixel( top, 5, 0 ) == 0x010203 && pixel( top, 10, 10 ) != 0x112233 && pixel( top, 10, 30 ) == 0x112233 );

    // Native 1:1 cursor draws crisply onto top or bottom framebuffer.
    const uint8_t curPx[4] = { 3, 2, 2, 3 };
    const uint8_t curTr[4] = { 0, 0, 1, 0 };
    const NativeCursor nativeCur{ true, false, 20, 30, curPx, curTr, 2, 2, 0, 0 };
    renderFramebuffers( dualImage.data(), 640, 480, palette, top.data() + 1, bottom.data() + 1, false, nullptr, nullptr, nullptr, &castleDual, nullptr, nullptr, &nativeCur );
    assert( pixel( top, 20, 30 ) == 0x010203 && pixel( top, 21, 30 ) == 0xABCDEF );

    // === RGB565 fast path tests (dirty 0xA55A buffers prove zero-waste clearing leaks no stale pixels) ===
    const auto pal565 = makePalette565( palette );
    const uint16_t c1 = pal565.normal[1];
    const uint16_t c2 = pal565.normal[2];
    const uint16_t c3 = pal565.normal[3];
    const uint16_t c4 = pal565.normal[4];
    std::vector<uint16_t> top565( topFramebufferPixels + 2, 0xA55A );
    std::vector<uint16_t> bot565( bottomFramebufferPixels + 2, 0xA55A );
    const auto dirtyBuffers = [&]() {
        std::fill( top565.begin() + 1, top565.end() - 1, uint16_t{ 0x5AA5 } );
        std::fill( bot565.begin() + 1, bot565.end() - 1, uint16_t{ 0x5AA5 } );
        top565.front() = top565.back() = bot565.front() = bot565.back() = 0xA55A;
    };
    const auto checkCanaries = [&]() {
        assert( top565.front() == 0xA55A && top565.back() == 0xA55A && bot565.front() == 0xA55A && bot565.back() == 0xA55A );
    };

    // Adventure 1:1 split (full canvas, unaligned +1 pointer).
    dirtyBuffers();
    renderFramebuffers565( image.data(), 640, 480, pal565, top565.data() + 1, bot565.data() + 1, true );
    checkCanaries();
    assert( pixel565( top565, 0, 0 ) == c1 && pixel565( top565, 399, 239 ) == c3 );
    assert( pixel565( bot565, 0, 0 ) == c2 && pixel565( bot565, 319, 239 ) == c4 );

    // Standard modal without snapshot (letterboxed top, clean black bottom).
    dirtyBuffers();
    renderFramebuffers565( image.data(), 640, 480, pal565, top565.data() + 1, bot565.data() + 1, false );
    checkCanaries();
    assert( pixel565( top565, 39, 0 ) == 0 && pixel565( top565, 360, 239 ) == 0 );
    assert( pixel565( top565, 40, 0 ) == c1 && pixel565( top565, 359, 239 ) == c2 );
    assert( pixel565( bot565, 0, 0 ) == 0 && pixel565( bot565, 319, 239 ) == 0 );

    // Standard modal with adventure snapshot preserved on bottom.
    dirtyBuffers();
    renderFramebuffers565( modal.data(), 640, 480, pal565, top565.data() + 1, bot565.data() + 1, false, adventureImage.data() );
    checkCanaries();
    assert( pixel565( top565, 90, 150 ) == c3 && pixel565( bot565, 100, 60 ) == c2 );

    // Dialog with frozenTop + dimBackground (both topOverlay=false and topOverlay=true).
    std::vector<uint8_t> frozenTop( 400 * 240, 1 );
    frozenTop[120 * 400 + 200] = 3;
    const DialogFrame dlgFrozen{ frozenTop.data(), false, 0, 240, 0, 0, 0, 0, true };
    dirtyBuffers();
    renderFramebuffers565( image.data(), 640, 480, pal565, top565.data() + 1, bot565.data() + 1, false, nullptr, nullptr, &dlgFrozen );
    checkCanaries();
    assert( pixel565( top565, 10, 10 ) == pal565.dim55[1] && pixel565( top565, 200, 120 ) == pal565.dim55[3] );
    assert( pixel565( bot565, 0, 0 ) == c2 && pixel565( bot565, 319, 239 ) == c4 );

    const DialogFrame dlgOverlay{ frozenTop.data(), true, 0, 240, 0, 0, 0, 0, true };
    dirtyBuffers();
    renderFramebuffers565( image.data(), 640, 480, pal565, top565.data() + 1, bot565.data() + 1, false, nullptr, nullptr, &dlgOverlay );
    checkCanaries();
    assert( pixel565( top565, 5, 5 ) == pal565.dim55[1] && pixel565( top565, 20, 20 ) == c1 );
    assert( pixel565( top565, 395, 235 ) == pal565.dim55[1] && pixel565( top565, 389, 229 ) == c1 );

    // Castle main view + banner + footer.
    dirtyBuffers();
    renderFramebuffers565( image.data(), 640, 480, pal565, top565.data() + 1, bot565.data() + 1, false, nullptr, nullptr, nullptr, &castleBanner );
    checkCanaries();
    assert( pixel565( top565, 0, 0 ) == c1 && pixel565( top565, 399, 239 ) == c2 );
    assert( pixel565( top565, 195, 218 ) == c3 && pixel565( top565, 204, 221 ) == c3 );
    assert( pixel565( bot565, 0, 0 ) == c2 && pixel565( bot565, 0, 192 ) == c3 && pixel565( bot565, 319, 239 ) == c3 );

    // Castle sub-view (top scaled, bottom cleared).
    dirtyBuffers();
    renderFramebuffers565( image.data(), 640, 480, pal565, top565.data() + 1, bot565.data() + 1, false, nullptr, nullptr, nullptr, &castleSub );
    checkCanaries();
    assert( pixel565( top565, 0, 0 ) == c1 && pixel565( top565, 399, 239 ) == c2 );
    assert( pixel565( bot565, 0, 0 ) == 0 && pixel565( bot565, 319, 239 ) == 0 );

    // Castle native dual.
    dirtyBuffers();
    renderFramebuffers565( dualImage.data(), 640, 480, pal565, top565.data() + 1, bot565.data() + 1, false, nullptr, nullptr, nullptr, &castleDual );
    checkCanaries();
    assert( pixel565( top565, 0, 0 ) == c1 && pixel565( top565, 399, 239 ) == c3 );
    assert( pixel565( bot565, 0, 0 ) == c2 && pixel565( bot565, 319, 239 ) == c3 );

    // Battle 1:1 + bottom panel, and zoomed 1.0f without bottom panel.
    dirtyBuffers();
    renderFramebuffers565( battleImage.data(), 640, 480, pal565, top565.data() + 1, bot565.data() + 1, false, nullptr, &battle1x );
    checkCanaries();
    assert( pixel565( top565, 0, 0 ) == c3 && pixel565( bot565, 0, 0 ) == c2 && pixel565( bot565, 160, 120 ) == c3 );

    dirtyBuffers();
    renderFramebuffers565( battleImage.data(), 640, 480, pal565, top565.data() + 1, bot565.data() + 1, false, nullptr, &battleFull );
    checkCanaries();
    assert( pixel565( top565, 399, 239 ) == c2 && pixel565( bot565, 0, 0 ) == 0 && pixel565( bot565, 10, 10 ) == 0 );

    // Battle zoomed 0.5f.
    dirtyBuffers();
    const BattleFrame battleHalf{ true, 120, 40, 436, 44, nullptr, 0.5f, nullptr };
    renderFramebuffers565( battleImage.data(), 640, 480, pal565, top565.data() + 1, bot565.data() + 1, false, nullptr, &battleHalf );
    checkCanaries();
    assert( pixel565( bot565, 0, 0 ) == 0 );

    // Video + subtitle mask (no duplication, exact letterbox clear).
    dirtyBuffers();
    renderFramebuffers565( image.data(), 640, 480, pal565, top565.data() + 1, bot565.data() + 1, false, nullptr, nullptr, nullptr, nullptr, &videoFrame );
    checkCanaries();
    assert( pixel565( top565, 39, 0 ) == 0 && pixel565( top565, 40, 0 ) == c1 && pixel565( bot565, 10, 10 ) == 0 );
    assert( pixel565( bot565, 160, 200 ) == packRgb565( 0xFF, 0xFF, 0xFF ) && pixel565( bot565, 160, 201 ) == packRgb565( 0xFF, 0xD9, 0x66 ) );

    // Adventure + overlay (single-pass dim42 & dim32 + crisp icon pixel).
    dirtyBuffers();
    renderFramebuffers565( adventureImage.data(), 640, 480, pal565, top565.data() + 1, bot565.data() + 1, true, nullptr, nullptr, nullptr, nullptr, nullptr, &advOverlay );
    checkCanaries();
    assert( pixel565( top565, 5, 0 ) == c3 && pixel565( top565, 10, 10 ) == pal565.dim42[1] && pixel565( top565, 10, 18 ) == pal565.dim32[1]
            && pixel565( top565, 10, 30 ) == c1 );

    // Native cursor: sprite + shadow + built-in arrow.
    const uint8_t curPxSh[4] = { 3, 2, 2, 3 };
    const uint8_t curTrSh[4] = { 0, 2, 1, 0 };
    const NativeCursor nativeCurSh{ true, false, 20, 30, curPxSh, curTrSh, 2, 2, 0, 0 };
    dirtyBuffers();
    renderFramebuffers565( dualImage.data(), 640, 480, pal565, top565.data() + 1, bot565.data() + 1, false, nullptr, nullptr, nullptr, &castleDual, nullptr, nullptr, &nativeCurSh );
    checkCanaries();
    assert( pixel565( top565, 20, 30 ) == c3 && pixel565( top565, 21, 30 ) == halfRgb565( c1 ) );

    const NativeCursor nativeArrow{ true, true, 10, 10, nullptr, nullptr, 0, 0, 0, 0 };
    dirtyBuffers();
    renderFramebuffers565( dualImage.data(), 640, 480, pal565, top565.data() + 1, bot565.data() + 1, false, nullptr, nullptr, nullptr, &castleDual, nullptr, nullptr, &nativeArrow );
    checkCanaries();
    assert( pixel565( bot565, 10, 10 ) == 0 && pixel565( bot565, 11, 12 ) == packRgb565( 0xFF, 0xFD, 0xF2 ) );

    // Tiny and null inputs clear unused pixels cleanly.
    dirtyBuffers();
    renderFramebuffers565( tiny, 2, 2, pal565, top565.data() + 1, bot565.data() + 1, true );
    checkCanaries();
    assert( pixel565( top565, 1, 0 ) == c4 && pixel565( top565, 2, 0 ) == 0 && pixel565( bot565, 0, 0 ) == 0 );
    dirtyBuffers();
    renderFramebuffers565( nullptr, 0, 0, pal565, top565.data() + 1, bot565.data() + 1, false );
    checkCanaries();
    assert( pixel565( top565, 40, 0 ) == 0 && pixel565( bot565, 0, 0 ) == 0 );
}
