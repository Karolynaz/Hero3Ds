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

#include "spell_book.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <iterator>
#include <set>
#include <vector>

#include "cursor.h"
#include "dialog.h"
#include "dialog_selectitems.h"
#include "game_assets.h"
#include "game_hotkeys.h"
#include "heroes_base.h"
#include "icn.h"
#include "image.h"
#include "localevent.h"
#include "math_base.h"
#include "math_tools.h"
#include "screen.h"
#include "tools.h"
#include "translations.h"
#include "ui_dialog.h"
#include "ui_text.h"
#if defined( TARGET_NINTENDO_3DS )
// libctru/3ds/svc.h declares typedef enum MapEvent which clashes with fheroes2's struct MapEvent.
#define MapEvent CtrSvcMapEvent
#include <3ds.h>
#undef MapEvent
#include <cmath>
#include <cstdlib>

#include "spell_info.h"
#include "timing.h"
#include "ui_3ds.h"
#endif

namespace
{
    const size_t spellsPerPage = 6;

    const fheroes2::Point bookmarkInfoOffset( 123, 273 );
    const fheroes2::Point bookmarkAdvOffset( 266, 269 );
    const fheroes2::Point bookmarkCombatoOffset( 299, 276 );
    const fheroes2::Point bookmarkCloseOffset( 416, 280 );

    const fheroes2::Point spellBookShadow( -16, 16 );

    fheroes2::Size getSpellBookSize( const SpellBook::Filter displayableSpells )
    {
        const fheroes2::Sprite & bookPage = Assets::getImage( ICN::BOOK, 0 );
        const fheroes2::Sprite & bookmark_info = Assets::getImage( ICN::BOOK, 6 );
        const fheroes2::Sprite & bookmark_advn = Assets::getImage( ICN::BOOK, 3 );
        const fheroes2::Sprite & bookmark_cmbt = Assets::getImage( ICN::BOOK, 4 );
        const fheroes2::Sprite & bookmark_clos = Assets::getImage( ICN::BOOK, 5 );

        const bool isAdventureTabPresent = displayableSpells != SpellBook::Filter::CMBT;
        const bool isCombatTabPresent = displayableSpells != SpellBook::Filter::ADVN;

        int32_t maximumHeight = bookmarkInfoOffset.y + bookmark_info.height();
        if ( isAdventureTabPresent && maximumHeight < bookmarkAdvOffset.y + bookmark_advn.height() ) {
            maximumHeight = bookmarkAdvOffset.y + bookmark_advn.height();
        }
        if ( isCombatTabPresent && maximumHeight < bookmarkCombatoOffset.y + bookmark_cmbt.height() ) {
            maximumHeight = bookmarkCombatoOffset.y + bookmark_cmbt.height();
        }
        if ( maximumHeight < bookmarkCloseOffset.y + bookmark_clos.height() ) {
            maximumHeight = bookmarkCloseOffset.y + bookmark_clos.height();
        }

        return { bookPage.width() * 2, maximumHeight };
    }

    void SpellBookRedrawSpells( const SpellStorage & spells, std::vector<fheroes2::Rect> & coords, const size_t index, const int32_t px, const int32_t py,
                                const HeroBase & hero, const bool canCastSpell, const bool isRight, fheroes2::Image & output, const fheroes2::Point & outputOffset )
    {
        for ( size_t i = 0; i < spellsPerPage; ++i ) {
            if ( spells.size() <= index + i ) {
                return;
            }

            const int32_t posX = static_cast<int32_t>( i % 2 );
            const int32_t ox = 84 + 81 * posX;
            // Make spell near left and right edge of book 5 pixels lower.
            const int32_t extraOffsetY = ( ( posX == 1 ) == isRight ) ? 0 : 5;
            const int32_t oy = 71 + 78 * static_cast<int32_t>( i / 2 ) - extraOffsetY;

            const Spell & spell = spells[i + index];
            const std::string & spellName = spell.GetName();
            const uint32_t spellCost = spell.spellPoints( &hero );
            // If casting spells is prohibited in principle, it makes no sense to check whether this hero can cast them and highlight them in gray if not
            const bool isAvailable = !canCastSpell || hero.CanCastSpell( spell );

            const fheroes2::Sprite & icon = Assets::getImage( ICN::SPELLS, spell.IndexSprite() );
            const int32_t vertOffset = std::min<int32_t>( 6, 49 - icon.height() );
            fheroes2::Rect rect( px + ox - ( icon.width() + icon.width() % 2 ) / 2, py + oy - icon.height() - vertOffset + 2, icon.width(), icon.height() + 10 );
            fheroes2::Blit( icon, output, rect.x, rect.y );

            const int32_t maxTextWidth = 80;
            const int32_t rowCount = fheroes2::Text{ spellName, fheroes2::FontType::smallWhite() }.rows( maxTextWidth );

            const fheroes2::Text text( spellName + ( rowCount == 1 ? '\n' : ' ' ) + '[' + std::to_string( spellCost ) + ']',
                                       isAvailable ? fheroes2::FontType::smallWhite() : fheroes2::FontType{ fheroes2::FontSize::SMALL, fheroes2::FontColor::GRAY } );
            text.draw( px + ox - 40, py + oy + 2, maxTextWidth, output );

            rect.x += outputOffset.x;
            rect.y += outputOffset.y;
            coords.push_back( rect );
        }
    }

    void SpellBookRedrawManaPoints( const fheroes2::Point & dst, uint32_t manaPoints, fheroes2::Image & output )
    {
        fheroes2::Point tp( dst.x + 11, dst.y + 11 );
        if ( manaPoints > 999 ) {
            manaPoints = 999; // just in case of a broken code
        }

        fheroes2::Text text( manaPoints >= 100 ? std::to_string( manaPoints / 100 ) : " ", fheroes2::FontType::smallWhite() );
        text.draw( tp.x - text.width() / 2, tp.y, output );
        tp.y += text.height();

        text.set( manaPoints >= 10 ? std::to_string( ( manaPoints % 100 ) / 10 ) : " ", fheroes2::FontType::smallWhite() );
        text.draw( tp.x - text.width() / 2, tp.y, output );
        tp.y += text.height();

        text.set( manaPoints > 0 ? std::to_string( manaPoints % 10 ) : "0", fheroes2::FontType::smallWhite() );
        text.draw( tp.x - text.width() / 2, tp.y, output );
    }

