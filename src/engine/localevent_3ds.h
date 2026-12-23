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
// Included inside localevent.cpp: native libctru implementation with the same
// event contract as the SDL backend. This file intentionally uses LocalEvent's
// private state through the EventEngine friendship.
#include <limits>
#include <vector>

namespace EventProcessing
{
    class EventEngine
    {
    public:
        static void initEvents() {}
        static void initTouchpad()
        {
            fheroes2::cursor().forceSoftwareEmulation();
        }
        void initController()
        {
            initTouchpad();
        }
        void closeController() {}
        bool isControllerValid() const
        {
            return false;
        }
        static int32_t getCurrentKeyModifiers()
        {
            return 0;
        }
        static void sleep( const uint32_t milliseconds )
        {
            svcSleepThread( static_cast<int64_t>( milliseconds ) * 1000000 );
        }
        static const char * getKeyName( const fheroes2::Key key )
        {
            switch ( key ) {
            case fheroes2::Key::KEY_ESCAPE:
                return "B";
            case fheroes2::Key::KEY_ENTER:
                return "Start";
            case fheroes2::Key::KEY_LEFT:
                return "D-Pad Left";
            case fheroes2::Key::KEY_RIGHT:
                return "D-Pad Right";
            case fheroes2::Key::KEY_UP:
                return "D-Pad Up";
            case fheroes2::Key::KEY_DOWN:
                return "D-Pad Down";
            default:
                return "";
            }
        }

        static const void * nextDialogButton( const std::vector<std::pair<const void *, fheroes2::Rect>> & buttons, const void * focused, const int horizontal,
                                              const int vertical )
        {
            const auto current = std::find_if( buttons.begin(), buttons.end(), [focused]( const auto & button ) { return button.first == focused; } );
            if ( current == buttons.end() ) {
                return buttons.empty() ? nullptr : buttons.front().first;
            }
            const auto center = []( const fheroes2::Rect & area ) { return fheroes2::Point( area.x + area.width / 2, area.y + area.height / 2 ); };
            const auto origin = center( current->second );
            const void * result = focused;
            double bestScore = std::numeric_limits<double>::max();
            for ( const auto & button : buttons ) {
                const auto point = center( button.second );
                const double x = point.x - origin.x;
                const double y = point.y - origin.y;
                const double forward = x * horizontal + y * vertical;
                if ( button.first == focused || forward <= 0.0 ) {
                    continue;
                }
                const double lateral = x * vertical - y * horizontal;
                const double score = x * x + y * y + 4.0 * lateral * lateral;
                if ( score < bestScore ) {
                    bestScore = score;
                    result = button.first;
                }
            }
            return result;
        }

