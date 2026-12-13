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

#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "image.h"
#include "math_base.h"

namespace fheroes2
{
    // The adventure UI uses native pixel regions of the 640x480 game canvas.
    void set3DSAdventureLayout( bool enabled );
    bool is3DSAdventureLayout();
    void set3DSAdventureEdgeScroll( Point direction );
    Point get3DSAdventureEdgeScroll();
    void set3DSAdventureResourceOverlay( const uint8_t * pixels, const uint8_t * transform, int width, int height );
    const uint8_t * get3DSAdventureResourceOverlay( int & width, int & height, const uint8_t *& transform );
    void set3DSLastInputTouch( bool touch );
    bool was3DSLastInputTouch();
    // Battle keeps its original 640x480 canvas, supports 3D-slider zoom from
    // 1:1 (400x240) to full battlefield, and uses a dedicated 320x240 bottom UI.
    void enterBattle3DSView();
    void leaveBattle3DSView();
    bool is3DSBattleView();
    Point get3DSBattleCamera();
    void pan3DSBattleCamera( Point delta );
    void focus3DSBattleCamera( Point sourceCenter );
    void set3DSBattleFooter( Rect sourceFooter );
    Rect get3DSBattleFooter();
    void set3DSBattleZoom( float zoom );
    float get3DSBattleZoom();
    void set3DSBattleBottomPanel( const uint8_t * pixels, int width, int height );
    const uint8_t * get3DSBattleBottomPanel( int & width, int & height );
    void set3DSBattleBottomTouch( Point pos, bool held, bool pressed, bool released );
    void poll3DSBattleBottomTouch( Point & pos, bool & held, bool & pressed, bool & released );
    Point map3DSBattleTouch( Point bottomPoint );
    Point map3DSBattlePointer( Point viewportPoint );
    const uint8_t * get3DSBattleSnapshot();
    void pushCastle3DSView( bool fullTop );
    void pushCastle3DSNativeDual();
    void popCastle3DSView();
    bool is3DSCastleView();
    bool is3DSCastleSubView();
    bool is3DSCastleNativeDual();
    Point map3DSCastleTopPointer( Point viewportPoint );
    Point map3DSCastleSubPointer( Point viewportPoint );
    Point map3DSCastleTouch( Point bottomPoint );
    void set3DSCastleFooter( const uint8_t * pixels, int width, int height, Rect exitRect );
    const uint8_t * get3DSCastleFooter( int & width, int & height );
    void set3DSCastleTopBanner( const uint8_t * pixels, int width, int height, int x, int y );
    const uint8_t * get3DSCastleTopBanner( int & width, int & height, int & x, int & y );
    void set3DSNativeCursor( bool visible, bool onBottom, int x, int y );
    bool get3DSNativeCursor( bool & onBottom, int & x, int & y );
    void pushVideo3DSView( Rect roi );
    void popVideo3DSView();
    bool is3DSVideoView();
    Rect get3DSVideoROI();
    void set3DSVideoSubtitleMask( const uint8_t * mask );
    const uint8_t * get3DSVideoSubtitleMask();
    class Scope3DSVideoView final
    {
    public:
        explicit Scope3DSVideoView( const Rect roi )
        {
            pushVideo3DSView( roi );
        }
        ~Scope3DSVideoView()
        {
            popVideo3DSView();
        }
        Scope3DSVideoView( const Scope3DSVideoView & ) = delete;
        Scope3DSVideoView & operator=( const Scope3DSVideoView & ) = delete;
    };
    class Scope3DSCastleView final
    {
    public:
        explicit Scope3DSCastleView( const bool fullTop = false )
        {
            pushCastle3DSView( fullTop );
        }
        ~Scope3DSCastleView()
        {
            popCastle3DSView();
        }
        Scope3DSCastleView( const Scope3DSCastleView & ) = delete;
        Scope3DSCastleView & operator=( const Scope3DSCastleView & ) = delete;
    };
    class Scope3DSCastleBuildView final
    {
    public:
        Scope3DSCastleBuildView()
        {
            pushCastle3DSNativeDual();
        }
        ~Scope3DSCastleBuildView()
        {
            popCastle3DSView();
        }
        Scope3DSCastleBuildView( const Scope3DSCastleBuildView & ) = delete;
        Scope3DSCastleBuildView & operator=( const Scope3DSCastleBuildView & ) = delete;
    };
    void pop3DSStandardLayout();
    void push3DSNativeDialog( bool topOverlay );
    bool is3DSNativeDialog();
    bool is3DSDialogExplicitLayout();
    size_t get3DSDialogScopeId();
    void set3DSNativeDialogEnabled( bool enabled );
    bool is3DSDialogClosable();
    void set3DSDialogClosable( bool enabled );
    void set3DSDialogCancelable( bool enabled );
    void set3DSDialogStickScrollsText( bool enabled );
    bool is3DSDialogStickScrollsText();
    void set3DSDialogCustomNav( bool enabled );
    bool is3DSDialogCustomNav();
    void set3DSNativeDialogTopOverlay( bool enabled );
    void register3DSDialogROI( Rect logicalWindow );
    Rect get3DSDialogViewport();
    void pan3DSDialogViewport( Point delta );
    Point map3DSDialogTouch( Point bottomPoint );
    const uint8_t * get3DSDialogFrozenTop();
    bool has3DSDialogTopOverlay();
    void set3DSDialogDimBackground( bool enabled );
    bool get3DSDialogDimBackground();
    void register3DSDialogButton( const void * id, Rect area, bool enabled );
    void unregister3DSDialogButton( const void * id );
    std::vector<std::pair<const void *, Rect>> get3DSDialogButtons();
    const void * get3DSDialogFocus();
    void set3DSDialogFocus( const void * id );
    void focus3DSDialogButton( Rect area );
    Rect get3DSDialogFocusRect();
    class Scope3DSNativeDialog final
    {
    public:
        explicit Scope3DSNativeDialog( bool topOverlay = false )
        {
            push3DSNativeDialog( topOverlay );
        }
        ~Scope3DSNativeDialog()
        {
            pop3DSStandardLayout();
        }
        Scope3DSNativeDialog( const Scope3DSNativeDialog & ) = delete;
        Scope3DSNativeDialog & operator=( const Scope3DSNativeDialog & ) = delete;
    };
    void push3DSStandardLayout();
    const uint8_t * get3DSAdventureSnapshot();