    void spellBookRedrawLists( const SpellStorage & spells, std::vector<fheroes2::Rect> & coords, const size_t index, const fheroes2::Point & pt,
                               const uint32_t spellPoints, const SpellBook::Filter displayableSpells, const HeroBase & hero, const bool canCastSpell )
    {
        const fheroes2::Size spellBookSize = getSpellBookSize( displayableSpells );

        fheroes2::Sprite output( spellBookSize.width, spellBookSize.height );
        output.reset();

        const fheroes2::Sprite & bookPage = Assets::getImage( ICN::BOOK, 0 );

        // Left page.
        fheroes2::Blit( bookPage, 0, 0, output, 0, 0, bookPage.width(), bookPage.height(), true );
        if ( index == 0 ) {
            const fheroes2::Sprite & straightCorner = Assets::getImage( ICN::BOOK, 7 );
            fheroes2::Blit( straightCorner, 0, 0, output, bookPage.width() - straightCorner.x() - straightCorner.width(), straightCorner.y(), straightCorner.width(),
                            straightCorner.height(), true );
        }

        // Right page.
        fheroes2::Blit( bookPage, 0, 0, output, bookPage.width(), 0, bookPage.width(), bookPage.height() );
        if ( spells.size() <= ( index + ( spellsPerPage * 2 ) ) ) {
            const fheroes2::Sprite & straightCorner = Assets::getImage( ICN::BOOK, 7 );
            fheroes2::Blit( straightCorner, 0, 0, output, bookPage.width() + straightCorner.x(), straightCorner.y(), straightCorner.width(), straightCorner.height() );
        }

        const fheroes2::Sprite & bookmarkSpellPoints = Assets::getImage( ICN::BOOK, 6 );
        fheroes2::Blit( bookmarkSpellPoints, output, bookmarkInfoOffset.x, bookmarkInfoOffset.y );

        if ( displayableSpells != SpellBook::Filter::CMBT ) {
            const fheroes2::Sprite & bookmarkAdvantureSpells = Assets::getImage( ICN::BOOK, 3 );
            fheroes2::Blit( bookmarkAdvantureSpells, output, bookmarkAdvOffset.x, bookmarkAdvOffset.y );
        }
        if ( displayableSpells != SpellBook::Filter::ADVN ) {
            const fheroes2::Sprite & bookmarkCombatSpells = Assets::getImage( ICN::BOOK, 4 );
            fheroes2::Blit( bookmarkCombatSpells, output, bookmarkCombatoOffset.x, bookmarkCombatoOffset.y );
        }

        const fheroes2::Sprite & bookmarkClose = Assets::getImage( ICN::BOOK, 5 );
        fheroes2::Blit( bookmarkClose, output, bookmarkCloseOffset.x, bookmarkCloseOffset.y );

        SpellBookRedrawManaPoints( bookmarkInfoOffset, spellPoints, output );

        coords.clear();
        SpellBookRedrawSpells( spells, coords, index, 0, 0, hero, canCastSpell, false, output, pt );
        SpellBookRedrawSpells( spells, coords, index + spellsPerPage, 220, 0, hero, canCastSpell, true, output, pt );

        output = fheroes2::addShadow( output, spellBookShadow, 3 );

        fheroes2::Blit( output, 0, 0, fheroes2::Display::instance(), pt.x + spellBookShadow.x, pt.y, output.width(), output.height() );
    }
}