        bool handleEvents( LocalEvent & events, const bool, bool & updateDisplay )
        {
            updateDisplay = false;
            if ( !aptMainLoop() ) {
                return false;
            }
            hidScanInput();
            const uint32_t down = hidKeysDown();
            const uint32_t up = hidKeysUp();
            const uint32_t held = hidKeysHeld();
            const double elapsed = _timer.getS();
            _timer.reset();
            circlePosition circle{};
            hidCircleRead( &circle );
            if ( std::abs( circle.dx ) > 20 || std::abs( circle.dy ) > 20 ) {
                fheroes2::set3DSLastInputTouch( false );
            }
            const fheroes2::Display & display = fheroes2::Display::instance();
            const bool nativeDialog = fheroes2::is3DSNativeDialog();
            const auto dialogScopeId = fheroes2::get3DSDialogScopeId();
            const bool dialogChanged = dialogScopeId != _dialogScopeId;
            _dialogScopeId = dialogScopeId;
            const bool battleView = !nativeDialog && fheroes2::is3DSBattleView();
            const bool castleView = !nativeDialog && !battleView && fheroes2::is3DSCastleView();
            const bool castleSubView = !nativeDialog && !battleView && !castleView && fheroes2::is3DSCastleSubView();
            const bool castleBuildView = !nativeDialog && !battleView && !castleView && !castleSubView && fheroes2::is3DSCastleNativeDual();
            const bool battleViewChanged = battleView != _wasBattleView;
            const bool castleViewChanged = ( castleView != _wasCastleView ) || ( castleSubView != _wasCastleSubView ) || ( castleBuildView != _wasCastleBuildView );
            const bool dialogFreePointer = nativeDialog && !fheroes2::is3DSDialogExplicitLayout() && ( held & KEY_L );
            if ( dialogFreePointer ) {
                auto viewport = fheroes2::get3DSDialogViewport();
                if ( !_wasDialogFreePointer || dialogChanged ) {
                    _dialogFreePointerPos
                        = { std::clamp( events._emulatedPointerPos.x - viewport.x, 0.0, 319.0 ), std::clamp( events._emulatedPointerPos.y - viewport.y, 0.0, 239.0 ) };
                    _dialogPanRemainder = {};
                }
                const int horizontal = static_cast<int>( ( held & KEY_DRIGHT ) != 0 ) - static_cast<int>( ( held & KEY_DLEFT ) != 0 );
                const int vertical = static_cast<int>( ( held & KEY_DDOWN ) != 0 ) - static_cast<int>( ( held & KEY_DUP ) != 0 );
                const double panDistance = 300.0 * std::clamp( elapsed, 0.0, 0.05 );
                _dialogPanRemainder.x = horizontal ? _dialogPanRemainder.x + horizontal * panDistance : 0.0;
                _dialogPanRemainder.y = vertical ? _dialogPanRemainder.y + vertical * panDistance : 0.0;
                const fheroes2::Point pan( static_cast<int32_t>( _dialogPanRemainder.x ), static_cast<int32_t>( _dialogPanRemainder.y ) );
                _dialogPanRemainder.x -= pan.x;
                _dialogPanRemainder.y -= pan.y;
                fheroes2::pan3DSDialogViewport( pan );
                const auto pannedViewport = fheroes2::get3DSDialogViewport();
                if ( viewport != pannedViewport ) {
                    updateDisplay = true;
                }
                viewport = pannedViewport;
                _dialogFreePointerPos.x = fheroes2::input3DS::cursorAxis( _dialogFreePointerPos.x, circle.dx, elapsed, viewport.width );
                _dialogFreePointerPos.y = fheroes2::input3DS::cursorAxis( _dialogFreePointerPos.y, -circle.dy, elapsed, viewport.height );
                if ( !_touchGate.active() ) {
                    const fheroes2::Point point( viewport.x + static_cast<int32_t>( _dialogFreePointerPos.x ),
                                                 viewport.y + static_cast<int32_t>( _dialogFreePointerPos.y ) );
                    if ( point != events.getMouseCursorPos() ) {
                        events.onMouseMotionEvent( point );
                    }
                    events._emulatedPointerPos = { viewport.x + _dialogFreePointerPos.x, viewport.y + _dialogFreePointerPos.y };
                }
                _dialogDirection = {};
                _dialogRepeat = 0.0;
            }
            else if ( nativeDialog ) {
                if ( !fheroes2::is3DSDialogCustomNav() ) {
                    const auto buttons = fheroes2::get3DSDialogButtons();
                    auto focused = fheroes2::get3DSDialogFocus();
                    if ( std::none_of( buttons.begin(), buttons.end(), [focused]( const auto & button ) { return button.first == focused; } ) ) {
                        focused = buttons.empty() ? nullptr : buttons.front().first;
                    }
                    const int horizontal = static_cast<int>( ( held & KEY_DRIGHT ) != 0 ) - static_cast<int>( ( held & KEY_DLEFT ) != 0 );
                    const int vertical = static_cast<int>( ( held & KEY_DDOWN ) != 0 ) - static_cast<int>( ( held & KEY_DUP ) != 0 );
                    const int directionX = horizontal ? horizontal : ( circle.dx > 60 ? 1 : ( circle.dx < -60 ? -1 : 0 ) );
                    const int directionY = vertical ? vertical
                                                    : ( fheroes2::is3DSDialogStickScrollsText() ? 0 : ( circle.dy > 60 ? -1 : ( circle.dy < -60 ? 1 : 0 ) ) );
                    const fheroes2::Point direction( directionX, directionY );
                    _dialogRepeat += std::clamp( elapsed, 0.0, 0.05 );
                    if ( !dialogChanged && direction != fheroes2::Point() && ( direction != _dialogDirection || _dialogRepeat >= 0.18 ) ) {
                        focused = nextDialogButton( buttons, focused, directionX, directionY );
                        _dialogRepeat = 0.0;
                    }
                    else if ( dialogChanged || direction == fheroes2::Point() ) {
                        _dialogRepeat = 0.0;
                    }
                    _dialogDirection = direction;
                    if ( focused != fheroes2::get3DSDialogFocus() ) {
                        fheroes2::set3DSDialogFocus( focused );
                    }
                    const auto selected = std::find_if( buttons.begin(), buttons.end(), [focused]( const auto & button ) { return button.first == focused; } );
                    if ( selected != buttons.end() && !_touchGate.active() ) {
                        const auto oldViewport = fheroes2::get3DSDialogViewport();
                        fheroes2::focus3DSDialogButton( selected->second );
                        if ( oldViewport != fheroes2::get3DSDialogViewport() ) {
                            updateDisplay = true;
                        }
                        const fheroes2::Point point( selected->second.x + selected->second.width / 2, selected->second.y + selected->second.height / 2 );
                        if ( point != events.getMouseCursorPos() ) {
                            events.onMouseMotionEvent( point );
                        }
                    }
                    else if ( buttons.empty() ) {
                        // Legacy custom controls without ButtonBase registration
                        // still retain a pointer inside the bottom viewport.
                        const auto viewport = fheroes2::get3DSDialogViewport();
                        const double x = fheroes2::input3DS::cursorAxis( events._emulatedPointerPos.x - viewport.x, circle.dx, elapsed, viewport.width );
                        const double y = fheroes2::input3DS::cursorAxis( events._emulatedPointerPos.y - viewport.y, -circle.dy, elapsed, viewport.height );
                        const fheroes2::Point point( viewport.x + static_cast<int32_t>( x ), viewport.y + static_cast<int32_t>( y ) );
                        if ( point != events.getMouseCursorPos() ) {
                            events.onMouseMotionEvent( point );
                        }
                        events._emulatedPointerPos = { viewport.x + x, viewport.y + y };
                    }
                }
            }
            else if ( battleView ) {
                const float slider = std::clamp( osGet3DSliderState(), 0.0f, 1.0f );
                const float prevZoom = fheroes2::get3DSBattleZoom();
                fheroes2::set3DSBattleZoom( slider );
                if ( std::abs( slider - prevZoom ) > 0.004f ) {
                    updateDisplay = true;
                }
                auto camera = fheroes2::get3DSBattleCamera();
                if ( !_wasBattleView ) {
                    _battlePointerPos = { 200.0, 120.0 };
                    _battlePanRemainder = {};
                    updateDisplay = true;
                }
                const auto prevPointer = _battlePointerPos;
                const double battleAimScale = ( held & KEY_B ) ? 0.32 : ( 1.0 - 0.35 * slider );
                _battlePointerPos.x = fheroes2::input3DS::cursorAxis( _battlePointerPos.x, circle.dx, elapsed * battleAimScale, 400 );
                _battlePointerPos.y = fheroes2::input3DS::cursorAxis( _battlePointerPos.y, -circle.dy, elapsed * battleAimScale, 240 );
                if ( static_cast<int>( _battlePointerPos.x ) != static_cast<int>( prevPointer.x )
                     || static_cast<int>( _battlePointerPos.y ) != static_cast<int>( prevPointer.y ) ) {
                    updateDisplay = true;
                }
                const int horizontal = static_cast<int>( ( held & KEY_DRIGHT ) != 0 ) - static_cast<int>( ( held & KEY_DLEFT ) != 0 );
                const int vertical = static_cast<int>( ( held & KEY_DDOWN ) != 0 ) - static_cast<int>( ( held & KEY_DUP ) != 0 );
                const auto edgeVelocity = []( const double pointer, const int axis, const int extent ) {
                    if ( ( pointer <= 0.0 && axis < -20 ) || ( pointer >= extent - 1 && axis > 20 ) ) {
                        const double magnitude = ( std::min( std::abs( axis ), 156 ) - 20 ) * 300.0 / 136.0;
                        return axis < 0 ? -magnitude : magnitude;
                    }
                    return 0.0;
                };
                const double velocityX = horizontal ? horizontal * 300.0 : edgeVelocity( _battlePointerPos.x, circle.dx, 400 );
                const double velocityY = vertical ? vertical * 300.0 : edgeVelocity( _battlePointerPos.y, -circle.dy, 240 );
                const double panElapsed = std::clamp( elapsed, 0.0, 0.05 );
                _battlePanRemainder.x = velocityX ? _battlePanRemainder.x + velocityX * panElapsed : 0.0;
                _battlePanRemainder.y = velocityY ? _battlePanRemainder.y + velocityY * panElapsed : 0.0;
                const fheroes2::Point pan( static_cast<int32_t>( _battlePanRemainder.x ), static_cast<int32_t>( _battlePanRemainder.y ) );
                _battlePanRemainder.x -= pan.x;
                _battlePanRemainder.y -= pan.y;
                if ( pan != fheroes2::Point() ) {
                    fheroes2::pan3DSBattleCamera( pan );
                    if ( camera != fheroes2::get3DSBattleCamera() ) {
                        updateDisplay = true;
                    }
                }
                const auto point = fheroes2::map3DSBattlePointer( { static_cast<int32_t>( _battlePointerPos.x ), static_cast<int32_t>( _battlePointerPos.y ) } );
                if ( point != events.getMouseCursorPos() )
                    events.onMouseMotionEvent( point );
                events._emulatedPointerPos = { static_cast<double>( point.x ), static_cast<double>( point.y ) };
                fheroes2::set3DSNativeCursor( true, false, static_cast<int>( _battlePointerPos.x ), static_cast<int>( _battlePointerPos.y ) );
            }
            else if ( castleView || castleSubView ) {
                if ( ( castleView && !_wasCastleView ) || ( castleSubView && !_wasCastleSubView ) ) {
                    _castleCursorOnBottom = false;
                    _castlePointerPos = { 200.0, 120.0 };
                    const auto point = castleView ? fheroes2::map3DSCastleTopPointer( { 200, 120 } ) : fheroes2::map3DSCastleSubPointer( { 200, 120 } );
                    if ( point != events.getMouseCursorPos() ) {
                        events.onMouseMotionEvent( point );
                    }
                    events._emulatedPointerPos = { static_cast<double>( point.x ), static_cast<double>( point.y ) };
                    fheroes2::set3DSNativeCursor( true, false, 200, 120 );
                    updateDisplay = true;
                }
                else if ( !_touchGate.active() && !( held & KEY_TOUCH ) && ( std::abs( circle.dx ) > 20 || std::abs( circle.dy ) > 20 ) ) {
                    const fheroes2::Point prevVp( static_cast<int32_t>( _castlePointerPos.x ), static_cast<int32_t>( _castlePointerPos.y ) );
                    const bool prevOnBottom = _castleCursorOnBottom;
                    const int maxExtentX = ( castleView && _castleCursorOnBottom ) ? 320 : 400;
                    _castlePointerPos.x = fheroes2::input3DS::cursorAxis( _castlePointerPos.x, circle.dx, elapsed, maxExtentX );
                    const int rawAxisY = -circle.dy;
                    const int magY = std::min( std::abs( rawAxisY ), 156 );
                    double nextY = _castlePointerPos.y;
                    if ( magY > 20 ) {
                        const double velY = ( magY - 20 ) * 300.0 / ( 156 - 20 );
                        nextY += ( rawAxisY < 0 ? -velY : velY ) * std::clamp( elapsed, 0.0, 0.05 );
                    }
                    if ( castleView ) {
                        if ( !_castleCursorOnBottom && nextY >= 240.0 ) {
                            _castleCursorOnBottom = true;
                            _castlePointerPos.x = std::clamp( _castlePointerPos.x - 40.0, 0.0, 319.0 );
                            _castlePointerPos.y = 2.0;
                        }
                        else if ( _castleCursorOnBottom && nextY < 0.0 ) {
                            _castleCursorOnBottom = false;
                            _castlePointerPos.x = std::clamp( _castlePointerPos.x + 40.0, 0.0, 399.0 );
                            _castlePointerPos.y = 237.0;
                        }
                        else {
                            _castlePointerPos.y = std::clamp( nextY, 0.0, 239.0 );
                        }
                    }
                    else {
                        _castlePointerPos.y = std::clamp( nextY, 0.0, 239.0 );
                    }
                    const fheroes2::Point vp( static_cast<int32_t>( _castlePointerPos.x ), static_cast<int32_t>( _castlePointerPos.y ) );
                    const auto point = castleView ? ( _castleCursorOnBottom ? fheroes2::map3DSCastleTouch( vp ) : fheroes2::map3DSCastleTopPointer( vp ) )
                                                  : fheroes2::map3DSCastleSubPointer( vp );
                    if ( point != events.getMouseCursorPos() ) {
                        events.onMouseMotionEvent( point );
                    }
                    events._emulatedPointerPos = { static_cast<double>( point.x ), static_cast<double>( point.y ) };
                    fheroes2::set3DSNativeCursor( true, castleView && _castleCursorOnBottom, vp.x, vp.y );
                    if ( vp != prevVp || _castleCursorOnBottom != prevOnBottom ) {
                        updateDisplay = true;
                    }
                }
            }
            else if ( castleBuildView ) {
                // Build Pen uses card focus on the top screen with no floating mouse cursor.
            }
            else {
                const bool adventureLayout = fheroes2::is3DSAdventureLayout();
                const int width = adventureLayout ? 400 : display.width();
                const int height = adventureLayout ? 240 : display.height();
                if ( !_touchGate.active() && !( held & KEY_TOUCH ) && ( std::abs( circle.dx ) > 20 || std::abs( circle.dy ) > 20 ) ) {
                    const double x = fheroes2::input3DS::cursorAxis( events._emulatedPointerPos.x, circle.dx, elapsed, width );
                    const double y = fheroes2::input3DS::cursorAxis( events._emulatedPointerPos.y, -circle.dy, elapsed, height );
                    const fheroes2::Point point( static_cast<int32_t>( x ), static_cast<int32_t>( y ) );
                    if ( point != events.getMouseCursorPos() ) {
                        events.onMouseMotionEvent( point );
                    }
                    events._emulatedPointerPos = { x, y };
                    _edgeScrollArmed = adventureLayout;
                }
                if ( !adventureLayout || _touchGate.active() || ( held & KEY_TOUCH ) ) {
                    _edgeScrollArmed = false;
                    fheroes2::set3DSAdventureEdgeScroll( {} );
                }
                else if ( _edgeScrollArmed && events.getMouseCursorPos().y < height ) {
                    const double x = events._emulatedPointerPos.x;
                    const double y = events._emulatedPointerPos.y;
                    // Only edge-scroll while the Circle Pad is actively pushed into an edge
                    // so releasing the stick never causes runaway camera panning.
                    const int edgeX = ( circle.dx < -20 && x <= 8.0 ) ? -1 : ( ( circle.dx > 20 && x >= width - 9.0 ) ? 1 : 0 );
                    const int edgeY = ( circle.dy > 20 && y <= 8.0 ) ? -1 : ( ( circle.dy < -20 && y >= height - 9.0 ) ? 1 : 0 );
                    fheroes2::set3DSAdventureEdgeScroll( { edgeX, edgeY } );
                }
                else {
                    fheroes2::set3DSAdventureEdgeScroll( {} );
                }
            }
            if ( !battleView && !castleView && !castleSubView ) {
                fheroes2::set3DSNativeCursor( false, false, 0, 0 );
            }
            if ( dialogFreePointer || nativeDialog || battleView || castleView || castleSubView || castleBuildView ) {
                _edgeScrollArmed = false;
                fheroes2::set3DSAdventureEdgeScroll( {} );
            }
            _wasBattleView = battleView;
            _wasCastleView = castleView;
            _wasCastleSubView = castleSubView;
            _wasCastleBuildView = castleBuildView;
            _wasDialogFreePointer = dialogFreePointer;
            touchPosition rawTouch{};
            if ( held & KEY_TOUCH ) {
                hidTouchRead( &rawTouch );
                _lastTouchRaw = { rawTouch.px, rawTouch.py };
            }
            const auto battleBottomTransition
                = _battleBottomTouchGate.update( battleView && !battleViewChanged, ( held & KEY_TOUCH ) != 0, ( down & KEY_TOUCH ) != 0, ( up & KEY_TOUCH ) != 0 );
            if ( battleView ) {
                fheroes2::set3DSBattleBottomTouch( _lastTouchRaw, _battleBottomTouchGate.active(),
                                                   battleBottomTransition == fheroes2::input3DS::TouchGate::Transition::Press,
                                                   battleBottomTransition == fheroes2::input3DS::TouchGate::Transition::Release );
            }
            fheroes2::Point projectedTouch( -1, -1 );
            if ( held & KEY_TOUCH ) {
                if ( nativeDialog ) {
                    projectedTouch = fheroes2::map3DSDialogTouch( { rawTouch.px, rawTouch.py } );
                }
                else if ( castleView ) {
                    projectedTouch = fheroes2::map3DSCastleTouch( { rawTouch.px, rawTouch.py } );
                }
                else if ( castleBuildView || fheroes2::is3DSAdventureLayout() ) {
                    projectedTouch = { rawTouch.px, rawTouch.py + 240 };
                }
            }
            const bool touchEnabled = nativeDialog || fheroes2::is3DSAdventureLayout() || castleBuildView
                                      || ( castleView && ( !( held & KEY_TOUCH ) || projectedTouch.x >= 0 ) );
            const auto touchTransition
                = _touchGate.update( touchEnabled && !battleViewChanged && !castleViewChanged && !dialogChanged, held & KEY_TOUCH, down & KEY_TOUCH, up & KEY_TOUCH );
            if ( _touchGate.active() && ( held & KEY_TOUCH ) ) {
                fheroes2::set3DSLastInputTouch( true );
                _touch = projectedTouch;
                events.onMouseMotionEvent( _touch );
                if ( castleView ) {
                    _castleCursorOnBottom = true;
                    _castlePointerPos = { static_cast<double>( rawTouch.px ), static_cast<double>( rawTouch.py ) };
                    fheroes2::set3DSNativeCursor( false, true, rawTouch.px, rawTouch.py );
                }
                if ( nativeDialog && !fheroes2::is3DSDialogCustomNav() ) {
                    const auto buttons = fheroes2::get3DSDialogButtons();
                    const auto touched = std::find_if( buttons.begin(), buttons.end(), [this]( const auto & button ) { return button.second & _touch; } );
                    if ( touched != buttons.end() && touched->first != fheroes2::get3DSDialogFocus() ) {
                        fheroes2::set3DSDialogFocus( touched->first );
                        updateDisplay = true;
                    }
                }
            }
            const bool customDialogNav = nativeDialog && fheroes2::is3DSDialogCustomNav();
            using TouchTransition = fheroes2::input3DS::TouchGate::Transition;
            if ( touchTransition == TouchTransition::Press ) {
                events.onMouseButtonEvent( true, LocalEvent::MouseButtonType::MOUSE_BUTTON_LEFT, _touch );
            }
            else if ( touchTransition == TouchTransition::Release ) {
                events.onMouseButtonEvent( false, LocalEvent::MouseButtonType::MOUSE_BUTTON_LEFT, _touch );
            }
            else if ( touchTransition == TouchTransition::Cancel ) {
                // Do not synthesize a click on modal controls when the lower
                // screen becomes a frozen dashboard (or a blank screen).
                events.resetStates( LocalEvent::MOUSE_PRESSED | LocalEvent::MOUSE_RELEASED | LocalEvent::DRAG_ONGOING );
                if ( ( held & KEY_A ) && !customDialogNav ) {
                    events.onMouseButtonEvent( true, LocalEvent::MouseButtonType::MOUSE_BUTTON_LEFT, events.getMouseCursorPos() );
                }
            }
            const bool adventureView = !nativeDialog && !battleView && !castleView && !castleSubView && !castleBuildView && fheroes2::is3DSAdventureLayout();
            if ( !adventureView ) {
                _advLChordUsed = false;
            }
            else if ( down & KEY_L ) {
                _advLChordUsed = false;
            }
            if ( !castleBuildView && !customDialogNav ) {
                if ( ( down & KEY_A ) && !( adventureView && ( held & KEY_L ) ) )
                    events.onMouseButtonEvent( true, LocalEvent::MouseButtonType::MOUSE_BUTTON_LEFT, events.getMouseCursorPos() );
                if ( down & KEY_R )
                    events.onMouseButtonEvent( true, LocalEvent::MouseButtonType::MOUSE_BUTTON_RIGHT, events.getMouseCursorPos() );
                if ( ( up & KEY_A ) && !( adventureView && ( held & KEY_L ) ) )
                    events.onMouseButtonEvent( false, LocalEvent::MouseButtonType::MOUSE_BUTTON_LEFT, events.getMouseCursorPos() );
                if ( up & KEY_R )
                    events.onMouseButtonEvent( false, LocalEvent::MouseButtonType::MOUSE_BUTTON_RIGHT, events.getMouseCursorPos() );
            }

            fheroes2::Key key = fheroes2::Key::NONE;
            if ( battleView && ( down & KEY_L ) ) {
                const auto camera = fheroes2::get3DSBattleCamera();
                fheroes2::pan3DSBattleCamera( { camera.x < 120 ? ( 240 - camera.x ) : -camera.x, 0 } );
                updateDisplay = true;
            }
            if ( adventureView && ( held & KEY_L ) && ( down & ( KEY_A | KEY_Y | KEY_X | KEY_B | KEY_SELECT ) ) ) {
                _advLChordUsed = true;
                if ( down & KEY_A )
                    key = fheroes2::Key::KEY_M;
                else if ( down & KEY_Y )
                    key = fheroes2::Key::KEY_K;
                else if ( down & KEY_X )
                    key = fheroes2::Key::KEY_C;
                else if ( down & KEY_B )
                    key = fheroes2::Key::KEY_A;
                else if ( down & KEY_SELECT )
                    key = fheroes2::Key::KEY_F2;
            }
            else if ( adventureView && ( up & KEY_L ) && !_advLChordUsed ) {
                key = fheroes2::Key::KEY_T;
            }
            else if ( adventureView && ( down & KEY_ZL ) ) {
                key = fheroes2::Key::KEY_M;
            }
            else if ( adventureView && ( down & KEY_ZR ) ) {
                key = fheroes2::Key::KEY_K;
            }
            else if ( ( down & KEY_SELECT ) && ( battleView || adventureView || castleView ) ) {
                key = adventureView ? fheroes2::Key::KEY_F : fheroes2::Key::KEY_O;
            }
            else if ( ( down & ( KEY_B | KEY_SELECT ) ) && ( !nativeDialog || fheroes2::is3DSDialogClosable() ) )
                key = fheroes2::Key::KEY_ESCAPE;
            else if ( ( down & KEY_START ) || ( castleBuildView && ( down & KEY_A ) ) )
                key = fheroes2::Key::KEY_ENTER;
            else if ( castleBuildView && ( down & KEY_L ) )
                key = fheroes2::Key::KEY_PAGE_UP;
            else if ( castleBuildView && ( down & KEY_R ) )
                key = fheroes2::Key::KEY_PAGE_DOWN;
            else if ( castleView && ( down & KEY_L ) )
                key = fheroes2::Key::KEY_RIGHT;
            else if ( castleView && ( down & KEY_X ) )
                key = fheroes2::Key::KEY_B;
            else if ( castleView && ( down & KEY_Y ) )
                key = fheroes2::Key::KEY_W;
            else if ( down & KEY_X )
                key = battleView ? fheroes2::Key::KEY_C : fheroes2::Key::KEY_E;
            else if ( down & KEY_Y )
                key = battleView ? fheroes2::Key::KEY_SPACE : fheroes2::Key::KEY_H;
            else if ( castleBuildView ) {
                const int stickH = ( circle.dx > 45 ) ? 1 : ( ( circle.dx < -45 ) ? -1 : 0 );
                const int stickV = ( circle.dy < -45 ) ? 1 : ( ( circle.dy > 45 ) ? -1 : 0 );
                const int dpadH = static_cast<int>( ( held & KEY_DRIGHT ) != 0 ) - static_cast<int>( ( held & KEY_DLEFT ) != 0 );
                const int dpadV = static_cast<int>( ( held & KEY_DDOWN ) != 0 ) - static_cast<int>( ( held & KEY_DUP ) != 0 );
                int dirH = dpadH != 0 ? dpadH : stickH;
                int dirV = dpadV != 0 ? dpadV : stickV;
                if ( dpadH == 0 && dpadV == 0 && stickH != 0 && stickV != 0 ) {
                    if ( std::abs( circle.dx ) >= std::abs( circle.dy ) )
                        dirV = 0;
                    else
                        dirH = 0;
                }
                fheroes2::Key desired = fheroes2::Key::NONE;
                if ( dirH < 0 )
                    desired = fheroes2::Key::KEY_LEFT;
                else if ( dirH > 0 )
                    desired = fheroes2::Key::KEY_RIGHT;
                else if ( dirV < 0 )
                    desired = fheroes2::Key::KEY_UP;
                else if ( dirV > 0 )
                    desired = fheroes2::Key::KEY_DOWN;

                if ( desired == fheroes2::Key::NONE ) {
                    _buildNavKey = fheroes2::Key::NONE;
                    _buildNavRepeat = 0.0;
                }
                else if ( desired != _buildNavKey || castleViewChanged ) {
                    key = desired;
                    _buildNavKey = desired;
                    _buildNavRepeat = 0.28;
                }
                else {
                    _buildNavRepeat -= std::clamp( elapsed, 0.0, 0.05 );
                    if ( _buildNavRepeat <= 0.0 ) {
                        key = desired;
                        _buildNavRepeat = 0.14;
                    }
                }
            }
            else {
                _buildNavKey = fheroes2::Key::NONE;
                _buildNavRepeat = 0.0;
                if ( !nativeDialog && !battleView && ( held & KEY_DLEFT ) )
                    key = fheroes2::Key::KEY_LEFT;
                else if ( !nativeDialog && !battleView && ( held & KEY_DRIGHT ) )
                    key = fheroes2::Key::KEY_RIGHT;
                else if ( !nativeDialog && !battleView && ( held & KEY_DUP ) )
                    key = fheroes2::Key::KEY_UP;
                else if ( !nativeDialog && !battleView && ( held & KEY_DDOWN ) )
                    key = fheroes2::Key::KEY_DOWN;
            }
            if ( _previousKey != fheroes2::Key::NONE && _previousKey != key ) {
                events.onKeyboardEvent( _previousKey, 0, LocalEvent::KeyboardEventState::KEY_UP );
            }
            if ( key != fheroes2::Key::NONE ) {
                events.onKeyboardEvent( key, 0, LocalEvent::KeyboardEventState::KEY_DOWN );
            }
            _previousKey = key;
            return true;
        }