    // Restore the previous layout after a modal window, including nested dialogs.
    class Scope3DSStandardLayout final
    {
    public:
        Scope3DSStandardLayout()
        {
            push3DSStandardLayout();
        }
        ~Scope3DSStandardLayout()
        {
            pop3DSStandardLayout();
        }
        Scope3DSStandardLayout( const Scope3DSStandardLayout & ) = delete;
        Scope3DSStandardLayout & operator=( const Scope3DSStandardLayout & ) = delete;
    };

    class Cursor;
    class Display;
    struct RGB;

    struct ResolutionInfo
    {
        ResolutionInfo() = default;

        ResolutionInfo( const int32_t gameWidth_, const int32_t gameHeight_ )
            : gameWidth( gameWidth_ )
            , gameHeight( gameHeight_ )
            , screenWidth( gameWidth_ )
            , screenHeight( gameHeight_ )
        {
            // Do nothing.
        }

        ResolutionInfo( const int32_t gameWidth_, const int32_t gameHeight_, const int32_t screenWidth_, const int32_t screenHeight_ )
            : gameWidth( gameWidth_ )
            , gameHeight( gameHeight_ )
            , screenWidth( screenWidth_ )
            , screenHeight( screenHeight_ )
        {
            // Do nothing.
        }

        bool operator==( const ResolutionInfo & info ) const
        {
            return gameWidth == info.gameWidth && gameHeight == info.gameHeight && screenWidth == info.screenWidth && screenHeight == info.screenHeight;
        }

        bool operator!=( const ResolutionInfo & info ) const
        {
            return !operator==( info );
        }

        bool operator<( const ResolutionInfo & info ) const
        {
            return std::tie( gameWidth, gameHeight, screenWidth, screenHeight ) < std::tie( info.gameWidth, info.gameHeight, info.screenWidth, info.screenHeight );
        }

        int32_t gameWidth{ 0 };

        int32_t gameHeight{ 0 };

        int32_t screenWidth{ 0 };

        int32_t screenHeight{ 0 };
    };

    class BaseRenderEngine
    {
    public:
        friend class Cursor;
        friend class Display;

        virtual ~BaseRenderEngine() = default;

        virtual void toggleFullScreen()
        {
            _isFullScreen = !_isFullScreen;
        }

        virtual bool isFullScreen() const
        {
            return _isFullScreen;
        }

        virtual std::vector<ResolutionInfo> getAvailableResolutions() const
        {
            return {};
        }

        virtual void setTitle( const std::string & /*unused*/ )
        {
            // Do nothing.
        }

        virtual void setIcon( const Image & /*unused*/ )
        {
            // Do nothing.
        }

        virtual Rect getActiveWindowROI() const
        {
            return {};
        }

        virtual Size getCurrentScreenResolution() const
        {
            return {};
        }

        virtual void setVSync( const bool /*unused*/ )
        {
            // Do nothing.
        }

        void setNearestScaling( const bool enable )
        {
            _nearestScaling = enable;
        }

        bool isNearestScaling() const
        {
            return _nearestScaling;
        }

        virtual Point getWindowPos() const
        {
            return { -1, -1 };
        }

        virtual void setWindowPos( const Point /* pos */ )
        {
            // Do nothing
        }

    protected:
        BaseRenderEngine() = default;

        virtual void clear()
        {
            // Do nothing.
        }

        virtual void render( const Display & /*unused*/, const Rect & /*unused*/ )
        {
            // Do nothing.
        }

