/***************************************************************************
 *   fheroes2: https://github.com/ihhub/fheroes2                           *
 *   Copyright (C) 2019 - 2026                                             *
 *                                                                         *
 *   Free Heroes2 Engine: http://sourceforge.net/projects/fheroes2         *
 *   Copyright (C) 2012 by Andrey Afletdinov <fheroes2@gmail.com>          *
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
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "army_bar.h"
#include "artifact.h"
#include "buildinginfo.h"
#include "captain.h"
#include "castle.h"
#include "cursor.h"
#include "dialog.h"
#include "game.h"
#include "game_assets.h"
#include "game_hotkeys.h"
#include "game_interface.h"
#include "heroes.h"
#include "heroes_base.h"
#include "icn.h"
#include "image.h"
#include "interface_base.h"
#include "interface_gamearea.h"
#include "interface_icons.h"
#include "interface_list.h"
#include "kingdom.h" // IWYU pragma: associated
#include "localevent.h"
#include "math_base.h"
#include "mp2.h"
#include "resource.h"
#include "screen.h"
#include "skill.h"
#include "skill_bar.h"
#include "tools.h"
#include "translations.h"
#include "ui_button.h"
#include "ui_dialog.h"
#include "ui_kingdom.h"
#include "ui_scrollbar.h"
#include "ui_text.h"
#include "ui_tool.h"
#include "ui_window.h"
#include "world.h"
#if defined( TARGET_NINTENDO_3DS )
// libctru/3ds/svc.h declares typedef enum MapEvent which clashes with fheroes2's struct MapEvent.
#define MapEvent CtrSvcMapEvent
#include <3ds.h>
#undef MapEvent
#include <array>
#include <cmath>
#include <cstdlib>

#include "pal.h"
#include "race.h"
#include "timing.h"
#include "ui_3ds.h"
#endif

namespace
{
    const int32_t scrollbarOffset = 626;

    bool needFadeIn{ false };

    std::string CapturedExtInfoString( const int resource, const PlayerColor color, const Funds & funds )
    {
        std::string output = std::to_string( world.CountCapturedMines( resource, color ) );

        const int32_t vals = funds.Get( resource );

        if ( vals != 0 ) {
            output += " (";
            if ( vals > 0 ) {
                output += '+';
            }
            output += std::to_string( vals );
            output += ')';
        }

        return output;
    }

    void redrawCommonBackground( const fheroes2::Point & dst, const int visibleItems, fheroes2::Image & output )
    {
        // Scrollbar background.
        const fheroes2::Sprite & scrollbar = Assets::getImage( ICN::OVERVIEW, 13 );
        fheroes2::Copy( scrollbar, 0, 0, output, dst.x + scrollbarOffset + 1, dst.y + 17, scrollbar.width(), scrollbar.height() );

        // Items background.
        const fheroes2::Sprite & itemsBack = Assets::getImage( ICN::OVERVIEW, 8 );
        const fheroes2::Sprite & overback = Assets::getImage( ICN::OVERBACK, 0 );
        const int32_t itemsBackWidth = itemsBack.width();
        const int32_t itemsBackHeight = itemsBack.height();
        const int32_t offsetX = dst.x + 30;
        int32_t offsetY = dst.y + 17;
        const int32_t stepY = itemsBackHeight + 4;
        const int32_t overbackOffsetX = dst.x + 29;
        int32_t overbackOffsetY = dst.y + 13;

        for ( int i = 0; i < visibleItems; ++i, offsetY += stepY, overbackOffsetY += stepY ) {
            fheroes2::Copy( itemsBack, 0, 0, output, offsetX, offsetY, itemsBackWidth, itemsBackHeight );
            // Horizontal yellow "grid" lines.
            fheroes2::Copy( overback, 29, 13, output, overbackOffsetX, overbackOffsetY, 595, 4 );
        }

        // Copy one vertical line in case of previous army selection.
        fheroes2::Copy( overback, 29, 12, output, overbackOffsetX, dst.y + 12, 1, 357 );
    }

    struct HeroRow
    {
        Heroes * hero{ nullptr };
        std::unique_ptr<ArmyBar> armyBar;
        std::unique_ptr<ArtifactsBar> artifactsBar;
        std::unique_ptr<SecondarySkillsBar> secSkillsBar;
        std::unique_ptr<PrimarySkillsBar> primSkillsBar;

        explicit HeroRow( Heroes * ptr = nullptr )
        {
            assert( ptr != nullptr );
            Init( ptr );
        }

        HeroRow( const HeroRow & ) = delete;
        HeroRow & operator=( const HeroRow & ) = delete;
        HeroRow( HeroRow && ) = default;
        HeroRow & operator=( HeroRow && ) = default;
        ~HeroRow() = default;

        void Init( Heroes * ptr )
        {
            hero = ptr;

            armyBar = std::make_unique<ArmyBar>( &hero->GetArmy(), true, false );
            armyBar->SetBackground( { 41, 53 }, fheroes2::GetColorId( 72, 28, 0 ) );
            armyBar->setTableSize( { 5, 1 } );
            armyBar->setInBetweenItemsOffset( { -1, 0 } );
            armyBar->setTroopWindowOffsetY( -60 );

            artifactsBar = std::make_unique<ArtifactsBar>( hero, true, false, false, true, nullptr );
            artifactsBar->setTableSize( { 7, 2 } );
            artifactsBar->setInBetweenItemsOffset( { 1, 8 } );
            artifactsBar->SetContent( hero->GetBagArtifacts() );

            secSkillsBar = std::make_unique<SecondarySkillsBar>( *hero );
            secSkillsBar->setTableSize( { 4, 2 } );
            secSkillsBar->setInBetweenItemsOffset( { -1, 8 } );
            secSkillsBar->SetContent( hero->GetSecondarySkills().ToVector() );

            primSkillsBar = std::make_unique<PrimarySkillsBar>( hero, true, false, false );
            primSkillsBar->setTableSize( { 4, 1 } );
            primSkillsBar->setInBetweenItemsOffset( { 2, 0 } );
            primSkillsBar->SetTextOff( 20, -13 );
        }
    };

    class StatsHeroesList : public Interface::ListBox<HeroRow>
    {
    public:
        StatsHeroesList( const fheroes2::Rect & windowArea, const fheroes2::Point & offset, const VecHeroes & heroes );

        bool Refresh( VecHeroes & heroes );

        void RedrawItem( const HeroRow & row, int32_t dstx, int32_t dsty, bool current ) override;
        void RedrawBackground( const fheroes2::Point & dst ) override;

        void ActionCurrentUp() override
        {
            // Do nothing.
        }

        void ActionCurrentDn() override
        {
            // Do nothing.
        }

        void ActionListSingleClick( HeroRow & /* unused */ ) override
        {
            // Do nothing.
        }

        void ActionListDoubleClick( HeroRow & /* unused */ ) override
        {
            // Do nothing.
        }

        void ActionListPressRight( HeroRow & /* unused */ ) override
        {
            // Do nothing.
        }

        void ActionListSingleClick( HeroRow & row, const fheroes2::Point & cursor, int32_t ox, int32_t oy ) override;
        void ActionListDoubleClick( HeroRow & row, const fheroes2::Point & cursor, int32_t ox, int32_t oy ) override;
        void ActionListPressRight( HeroRow & row, const fheroes2::Point & cursor, int32_t ox, int32_t oy ) override;
        bool ActionListCursor( HeroRow & row, const fheroes2::Point & cursor ) override;

    private:
        void SetContent( const VecHeroes & heroes );

        std::vector<HeroRow> content;
        const fheroes2::Rect _windowArea;
    };

    StatsHeroesList::StatsHeroesList( const fheroes2::Rect & windowArea, const fheroes2::Point & offset, const VecHeroes & heroes )
        : Interface::ListBox<HeroRow>( offset )
        , _windowArea( windowArea )
    {
        const fheroes2::Sprite & back = Assets::getImage( ICN::OVERVIEW, 13 );
        const int32_t backHeight = back.height();

        SetTopLeft( offset );
        const int32_t offsetX = offset.x + scrollbarOffset;
        setScrollBarArea( { offsetX + 2, offset.y + 18, back.width(), backHeight - 2 } );

        const fheroes2::Sprite & originalSlider = Assets::getImage( ICN::SCROLL, 4 );
        fheroes2::Image scrollbarSlider = fheroes2::generateScrollbarSlider( originalSlider, false, backHeight - 2, 4, static_cast<int32_t>( heroes.size() ),
                                                                             { 0, 0, originalSlider.width(), 8 }, { 0, 7, originalSlider.width(), 8 } );

        setScrollBarImage( std::move( scrollbarSlider ) );
        SetScrollButtonUp( ICN::SCROLL, 0, 1, { offsetX, offset.y } );
        SetScrollButtonDn( ICN::SCROLL, 2, 3, { offsetX, offset.y + 20 + backHeight } );
        SetAreaMaxItems( 4 );
        SetAreaItems( { offset.x + 30, offset.y + 17, 594, 344 } );
        SetContent( heroes );
    }

    void StatsHeroesList::SetContent( const VecHeroes & heroes )
    {
        content.clear();
        content.reserve( heroes.size() );
        for ( Heroes * hero : heroes ) {
            content.emplace_back( hero );
        }
        SetListContent( content );
    }

    // Updates the UI list according to current list of kingdom heroes.
    // Returns true if we updated something
    bool StatsHeroesList::Refresh( VecHeroes & heroes )
    {
        const size_t contentSize = content.size();

        if ( heroes.size() != contentSize ) {
            const fheroes2::Sprite & back = Assets::getImage( ICN::OVERVIEW, 13 );
            const fheroes2::Sprite & originalSlider = Assets::getImage( ICN::SCROLL, 4 );
            fheroes2::Image scrollbarSlider = fheroes2::generateScrollbarSlider( originalSlider, false, back.height() - 2, 4, static_cast<int32_t>( heroes.size() ),
                                                                                 { 0, 0, originalSlider.width(), 8 }, { 0, 7, originalSlider.width(), 8 } );
            setScrollBarImage( std::move( scrollbarSlider ) );

            SetContent( heroes );

            return true;
        }
        for ( size_t i = 0; i < contentSize; ++i ) {
            if ( heroes[i] != content[i].hero ) {
                SetContent( heroes );
                return true;
            }
        }
        return false;
    }

    void StatsHeroesList::ActionListDoubleClick( HeroRow & row, const fheroes2::Point & cursor, int32_t ox, int32_t oy )
    {
        ActionListSingleClick( row, cursor, ox, oy );
    }

    void StatsHeroesList::ActionListSingleClick( HeroRow & row, const fheroes2::Point & cursor, int32_t ox, int32_t oy )
    {
        if ( row.hero && ( fheroes2::Rect( ox + 5, oy + 4, Interface::IconsBar::getItemWidth(), Interface::IconsBar::getItemHeight() ) & cursor ) ) {
            Game::OpenHeroesDialog( *row.hero, false, false );

            needFadeIn = true;
        }
    }

    void StatsHeroesList::ActionListPressRight( HeroRow & row, const fheroes2::Point & cursor, int32_t ox, int32_t oy )
    {
        if ( row.hero && ( fheroes2::Rect( ox + 5, oy + 4, Interface::IconsBar::getItemWidth(), Interface::IconsBar::getItemHeight() ) & cursor ) ) {
            Dialog::QuickInfoWithIndicationOnRadar( *row.hero, _windowArea );
        }
    }

    bool StatsHeroesList::ActionListCursor( HeroRow & row, const fheroes2::Point & cursor )
    {
        const fheroes2::Point cursorPos( cursor.x, cursor.y );

        if ( ( row.armyBar->GetArea() & cursorPos ) && row.armyBar->QueueEventProcessing() ) {
            if ( row.artifactsBar->isSelected() ) {
                row.artifactsBar->ResetSelected();
            }
            return true;
        }

        if ( ( row.artifactsBar->GetArea() & cursorPos ) && row.artifactsBar->QueueEventProcessing() ) {
            if ( row.armyBar->isSelected() ) {
                row.armyBar->ResetSelected();
            }
            return true;
        }

        if ( ( row.primSkillsBar->GetArea() & cursorPos ) && row.primSkillsBar->QueueEventProcessing() ) {
            return true;
        }

        if ( ( row.secSkillsBar->GetArea() & cursorPos ) && row.secSkillsBar->QueueEventProcessing() ) {
            return true;
        }

        return false;
    }

    void StatsHeroesList::RedrawItem( const HeroRow & row, int32_t dstx, int32_t dsty, bool current )
    {
        (void)current;

        if ( row.hero == nullptr ) {
            // No hero to draw.
            return;
        }

        fheroes2::Display & display = fheroes2::Display::instance();
        fheroes2::Blit( Assets::getImage( ICN::OVERVIEW, 10 ), display, dstx, dsty );

        // base info
        Interface::redrawHeroesIcon( *row.hero, dstx + 5, dsty + 4 );

        int32_t offsetX = dstx + 90;
        const int32_t offsetY = dsty + 22;

        fheroes2::Text text( std::to_string( row.hero->GetAttack() ), fheroes2::FontType::smallWhite() );
        text.draw( offsetX - text.width(), offsetY, display );

        offsetX += 35;
        text.set( std::to_string( row.hero->GetDefense() ), fheroes2::FontType::smallWhite() );
        text.draw( offsetX - text.width(), offsetY, display );

        offsetX += 35;
        text.set( std::to_string( row.hero->GetPower() ), fheroes2::FontType::smallWhite() );
        text.draw( offsetX - text.width(), offsetY, display );

        offsetX += 35;
        text.set( std::to_string( row.hero->GetKnowledge() ), fheroes2::FontType::smallWhite() );
        text.draw( offsetX - text.width(), offsetY, display );

        // primary skills info
        row.primSkillsBar->setRenderingOffset( { dstx + 56, dsty - 3 } );
        row.primSkillsBar->Redraw( display );

        // secondary skills info
        row.secSkillsBar->setRenderingOffset( { dstx + 206, dsty + 3 } );
        row.secSkillsBar->Redraw( display );

        // artifacts info
        row.artifactsBar->setRenderingOffset( { dstx + 348, dsty + 3 } );
        row.artifactsBar->Redraw( display );

        // army info
        row.armyBar->setRenderingOffset( { dstx - 1, dsty + 30 } );
        row.armyBar->Redraw( display );
    }

    void StatsHeroesList::RedrawBackground( const fheroes2::Point & dst )
    {
        fheroes2::Display & display = fheroes2::Display::instance();

        const fheroes2::Sprite & header = Assets::getImage( ICN::OVERVIEW, 6 );
        fheroes2::Copy( header, 0, 0, display, dst.x + 30, dst.y, header.width(), header.height() );

        const int32_t offsetY = dst.y + 3;

        fheroes2::Text text( _( "Hero/Stats" ), fheroes2::FontType::smallWhite() );
        text.draw( dst.x + 130 - text.width() / 2, offsetY, display );

        text.set( _( "Skills" ), fheroes2::FontType::smallWhite() );
        text.draw( dst.x + 300 - text.width() / 2, offsetY, display );

        text.set( _( "Artifacts" ), fheroes2::FontType::smallWhite() );
        text.draw( dst.x + 500 - text.width() / 2, offsetY, display );

        redrawCommonBackground( dst, VisibleItemCount(), display );
    }

    struct CstlRow
    {
        Castle * castle{ nullptr };
        std::unique_ptr<ArmyBar> garrisonArmyBar;
        std::unique_ptr<ArmyBar> heroArmyBar;
        std::unique_ptr<DwellingsBar> dwellingsBar;

        explicit CstlRow( Castle * ptr = nullptr )
        {
            assert( ptr != nullptr );
            Init( ptr );
        }

        CstlRow( const CstlRow & ) = delete;
        CstlRow & operator=( const CstlRow & ) = delete;
        CstlRow( CstlRow && ) = default;
        CstlRow & operator=( CstlRow && ) = default;
        ~CstlRow() = default;

        void Init( Castle * ptr )
        {
            castle = ptr;

            garrisonArmyBar = std::make_unique<ArmyBar>( &castle->GetArmy(), true, false );
            garrisonArmyBar->SetBackground( { 41, 41 }, fheroes2::GetColorId( 40, 12, 0 ) );
            garrisonArmyBar->setTableSize( { 5, 1 } );
            garrisonArmyBar->setInBetweenItemsOffset( { -1, 0 } );
            garrisonArmyBar->setTroopWindowOffsetY( -60 );

            updateHeroArmyBar();

            dwellingsBar = std::make_unique<DwellingsBar>( *castle, fheroes2::Size{ 39, 52 } );
            dwellingsBar->setTableSize( { 6, 1 } );
            dwellingsBar->setInBetweenItemsOffset( { 2, 0 } );
        }

        void updateHeroArmyBar()
        {
            Heroes * hero = world.GetHero( *castle );

            if ( hero ) {
                heroArmyBar = std::make_unique<ArmyBar>( &hero->GetArmy(), true, false );
                heroArmyBar->SetBackground( { 41, 41 }, fheroes2::GetColorId( 40, 12, 0 ) );
                heroArmyBar->setTableSize( { 5, 1 } );
                heroArmyBar->setInBetweenItemsOffset( { -1, 0 } );
            }
            else {
                heroArmyBar.reset();
            }
        }
    };

    class StatsCastlesList : public Interface::ListBox<CstlRow>
    {
    public:
        StatsCastlesList( const fheroes2::Rect & windowArea, const fheroes2::Point & offset, const VecCastles & castles );

        void RedrawItem( const CstlRow & row, int32_t dstx, int32_t dsty, bool current ) override;
        void RedrawBackground( const fheroes2::Point & dst ) override;

        void ActionCurrentUp() override
        {
            // Do nothing.
        }

        void ActionCurrentDn() override
        {
            // Do nothing.
        }

        void ActionListDoubleClick( CstlRow & /* unused */ ) override
        {
            // Do nothing.
        }

        void ActionListSingleClick( CstlRow & /* unused */ ) override
        {
            // Do nothing.
        }

        void ActionListPressRight( CstlRow & /* unused */ ) override
        {
            // Do nothing.
        }

        void ActionListSingleClick( CstlRow & row, const fheroes2::Point & cursor, int32_t ox, int32_t oy ) override;
        void ActionListDoubleClick( CstlRow & row, const fheroes2::Point & cursor, int32_t ox, int32_t oy ) override;
        void ActionListPressRight( CstlRow & row, const fheroes2::Point & cursor, int32_t ox, int32_t oy ) override;
        bool ActionListCursor( CstlRow & row, const fheroes2::Point & cursor ) override;

        void updateHeroArmyBars()
        {
            for ( CstlRow & row : content ) {
                row.updateHeroArmyBar();
            }
        }

    private:
        std::vector<CstlRow> content;
        const fheroes2::Rect _windowArea;
    };

    StatsCastlesList::StatsCastlesList( const fheroes2::Rect & windowArea, const fheroes2::Point & offset, const VecCastles & castles )
        : Interface::ListBox<CstlRow>( offset )
        , _windowArea( windowArea )
    {
        const fheroes2::Sprite & back = Assets::getImage( ICN::OVERVIEW, 13 );
        const int32_t backHeight = back.height();

        SetTopLeft( offset );
        const int32_t offsetX = offset.x + scrollbarOffset;
        setScrollBarArea( { offsetX + 2, offset.y + 18, back.width(), backHeight - 2 } );

        const fheroes2::Sprite & originalSlider = Assets::getImage( ICN::SCROLL, 4 );
        fheroes2::Image scrollbarSlider = fheroes2::generateScrollbarSlider( originalSlider, false, back.height() - 2, 4, static_cast<int32_t>( castles.size() ),
                                                                             { 0, 0, originalSlider.width(), 8 }, { 0, 7, originalSlider.width(), 8 } );

        setScrollBarImage( std::move( scrollbarSlider ) );
        SetScrollButtonUp( ICN::SCROLL, 0, 1, { offsetX, offset.y } );
        SetScrollButtonDn( ICN::SCROLL, 2, 3, { offsetX, offset.y + 20 + backHeight } );
        SetAreaMaxItems( 4 );
        SetAreaItems( { offset.x + 30, offset.y + 17, 594, 344 } );

        content.reserve( castles.size() );

        for ( Castle * castle : castles ) {
            content.emplace_back( castle );
        }

        SetListContent( content );
    }

    void StatsCastlesList::ActionListDoubleClick( CstlRow & row, const fheroes2::Point & cursor, int32_t ox, int32_t oy )
    {
        ActionListSingleClick( row, cursor, ox, oy );
    }

    void StatsCastlesList::ActionListSingleClick( CstlRow & row, const fheroes2::Point & cursor, int32_t ox, int32_t oy )
    {
        if ( row.castle ) {
            // click castle icon
            if ( fheroes2::Rect( ox + 17, oy + 19, Interface::IconsBar::getItemWidth(), Interface::IconsBar::getItemHeight() ) & cursor ) {
                Game::OpenCastleDialog( *row.castle, false, false );
            }

            // click hero icon
            else if ( fheroes2::Rect( ox + 82, oy + 19, Interface::IconsBar::getItemWidth(), Interface::IconsBar::getItemHeight() ) & cursor ) {
                Heroes * hero = row.castle->GetHero();

                if ( !hero ) {
                    return;
                }

                Game::OpenHeroesDialog( *hero, false, false );
            }
            else {
                return;
            }

            needFadeIn = true;
        }
    }

    void StatsCastlesList::ActionListPressRight( CstlRow & row, const fheroes2::Point & cursor, int32_t ox, int32_t oy )
    {
        if ( row.castle ) {
            if ( fheroes2::Rect( ox + 17, oy + 19, Interface::IconsBar::getItemWidth(), Interface::IconsBar::getItemHeight() ) & cursor ) {
                Dialog::QuickInfoWithIndicationOnRadar( *row.castle, _windowArea );
            }
            else if ( fheroes2::Rect( ox + 82, oy + 19, Interface::IconsBar::getItemWidth(), Interface::IconsBar::getItemHeight() ) & cursor ) {
                const Heroes * hero = row.castle->GetHero();
                if ( hero ) {
                    Dialog::QuickInfoWithIndicationOnRadar( *hero, _windowArea );
                }
                else if ( row.castle->isBuild( BUILD_CAPTAIN ) ) {
                    Dialog::QuickInfoWithIndicationOnRadar( row.castle->GetCaptain(), _windowArea );
                }
            }
        }
    }

    bool StatsCastlesList::ActionListCursor( CstlRow & row, const fheroes2::Point & cursor )
    {
        const fheroes2::Point cursorPos( cursor.x, cursor.y );

        if ( row.garrisonArmyBar && ( row.garrisonArmyBar->GetArea() & cursorPos )
             && ( row.heroArmyBar ? row.garrisonArmyBar->QueueEventProcessing( *row.heroArmyBar ) : row.garrisonArmyBar->QueueEventProcessing() ) ) {
            if ( row.heroArmyBar && row.heroArmyBar->isSelected() ) {
                row.heroArmyBar->ResetSelected();
            }
            return true;
        }

        if ( row.heroArmyBar && ( row.heroArmyBar->GetArea() & cursorPos )
             && ( row.garrisonArmyBar ? row.heroArmyBar->QueueEventProcessing( *row.garrisonArmyBar ) : row.heroArmyBar->QueueEventProcessing() ) ) {
            if ( row.garrisonArmyBar && row.garrisonArmyBar->isSelected() ) {
                row.garrisonArmyBar->ResetSelected();
            }
            return true;
        }

        if ( row.dwellingsBar && ( row.dwellingsBar->GetArea() & cursorPos ) && row.dwellingsBar->QueueEventProcessing() ) {
            if ( row.heroArmyBar && row.heroArmyBar->isSelected() ) {
                row.heroArmyBar->ResetSelected();
            }
            if ( row.garrisonArmyBar && row.garrisonArmyBar->isSelected() ) {
                row.garrisonArmyBar->ResetSelected();
            }
            return true;
        }

        return false;
    }

    void StatsCastlesList::RedrawItem( const CstlRow & row, int32_t dstx, int32_t dsty, bool current )
    {
        (void)current;

        if ( row.castle == nullptr ) {
            // No castle to draw.
            return;
        }

        fheroes2::Display & display = fheroes2::Display::instance();

        fheroes2::Blit( Assets::getImage( ICN::OVERVIEW, 11 ), display, dstx, dsty );

        // base info
        Interface::redrawCastleIcon( *row.castle, dstx + 17, dsty + 19 );

        const Heroes * hero = row.castle->GetHero();

        if ( hero ) {
            Interface::redrawHeroesIcon( *hero, dstx + 82, dsty + 19 );
            const std::string sep = "-";

            const fheroes2::Text text( std::to_string( hero->GetAttack() ) + sep + std::to_string( hero->GetDefense() ) + sep + std::to_string( hero->GetPower() ) + sep
                                           + std::to_string( hero->GetKnowledge() ),
                                       fheroes2::FontType::smallWhite() );
            text.draw( dstx + 104 - text.width() / 2, dsty + 45, display );
        }
        else if ( row.castle->GetCaptain().isValid() ) {
            const Captain & captain = row.castle->GetCaptain();
            captain.PortraitRedraw( dstx + 82, dsty + 19, PORT_SMALL, display );
            const std::string sep = "-";

            const fheroes2::Text text( std::to_string( captain.GetAttack() ) + sep + std::to_string( captain.GetDefense() ) + sep + std::to_string( captain.GetPower() )
                                           + sep + std::to_string( captain.GetKnowledge() ),
                                       fheroes2::FontType::smallWhite() );
            text.draw( dstx + 104 - text.width() / 2, dsty + 45, display );
        }

        const fheroes2::Text text( row.castle->GetName(), fheroes2::FontType::smallWhite() );
        text.draw( dstx + 72 - text.width() / 2, dsty + 63, display );

        // army info
        if ( row.garrisonArmyBar ) {
            row.garrisonArmyBar->setRenderingOffset( { dstx + 146, row.heroArmyBar ? dsty : dsty + 20 } );
            row.garrisonArmyBar->Redraw( display );
        }

        if ( row.heroArmyBar ) {
            row.heroArmyBar->setRenderingOffset( { dstx + 146, row.garrisonArmyBar ? dsty + 41 : dsty + 20 } );
            row.heroArmyBar->Redraw( display );
        }

        row.dwellingsBar->setRenderingOffset( { dstx + 349, dsty + 15 } );
        row.dwellingsBar->Redraw( display );
    }

    void StatsCastlesList::RedrawBackground( const fheroes2::Point & dst )
    {
        fheroes2::Display & display = fheroes2::Display::instance();

        const fheroes2::Sprite & header = Assets::getImage( ICN::OVERVIEW, 7 );
        fheroes2::Copy( header, 0, 0, display, dst.x + 30, dst.y, header.width(), header.height() );

        const int32_t offsetY = dst.y + 3;

        fheroes2::Text text( _( "Town/Castle" ), fheroes2::FontType::smallWhite() );
        text.draw( dst.x + 105 - text.width() / 2, offsetY, display );

        text.set( _( "Garrison" ), fheroes2::FontType::smallWhite() );
        text.draw( dst.x + 275 - text.width() / 2, offsetY, display );

        text.set( _( "Available" ), fheroes2::FontType::smallWhite() );
        text.draw( dst.x + 500 - text.width() / 2, offsetY, display );

        redrawCommonBackground( dst, VisibleItemCount(), display );
    }

    void RedrawIncomeInfo( const fheroes2::Point & pt, const Kingdom & myKingdom )
    {
        const Funds income = myKingdom.GetIncome( Kingdom::INCOME_ARTIFACTS | Kingdom::INCOME_HERO_SKILLS | Kingdom::INCOME_CAMPAIGN_BONUS );
        const int32_t offsetY = pt.y + 410;
        fheroes2::Display & display = fheroes2::Display::instance();

        fheroes2::Text text( CapturedExtInfoString( Resource::WOOD, myKingdom.GetColor(), income ), fheroes2::FontType::smallWhite() );
        text.draw( pt.x + 54 - text.width() / 2, offsetY, display );

        text.set( CapturedExtInfoString( Resource::MERCURY, myKingdom.GetColor(), income ), fheroes2::FontType::smallWhite() );
        text.draw( pt.x + 146 - text.width() / 2, offsetY, display );

        text.set( CapturedExtInfoString( Resource::ORE, myKingdom.GetColor(), income ), fheroes2::FontType::smallWhite() );
        text.draw( pt.x + 228 - text.width() / 2, offsetY, display );

        text.set( CapturedExtInfoString( Resource::SULFUR, myKingdom.GetColor(), income ), fheroes2::FontType::smallWhite() );
        text.draw( pt.x + 294 - text.width() / 2, offsetY, display );

        text.set( CapturedExtInfoString( Resource::CRYSTAL, myKingdom.GetColor(), income ), fheroes2::FontType::smallWhite() );
        text.draw( pt.x + 360 - text.width() / 2, offsetY, display );

        text.set( CapturedExtInfoString( Resource::GEMS, myKingdom.GetColor(), income ), fheroes2::FontType::smallWhite() );
        text.draw( pt.x + 428 - text.width() / 2, offsetY, display );

        text.set( CapturedExtInfoString( Resource::GOLD, myKingdom.GetColor(), income ), fheroes2::FontType::smallWhite() );
        text.draw( pt.x + 494 - text.width() / 2, offsetY, display );
    }

    void RedrawFundsInfo( const fheroes2::Point & pt, const Kingdom & myKingdom )
    {
        const Funds & funds = myKingdom.GetFunds();
        int32_t offsetY = pt.y + 450;

        fheroes2::Display & display = fheroes2::Display::instance();
        fheroes2::Blit( Assets::getImage( ICN::OVERBACK, 0 ), 4, 422, display, pt.x + 4, pt.y + 422, 530, 56 );

        fheroes2::Text text( std::to_string( funds.wood ), fheroes2::FontType::smallWhite() );
        text.draw( pt.x + 56 - text.width() / 2, offsetY, display );

        text.set( std::to_string( funds.mercury ), fheroes2::FontType::smallWhite() );
        text.draw( pt.x + 146 - text.width() / 2, offsetY, display );

        text.set( std::to_string( funds.ore ), fheroes2::FontType::smallWhite() );
        text.draw( pt.x + 226 - text.width() / 2, offsetY, display );

        text.set( std::to_string( funds.sulfur ), fheroes2::FontType::smallWhite() );
        text.draw( pt.x + 294 - text.width() / 2, offsetY, display );

        text.set( std::to_string( funds.crystal ), fheroes2::FontType::smallWhite() );
        text.draw( pt.x + 362 - text.width() / 2, offsetY, display );

        text.set( std::to_string( funds.gems ), fheroes2::FontType::smallWhite() );
        text.draw( pt.x + 428 - text.width() / 2, offsetY, display );

        text.set( std::to_string( funds.gold ), fheroes2::FontType::smallWhite() );
        text.draw( pt.x + 496 - text.width() / 2, offsetY, display );

        offsetY += 14;
        text.set( _( "Gold Per Day:" ) + std::string( " " ) + std::to_string( myKingdom.GetIncome().Get( Resource::GOLD ) ), fheroes2::FontType::smallWhite() );
        text.draw( pt.x + 180, offsetY, display );

        std::string msg = _( "Day: %{day}" );
        StringReplace( msg, "%{day}", world.GetDay() );
        text.set( msg, fheroes2::FontType::smallWhite() );
        text.draw( pt.x + 360, offsetY, display );

        // Show Lighthouse count
        const uint32_t lighthouseCount = world.CountCapturedObject( MP2::OBJ_LIGHTHOUSE, myKingdom.GetColor() );
        text.set( std::to_string( lighthouseCount ), fheroes2::FontType::smallWhite() );
        text.draw( pt.x + 105, offsetY, display );

        const fheroes2::Sprite & lighthouse = Assets::getImage( ICN::OVERVIEW, 14 );
        fheroes2::Blit( lighthouse, 0, 0, display, pt.x + 100 - lighthouse.width(), pt.y + 459, lighthouse.width(), lighthouse.height() );
    }
}