Spell SpellBook::Open( const HeroBase & hero, const Filter displayableSpells, const bool canCastSpell, const bool restorePreviousState,
                       const std::function<void( const std::string & )> & statusCallback ) const
{
    if ( !hero.HaveSpellBook() ) {
        fheroes2::showStandardTextMessage( "", _( "You have no Magic Book, so you cannot cast a spell." ), Dialog::OK );
        return Spell::NONE;
    }

    if ( displayableSpells == Filter::ALL ) {
        _spellFilter = Filter::ADVN;
        _startSpellIndex = 0;
    }
    else if ( !restorePreviousState || _spellFilter != displayableSpells ) {
        _spellFilter = displayableSpells;
        _startSpellIndex = 0;
    }

    SpellStorage displayedSpells = SetFilter( _spellFilter, &hero );

    if ( canCastSpell && displayedSpells.empty() ) {
        fheroes2::showStandardTextMessage( "", _( "No spell to cast." ), Dialog::OK );
        return Spell::NONE;
    }

    if ( _startSpellIndex >= displayedSpells.size() ) {
        _startSpellIndex = 0;
    }

#if defined( TARGET_NINTENDO_3DS )
    {
        fheroes2::Display & nativeDisplay = fheroes2::Display::instance();
        const fheroes2::ImageRestorer screenRestorer( nativeDisplay, 0, 0, nativeDisplay.width(), nativeDisplay.height() );
        const fheroes2::Scope3DSNativeDialog nativeScope( true );
        fheroes2::set3DSDialogDimBackground( false );
        fheroes2::set3DSDialogCancelable( true );
        fheroes2::set3DSDialogCustomNav( true );
        const CursorRestorer nativeCursor( true, Cursor::POINTER );
        LocalEvent & nativeEvents = LocalEvent::Get();

        const uint8_t colorDarkBg = fheroes2::GetColorId( 24, 18, 12 );
        const uint8_t colorTileBg = fheroes2::GetColorId( 36, 26, 16 );
        const uint8_t colorTileBorder = fheroes2::GetColorId( 118, 86, 46 );
        const uint8_t colorGold = fheroes2::GetColorId( 236, 198, 92 );
        const uint8_t colorPressed = fheroes2::GetColorId( 255, 232, 160 );
        const uint8_t colorDivider = fheroes2::GetColorId( 138, 98, 48 );

        constexpr int32_t tabAdvX = 12;
        constexpr int32_t tabCmbX = 164;
        constexpr int32_t tabY = 252;
        constexpr int32_t tabW = 144;
        constexpr int32_t tabH = 24;
        const fheroes2::Rect tabAdvRect{ tabAdvX, tabY, tabW, tabH };
        const fheroes2::Rect tabCmbRect{ tabCmbX, tabY, tabW, tabH };

        constexpr int32_t listX = 12;
        constexpr int32_t listY = 282;
        constexpr int32_t listW = 286;
        constexpr int32_t listH = 152;
        constexpr int32_t cellW = 92;
        constexpr int32_t cellH = 72;
        constexpr int32_t gapX = 5;
        constexpr int32_t gapY = 6;
        constexpr int32_t colPitch = cellW + gapX;
        constexpr int32_t rowPitch = cellH + gapY;
        constexpr int32_t cols = 3;

        const fheroes2::Rect btnCastRect{ 12, 440, 144, 28 };
        const fheroes2::Rect btnCloseRect = canCastSpell ? fheroes2::Rect{ 164, 440, 144, 28 } : fheroes2::Rect{ 88, 440, 144, 28 };

        const fheroes2::Rect topHeaderRoi{ 22, 18, 356, 22 };
        const fheroes2::Rect topContentRoi{ 22, 42, 356, 178 };
        const fheroes2::Rect descRoi{ 26, 114, 338, 100 };

        fheroes2::draw3DSPanel( { 10, 10, 380, 220 } );
        fheroes2::draw3DSPanel( { 0, 240, 320, 240 } );

        fheroes2::ImageRestorer topHeaderRestorer( nativeDisplay, topHeaderRoi.x, topHeaderRoi.y, topHeaderRoi.width, topHeaderRoi.height );
        fheroes2::ImageRestorer topContentRestorer( nativeDisplay, topContentRoi.x, topContentRoi.y, topContentRoi.width, topContentRoi.height );
        fheroes2::ImageRestorer gridBackground( nativeDisplay, listX, listY, 298, listH );
        fheroes2::ImageRestorer tabsBackground( nativeDisplay, 12, tabY, 296, tabH );
        fheroes2::ImageRestorer actionsBackground( nativeDisplay, 12, 440, 296, 28 );

        fheroes2::Sprite tabAdvDef, tabAdvFoc, tabAdvPrs, tabAdvDis;
        fheroes2::Sprite tabCmbDef, tabCmbFoc, tabCmbPrs, tabCmbDis;
        fheroes2::make3DSButtonSprites( _( "Adventure" ), tabW, tabH, tabAdvDef, tabAdvFoc, tabAdvPrs, tabAdvDis );
        fheroes2::make3DSButtonSprites( _( "Combat" ), tabW, tabH, tabCmbDef, tabCmbFoc, tabCmbPrs, tabCmbDis );

        fheroes2::Sprite castDef, castFoc, castPrs, castDis;
        fheroes2::Sprite closeDef, closeFoc, closePrs, closeDis;
        fheroes2::make3DSButtonSprites( _( "Cast" ), btnCastRect.width, btnCastRect.height, castDef, castFoc, castPrs, castDis );
        fheroes2::make3DSButtonSprites( _( "Close" ), btnCloseRect.width, btnCloseRect.height, closeDef, closeFoc, closePrs, closeDis );

        fheroes2::Image gridBuffer( listW, listH );
        gridBuffer._disableTransformLayer();

        int selectedIndex = displayedSpells.empty() ? -1 : std::clamp<int>( static_cast<int>( _startSpellIndex ), 0, static_cast<int>( displayedSpells.size() ) - 1 );
        int pressedIndex = -1;
        bool pressedCast = false;
        bool pressedClose = false;
        double targetScroll = 0.0;
        double currentScroll = 0.0;
        double descScroll = 0.0;
        int32_t maxScroll = 0;
        int32_t totalGridH = 0;
        int32_t descTotalH = 0;
        int32_t maxDescScroll = 0;
        fheroes2::Text descText( {}, fheroes2::FontType::normalWhite() );

        const auto truncateToWidth = []( const std::string & src, const fheroes2::FontType font, const int32_t maxW ) -> std::string {
            if ( fheroes2::Text( src, font ).width() <= maxW ) {
                return src;
            }
            std::string trimmed = src;
            while ( !trimmed.empty() && fheroes2::Text( trimmed + "...", font ).width() > maxW ) {
                trimmed.pop_back();
            }
            return trimmed + "...";
        };

        const auto recalcGridMetrics = [&]() {
            const int32_t count = static_cast<int32_t>( displayedSpells.size() );
            const int32_t rows = ( count + cols - 1 ) / cols;
            totalGridH = ( rows <= 0 ) ? 0 : ( rows * cellH + ( rows - 1 ) * gapY );
            maxScroll = std::max<int32_t>( 0, totalGridH - listH );
        };

        const auto ensureSelectedVisible = [&]( const int idx ) {
            if ( idx < 0 || maxScroll <= 0 ) {
                targetScroll = 0.0;
                return;
            }
            const int32_t row = idx / cols;
            const int32_t itemTop = row * rowPitch;
            const int32_t itemBottom = itemTop + cellH;
            if ( itemTop < targetScroll ) {
                targetScroll = std::max<double>( 0.0, static_cast<double>( itemTop ) );
            }
            else if ( itemBottom > targetScroll + listH ) {
                targetScroll = std::min<double>( static_cast<double>( maxScroll ), static_cast<double>( itemBottom - listH ) );
            }
        };

        const auto updateSelectedDescription = [&]() {
            descScroll = 0.0;
            if ( selectedIndex < 0 || static_cast<size_t>( selectedIndex ) >= displayedSpells.size() ) {
                descText.set( {}, fheroes2::FontType::normalWhite() );
                descTotalH = 0;
                maxDescScroll = 0;
                return;
            }
            const Spell & spell = displayedSpells[static_cast<size_t>( selectedIndex )];
            descText.set( fheroes2::getSpellDescription( spell, &hero ), fheroes2::FontType::normalWhite() );
            descTotalH = descText.height( descRoi.width );
            maxDescScroll = std::max<int32_t>( 0, descTotalH - descRoi.height );
        };

        const auto redrawTop = [&]() {
            topHeaderRestorer.restore();
            fheroes2::Text( _spellFilter == Filter::CMBT ? _( "Combat Spells" ) : _( "Adventure Spells" ), fheroes2::FontType::normalYellow() )
                .draw( 26, 20, 220, nativeDisplay );
            const std::string manaStr = std::string( _( "Mana" ) ) + ": " + std::to_string( hero.GetSpellPoints() ) + "/" + std::to_string( hero.GetMaxSpellPoints() );
            const fheroes2::Text manaText( manaStr, fheroes2::FontType::normalWhite() );
            manaText.draw( 374 - manaText.width(), 20, nativeDisplay );

            topContentRestorer.restore();
            if ( selectedIndex < 0 || static_cast<size_t>( selectedIndex ) >= displayedSpells.size() ) {
                const fheroes2::Text emptyTxt( _( "No spells available." ), fheroes2::FontType::normalWhite() );
                emptyTxt.draw( 200 - emptyTxt.width() / 2, 120, nativeDisplay );
                return;
            }

            const Spell & spell = displayedSpells[static_cast<size_t>( selectedIndex )];
            fheroes2::Fill( nativeDisplay, 26, 46, 76, 56, colorDarkBg );
            fheroes2::DrawRect( nativeDisplay, { 26, 46, 76, 56 }, colorTileBorder );
            const fheroes2::Sprite & icon = Assets::getImage( ICN::SPELLS, spell.IndexSprite() );
            fheroes2::drawFittedSprite3DS( icon, nativeDisplay, { 28, 48, 72, 52 } );

            fheroes2::Text( truncateToWidth( spell.GetName(), fheroes2::FontType::normalYellow(), 262 ), fheroes2::FontType::normalYellow() )
                .draw( 110, 46, 264, nativeDisplay );
            const std::string meta = std::string( _( "Level" ) ) + " " + std::to_string( spell.Level() ) + "   " + _( "Cost" ) + ": "
                                     + std::to_string( spell.spellPoints( &hero ) );
            fheroes2::Text( meta, fheroes2::FontType::normalWhite() ).draw( 110, 66, 264, nativeDisplay );

            if ( canCastSpell ) {
                std::string explanation;
                const bool ok = hero.CanCastSpell( spell, &explanation );
                if ( ok ) {
                    fheroes2::Text( _( "Ready to cast" ), fheroes2::FontType::smallWhite() ).draw( 110, 86, 264, nativeDisplay );
                }
                else {
                    const auto warnFont = fheroes2::FontType{ fheroes2::FontSize::SMALL, fheroes2::FontColor::YELLOW };
                    fheroes2::Text( truncateToWidth( explanation, warnFont, 262 ), warnFont ).draw( 110, 86, 264, nativeDisplay );
                }
            }
            else {
                fheroes2::Text( _( "Viewing Spell Book" ), fheroes2::FontType::smallWhite() ).draw( 110, 86, 264, nativeDisplay );
            }

            fheroes2::DrawLine( nativeDisplay, { 26, 108 }, { 374, 108 }, colorDivider );
            const int32_t scrollPx = static_cast<int32_t>( std::lround( descScroll ) );
            descText.drawInRoi( descRoi.x, descRoi.y - scrollPx, descRoi.width, nativeDisplay, descRoi );
            if ( maxDescScroll > 0 ) {
                fheroes2::draw3DSScrollbar( nativeDisplay, { 368, descRoi.y, 6, descRoi.height }, scrollPx, maxDescScroll, descRoi.height, descTotalH );
            }
        };

        const auto redrawTabs = [&]() {
            tabsBackground.restore();
            const fheroes2::Sprite & advSpr = ( displayableSpells == Filter::CMBT ) ? tabAdvDis : ( _spellFilter == Filter::ADVN ? tabAdvFoc : tabAdvDef );
            const fheroes2::Sprite & cmbSpr = ( displayableSpells == Filter::ADVN ) ? tabCmbDis : ( _spellFilter == Filter::CMBT ? tabCmbFoc : tabCmbDef );
            fheroes2::Copy( advSpr, 0, 0, nativeDisplay, tabAdvRect.x, tabAdvRect.y, tabAdvRect.width, tabAdvRect.height );
            fheroes2::Copy( cmbSpr, 0, 0, nativeDisplay, tabCmbRect.x, tabCmbRect.y, tabCmbRect.width, tabCmbRect.height );
        };

        const auto redrawActions = [&]() {
            actionsBackground.restore();
            if ( canCastSpell ) {
                const bool castEnabled = selectedIndex >= 0 && static_cast<size_t>( selectedIndex ) < displayedSpells.size()
                                         && hero.CanCastSpell( displayedSpells[static_cast<size_t>( selectedIndex )] );
                const fheroes2::Sprite & castSpr = !castEnabled ? castDis : ( pressedCast ? castPrs : castDef );
                fheroes2::Copy( castSpr, 0, 0, nativeDisplay, btnCastRect.x, btnCastRect.y, btnCastRect.width, btnCastRect.height );
            }
            const fheroes2::Sprite & closeSpr = pressedClose ? closePrs : closeDef;
            fheroes2::Copy( closeSpr, 0, 0, nativeDisplay, btnCloseRect.x, btnCloseRect.y, btnCloseRect.width, btnCloseRect.height );
        };

        const auto redrawGrid = [&]() {
            gridBackground.restore();
            if ( displayedSpells.empty() ) {
                return;
            }
            fheroes2::Copy( nativeDisplay, listX, listY, gridBuffer, 0, 0, listW, listH );
            const int32_t scrollPx = static_cast<int32_t>( std::lround( currentScroll ) );
            fheroes2::Image tile( cellW, cellH );
            tile._disableTransformLayer();
            for ( size_t i = 0; i < displayedSpells.size(); ++i ) {
                const int32_t col = static_cast<int32_t>( i % cols );
                const int32_t row = static_cast<int32_t>( i / cols );
                const int32_t tx = col * colPitch;
                const int32_t ty = row * rowPitch - scrollPx;
                if ( ty + cellH <= 0 || ty >= listH ) {
                    continue;
                }
                const Spell & spell = displayedSpells[i];
                const bool available = !canCastSpell || hero.CanCastSpell( spell );
                const bool isSelected = static_cast<int>( i ) == selectedIndex;
                const bool isPressed = static_cast<int>( i ) == pressedIndex;

                fheroes2::Fill( tile, 0, 0, cellW, cellH, isPressed ? fheroes2::GetColorId( 72, 52, 28 ) : colorTileBg );
                fheroes2::DrawRect( tile, { 0, 0, cellW, cellH }, isPressed ? colorPressed : ( isSelected ? colorGold : colorTileBorder ) );
                if ( isSelected || isPressed ) {
                    fheroes2::DrawRect( tile, { 1, 1, cellW - 2, cellH - 2 }, isPressed ? colorPressed : colorGold );
                }
                const fheroes2::Sprite & icon = Assets::getImage( ICN::SPELLS, spell.IndexSprite() );
                fheroes2::drawFittedSprite3DS( icon, tile, { 8, 3, cellW - 16, 40 } );

                const auto nameFont = available ? fheroes2::FontType::smallWhite() : fheroes2::FontType{ fheroes2::FontSize::SMALL, fheroes2::FontColor::GRAY };
                const std::string nameLabel = truncateToWidth( spell.GetName(), nameFont, cellW - 8 );
                const fheroes2::Text nameText( nameLabel, nameFont );
                nameText.draw( ( cellW - nameText.width() ) / 2, 46, tile );

                const auto costFont = available ? fheroes2::FontType::smallYellow() : fheroes2::FontType{ fheroes2::FontSize::SMALL, fheroes2::FontColor::GRAY };
                const fheroes2::Text costText( "[" + std::to_string( spell.spellPoints( &hero ) ) + "]", costFont );
                costText.draw( ( cellW - costText.width() ) / 2, 58, tile );

                const int32_t srcY = ( ty < 0 ) ? -ty : 0;
                const int32_t dstY = std::max<int32_t>( 0, ty );
                const int32_t drawH = std::min<int32_t>( cellH - srcY, listH - dstY );
                if ( drawH > 0 ) {
                    fheroes2::Copy( tile, 0, srcY, gridBuffer, tx, dstY, cellW, drawH );
                }
            }
            fheroes2::Copy( gridBuffer, 0, 0, nativeDisplay, listX, listY, listW, listH );
            if ( maxScroll > 0 ) {
                fheroes2::draw3DSScrollbar( nativeDisplay, { 302, listY, 6, listH }, scrollPx, maxScroll, listH, totalGridH );
            }
        };

        const auto hitTestSpell = [&]( const fheroes2::Point & pt ) -> int {
            if ( pt.x < listX || pt.x >= listX + listW || pt.y < listY || pt.y >= listY + listH ) {
                return -1;
            }
            const int32_t scrollPx = static_cast<int32_t>( std::lround( currentScroll ) );
            const int32_t lx = pt.x - listX;
            const int32_t ly = pt.y - listY + scrollPx;
            const int32_t col = lx / colPitch;
            const int32_t row = ly / rowPitch;
            if ( col < 0 || col >= cols || row < 0 ) {
                return -1;
            }
            if ( lx - col * colPitch >= cellW || ly - row * rowPitch >= cellH ) {
                return -1;
            }
            const int idx = row * cols + col;
            return ( idx >= 0 && static_cast<size_t>( idx ) < displayedSpells.size() ) ? idx : -1;
        };

        const auto switchFilter = [&]( const Filter target ) {
            if ( displayableSpells != Filter::ALL || _spellFilter == target ) {
                return false;
            }
            _spellFilter = target;
            displayedSpells = SetFilter( _spellFilter, &hero );
            selectedIndex = displayedSpells.empty() ? -1 : 0;
            pressedIndex = -1;
            targetScroll = 0.0;
            currentScroll = 0.0;
            recalcGridMetrics();
            updateSelectedDescription();
            return true;
        };

        const auto tryActivateSelected = [&]() -> std::pair<bool, Spell> {
            if ( selectedIndex < 0 || static_cast<size_t>( selectedIndex ) >= displayedSpells.size() ) {
                return { false, Spell::NONE };
            }
            const Spell & spell = displayedSpells[static_cast<size_t>( selectedIndex )];
            _startSpellIndex = static_cast<size_t>( selectedIndex );
            if ( canCastSpell ) {
                std::string explanation;
                if ( hero.CanCastSpell( spell, &explanation ) ) {
                    return { true, spell };
                }
                fheroes2::showStandardTextMessage( spell.GetName(), explanation, Dialog::OK );
            }
            else {
                fheroes2::SpellDialogElement( spell, &hero ).showPopup( Dialog::OK );
            }
            return { false, Spell::NONE };
        };

        recalcGridMetrics();
        ensureSelectedVisible( selectedIndex );
        currentScroll = targetScroll;
        updateSelectedDescription();
        redrawTop();
        redrawTabs();
        redrawGrid();
        redrawActions();
        nativeDisplay.render();

        fheroes2::Time frameTimer;
        int prevStep = 0;
        double stepRepeat = 0.0;
        bool touchTrackingGrid = false;
        bool touchMovedGrid = false;
        bool touchAlreadySelected = false;
        int32_t touchStartY = 0;
        int32_t touchLastY = 0;
        int lastDrawnGridScroll = static_cast<int>( std::lround( currentScroll ) );
        int lastDrawnDescScroll = static_cast<int>( std::lround( descScroll ) );

        while ( nativeEvents.HandleEvents() ) {
            const double dt = std::clamp( frameTimer.getS(), 0.001, 0.05 );
            frameTimer.reset();
            bool topDirty = false;
            bool tabsDirty = false;
            bool gridDirty = false;
            bool actionsDirty = false;

            const uint32_t down = hidKeysDown();
            const uint32_t held = hidKeysHeld();
            circlePosition circle{};
            hidCircleRead( &circle );

            if ( down & ( KEY_B | KEY_SELECT ) ) {
                break;
            }
            if ( ( down & KEY_X ) && displayableSpells == Filter::ALL ) {
                if ( switchFilter( _spellFilter == Filter::ADVN ? Filter::CMBT : Filter::ADVN ) ) {
                    topDirty = tabsDirty = gridDirty = actionsDirty = true;
                }
            }
            if ( ( down & ( KEY_A | KEY_START ) ) && selectedIndex >= 0 ) {
                const auto [castNow, chosen] = tryActivateSelected();
                if ( castNow ) {
                    return chosen;
                }
                topDirty = tabsDirty = gridDirty = actionsDirty = true;
            }

            if ( maxDescScroll > 0 ) {
                const int lr = static_cast<int>( ( held & KEY_R ) != 0 ) - static_cast<int>( ( held & KEY_L ) != 0 );
                if ( lr != 0 ) {
                    descScroll = std::clamp<double>( descScroll + lr * 170.0 * dt, 0.0, static_cast<double>( maxDescScroll ) );
                }
            }

            if ( !displayedSpells.empty() ) {
                int step = 0;
                if ( held & KEY_DLEFT ) {
                    step = -1;
                }
                else if ( held & KEY_DRIGHT ) {
                    step = 1;
                }
                else if ( held & KEY_DUP ) {
                    step = -cols;
                }
                else if ( held & KEY_DDOWN ) {
                    step = cols;
                }
                else if ( std::abs( circle.dx ) > 60 || std::abs( circle.dy ) > 60 ) {
                    if ( std::abs( circle.dx ) >= std::abs( circle.dy ) ) {
                        step = ( circle.dx < 0 ) ? -1 : 1;
                    }
                    else {
                        step = ( circle.dy > 0 ) ? -cols : cols;
                    }
                }
                if ( step != 0 ) {
                    stepRepeat += dt;
                    if ( step != prevStep || stepRepeat >= 0.24 ) {
                        const int nextIdx = std::clamp<int>( selectedIndex + step, 0, static_cast<int>( displayedSpells.size() ) - 1 );
                        if ( nextIdx != selectedIndex ) {
                            selectedIndex = nextIdx;
                            ensureSelectedVisible( selectedIndex );
                            updateSelectedDescription();
                            topDirty = gridDirty = actionsDirty = true;
                        }
                        stepRepeat = ( step == prevStep ) ? 0.13 : 0.0;
                    }
                }
                else {
                    stepRepeat = 0.0;
                }
                prevStep = step;
            }

            if ( down & KEY_TOUCH ) {
                touchPosition tp{};
                hidTouchRead( &tp );
                const fheroes2::Point touchPt( tp.px, tp.py + 240 );
                if ( tabAdvRect & touchPt ) {
                    if ( switchFilter( Filter::ADVN ) ) {
                        topDirty = tabsDirty = gridDirty = actionsDirty = true;
                    }
                }
                else if ( tabCmbRect & touchPt ) {
                    if ( switchFilter( Filter::CMBT ) ) {
                        topDirty = tabsDirty = gridDirty = actionsDirty = true;
                    }
                }
                else if ( btnCloseRect & touchPt ) {
                    pressedClose = true;
                    actionsDirty = true;
                }
                else if ( canCastSpell && ( btnCastRect & touchPt ) ) {
                    if ( selectedIndex >= 0 && hero.CanCastSpell( displayedSpells[static_cast<size_t>( selectedIndex )] ) ) {
                        pressedCast = true;
                        actionsDirty = true;
                    }
                }
                else if ( touchPt.x >= listX && touchPt.x < listX + listW && touchPt.y >= listY && touchPt.y < listY + listH ) {
                    touchTrackingGrid = true;
                    touchMovedGrid = false;
                    touchAlreadySelected = false;
                    touchStartY = touchPt.y;
                    touchLastY = touchPt.y;
                    const int hit = hitTestSpell( touchPt );
                    if ( hit >= 0 ) {
                        pressedIndex = hit;
                        touchAlreadySelected = ( hit == selectedIndex );
                        if ( selectedIndex != hit ) {
                            selectedIndex = hit;
                            ensureSelectedVisible( selectedIndex );
                            updateSelectedDescription();
                            topDirty = actionsDirty = true;
                        }
                        gridDirty = true;
                    }
                }
            }
            else if ( held & KEY_TOUCH ) {
                if ( touchTrackingGrid ) {
                    touchPosition tp{};
                    hidTouchRead( &tp );
                    const int32_t touchY = tp.py + 240;
                    if ( std::abs( touchY - touchStartY ) >= 6 ) {
                        touchMovedGrid = true;
                        if ( pressedIndex != -1 ) {
                            pressedIndex = -1;
                            gridDirty = true;
                        }
                    }
                    if ( touchMovedGrid && maxScroll > 0 ) {
                        const int32_t dy = touchY - touchLastY;
                        if ( dy != 0 ) {
                            currentScroll = std::clamp<double>( currentScroll - dy, 0.0, static_cast<double>( maxScroll ) );
                            targetScroll = currentScroll;
                            gridDirty = true;
                        }
                    }
                    touchLastY = touchY;
                }
            }
            else {
                if ( pressedClose ) {
                    pressedClose = false;
                    break;
                }
                if ( pressedCast ) {
                    pressedCast = false;
                    actionsDirty = true;
                    const auto [castNow, chosen] = tryActivateSelected();
                    if ( castNow ) {
                        return chosen;
                    }
                    topDirty = tabsDirty = gridDirty = actionsDirty = true;
                }
                if ( touchTrackingGrid ) {
                    const bool activate = !touchMovedGrid && touchAlreadySelected && pressedIndex >= 0;
                    touchTrackingGrid = false;
                    touchAlreadySelected = false;
                    if ( pressedIndex != -1 ) {
                        pressedIndex = -1;
                        gridDirty = true;
                    }
                    if ( activate ) {
                        const auto [castNow, chosen] = tryActivateSelected();
                        if ( castNow ) {
                            return chosen;
                        }
                        topDirty = tabsDirty = gridDirty = actionsDirty = true;
                    }
                }
            }

            if ( !touchTrackingGrid && std::abs( targetScroll - currentScroll ) > 0.4 ) {
                currentScroll += ( targetScroll - currentScroll ) * std::min( 1.0, dt * 15.0 );
                if ( std::abs( targetScroll - currentScroll ) <= 0.4 ) {
                    currentScroll = targetScroll;
                }
            }

            const int curGridInt = static_cast<int>( std::lround( currentScroll ) );
            if ( curGridInt != lastDrawnGridScroll ) {
                lastDrawnGridScroll = curGridInt;
                gridDirty = true;
            }
            const int curDescInt = static_cast<int>( std::lround( descScroll ) );
            if ( curDescInt != lastDrawnDescScroll ) {
                lastDrawnDescScroll = curDescInt;
                topDirty = true;
            }

            if ( topDirty ) {
                redrawTop();
            }
            if ( tabsDirty ) {
                redrawTabs();
            }
            if ( gridDirty ) {
                redrawGrid();
            }
            if ( actionsDirty ) {
                redrawActions();
            }
            if ( topDirty || tabsDirty || gridDirty || actionsDirty ) {
                nativeDisplay.render();
            }
        }
        if ( selectedIndex >= 0 ) {
            _startSpellIndex = static_cast<size_t>( selectedIndex );
        }
        return Spell::NONE;
    }
#endif

    const CursorRestorer cursorRestorer( true, Cursor::POINTER );

    const fheroes2::Sprite & bookPage = Assets::getImage( ICN::BOOK, 0 );

    const fheroes2::Sprite & bookmark_info = Assets::getImage( ICN::BOOK, 6 );
    const fheroes2::Sprite & bookmark_advn = Assets::getImage( ICN::BOOK, 3 );
    const fheroes2::Sprite & bookmark_cmbt = Assets::getImage( ICN::BOOK, 4 );
    const fheroes2::Sprite & bookmark_clos = Assets::getImage( ICN::BOOK, 5 );

    const fheroes2::Size spellBookSize = getSpellBookSize( displayableSpells );

    fheroes2::Display & display = fheroes2::Display::instance();
    const fheroes2::Rect pos( ( display.width() - ( bookPage.width() * 2 ) ) / 2, ( display.height() - bookPage.height() ) / 2, spellBookSize.width,
                              spellBookSize.height );

    fheroes2::ImageRestorer restorer( display, pos.x + spellBookShadow.x, pos.y, pos.width - spellBookShadow.x, pos.height + spellBookShadow.y );

    const fheroes2::Rect previousPageRoi( pos.x + 30, pos.y + 8, 30, 25 );
    const fheroes2::Rect nextPageRoi( pos.x + 410, pos.y + 8, 30, 25 );

    const fheroes2::Rect spellPointsRoi( pos.x + bookmarkInfoOffset.x, pos.y + bookmarkInfoOffset.y, bookmark_info.width(), bookmark_info.height() );
    const fheroes2::Rect adventureSpellsRoi( pos.x + bookmarkAdvOffset.x, pos.y + bookmarkAdvOffset.y, bookmark_advn.width(), bookmark_advn.height() );
    const fheroes2::Rect combatSpellsRoi( pos.x + bookmarkCombatoOffset.x, pos.y + bookmarkCombatoOffset.y, bookmark_cmbt.width(), bookmark_cmbt.height() );
    const fheroes2::Rect closeRoi( pos.x + bookmarkCloseOffset.x, pos.y + bookmarkCloseOffset.y, bookmark_clos.width(), bookmark_clos.height() );

    Spell curspell = Spell::NONE;

    std::vector<fheroes2::Rect> coords;
    coords.reserve( spellsPerPage * 2 );

    spellBookRedrawLists( displayedSpells, coords, _startSpellIndex, pos.getPosition(), hero.GetSpellPoints(), displayableSpells, hero, canCastSpell );
    bool redraw = false;

    display.render( restorer.rect() );

    const auto getHeroSpellPointsInfo = [&hero]() {
        std::string result = _( "Your hero has %{sp} spell points remaining out of %{max}." );

        StringReplace( result, "%{sp}", hero.GetSpellPoints() );
        StringReplace( result, "%{max}", hero.GetMaxSpellPoints() );

        return result;
    };

    LocalEvent & le = LocalEvent::Get();

    while ( le.HandleEvents() ) {
        if ( !_isFirstPage() && ( le.MouseClickLeft( previousPageRoi ) || HotKeyPressEvent( Game::HotKeyEvent::DEFAULT_LEFT ) || le.isMouseWheelUp() ) ) {
            _startSpellIndex -= spellsPerPage * 2;
            redraw = true;
        }
        else if ( !_isLastPage( displayedSpells.size(), spellsPerPage * 2 )
                  && ( le.MouseClickLeft( nextPageRoi ) || HotKeyPressEvent( Game::HotKeyEvent::DEFAULT_RIGHT ) || le.isMouseWheelDown() ) ) {
            _startSpellIndex += spellsPerPage * 2;
            redraw = true;
        }
        else if ( le.MouseClickLeft( spellPointsRoi ) ) {
            fheroes2::showStandardTextMessage( "", getHeroSpellPointsInfo(), Dialog::OK );
        }
        else if ( le.MouseClickLeft( adventureSpellsRoi ) && _spellFilter != Filter::ADVN && displayableSpells != Filter::CMBT ) {
            _spellFilter = Filter::ADVN;
            _startSpellIndex = 0;
            displayedSpells = SetFilter( _spellFilter, &hero );
            redraw = true;
        }
        else if ( le.MouseClickLeft( combatSpellsRoi ) && _spellFilter != Filter::CMBT && displayableSpells != Filter::ADVN ) {
            _spellFilter = Filter::CMBT;
            _startSpellIndex = 0;
            displayedSpells = SetFilter( _spellFilter, &hero );
            redraw = true;
        }
        else if ( le.isMouseRightButtonPressedInArea( spellPointsRoi ) ) {
            fheroes2::showStandardTextMessage( "", getHeroSpellPointsInfo(), Dialog::ZERO );
        }
        else if ( le.isMouseRightButtonPressedInArea( adventureSpellsRoi ) && displayableSpells != Filter::CMBT ) {
            fheroes2::showStandardTextMessage( "", _( "View Adventure Spells" ), Dialog::ZERO );
        }
        else if ( le.isMouseRightButtonPressedInArea( combatSpellsRoi ) && displayableSpells != Filter::ADVN ) {
            fheroes2::showStandardTextMessage( "", _( "View Combat Spells" ), Dialog::ZERO );
        }
        else if ( !_isFirstPage() && le.isMouseRightButtonPressedInArea( previousPageRoi ) ) {
            fheroes2::showStandardTextMessage( "", _( "View previous page" ), Dialog::ZERO );
        }
        else if ( !_isLastPage( displayedSpells.size(), spellsPerPage * 2 ) && le.isMouseRightButtonPressedInArea( nextPageRoi ) ) {
            fheroes2::showStandardTextMessage( "", _( "View next page" ), Dialog::ZERO );
        }
        else if ( le.MouseClickLeft( closeRoi ) || Game::HotKeyCloseWindow() ) {
            break;
        }
        else if ( le.MouseClickLeft( pos ) ) {
            const int32_t index = GetRectIndex( coords, le.getMouseCursorPos() );

            if ( 0 <= index ) {
                const SpellStorage::const_iterator spell = displayedSpells.begin() + ( index + _startSpellIndex );

                if ( spell < displayedSpells.end() ) {
                    if ( canCastSpell ) {
                        std::string str;

                        if ( hero.CanCastSpell( *spell, &str ) ) {
                            curspell = *spell;
                            break;
                        }
                        fheroes2::showStandardTextMessage( spell->GetName(), str, Dialog::OK );
                        display.render();
                    }
                    else {
                        fheroes2::SpellDialogElement( *spell, &hero ).showPopup( Dialog::OK );
                        display.render();
                    }
                }
            }
        }

        if ( statusCallback ) {
            if ( le.isMouseCursorPosInArea( spellPointsRoi ) ) {
                statusCallback( getHeroSpellPointsInfo() );
            }
            else if ( le.isMouseCursorPosInArea( adventureSpellsRoi ) && displayableSpells != Filter::CMBT ) {
                statusCallback( _( "View Adventure Spells" ) );
            }
            else if ( le.isMouseCursorPosInArea( combatSpellsRoi ) && displayableSpells != Filter::ADVN ) {
                statusCallback( _( "View Combat Spells" ) );
            }
            else if ( !_isFirstPage() && le.isMouseCursorPosInArea( previousPageRoi ) ) {
                statusCallback( _( "View previous page" ) );
            }
            else if ( !_isLastPage( displayedSpells.size(), spellsPerPage * 2 ) && le.isMouseCursorPosInArea( nextPageRoi ) ) {
                statusCallback( _( "View next page" ) );
            }
            else if ( le.isMouseCursorPosInArea( closeRoi ) ) {
                statusCallback( _( "Close Spellbook" ) );
            }
            else if ( le.isMouseCursorPosInArea( pos ) ) {
                const int32_t index = GetRectIndex( coords, le.getMouseCursorPos() );

                if ( 0 <= index && index + _startSpellIndex < displayedSpells.size() ) {
                    const Spell & spell = displayedSpells[index + _startSpellIndex];

                    std::string str = _( "View %{spell}" );
                    StringReplace( str, "%{spell}", spell.GetName() );

                    statusCallback( str );
                }
                else if ( displayableSpells == Filter::CMBT ) {
                    statusCallback( _( "View Combat Spells" ) );
                }
                else if ( displayableSpells == Filter::ADVN ) {
                    statusCallback( _( "View Adventure Spells" ) );
                }
                else {
                    statusCallback( _( "View Spells" ) );
                }
            }
        }

        if ( le.isMouseRightButtonPressedInArea( pos ) ) {
            const int32_t index = GetRectIndex( coords, le.getMouseCursorPos() );

            if ( 0 <= index ) {
                const SpellStorage::const_iterator spell = displayedSpells.begin() + ( index + _startSpellIndex );
                if ( spell < displayedSpells.end() ) {
                    fheroes2::SpellDialogElement( *spell, &hero ).showPopup( Dialog::ZERO );
                    display.render();
                }
            }
        }

        if ( redraw ) {
            restorer.restore();
            spellBookRedrawLists( displayedSpells, coords, _startSpellIndex, pos.getPosition(), hero.GetSpellPoints(), displayableSpells, hero, canCastSpell );
            display.render( restorer.rect() );
            redraw = false;
        }
    }

    restorer.restore();
    display.render( restorer.rect() );

    return curspell;
}