        virtual bool allocate( ResolutionInfo & /*unused*/, bool /*unused*/ )
        {
            return false;
        }

        virtual bool isMouseCursorActive() const
        {
            return false;
        }

        // To support color cycling we need to update palette.
        virtual void updatePalette( const std::vector<uint8_t> & )
        {
            // Do nothing.
        }

        void linkRenderSurface( uint8_t * surface ) const; // declaration of this method is in source file

    private:
        bool _isFullScreen{ false };

        bool _nearestScaling{ false };
    };

    class Display final : public Image
    {
    public:
        friend class BaseRenderEngine;

        enum : int32_t
        {
            DEFAULT_WIDTH = 640,
            DEFAULT_HEIGHT = 480
        };

        static Display & instance();

        ~Display() override = default;

        // Render an entire frame on screen.
        void render()
        {
            render( { 0, 0, width(), height() } );
        }

        // Render a part of frame on screen.
        void render( const Rect & roi );

        // Update the area which will be rendered on the next render() call.
        void updateNextRenderRoi( const Rect & roi );

        // Do not call this method. It serves as a patch over the basic class.
        void resize( int32_t width_, int32_t height_ ) override;

        void setResolution( ResolutionInfo info );

        // Call this method only if you need to reset renderer to update its parameters (e.g. screen scaling).
        void resetRenderer();

        bool isDefaultSize() const
        {
            return width() == DEFAULT_WIDTH && height() == DEFAULT_HEIGHT;
        }

        Point getWindowPos() const
        {
            return _engine->getWindowPos();
        }

        void setWindowPos( const Point point );

        // this function must return true if new palette has been generated
        using PreRenderProcessing = std::function<bool( std::vector<uint8_t> & )>;
        using PostRenderProcessing = std::function<void()>;

        void subscribe( const PreRenderProcessing & preprocessing, const PostRenderProcessing & postprocessing )
        {
            _preprocessing = preprocessing;
            _postprocessing = postprocessing;
        }

        // For 8-bit mode we return a pointer to direct surface which we draw on screen
        uint8_t * image() override;
        const uint8_t * image() const override;

        void release(); // to release all allocated resources. Should be used at the end of the application

        // Change the whole color representation on the screen. Make sure that palette exists all the time!!!
        // nullptr input parameter is used to reset palette to default one.
        void changePalette( const RGB * palette = nullptr, const bool forceDefaultPaletteUpdate = false ) const;

        Size screenSize() const
        {
            return _screenSize;
        }

        friend BaseRenderEngine & engine();
        friend Cursor & cursor();

    private:
        std::unique_ptr<BaseRenderEngine> _engine;
        std::unique_ptr<Cursor> _cursor;
        PreRenderProcessing _preprocessing{ nullptr };
        PostRenderProcessing _postprocessing{ nullptr };

        uint8_t * _renderSurface{ nullptr };

        // Previous area drawn on the screen.
        Rect _prevRoi;

        Size _screenSize;

        // Only for cases of direct drawing on rendered 8-bit image.
        void linkRenderSurface( uint8_t * surface )
        {
            _renderSurface = surface;
        }

        Display();

        void _renderFrame( const Rect & roi ) const; // prepare and render a frame
    };

    class Cursor
    {
    public:
        friend Display;

        Cursor( const Cursor & ) = delete;

        Cursor & operator=( const Cursor & ) = delete;

        virtual ~Cursor() = default;

        virtual void show( const bool enable )
        {
            _show = enable;
        }

        virtual bool isVisible() const
        {
            return _show;
        }

        static bool isFocusActive();

        virtual void update( const Image & image, int32_t offsetX, int32_t offsetY )
        {
            _image = Sprite( image, offsetX, offsetY );
            _hotspot = { offsetX, offsetY };
        }

        const Sprite & sprite() const
        {
            return _image;
        }

        Point hotspot() const
        {
            return _hotspot;
        }

        void setPosition( const int32_t x, const int32_t y )
        {
            _image.setPosition( x, y );
        }

        virtual void enableSoftwareEmulation( const bool enable )
        {
            _emulation = enable;
        }

        bool isSoftwareEmulation() const
        {
            return _emulation;
        }

        void forceSoftwareEmulation()
        {
            _forceEmulation = true;
            enableSoftwareEmulation( true );
        }

        bool isSoftwareEmulationForced() const
        {
            return _forceEmulation;
        }

        void registerUpdater( void ( *cursorUpdater )() )
        {
            _cursorUpdater = cursorUpdater;
        }

        void keepInScreenArea( const bool value )
        {
            _keepInScreenArea = value;
        }

    protected:
        Sprite _image;
        Point _hotspot{ 0, 0 };
        void ( *_cursorUpdater )(){ nullptr };
        bool _emulation{ false };
        bool _forceEmulation{ false };
        bool _show{ false };
        bool _keepInScreenArea{ false };

        Cursor() = default;
    };

    BaseRenderEngine & engine();
    Cursor & cursor();
}