void Kingdom::openOverviewDialog()
{
    Game::SetUpdateSoundsOnFocusUpdate( false );

    fheroes2::Display & display = fheroes2::Display::instance();

#if defined( TARGET_NINTENDO_3DS )
    {
        const fheroes2::ImageRestorer screenRestorer( display, 0, 0, display.width(), display.height() );
        const fheroes2::Scope3DSNativeDialog nativeScope( true );
        fheroes2::set3DSDialogDimBackground( false );
        fheroes2::set3DSDialogCancelable( true );
        fheroes2::set3DSDialogCustomNav( true );
        const CursorRestorer cursorRestorer( true, Cursor::POINTER );

        const uint8_t colorDarkBg = fheroes2::GetColorId( 24, 18, 12 );
        const uint8_t colorBorder = fheroes2::GetColorId( 118, 86, 46 );

        constexpr int32_t tabHeroesX = 12;
        constexpr int32_t tabTownsX = 164;
        constexpr int32_t tabY = 252;
        constexpr int32_t tabW = 144;
        constexpr int32_t tabH = 24;
        const fheroes2::Rect tabHeroesRect{ tabHeroesX, tabY, tabW, tabH };
        const fheroes2::Rect tabTownsRect{ tabTownsX, tabY, tabW, tabH };

        constexpr int32_t listX = 14;
        constexpr int32_t listY = 282;
        constexpr int32_t listW = 282;
        constexpr int32_t listH = 152;
        constexpr int32_t btnH = 34;
        constexpr int32_t gap = 4;
        constexpr int32_t pitch = btnH + gap;

        const fheroes2::Rect btnOpenRect{ 12, 440, 94, 28 };
        const fheroes2::Rect btnIncomeRect{ 113, 440, 94, 28 };
        const fheroes2::Rect btnExitRect{ 214, 440, 94, 28 };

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

        bool showCastles = Modes( KINGDOM_OVERVIEW_CASTLE_SELECTION );
        int selectedHero = heroes.empty() ? -1 : std::clamp<int>( static_cast<int>( _topHeroInKingdomView ), 0, static_cast<int>( heroes.size() ) - 1 );
        int selectedCastle = castles.empty() ? -1 : std::clamp<int>( static_cast<int>( _topCastleInKingdomView ), 0, static_cast<int>( castles.size() ) - 1 );
        int pressedIndex = -1;
        bool pressedOpen = false;
        bool pressedIncome = false;
        bool pressedExit = false;
        uint32_t worldMapRedrawMask = 0;

        fheroes2::draw3DSPanel( { 0, 0, 400, 240 }, _( "Kingdom Overview" ) );
        fheroes2::draw3DSPanel( { 0, 240, 320, 240 } );

        fheroes2::ImageRestorer topContentRestorer( display, 12, 36, 376, 192 );
        fheroes2::ImageRestorer tabsBackground( display, 12, tabY, 296, tabH );
        fheroes2::ImageRestorer listBackground( display, listX, listY, 296, listH );
        fheroes2::ImageRestorer actionsBackground( display, 12, 440, 296, 28 );

        fheroes2::Image listBuffer( listW, listH );
        listBuffer._disableTransformLayer();

        struct RowSprite
        {
            std::string label;
            bool built{ false };
            fheroes2::Sprite def;
            fheroes2::Sprite foc;
            fheroes2::Sprite prs;
            fheroes2::Sprite dis;
        };
        std::vector<RowSprite> rows;
        int32_t totalListH = 0;
        int32_t maxScroll = 0;
        double targetScroll = 0.0;
        double currentScroll = 0.0;

        fheroes2::Sprite tabHDef, tabHFoc, tabHPrs, tabHDis;
        fheroes2::Sprite tabCDef, tabCFoc, tabCPrs, tabCDis;
        fheroes2::Sprite openDef, openFoc, openPrs, openDis;
        fheroes2::Sprite incDef, incFoc, incPrs, incDis;
        fheroes2::Sprite exitDef, exitFoc, exitPrs, exitDis;
        fheroes2::make3DSButtonSprites( _( "Open" ), btnOpenRect.width, btnOpenRect.height, openDef, openFoc, openPrs, openDis );
        fheroes2::make3DSButtonSprites( _( "Income" ), btnIncomeRect.width, btnIncomeRect.height, incDef, incFoc, incPrs, incDis );
        fheroes2::make3DSButtonSprites( _( "Exit" ), btnExitRect.width, btnExitRect.height, exitDef, exitFoc, exitPrs, exitDis );

        const auto rebuildTabSprites = [&]() {
            const std::string hLabel = std::string( _( "Heroes" ) ) + " (" + std::to_string( heroes.size() ) + ")";
            const std::string cLabel = std::string( _( "Towns" ) ) + " (" + std::to_string( castles.size() ) + ")";
            fheroes2::make3DSButtonSprites( hLabel, tabW, tabH, tabHDef, tabHFoc, tabHPrs, tabHDis );
            fheroes2::make3DSButtonSprites( cLabel, tabW, tabH, tabCDef, tabCFoc, tabCPrs, tabCDis );
        };

        const auto rebuildRows = [&]() {
            rows.clear();
            if ( showCastles ) {
                rows.reserve( castles.size() );
                for ( const Castle * c : castles ) {
                    RowSprite rs;
                    rs.label = c ? ( c->GetName() + ( c->Modes( Castle::ALLOW_TO_BUILD_TODAY ) ? " *" : "" ) ) : std::string();
                    rows.push_back( std::move( rs ) );
                }
                if ( castles.empty() ) {
                    selectedCastle = -1;
                }
                else {
                    selectedCastle = std::clamp<int>( selectedCastle < 0 ? 0 : selectedCastle, 0, static_cast<int>( castles.size() ) - 1 );
                }
            }
            else {
                rows.reserve( heroes.size() );
                for ( const Heroes * h : heroes ) {
                    RowSprite rs;
                    rs.label = h ? ( h->GetName() + " (" + _( "Lv" ) + " " + std::to_string( h->GetLevel() ) + ")" ) : std::string();
                    rows.push_back( std::move( rs ) );
                }
                if ( heroes.empty() ) {
                    selectedHero = -1;
                }
                else {
                    selectedHero = std::clamp<int>( selectedHero < 0 ? 0 : selectedHero, 0, static_cast<int>( heroes.size() ) - 1 );
                }
            }
            totalListH = rows.empty() ? 0 : static_cast<int32_t>( rows.size() ) * btnH + static_cast<int32_t>( rows.size() - 1 ) * gap;
            maxScroll = std::max<int32_t>( 0, totalListH - listH );
            pressedIndex = -1;
        };

        const auto activeSelection = [&]() -> int { return showCastles ? selectedCastle : selectedHero; };
        const auto setActiveSelection = [&]( const int idx ) {
            if ( showCastles ) {
                selectedCastle = idx;
            }
            else {
                selectedHero = idx;
            }
        };

        const auto ensureSelectedVisible = [&]() {
            const int idx = activeSelection();
            if ( idx < 0 || maxScroll <= 0 ) {
                targetScroll = 0.0;
                return;
            }
            const int32_t itemTop = idx * pitch;
            const int32_t itemBottom = itemTop + btnH;
            if ( itemTop < targetScroll ) {
                targetScroll = std::max<double>( 0.0, static_cast<double>( itemTop ) );
            }
            else if ( itemBottom > targetScroll + listH ) {
                targetScroll = std::min<double>( static_cast<double>( maxScroll ), static_cast<double>( itemBottom - listH ) );
            }
        };

        const auto redrawTop = [&]() {
            topContentRestorer.restore();
            if ( !showCastles ) {
                if ( selectedHero < 0 || static_cast<size_t>( selectedHero ) >= heroes.size() || !heroes[static_cast<size_t>( selectedHero )] ) {
                    const fheroes2::Text emptyTxt( _( "No heroes available." ), fheroes2::FontType::normalWhite() );
                    emptyTxt.draw( 200 - emptyTxt.width() / 2, 82, display );
                }
                else {
                    Heroes * h = heroes[static_cast<size_t>( selectedHero )];
                    const fheroes2::Sprite & portrait = h->GetPortrait( PORT_MEDIUM );
                    h->PortraitRedraw( 18, 42, PORT_MEDIUM, display );
                    if ( !portrait.empty() ) {
                        fheroes2::DrawRect( display, { 17, 41, portrait.width() + 2, portrait.height() + 2 }, colorBorder );
                    }
                    fheroes2::Text( truncateToWidth( h->GetName(), fheroes2::FontType::normalYellow(), 296 ), fheroes2::FontType::normalYellow() )
                        .draw( 76, 42, 300, display );
                    const std::string lvLine = std::string( _( "Lv" ) ) + " " + std::to_string( h->GetLevel() ) + " " + Race::String( h->GetRace() ) + "   "
                                               + _( "SP" ) + ": " + std::to_string( h->GetSpellPoints() ) + "/" + std::to_string( h->GetMaxSpellPoints() );
                    fheroes2::Text( lvLine, fheroes2::FontType::smallWhite() ).draw( 76, 60, 300, display );
                    const std::string statsLine = std::string( _( "Atk" ) ) + " " + std::to_string( h->GetAttack() ) + "  " + _( "Def" ) + " "
                                                  + std::to_string( h->GetDefense() ) + "  " + _( "Pwr" ) + " " + std::to_string( h->GetPower() ) + "  "
                                                  + _( "Knw" ) + " " + std::to_string( h->GetKnowledge() );
                    fheroes2::Text( statsLine, fheroes2::FontType::smallWhite() ).draw( 76, 75, 300, display );

                    ArmyBar armyBar( &h->GetArmy(), true, true, false, false );
                    armyBar.setTableSize( { 5, 1 } );
                    armyBar.setInBetweenItemsOffset( { 5, 0 } );
                    armyBar.setRenderingOffset( { 18, 94 } );
                    armyBar.Redraw( display );

                    int artCount = 0;
                    for ( const auto & art : h->GetBagArtifacts() ) {
                        if ( art.isValid() ) {
                            ++artCount;
                        }
                    }
                    fheroes2::Text( std::string( _( "Move" ) ) + ": " + std::to_string( h->GetMovePoints() ) + "/" + std::to_string( h->GetMaxMovePoints() ),
                                    fheroes2::FontType::smallWhite() )
                        .draw( 262, 96, 120, display );
                    fheroes2::Text( std::string( _( "Mor" ) ) + ": " + std::to_string( h->GetMorale() ) + "  " + _( "Lck" ) + ": " + std::to_string( h->GetLuck() ),
                                    fheroes2::FontType::smallWhite() )
                        .draw( 262, 111, 120, display );
                    fheroes2::Text( std::string( _( "Artifacts" ) ) + ": " + std::to_string( artCount ), fheroes2::FontType::smallWhite() )
                        .draw( 262, 126, 120, display );
                }
            }
            else {
                if ( selectedCastle < 0 || static_cast<size_t>( selectedCastle ) >= castles.size() || !castles[static_cast<size_t>( selectedCastle )] ) {
                    const fheroes2::Text emptyTxt( _( "No towns or castles." ), fheroes2::FontType::normalWhite() );
                    emptyTxt.draw( 200 - emptyTxt.width() / 2, 82, display );
                }
                else {
                    Castle * c = castles[static_cast<size_t>( selectedCastle )];
                    Interface::redrawCastleIcon( *c, 18, 42 );
                    if ( const Heroes * vh = c->GetHero(); vh != nullptr ) {
                        Interface::redrawHeroesIcon( *vh, 18, 66 );
                    }
                    fheroes2::Text( truncateToWidth( c->GetName(), fheroes2::FontType::normalYellow(), 296 ), fheroes2::FontType::normalYellow() )
                        .draw( 76, 42, 300, display );
                    const std::string kindLine = std::string( c->isCastle() ? _( "Castle" ) : _( "Town" ) ) + " - " + Race::String( c->GetRace() )
                                                 + ( c->Modes( Castle::ALLOW_TO_BUILD_TODAY ) ? "  [Can Build]" : "  [Built]" );
                    fheroes2::Text( truncateToWidth( kindLine, fheroes2::FontType::smallWhite(), 300 ), fheroes2::FontType::smallWhite() )
                        .draw( 76, 60, 300, display );
                    const std::string heroLine = c->GetHero() ? ( std::string( _( "Hero" ) ) + ": " + c->GetHero()->GetName() ) : std::string( _( "No visiting hero" ) );
                    fheroes2::Text( truncateToWidth( heroLine, fheroes2::FontType::smallWhite(), 300 ), fheroes2::FontType::smallWhite() )
                        .draw( 76, 75, 300, display );

                    ArmyBar armyBar( &c->GetActualArmy(), true, true, false, false );
                    armyBar.setTableSize( { 5, 1 } );
                    armyBar.setInBetweenItemsOffset( { 5, 0 } );
                    armyBar.setRenderingOffset( { 18, 94 } );
                    armyBar.Redraw( display );

                    fheroes2::Text( std::string( _( "Mage Guild" ) ) + ": " + _( "Lv" ) + " " + std::to_string( c->GetLevelMageGuild() ),
                                    fheroes2::FontType::smallWhite() )
                        .draw( 262, 96, 120, display );
                    fheroes2::Text( std::string( _( "Buildings" ) ) + ": " + std::to_string( c->CountBuildings() ), fheroes2::FontType::smallWhite() )
                        .draw( 262, 111, 120, display );
                    fheroes2::Text( std::string( _( "Day" ) ) + ": " + std::to_string( world.GetDay() ), fheroes2::FontType::smallWhite() )
                        .draw( 262, 126, 120, display );
                }
            }

            fheroes2::Fill( display, 14, 144, 372, 82, colorDarkBg );
            fheroes2::DrawRect( display, { 14, 144, 372, 82 }, colorBorder );
            const Funds income = GetIncome( INCOME_ARTIFACTS | INCOME_HERO_SKILLS | INCOME_CAMPAIGN_BONUS );
            const Funds & curFunds = GetFunds();
            const uint32_t lighthouseCount = world.CountCapturedObject( MP2::OBJ_LIGHTHOUSE, GetColor() );
            const std::string resHeader = std::string( _( "Day" ) ) + ": " + std::to_string( world.GetDay() ) + "   " + _( "Gold/Day" ) + ": +"
                                          + std::to_string( income.gold ) + "   " + _( "Lighthouses" ) + ": " + std::to_string( lighthouseCount );
            fheroes2::Text( resHeader, fheroes2::FontType::smallYellow() ).draw( 22, 148, 356, display );

            const std::array<int, 7> resTypes{ Resource::WOOD, Resource::MERCURY, Resource::ORE, Resource::SULFUR, Resource::CRYSTAL, Resource::GEMS, Resource::GOLD };
            for ( size_t i = 0; i < resTypes.size(); ++i ) {
                const int32_t colX = 18 + static_cast<int32_t>( i ) * 52;
                const int res = resTypes[i];
                const fheroes2::Sprite & icon = Assets::getImage( ICN::RESOURCE, Resource::getIconIcnIndex( res ) );
                fheroes2::drawFittedSprite3DS( icon, display, { colX + 13, 165, 26, 20 } );
                const fheroes2::Text amtTxt( std::to_string( curFunds.Get( res ) ), fheroes2::FontType::smallWhite() );
                amtTxt.draw( colX + 26 - amtTxt.width() / 2, 189, display );
                const fheroes2::Text mineTxt( CapturedExtInfoString( res, GetColor(), income ), fheroes2::FontType::smallYellow() );
                mineTxt.draw( colX + 26 - mineTxt.width() / 2, 206, display );
            }
        };

        const auto redrawTabs = [&]() {
            tabsBackground.restore();
            const fheroes2::Sprite & hSpr = !showCastles ? tabHFoc : tabHDef;
            const fheroes2::Sprite & cSpr = showCastles ? tabCFoc : tabCDef;
            fheroes2::Copy( hSpr, 0, 0, display, tabHeroesRect.x, tabHeroesRect.y, tabHeroesRect.width, tabHeroesRect.height );
            fheroes2::Copy( cSpr, 0, 0, display, tabTownsRect.x, tabTownsRect.y, tabTownsRect.width, tabTownsRect.height );
        };

        const auto redrawActions = [&]() {
            actionsBackground.restore();
            const bool canOpen = activeSelection() >= 0;
            const fheroes2::Sprite & openSpr = !canOpen ? openDis : ( pressedOpen ? openPrs : openDef );
            const fheroes2::Sprite & incSpr = pressedIncome ? incPrs : incDef;
            const fheroes2::Sprite & exitSpr = pressedExit ? exitPrs : exitDef;
            fheroes2::Copy( openSpr, 0, 0, display, btnOpenRect.x, btnOpenRect.y, btnOpenRect.width, btnOpenRect.height );
            fheroes2::Copy( incSpr, 0, 0, display, btnIncomeRect.x, btnIncomeRect.y, btnIncomeRect.width, btnIncomeRect.height );
            fheroes2::Copy( exitSpr, 0, 0, display, btnExitRect.x, btnExitRect.y, btnExitRect.width, btnExitRect.height );
        };

        const auto redrawList = [&]() {
            listBackground.restore();
            if ( rows.empty() ) {
                return;
            }
            fheroes2::Copy( display, listX, listY, listBuffer, 0, 0, listW, listH );
            const int32_t scrollPx = static_cast<int32_t>( std::lround( currentScroll ) );
            const int sel = activeSelection();
            for ( size_t i = 0; i < rows.size(); ++i ) {
                const int32_t iy = static_cast<int32_t>( i ) * pitch - scrollPx;
                if ( iy + btnH <= 0 || iy >= listH ) {
                    continue;
                }
                if ( !rows[i].built ) {
                    fheroes2::make3DSButtonSprites( rows[i].label, listW, btnH, rows[i].def, rows[i].foc, rows[i].prs, rows[i].dis );
                    rows[i].built = true;
                }
                const fheroes2::Sprite & spr = ( static_cast<int>( i ) == pressedIndex ) ? rows[i].prs
                                               : ( static_cast<int>( i ) == sel )        ? rows[i].foc
                                                                                         : rows[i].def;
                const int32_t srcY = iy < 0 ? -iy : 0;
                const int32_t dstY = std::max<int32_t>( 0, iy );
                const int32_t drawH = std::min<int32_t>( btnH - srcY, listH - dstY );
                if ( drawH > 0 ) {
                    fheroes2::Copy( spr, 0, srcY, listBuffer, 0, dstY, listW, drawH );
                }
            }
            fheroes2::Copy( listBuffer, 0, 0, display, listX, listY, listW, listH );
            if ( maxScroll > 0 ) {
                fheroes2::draw3DSScrollbar( display, { 300, listY, 6, listH }, scrollPx, maxScroll, listH, totalListH );
            }
        };

        const auto hitTestRow = [&]( const fheroes2::Point & pt ) -> int {
            if ( pt.x < listX || pt.x >= listX + listW || pt.y < listY || pt.y >= listY + listH ) {
                return -1;
            }
            const int32_t scrollPx = static_cast<int32_t>( std::lround( currentScroll ) );
            const int32_t ly = pt.y - listY + scrollPx;
            if ( ly < 0 ) {
                return -1;
            }
            const int idx = ly / pitch;
            if ( idx < 0 || static_cast<size_t>( idx ) >= rows.size() ) {
                return -1;
            }
            if ( ly - idx * pitch >= btnH ) {
                return -1;
            }
            return idx;
        };

        const auto switchTab = [&]( const bool toCastles ) -> bool {
            if ( showCastles == toCastles ) {
                return false;
            }
            showCastles = toCastles;
            if ( showCastles ) {
                SetModes( KINGDOM_OVERVIEW_CASTLE_SELECTION );
            }
            else {
                ResetModes( KINGDOM_OVERVIEW_CASTLE_SELECTION );
            }
            rebuildRows();
            ensureSelectedVisible();
            currentScroll = targetScroll;
            return true;
        };

        const auto openSelected = [&]() {
            if ( showCastles ) {
                if ( selectedCastle >= 0 && static_cast<size_t>( selectedCastle ) < castles.size() && castles[static_cast<size_t>( selectedCastle )] ) {
                    Game::OpenCastleDialog( *castles[static_cast<size_t>( selectedCastle )], false, false );
                }
            }
            else {
                if ( selectedHero >= 0 && static_cast<size_t>( selectedHero ) < heroes.size() && heroes[static_cast<size_t>( selectedHero )] ) {
                    Game::OpenHeroesDialog( *heroes[static_cast<size_t>( selectedHero )], false, false );
                }
            }
            worldMapRedrawMask |= Interface::AdventureMap::Get().getRedrawMask() | Interface::REDRAW_HEROES;
            rebuildTabSprites();
            rebuildRows();
            ensureSelectedVisible();
            currentScroll = targetScroll;
        };

        rebuildTabSprites();
        rebuildRows();
        ensureSelectedVisible();
        currentScroll = targetScroll;
        redrawTop();
        redrawTabs();
        redrawList();
        redrawActions();
        display.render();

        fheroes2::Time frameTimer;
        int prevDir = 0;
        double dirRepeat = 0.0;
        bool touchTracking = false;
        bool touchMoved = false;
        bool touchAlreadySelected = false;
        int32_t touchStartY = 0;
        int32_t touchLastY = 0;
        int lastDrawnScroll = static_cast<int>( std::lround( currentScroll ) );

        LocalEvent & le = LocalEvent::Get();
        while ( le.HandleEvents() ) {
            const double dt = std::clamp( frameTimer.getS(), 0.001, 0.05 );
            frameTimer.reset();
            bool topDirty = false;
            bool tabsDirty = false;
            bool listDirty = false;
            bool actionsDirty = false;

            const uint32_t down = hidKeysDown();
            const uint32_t held = hidKeysHeld();
            circlePosition circle{};
            hidCircleRead( &circle );

            if ( down & ( KEY_B | KEY_SELECT ) ) {
                break;
            }
            if ( down & ( KEY_L | KEY_R | KEY_DLEFT | KEY_DRIGHT ) ) {
                if ( switchTab( !showCastles ) ) {
                    topDirty = tabsDirty = listDirty = actionsDirty = true;
                }
            }
            if ( down & KEY_X ) {
                fheroes2::showKingdomIncome( *this, Dialog::OK );
                topDirty = tabsDirty = listDirty = actionsDirty = true;
            }
            if ( ( down & ( KEY_A | KEY_START ) ) && activeSelection() >= 0 ) {
                openSelected();
                topDirty = tabsDirty = listDirty = actionsDirty = true;
            }

            if ( !rows.empty() ) {
                const int dpadDir = static_cast<int>( ( held & KEY_DDOWN ) != 0 ) - static_cast<int>( ( held & KEY_DUP ) != 0 );
                const int stickDir = ( circle.dy > 60 ) ? -1 : ( ( circle.dy < -60 ) ? 1 : 0 );
                const int dir = dpadDir ? dpadDir : stickDir;
                if ( dir != 0 ) {
                    dirRepeat += dt;
                    if ( dir != prevDir || dirRepeat >= 0.24 ) {
                        const int cur = activeSelection();
                        const int count = static_cast<int>( rows.size() );
                        const int nextIdx = ( cur + dir + count ) % count;
                        if ( nextIdx != cur ) {
                            setActiveSelection( nextIdx );
                            ensureSelectedVisible();
                            topDirty = listDirty = true;
                        }
                        dirRepeat = ( dir == prevDir ) ? 0.13 : 0.0;
                    }
                }
                else {
                    dirRepeat = 0.0;
                }
                prevDir = dir;
            }

            if ( down & KEY_TOUCH ) {
                touchPosition tp{};
                hidTouchRead( &tp );
                const fheroes2::Point touchPt( tp.px, tp.py + 240 );
                if ( tabHeroesRect & touchPt ) {
                    if ( switchTab( false ) ) {
                        topDirty = tabsDirty = listDirty = actionsDirty = true;
                    }
                }
                else if ( tabTownsRect & touchPt ) {
                    if ( switchTab( true ) ) {
                        topDirty = tabsDirty = listDirty = actionsDirty = true;
                    }
                }
                else if ( btnExitRect & touchPt ) {
                    pressedExit = true;
                    actionsDirty = true;
                }
                else if ( btnIncomeRect & touchPt ) {
                    pressedIncome = true;
                    actionsDirty = true;
                }
                else if ( ( btnOpenRect & touchPt ) && activeSelection() >= 0 ) {
                    pressedOpen = true;
                    actionsDirty = true;
                }
                else if ( touchPt.x >= listX && touchPt.x < listX + listW && touchPt.y >= listY && touchPt.y < listY + listH ) {
                    touchTracking = true;
                    touchMoved = false;
                    touchAlreadySelected = false;
                    touchStartY = touchPt.y;
                    touchLastY = touchPt.y;
                    const int hit = hitTestRow( touchPt );
                    if ( hit >= 0 ) {
                        pressedIndex = hit;
                        touchAlreadySelected = ( hit == activeSelection() );
                        if ( hit != activeSelection() ) {
                            setActiveSelection( hit );
                            ensureSelectedVisible();
                            topDirty = actionsDirty = true;
                        }
                        listDirty = true;
                    }
                }
            }
            else if ( held & KEY_TOUCH ) {
                if ( touchTracking ) {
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
            }
            else {
                if ( pressedExit ) {
                    pressedExit = false;
                    break;
                }
                if ( pressedIncome ) {
                    pressedIncome = false;
                    actionsDirty = true;
                    fheroes2::showKingdomIncome( *this, Dialog::OK );
                    topDirty = tabsDirty = listDirty = actionsDirty = true;
                }
                if ( pressedOpen ) {
                    pressedOpen = false;
                    actionsDirty = true;
                    if ( activeSelection() >= 0 ) {
                        openSelected();
                        topDirty = tabsDirty = listDirty = actionsDirty = true;
                    }
                }
                if ( touchTracking ) {
                    const bool activate = !touchMoved && touchAlreadySelected && pressedIndex >= 0;
                    touchTracking = false;
                    touchAlreadySelected = false;
                    if ( pressedIndex != -1 ) {
                        pressedIndex = -1;
                        listDirty = true;
                    }
                    if ( activate ) {
                        openSelected();
                        topDirty = tabsDirty = listDirty = actionsDirty = true;
                    }
                }
            }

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

            if ( topDirty ) {
                redrawTop();
            }
            if ( tabsDirty ) {
                redrawTabs();
            }
            if ( listDirty ) {
                redrawList();
            }
            if ( actionsDirty ) {
                redrawActions();
            }
            if ( topDirty || tabsDirty || listDirty || actionsDirty ) {
                display.render();
            }
        }

        _topHeroInKingdomView = static_cast<int32_t>( std::max( 0, selectedHero ) );
        _topCastleInKingdomView = static_cast<int32_t>( std::max( 0, selectedCastle ) );
        Interface::AdventureMap::Get().getGameArea().setFastScrollStatus( false );
        Game::SetUpdateSoundsOnFocusUpdate( true );

        Interface::AdventureMap & adventureMapInterface = Interface::AdventureMap::Get();
        if ( worldMapRedrawMask != 0 ) {
            adventureMapInterface.setRedraw( worldMapRedrawMask );
            adventureMapInterface.ResetFocus( Interface::GetFocusType(), false );
        }
        adventureMapInterface.RedrawFocus();
        return;
    }
#endif

    // setup cursor
    const CursorRestorer cursorRestorer( true, Cursor::POINTER );

    const fheroes2::StandardWindow background( display.DEFAULT_WIDTH, display.DEFAULT_HEIGHT, false );

    // Fade-out game screen only for 640x480 resolution.
    const bool isDefaultScreenSize = display.isDefaultSize();
    if ( isDefaultScreenSize ) {
        fheroes2::fadeOutDisplay();
    }

    const fheroes2::Point cur_pt( background.activeArea().x, background.activeArea().y );
    fheroes2::Point dst_pt( cur_pt );

    fheroes2::Blit( Assets::getImage( ICN::OVERBACK, 0 ), display, dst_pt.x, dst_pt.y );

    RedrawIncomeInfo( cur_pt, *this );
    RedrawFundsInfo( cur_pt, *this );

    StatsHeroesList listHeroes( background.windowArea(), dst_pt, heroes );
    StatsCastlesList listCastles( background.windowArea(), dst_pt, castles );

    // buttons
    dst_pt.x = cur_pt.x + 540;
    dst_pt.y = cur_pt.y + 361;
    fheroes2::Button buttonHeroes( dst_pt.x, dst_pt.y, ICN::BUTTON_KINGDOM_HEROES, 0, 1 );

    dst_pt.y += 45;
    fheroes2::Button buttonCastle( dst_pt.x, dst_pt.y, ICN::BUTTON_KINGDOM_TOWNS, 0, 1 );

    dst_pt.y += 48;
    fheroes2::Button buttonExit( dst_pt.x, dst_pt.y, ICN::BUTTON_KINGDOM_EXIT, 0, 1 );

    const fheroes2::Rect rectIncome( cur_pt.x + 1, cur_pt.y + 360, 535, 60 );
    const fheroes2::Rect rectGoldPerDay( cur_pt.x + 124, cur_pt.y + 459, 289, 16 );

    const fheroes2::Sprite & lighthouse = Assets::getImage( ICN::OVERVIEW, 14 );
    const fheroes2::Rect rectLighthouse( cur_pt.x + 100 - lighthouse.width(), cur_pt.y + 459, lighthouse.width() + 10, lighthouse.height() );

    Interface::ListBasic * listStats = nullptr;

    if ( Modes( KINGDOM_OVERVIEW_CASTLE_SELECTION ) ) {
        // set state view: castles
        buttonCastle.press();
        buttonHeroes.release();

        listStats = &listCastles;
    }
    else {
        // set state view: heroes
        buttonHeroes.press();
        buttonCastle.release();

        listStats = &listHeroes;
    }

    listCastles.setTopVisibleItem( _topCastleInKingdomView );
    listHeroes.setTopVisibleItem( _topHeroInKingdomView );

    listStats->Redraw();

    buttonHeroes.draw();
    buttonCastle.draw();
    buttonExit.draw();

    // Fade-in Kingdom overview dialog.
    if ( !isDefaultScreenSize ) {
        // We need to expand the ROI for the next render to properly render window borders and shadow.
        display.updateNextRenderRoi( background.totalArea() );
    }

    fheroes2::fadeInDisplay( background.activeArea(), !isDefaultScreenSize );

    LocalEvent & le = LocalEvent::Get();
    bool redraw = true;
    uint32_t worldMapRedrawMask = 0;

    // dialog menu loop
    while ( le.HandleEvents() ) {
        buttonExit.drawOnState( le.isMouseLeftButtonPressedAndHeldInArea( buttonExit.area() ) );

        if ( le.isMouseRightButtonPressedInArea( buttonHeroes.area() ) ) {
            fheroes2::showStandardTextMessage( _( "Heroes" ), _( "View Heroes." ), Dialog::ZERO );
        }
        else if ( le.isMouseRightButtonPressedInArea( buttonCastle.area() ) ) {
            fheroes2::showStandardTextMessage( _( "Towns/Castles" ), _( "View Towns and Castles." ), Dialog::ZERO );
        }
        else if ( le.isMouseRightButtonPressedInArea( buttonExit.area() ) ) {
            fheroes2::showStandardTextMessage( _( "Exit" ), _( "Exit this menu." ), Dialog::ZERO );
        }
        else if ( le.isMouseRightButtonPressedInArea( rectIncome ) || le.isMouseRightButtonPressedInArea( rectGoldPerDay ) ) {
            fheroes2::showKingdomIncome( *this, Dialog::ZERO );
        }
        else if ( le.isMouseRightButtonPressedInArea( rectLighthouse ) ) {
            fheroes2::showLighthouseInfo( *this, Dialog::ZERO );
        }

        // Exit this dialog.
        if ( le.MouseClickLeft( buttonExit.area() ) || Game::HotKeyCloseWindow() ) {
            // Disable fast scroll for resolutions where the exit button is directly above the border.
            Interface::AdventureMap::Get().getGameArea().setFastScrollStatus( false );

            // Fade-out Kingdom overview dialog.
            fheroes2::fadeOutDisplay( background.activeArea(), !isDefaultScreenSize );
            if ( isDefaultScreenSize ) {
                Game::setDisplayFadeIn();
            }

            break;
        }

        // switch view: heroes/castle
        if ( buttonHeroes.isReleased() && le.MouseClickLeft( buttonHeroes.area() ) ) {
            buttonHeroes.drawOnPress();
            buttonCastle.drawOnRelease();
            listStats = &listHeroes;
            ResetModes( KINGDOM_OVERVIEW_CASTLE_SELECTION );
            redraw = true;
        }
        else if ( buttonCastle.isReleased() && le.MouseClickLeft( buttonCastle.area() ) ) {
            buttonCastle.drawOnPress();
            buttonHeroes.drawOnRelease();
            listStats = &listCastles;
            SetModes( KINGDOM_OVERVIEW_CASTLE_SELECTION );
            redraw = true;
        }

        redraw |= listStats->QueueEventProcessing();

        if ( le.MouseClickLeft( rectIncome ) || le.MouseClickLeft( rectGoldPerDay ) ) {
            fheroes2::showKingdomIncome( *this, Dialog::OK );
        }

        if ( le.MouseClickLeft( rectLighthouse ) ) {
            fheroes2::showLighthouseInfo( *this, Dialog::OK );
        }

        if ( !listStats->IsNeedRedraw() && !redraw ) {
            continue;
        }

        // Check if graphics in main world map window should change,
        // this can happen if hero was hired or dismissed: hero icon list is updated.
        // So, it's equivalent to check if hero list changed.
        if ( listHeroes.Refresh( heroes ) ) {
            worldMapRedrawMask |= Interface::AdventureMap::Get().getRedrawMask();
            worldMapRedrawMask |= Interface::REDRAW_HEROES;

            // Update army bars in Castles.
            listCastles.updateHeroArmyBars();
        }

        listStats->Redraw();

        RedrawIncomeInfo( cur_pt, *this );

        if ( Modes( KINGDOM_OVERVIEW_CASTLE_SELECTION ) ) {
            // Funds could be changed only after an action in the castle.
            RedrawFundsInfo( cur_pt, *this );
        }

        if ( needFadeIn ) {
            needFadeIn = false;

            fheroes2::fadeInDisplay( background.activeArea(), !isDefaultScreenSize );
        }
        else {
            display.render();
        }

        redraw = false;
    }

    _topCastleInKingdomView = listCastles.getTopId();
    _topHeroInKingdomView = listHeroes.getTopId();

    Game::SetUpdateSoundsOnFocusUpdate( true );

    Interface::AdventureMap & adventureMapInterface = Interface::AdventureMap::Get();

    if ( worldMapRedrawMask != 0 ) {
        // Force redraw of all UI elements that changed, that were masked by Kingdom window
        adventureMapInterface.setRedraw( worldMapRedrawMask );

        // Update focus because there were some changes made in the Kingdom overview dialog.
        adventureMapInterface.ResetFocus( Interface::GetFocusType(), false );
    }

    // The army of the selected hero / castle may have been changed.
    adventureMapInterface.RedrawFocus();
}