void SpellBook::Edit( const HeroBase & hero )
{
    // Editing spells in a spell book does not require memorizing last open page.
    fheroes2::Display & display = fheroes2::Display::instance();

    // setup cursor
    const CursorRestorer cursorRestorer( true, Cursor::POINTER );

    size_t firstSpellOnPageIndex = 0;
    SpellStorage displayedSpells = SetFilter( Filter::ALL, &hero );

    const fheroes2::Sprite & bookmark_clos = Assets::getImage( ICN::BOOK, 5 );

    const fheroes2::Sprite & bookPage = Assets::getImage( ICN::BOOK, 0 );

    const fheroes2::Size spellBookSize = getSpellBookSize( Filter::ALL );

    const fheroes2::Rect pos( ( display.width() - ( bookPage.width() * 2 ) ) / 2, ( display.height() - bookPage.height() ) / 2, spellBookSize.width,
                              spellBookSize.height );

    fheroes2::ImageRestorer restorer( display, pos.x + spellBookShadow.x, pos.y, pos.width - spellBookShadow.x, pos.height + spellBookShadow.y );

    const fheroes2::Rect previousPageRoi( pos.x + 30, pos.y + 8, 30, 25 );
    const fheroes2::Rect nextPageRoi( pos.x + 410, pos.y + 8, 30, 25 );
    const fheroes2::Rect closeRoi( pos.x + 420, pos.y + 284, bookmark_clos.width(), bookmark_clos.height() );

    std::vector<fheroes2::Rect> coords;
    const size_t twoPagesSpells = spellsPerPage * 2;
    coords.reserve( twoPagesSpells );

    spellBookRedrawLists( displayedSpells, coords, firstSpellOnPageIndex, pos.getPosition(), hero.GetSpellPoints(), Filter::ALL, hero, false );
    bool redraw = false;

    display.render( restorer.rect() );

    LocalEvent & le = LocalEvent::Get();

    // message loop
    while ( le.HandleEvents() ) {
        if ( ( le.MouseClickLeft( previousPageRoi ) || HotKeyPressEvent( Game::HotKeyEvent::DEFAULT_LEFT ) || le.isMouseWheelUp() ) && firstSpellOnPageIndex ) {
            firstSpellOnPageIndex -= twoPagesSpells;
            redraw = true;
        }
        else if ( ( le.MouseClickLeft( nextPageRoi ) || HotKeyPressEvent( Game::HotKeyEvent::DEFAULT_RIGHT ) || le.isMouseWheelDown() )
                  && size() > ( firstSpellOnPageIndex + twoPagesSpells ) ) {
            firstSpellOnPageIndex += twoPagesSpells;
            redraw = true;
        }
        else if ( le.MouseClickLeft( closeRoi ) || Game::HotKeyPressEvent( Game::HotKeyEvent::DEFAULT_CANCEL ) ) {
            // Close Spell Book.
            break;
        }
        else if ( le.MouseClickLeft( pos ) ) {
            const int32_t index = GetRectIndex( coords, le.getMouseCursorPos() );

            if ( 0 <= index ) {
                const SpellStorage::const_iterator spell = displayedSpells.begin() + ( index + firstSpellOnPageIndex );

                if ( spell < displayedSpells.end() ) {
                    fheroes2::SpellDialogElement( *spell, &hero ).showPopup( Dialog::OK );
                }
            }
            else {
                std::set<int32_t> spellsToExclude;
                for ( const Spell spell : *this ) {
                    spellsToExclude.insert( spell.GetID() );
                }

                const Spell spell = Dialog::selectSpell( Spell::NONE, false, spellsToExclude );
                if ( spell != Spell::NONE ) {
                    Append( spell );
                    displayedSpells = SetFilter( Filter::ALL, &hero );
                    redraw = true;
                }
            }
        }
        else if ( le.MouseClickRight( pos ) ) {
            // Remove Spell under the cursor from the Spell Book.
            const int32_t index = GetRectIndex( coords, le.getMouseCursorPos() );

            if ( index >= 0 ) {
                const SpellStorage::const_iterator spell = displayedSpells.begin() + ( index + firstSpellOnPageIndex );

                if ( spell < displayedSpells.end() && removeSpell( *spell ) ) {
                    displayedSpells = SetFilter( Filter::ALL, &hero );
                    redraw = true;
                }
            }
        }

        if ( redraw ) {
            restorer.restore();
            spellBookRedrawLists( displayedSpells, coords, firstSpellOnPageIndex, pos.getPosition(), hero.GetSpellPoints(), Filter::ALL, hero, false );
            display.render( restorer.rect() );
            redraw = false;
        }
    }

    restorer.restore();
    display.render( restorer.rect() );
}

void SpellBook::resetState()
{
    _startSpellIndex = 0;
    _spellFilter = Filter::ADVN;
}

SpellStorage SpellBook::SetFilter( const Filter filter, const HeroBase * hero /* = nullptr */ ) const
{
    const SpellStorage & storage = *this;
    SpellStorage res = storage;

    // add heroes spell scrolls
    if ( hero != nullptr ) {
        res.Append( hero->GetBagArtifacts() );
    }

    if ( filter != SpellBook::Filter::ALL ) {
        res.resize( std::distance( res.begin(), std::remove_if( res.begin(), res.end(), [filter]( const Spell & s ) {
                                       return ( ( SpellBook::Filter::ADVN == filter ) && s.isCombat() ) || ( ( SpellBook::Filter::CMBT == filter ) && !s.isCombat() );
                                   } ) ) );
    }

    // sorting results
    std::sort( res.begin(), res.end() );

    return res;
}