    private:
        fheroes2::Time _timer;
        fheroes2::Point _touch;
        fheroes2::PointBase2D<double> _battlePointerPos;
        fheroes2::PointBase2D<double> _battlePanRemainder;
        fheroes2::PointBase2D<double> _castlePointerPos{ 200.0, 120.0 };
        bool _castleCursorOnBottom{ false };
        bool _wasBattleView{ false };
        bool _wasCastleView{ false };
        bool _wasCastleSubView{ false };
        bool _wasCastleBuildView{ false };
        bool _wasDialogFreePointer{ false };
        bool _edgeScrollArmed{ false };
        bool _advLChordUsed{ false };
        fheroes2::Key _buildNavKey{ fheroes2::Key::NONE };
        double _buildNavRepeat{ 0.0 };
        fheroes2::PointBase2D<double> _dialogFreePointerPos;
        fheroes2::PointBase2D<double> _dialogPanRemainder;
        size_t _dialogScopeId{ 0 };
        fheroes2::Point _dialogDirection;
        double _dialogRepeat{ 0.0 };
        fheroes2::input3DS::TouchGate _touchGate;
        fheroes2::input3DS::TouchGate _battleBottomTouchGate;
        fheroes2::Point _lastTouchRaw{ -1, -1 };
        fheroes2::Key _previousKey{ fheroes2::Key::NONE };
    };
}
