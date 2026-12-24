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

#include "screen.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstring>
#include <iterator>
#include <optional>
#include <ostream>
#include <set>
#include <utility>

#if !defined( TARGET_NINTENDO_3DS )
// Managing compiler warnings for SDL headers
#if defined( __GNUC__ )
#pragma GCC diagnostic push

#pragma GCC diagnostic ignored "-Wdouble-promotion"
#pragma GCC diagnostic ignored "-Wold-style-cast"
#pragma GCC diagnostic ignored "-Wswitch-default"
#endif

#include <SDL_error.h>
#include <SDL_events.h>
#include <SDL_hints.h>
#include <SDL_mouse.h>
#include <SDL_pixels.h>
#include <SDL_rect.h>
#include <SDL_render.h>
#include <SDL_stdinc.h>
#include <SDL_surface.h>
#include <SDL_version.h>
#include <SDL_video.h>

// Managing compiler warnings for SDL headers
#if defined( __GNUC__ )
#pragma GCC diagnostic pop
#endif

#else
#include <3ds.h>

#include "framebuffer_3ds.h"
#endif

#if defined( TARGET_PS_VITA )
#include <vita2d.h>
#endif

#include "image_palette.h"
#include "logging.h"
#include "math_tools.h"
#include "system.h"

namespace
{
#if !defined( TARGET_NINTENDO_3DS )
    // Returns nearest screen supported resolution
    fheroes2::ResolutionInfo GetNearestResolution( fheroes2::ResolutionInfo resolutionInfo, const std::vector<fheroes2::ResolutionInfo> & resolutions )
    {
        if ( resolutions.empty() ) {
            return resolutionInfo;
        }

        if ( resolutionInfo.gameWidth < 1 ) {
            resolutionInfo.gameWidth = 1;
        }

        if ( resolutionInfo.gameHeight < 1 ) {
            resolutionInfo.gameHeight = 1;
        }

        if ( resolutionInfo.screenWidth < resolutionInfo.gameWidth ) {
            resolutionInfo.screenWidth = resolutionInfo.gameWidth;
        }

        if ( resolutionInfo.screenHeight < resolutionInfo.gameHeight ) {
            resolutionInfo.screenHeight = resolutionInfo.gameHeight;
        }

        const double gameX = resolutionInfo.gameWidth;
        const double gameY = resolutionInfo.gameHeight;
        const double screenX = resolutionInfo.screenWidth;
        const double screenY = resolutionInfo.screenHeight;

        std::vector<double> similarity( resolutions.size(), 0 );
        for ( size_t i = 0; i < resolutions.size(); ++i ) {
            similarity[i] = std::fabs( resolutions[i].gameWidth - gameX ) / gameX + std::fabs( resolutions[i].gameHeight - gameY ) / gameY
                            + std::fabs( resolutions[i].screenWidth - screenX ) / screenX + std::fabs( resolutions[i].screenHeight - screenY ) / screenY;
        }

        const std::vector<double>::difference_type id = std::distance( similarity.begin(), std::min_element( similarity.begin(), similarity.end() ) );

        return resolutions[id];
    }

#if !defined( TARGET_PS_VITA )
    bool IsLowerThanDefaultRes( const fheroes2::ResolutionInfo & value )
    {
        return value.gameWidth < fheroes2::Display::DEFAULT_WIDTH || value.gameHeight < fheroes2::Display::DEFAULT_HEIGHT;
    }

    std::set<fheroes2::ResolutionInfo> FilterResolutions( const std::set<fheroes2::ResolutionInfo> & resolutionSet )
    {
        static_assert( fheroes2::Display::DEFAULT_WIDTH == 640 && fheroes2::Display::DEFAULT_HEIGHT == 480, "Default resolution must be 640 x 480" );

        if ( resolutionSet.empty() ) {
            return { { fheroes2::Display::DEFAULT_WIDTH, fheroes2::Display::DEFAULT_HEIGHT } };
        }

        std::set<fheroes2::ResolutionInfo> resolutions;

        for ( const fheroes2::ResolutionInfo & resolution : resolutionSet ) {
            if ( IsLowerThanDefaultRes( resolution ) ) {
                continue;
            }

            resolutions.emplace( resolution );
        }

        if ( resolutions.empty() ) {
            return { { fheroes2::Display::DEFAULT_WIDTH, fheroes2::Display::DEFAULT_HEIGHT } };
        }

        {
            // TODO: add resolutions which are close to the current screen aspect ratio.
            // Some operating systems do not work well with SDL so they return very limited number of high resolutions.
            // Populate missing resolutions into the list.
            const std::set<fheroes2::ResolutionInfo> possibleResolutions
                = { { 640, 480 },   { 800, 600 },  { 1024, 768 },  { 1152, 864 }, { 1280, 600 }, { 1280, 720 },  { 1280, 768 }, { 1280, 960 },
                    { 1280, 1024 }, { 1360, 768 }, { 1400, 1050 }, { 1440, 900 }, { 1600, 900 }, { 1680, 1050 }, { 1920, 1080 } };

            assert( !resolutions.empty() );
            const fheroes2::ResolutionInfo lowestResolution = *( resolutions.begin() );

            for ( const fheroes2::ResolutionInfo & resolution : possibleResolutions ) {
                if ( lowestResolution.gameWidth < resolution.gameWidth || lowestResolution.gameHeight < resolution.gameHeight || lowestResolution == resolution ) {
                    continue;
                }

                resolutions.emplace( resolution );
            }
        }

        std::set<fheroes2::ResolutionInfo> scaledResolutions;

        {
            // Widescreen devices support much higher resolutions but items on such resolutions are too tiny. In order to improve user
            // experience on these devices we are adding a special non-standard resolution with (potentially) non-integer scale.
            assert( !resolutions.empty() );
            const fheroes2::ResolutionInfo biggestResolution = *( std::prev( resolutions.end() ) );
            assert( biggestResolution.gameWidth == biggestResolution.screenWidth && biggestResolution.gameHeight == biggestResolution.screenHeight );

            // This resolution should be really "widescreen" (or at least square), i.e. the width should be not less than the height, otherwise
            // the scaled resolution's in-game width will become less than DEFAULT_WIDTH
            if ( biggestResolution.gameWidth > fheroes2::Display::DEFAULT_WIDTH && biggestResolution.gameWidth >= biggestResolution.gameHeight ) {
                assert( biggestResolution.gameHeight >= fheroes2::Display::DEFAULT_HEIGHT );

                scaledResolutions.emplace( biggestResolution.gameWidth * fheroes2::Display::DEFAULT_HEIGHT / biggestResolution.gameHeight,
                                           fheroes2::Display::DEFAULT_HEIGHT, biggestResolution.gameWidth, biggestResolution.gameHeight );
            }
        }

        // Try to find and add scaled resolutions with integer scale (x2, x3, x4, etc) which correspond to existing "hardware" resolutions
        for ( const fheroes2::ResolutionInfo & resolution : resolutions ) {
            assert( resolution.gameWidth == resolution.screenWidth && resolution.gameHeight == resolution.screenHeight );

            const int32_t maxScale = std::min( resolution.gameWidth / fheroes2::Display::DEFAULT_WIDTH, resolution.gameHeight / fheroes2::Display::DEFAULT_HEIGHT );

            for ( int32_t scale = 2; scale <= maxScale; ++scale ) {
                if ( resolution.gameWidth % scale != 0 || resolution.gameHeight % scale != 0 ) {
                    continue;
                }

                scaledResolutions.emplace( resolution.gameWidth / scale, resolution.gameHeight / scale, resolution.gameWidth, resolution.gameHeight );
            }
        }

        resolutions.merge( scaledResolutions );

        return resolutions;
    }
#endif

#endif

    std::vector<uint8_t> StandardPaletteIndexes()
    {
        std::vector<uint8_t> indexes( fheroes2::paletteSize );
        for ( uint32_t i = 0; i < fheroes2::paletteSize; ++i ) {
            indexes[i] = static_cast<uint8_t>( i );
        }
        return indexes;
    }

    const fheroes2::RGB * RGBPalette( const bool forceDefaultPaletteUpdate = false )
    {
        static std::array<fheroes2::RGB, fheroes2::paletteSize> palette;
        static bool paletteInitialized = false;
        if ( forceDefaultPaletteUpdate || !paletteInitialized ) {
            palette = fheroes2::getNormalizedRGBGamePalette();

            paletteInitialized = true;
        }

        return palette.data();
    }

    // Updates `roi` to be only inside {0, 0, width, height} rectangle.
    // Returns false if `roi` is out of such rectangle.
    bool getActiveArea( fheroes2::Rect & roi, const int32_t width, const int32_t height )
    {
        if ( roi.width <= 0 || roi.height <= 0 || roi.x >= width || roi.y >= height ) {
            return false;
        }

        if ( roi.x < 0 ) {
            if ( -roi.x >= roi.width ) {
                return false;
            }

            roi.width += roi.x;
            roi.x = 0;
        }

        if ( roi.y < 0 ) {
            if ( -roi.y >= roi.height ) {
                return false;
            }

            roi.height += roi.y;
            roi.y = 0;
        }

        if ( const int32_t offsetX = roi.x + roi.width - width; offsetX > 0 ) {
            if ( offsetX >= roi.width ) {
                return false;
            }

            roi.width -= offsetX;
        }

        if ( const int32_t offsetY = roi.y + roi.height - height; offsetY > 0 ) {
            if ( offsetY >= roi.height ) {
                return false;
            }

            roi.height -= offsetY;
        }

        return true;
    }

    const fheroes2::RGB * currentRGBPalette = RGBPalette();

// If SDL library is used
#if !defined( TARGET_PS_VITA ) && !defined( TARGET_NINTENDO_3DS )
    class BaseSDLRenderer
    {
    protected:
        std::vector<uint32_t> _palette32Bit;
        std::vector<SDL_Color> _palette8Bit;

        void copyImageToSurface( const fheroes2::Image & image, SDL_Surface * surface, const fheroes2::Rect & roi )
        {
            assert( surface != nullptr && !image.empty() );

            if ( SDL_MUSTLOCK( surface ) ) {
                const int returnCode = SDL_LockSurface( surface );
                if ( returnCode < 0 ) {
                    ERROR_LOG( "Failed to lock surface. The error value: " << returnCode << ", description: " << SDL_GetError() )
                }
            }

            const int32_t imageWidth = image.width();
            const int32_t imageHeight = image.height();

            const bool fullFrame = ( roi.width == imageWidth ) && ( roi.height == imageHeight );

            const uint8_t * imageIn = image.image();

            if ( fullFrame ) {
                if ( surface->format->BitsPerPixel == 32 ) {
                    uint32_t * out = static_cast<uint32_t *>( surface->pixels );
                    const uint32_t * outEnd = out + imageWidth * imageHeight;
                    const uint8_t * in = imageIn;
                    const uint32_t * transform = _palette32Bit.data();

                    for ( ; out != outEnd; ++out, ++in )
                        *out = *( transform + *in );
                }
                else if ( ( surface->format->BitsPerPixel == 8 ) && ( surface->pixels != imageIn ) ) {
                    if ( imageWidth % 4 != 0 ) {
                        const int32_t screenWidth = ( imageWidth / 4 ) * 4 + 4;
                        for ( int32_t i = 0; i < imageHeight; ++i ) {
                            memcpy( static_cast<uint8_t *>( surface->pixels ) + screenWidth * i, imageIn + imageWidth * i, static_cast<size_t>( imageWidth ) );
                        }
                    }
                    else {
                        memcpy( surface->pixels, imageIn, static_cast<size_t>( imageWidth ) * imageHeight );
                    }
                }
            }
            else {
                if ( surface->format->BitsPerPixel == 32 ) {
                    uint32_t * outY = static_cast<uint32_t *>( surface->pixels );
                    const uint32_t * outYEnd = outY + imageWidth * roi.height;
                    const uint8_t * inY = imageIn + roi.x + roi.y * imageWidth;
                    const uint32_t * transform = _palette32Bit.data();

                    for ( ; outY != outYEnd; outY += imageWidth, inY += imageWidth ) {
                        uint32_t * outX = outY;
                        const uint32_t * outXEnd = outX + roi.width;
                        const uint8_t * inX = inY;

                        for ( ; outX != outXEnd; ++outX, ++inX )
                            *outX = *( transform + *inX );
                    }
                }
                else if ( ( surface->format->BitsPerPixel == 8 ) && ( surface->pixels != imageIn ) ) {
                    const int32_t screenWidth = ( imageWidth / 4 ) * 4 + 4;
                    const int32_t screenOffset = roi.x + roi.y * screenWidth;
                    const int32_t imageOffset = roi.x + roi.y * imageWidth;
                    for ( int32_t i = 0; i < roi.height; ++i ) {
                        memcpy( static_cast<uint8_t *>( surface->pixels ) + screenWidth * i + screenOffset, imageIn + imageOffset + imageWidth * i,
                                static_cast<size_t>( roi.width ) );
                    }
                }
            }

            if ( SDL_MUSTLOCK( surface ) )
                SDL_UnlockSurface( surface );
        }

        void generatePalette( const std::vector<uint8_t> & colorIds, const SDL_Surface * surface )
        {
            assert( surface != nullptr );

            if ( surface->format->BitsPerPixel == 32 ) {
                _palette32Bit.resize( fheroes2::paletteSize );

                if ( surface->format->Amask > 0 ) {
                    if ( surface->format->format == SDL_PIXELFORMAT_RGBA32 ) {
                        for ( size_t i = 0; i < fheroes2::paletteSize; ++i ) {
                            _palette32Bit[i] = currentRGBPalette[colorIds[i]].getRGBA();
                        }
                    }
                    else if ( surface->format->format == SDL_PIXELFORMAT_BGRA32 ) {
                        for ( size_t i = 0; i < fheroes2::paletteSize; ++i ) {
                            _palette32Bit[i] = currentRGBPalette[colorIds[i]].getBGRA();
                        }
                    }
                }
                else {
#if SDL_VERSION_ATLEAST( 2, 30, 0 )
                    if ( surface->format->format == SDL_PIXELFORMAT_RGBX32 ) {
#elif SDL_BYTEORDER == SDL_BIG_ENDIAN
                    if ( surface->format->format == SDL_PIXELFORMAT_RGBX8888 ) {
#else
                    if ( surface->format->format == SDL_PIXELFORMAT_XBGR8888 ) {
#endif
                        for ( size_t i = 0; i < fheroes2::paletteSize; ++i ) {
                            _palette32Bit[i] = currentRGBPalette[colorIds[i]].getRGBX();
                        }
                    }
#if SDL_VERSION_ATLEAST( 2, 30, 0 )
                    else if ( surface->format->format == SDL_PIXELFORMAT_BGRX32 ) {
#elif SDL_BYTEORDER == SDL_BIG_ENDIAN
                    if ( surface->format->format == SDL_PIXELFORMAT_BGRX8888 ) {
#else
                    if ( surface->format->format == SDL_PIXELFORMAT_XRGB8888 ) {
#endif
                        for ( size_t i = 0; i < fheroes2::paletteSize; ++i ) {
                            _palette32Bit[i] = currentRGBPalette[colorIds[i]].getBGRX();
                        }
                    }
                }
            }
            else if ( surface->format->BitsPerPixel == 8 ) {
                _palette8Bit.resize( fheroes2::paletteSize );
                for ( uint32_t i = 0; i < fheroes2::paletteSize; ++i ) {
                    const auto & pal = currentRGBPalette[colorIds[i]];
                    SDL_Color & col = _palette8Bit[i];

                    col.r = pal.r;
                    col.g = pal.g;
                    col.b = pal.b;
                }
            }
            else {
                // This is unsupported format. Please implement it.
                assert( 0 );
            }
        }

        static SDL_Surface * generateIconSurface( const fheroes2::Image & icon )
        {
            if ( icon.empty() || icon.singleLayer() ) {
                // What are you trying to do? Icon should have not empty both image and transform layers.
                assert( 0 );
                return nullptr;
            }

            SDL_Surface * surface = SDL_CreateRGBSurface( 0, icon.width(), icon.height(), 32, 0xFF, 0xFF00, 0xFF0000, 0xFF000000 );
            if ( surface == nullptr ) {
                ERROR_LOG( "Failed to create a surface of " << icon.width() << " x " << icon.height() << " size for cursor. The error: " << SDL_GetError() )
                return nullptr;
            }

            const uint32_t width = icon.width();
            const uint32_t height = icon.height();

            uint32_t * out = static_cast<uint32_t *>( surface->pixels );
            const uint32_t * outEnd = out + width * height;
            const uint8_t * in = icon.image();
            const uint8_t * transform = icon.transform();

            if ( surface->format->Amask > 0 ) {
                for ( ; out != outEnd; ++out, ++in, ++transform ) {
                    if ( *transform == 0 ) {
                        *out = currentRGBPalette[*in].getRGBA();
                    }
                }
            }
            else {
                for ( ; out != outEnd; ++out, ++in, ++transform ) {
                    if ( *transform == 0 ) {
                        *out = currentRGBPalette[*in].getRGBX();
                    }
                    else {
                        *out = 0;
                    }
                }
            }

            return surface;
        }
    };

    class RenderCursor final : public fheroes2::Cursor
    {
    public:
        ~RenderCursor() override
        {
            clear();
        }

        void show( const bool enable ) override
        {
            Cursor::show( enable );

            if ( !_emulation ) {
                const int returnCode = SDL_ShowCursor( _show ? SDL_ENABLE : SDL_DISABLE );
                if ( returnCode < 0 ) {
                    ERROR_LOG( "Failed to set cursor. The error value: " << returnCode << ", description: " << SDL_GetError() )
                }
            }
        }

        bool isVisible() const override
        {
            if ( _emulation ) {
                return Cursor::isVisible();
            }

            return Cursor::isVisible() && ( SDL_ShowCursor( SDL_QUERY ) == SDL_ENABLE );
        }

        void update( const fheroes2::Image & image, const int32_t offsetX, const int32_t offsetY ) override
        {
            if ( image.empty() || image.singleLayer() ) {
                // What are you trying to do? Set an invisible cursor? Use hide() method!
                assert( 0 );
                return;
            }

            if ( _emulation ) {
                Cursor::update( image, offsetX, offsetY );
                return;
            }

            SDL_Surface * surface = SDL_CreateRGBSurface( 0, image.width(), image.height(), 32, 0xFF, 0xFF00, 0xFF0000, 0xFF000000 );
            if ( surface == nullptr ) {
                ERROR_LOG( "Failed to create a surface of " << image.width() << " x " << image.height() << " size for cursor. The error: " << SDL_GetError() )
                return;
            }

            const uint32_t width = image.width();
            const uint32_t height = image.height();

            uint32_t * out = static_cast<uint32_t *>( surface->pixels );
            const uint32_t * outEnd = out + width * height;
            const uint8_t * in = image.image();
            const uint8_t * transform = image.transform();

            if ( surface->format->Amask > 0 ) {
                for ( ; out != outEnd; ++out, ++in, ++transform ) {
                    if ( *transform == 0 ) {
                        *out = currentRGBPalette[*in].getRGBA();
                    }
                    else if ( *transform > 1 && *transform < 6 ) {
                        // SDL2 uses RGBA image on OS level separately from frame rendering.
                        // Here we are trying to simulate cursor's shadow as close as possible to the original game.
                        // Shadow strength in transform layer is: from 5 (light) to 2 (strong).
                        *out = 8U << ( ( 5U - *transform ) + 24U );
                    }
                }
            }
            else {
                for ( ; out != outEnd; ++out, ++in, ++transform ) {
                    if ( *transform == 0 ) {
                        *out = currentRGBPalette[*in].getRGBX();
                    }
                    else {
                        *out = SDL_MapRGB( surface->format, 0, 0, 0 );
                    }
                }
            }

            SDL_Cursor * tempCursor = SDL_CreateColorCursor( surface, offsetX, offsetY );
            if ( tempCursor == nullptr ) {
                ERROR_LOG( "Failed to create a cursor. The error description: " << SDL_GetError() )
            }
            else {
                SDL_SetCursor( tempCursor );
            }

            const int returnCode = SDL_ShowCursor( _show ? SDL_ENABLE : SDL_DISABLE );
            if ( returnCode < 0 ) {
                ERROR_LOG( "Failed to set cursor state. The error value: " << returnCode << ", description: " << SDL_GetError() )
            }
            SDL_FreeSurface( surface );

            if ( tempCursor != nullptr ) {
                clear();
                std::swap( _cursor, tempCursor );
            }
        }

        void enableSoftwareEmulation( const bool enable ) override
        {
            const bool newState = enable || isSoftwareEmulationForced();

            if ( newState == _emulation ) {
                return;
            }

            if ( newState ) {
                clear();

                const int returnCode = SDL_ShowCursor( SDL_DISABLE );
                if ( returnCode < 0 ) {
                    ERROR_LOG( "Failed to disable cursor. The error value: " << returnCode << ", description: " << SDL_GetError() )
                }

                _emulation = true;
            }
            else {
                const int returnCode = SDL_ShowCursor( _show ? SDL_ENABLE : SDL_DISABLE );
                if ( returnCode < 0 ) {
                    ERROR_LOG( "Failed to set cursor state. The error value: " << returnCode << ", description: " << SDL_GetError() )
                }

                _emulation = false;
            }

            if ( _cursorUpdater != nullptr ) {
                _cursorUpdater();
            }
        }

        static RenderCursor * create()
        {
            return new RenderCursor;
        }

    private:
        SDL_Cursor * _cursor{ nullptr };

        RenderCursor()
        {
            _emulation = false;

            const int returnCode = SDL_ShowCursor( _show ? SDL_ENABLE : SDL_DISABLE );
            if ( returnCode < 0 ) {
                ERROR_LOG( "Failed to set cursor state. The error value: " << returnCode << ", description: " << SDL_GetError() )
            }
        }

        void clear()
        {
            if ( _cursor != nullptr ) {
                SDL_FreeCursor( _cursor );
                _cursor = nullptr;
            }
        }
    };
#endif

#if defined( TARGET_NINTENDO_3DS )
#include "screen_3ds.inc"
#elif defined( TARGET_PS_VITA )
    class RenderCursor final : public fheroes2::Cursor
    {
    public:
        static RenderCursor * create()
        {
            auto * cursor = new RenderCursor;
            cursor->forceSoftwareEmulation();

            return cursor;
        }
    };

    class RenderEngine final : public fheroes2::BaseRenderEngine
    {
    public:
        RenderEngine( const RenderEngine & ) = delete;

        ~RenderEngine() override
        {
            clear();
        }

        RenderEngine & operator=( const RenderEngine & ) = delete;

        void toggleFullScreen() override
        {
            BaseRenderEngine::toggleFullScreen();

            const fheroes2::Display & display = fheroes2::Display::instance();
            _calculateScreenScaling( display.width(), display.height(), isFullScreen() );
        }

        static RenderEngine * create()
        {
            return new RenderEngine;
        }

        fheroes2::Rect getActiveWindowROI() const override
        {
            return _destRect;
        }

        fheroes2::Size getCurrentScreenResolution() const override
        {
            return { VITA_FULLSCREEN_WIDTH, VITA_FULLSCREEN_HEIGHT };
        }

        std::vector<fheroes2::ResolutionInfo> getAvailableResolutions() const override
        {
            static const std::vector<fheroes2::ResolutionInfo> filteredResolutions = []() {
                std::set<fheroes2::ResolutionInfo> resolutionSet;
                resolutionSet.emplace( fheroes2::Display::DEFAULT_WIDTH, fheroes2::Display::DEFAULT_HEIGHT );
                resolutionSet.emplace( VITA_ASPECT_CORRECTED_WIDTH, fheroes2::Display::DEFAULT_HEIGHT );
                resolutionSet.emplace( VITA_FULLSCREEN_WIDTH, VITA_FULLSCREEN_HEIGHT );

                return std::vector<fheroes2::ResolutionInfo>{ resolutionSet.rbegin(), resolutionSet.rend() };
            }();

            return filteredResolutions;
        }

    private:
        // SDL capture touchscreen events only in SDL_Window rectangle. We create SDL_Window on PS Vita only for this purpose.
        SDL_Window * _window{ nullptr };
        vita2d_texture * _texBuffer{ nullptr };
        uint8_t * _palettedTexturePointer{ nullptr };
        fheroes2::Rect _destRect;

        RenderEngine() = default;

        enum : int32_t
        {
            VITA_FULLSCREEN_WIDTH = 960,
            VITA_FULLSCREEN_HEIGHT = 544,
            VITA_ASPECT_CORRECTED_WIDTH = 848
        };

        void clear() override
        {
            if ( _window != nullptr ) {
                SDL_DestroyWindow( _window );
                _window = nullptr;
            }

            vita2d_fini();

            if ( _texBuffer != nullptr ) {
                vita2d_free_texture( _texBuffer );
                _texBuffer = nullptr;
            }
        }

        bool allocate( fheroes2::ResolutionInfo & resolutionInfo, bool isFullScreen ) override
        {
            clear();

            const std::vector<fheroes2::ResolutionInfo> resolutions = getAvailableResolutions();
            assert( !resolutions.empty() );
            if ( !resolutions.empty() ) {
                resolutionInfo = GetNearestResolution( resolutionInfo, resolutions );
            }

            vita2d_init();

            _window = SDL_CreateWindow( "", 0, 0, resolutionInfo.gameWidth, resolutionInfo.gameHeight, 0 );
            if ( _window == nullptr ) {
                ERROR_LOG( "Failed to create an application window of " << resolutionInfo.gameWidth << " x " << resolutionInfo.gameHeight
                                                                        << " size. The error: " << SDL_GetError() )

                clear();
                return false;
            }

            vita2d_texture_set_alloc_memblock_type( SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW );
            _texBuffer = vita2d_create_empty_texture_format( resolutionInfo.gameWidth, resolutionInfo.gameHeight, SCE_GXM_TEXTURE_FORMAT_P8_ABGR );
            _palettedTexturePointer = static_cast<uint8_t *>( vita2d_texture_get_datap( _texBuffer ) );
            memset( _palettedTexturePointer, 0, resolutionInfo.gameWidth * resolutionInfo.gameHeight * sizeof( uint8_t ) );
            _createPalette();

            _calculateScreenScaling( resolutionInfo.gameWidth, resolutionInfo.gameHeight, isFullScreen );

            return true;
        }

        void render( const fheroes2::Display & display, const fheroes2::Rect & roi ) override
        {
            (void)roi;

            if ( _texBuffer == nullptr )
                return;

            const int32_t width = display.width();
            const int32_t height = display.height();

            memcpy( _palettedTexturePointer, display.image(), width * height * sizeof( uint8_t ) );

            vita2d_start_drawing();
            vita2d_draw_rectangle( 0, 0, VITA_FULLSCREEN_WIDTH, VITA_FULLSCREEN_HEIGHT, 0xff000000 );
            vita2d_draw_texture_scale( _texBuffer, _destRect.x, _destRect.y, static_cast<float>( _destRect.width ) / width,
                                       static_cast<float>( _destRect.height ) / height );
            vita2d_end_drawing();
            vita2d_swap_buffers();
        }

        void updatePalette( const std::vector<uint8_t> & colorIds ) override
        {
            if ( colorIds.size() != fheroes2::paletteSize || _texBuffer == nullptr )
                return;

            auto * palette32Bit = reinterpret_cast<uint32_t *>( vita2d_texture_get_palette( _texBuffer ) );

            for ( size_t i = 0; i < fheroes2::paletteSize; ++i ) {
                palette32Bit[i] = currentRGBPalette[colorIds[i]].getRGBA();
            }
        }

        bool isMouseCursorActive() const override
        {
            return true;
        }

        void _createPalette()
        {
            updatePalette( StandardPaletteIndexes() );
        }

        void _calculateScreenScaling( const int32_t width_, const int32_t height_, const bool isFullScreen )
        {
            _destRect.x = 0;
            _destRect.y = 0;
            _destRect.width = width_;
            _destRect.height = height_;

            if ( width_ == VITA_FULLSCREEN_WIDTH && height_ == VITA_FULLSCREEN_HEIGHT ) {
                // Nothing to do more.
                return;
            }

            if ( !isFullScreen ) {
                // Center game area.
                _destRect.x = ( VITA_FULLSCREEN_WIDTH - width_ ) / 2;
                _destRect.y = ( VITA_FULLSCREEN_HEIGHT - height_ ) / 2;
                return;
            }

            const SceGxmTextureFilter textureFilter = isNearestScaling() ? SCE_GXM_TEXTURE_FILTER_POINT : SCE_GXM_TEXTURE_FILTER_LINEAR;

            vita2d_texture_set_filters( _texBuffer, textureFilter, textureFilter );
            if ( ( static_cast<float>( VITA_FULLSCREEN_WIDTH ) / VITA_FULLSCREEN_HEIGHT ) >= ( static_cast<float>( width_ ) / height_ ) ) {
                const float scale = static_cast<float>( VITA_FULLSCREEN_HEIGHT ) / height_;
                _destRect.width = static_cast<int32_t>( static_cast<float>( width_ ) * scale );
                _destRect.height = VITA_FULLSCREEN_HEIGHT;
                _destRect.x = ( VITA_FULLSCREEN_WIDTH - _destRect.width ) / 2;
            }
            else {
                const float scale = static_cast<float>( VITA_FULLSCREEN_WIDTH ) / width_;
                _destRect.width = VITA_FULLSCREEN_WIDTH;
                _destRect.height = static_cast<int32_t>( static_cast<float>( height_ ) * scale );
                _destRect.y = ( VITA_FULLSCREEN_HEIGHT - _destRect.height ) / 2;
            }
        }
    };
#else
    bool shouldUseFullscreenDesktopMode()
    {
        return fheroes2::cursor().isSoftwareEmulation();
    }

    std::optional<bool> isWindowInAnyDisplay( const fheroes2::ResolutionInfo & resolutionInfo, const fheroes2::Point & windowPos )
    {
        const int numDisplays = SDL_GetNumVideoDisplays();
        if ( numDisplays < 1 ) {
            ERROR_LOG( "Failed to get the number of video displays. The error value: " << numDisplays << ", description: " << SDL_GetError() )
            return std::nullopt;
        }

        for ( int displayIndex = 0; displayIndex < numDisplays; ++displayIndex ) {
            SDL_Rect displayBounds;
            if ( SDL_GetDisplayBounds( displayIndex, &displayBounds ) != 0 ) {
                ERROR_LOG( "Failed to get display bounds for display #" << displayIndex << ". The error: " << SDL_GetError() )
                continue;
            }
            const int displayMaxX = displayBounds.x + displayBounds.w;
            const int displayMaxY = displayBounds.y + displayBounds.h;
            const int32_t windowMaxX = windowPos.x + resolutionInfo.screenWidth;
            const int32_t windowMaxY = windowPos.y + resolutionInfo.screenHeight;
            if ( windowPos.x >= displayBounds.x && windowMaxX < displayMaxX && windowPos.y >= displayBounds.y && windowMaxY < displayMaxY ) {
                return true;
            }
        }
        return false;
    }

    class RenderEngine final : public fheroes2::BaseRenderEngine, public BaseSDLRenderer
    {
    public:
        RenderEngine( const RenderEngine & ) = delete;

        ~RenderEngine() override
        {
            clear();
        }

        RenderEngine & operator=( const RenderEngine & ) = delete;

        void toggleFullScreen() override
        {
            if ( _window == nullptr ) {
                BaseRenderEngine::toggleFullScreen();
                return;
            }

            uint32_t flags = SDL_GetWindowFlags( _window );
            if ( flags & ( SDL_WINDOW_FULLSCREEN | SDL_WINDOW_FULLSCREEN_DESKTOP ) ) {
                flags &= ~( SDL_WINDOW_FULLSCREEN | SDL_WINDOW_FULLSCREEN_DESKTOP );
            }
            else {
#if defined( _WIN32 )
                // We force fullscreen at desktop resolution for nearest scaling to disable hardware scaling of game resolution by the monitor.
                if ( isNearestScaling() || fheroes2::cursor().isSoftwareEmulation() ) {
                    flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
                }
                else {
                    flags |= SDL_WINDOW_FULLSCREEN;
                }
#else
                flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
#endif

                // Update the window position, in case we get queried for it
                SDL_GetWindowPosition( _window, &_prevWindowPos.x, &_prevWindowPos.y );

                // If the window size has been manually changed to one that does not match any of the resolutions supported by the display, then after switching
                // to full-screen mode, the in-game display area may not occupy the entire screen, and black bars will remain on the sides of the screen. In this
                // case, even if it is specified to use the SDL_WINDOW_FULLSCREEN, the SDL_WINDOW_FULLSCREEN_DESKTOP will still be used under the hood. To avoid
                // this, we need to remember the window size (to restore it later when turning off full-screen mode) and then set the window size to the size of
                // the in-game display area before switching to the full-screen mode.
                SDL_GetWindowSize( _window, &_windowedSize.width, &_windowedSize.height );

                if ( const fheroes2::Display & display = fheroes2::Display::instance(); display.width() != 0 && display.height() != 0 ) {
                    assert( display.screenSize().width >= display.width() && display.screenSize().height >= display.height() );

                    SDL_SetWindowSize( _window, display.screenSize().width, display.screenSize().height );
                }
            }

            if ( const int returnCode = SDL_SetWindowFullscreen( _window, flags ); returnCode < 0 ) {
                ERROR_LOG( "Failed to set fullscreen mode flags. The error value: " << returnCode << ", description: " << SDL_GetError() )
            }

            _syncFullScreen();

            // If the full-screen mode has been turned off, then restore the remembered window size.
            if ( !isFullScreen() && _windowedSize.width != 0 && _windowedSize.height != 0 ) {
                SDL_SetWindowSize( _window, _windowedSize.width, _windowedSize.height );
            }

            _retrieveWindowInfo();
            _toggleMouseCaptureMode();
        }

        bool isFullScreen() const override
        {
            if ( _window == nullptr ) {
                return BaseRenderEngine::isFullScreen();
            }

            const uint32_t flags = SDL_GetWindowFlags( _window );
            return ( flags & ( SDL_WINDOW_FULLSCREEN | SDL_WINDOW_FULLSCREEN_DESKTOP ) );
        }

        std::vector<fheroes2::ResolutionInfo> getAvailableResolutions() const override
        {
            std::set<fheroes2::ResolutionInfo> resolutionSet;

            const int displayCount = SDL_GetNumVideoDisplays();
            if ( displayCount >= 1 ) {
                for ( int displayId = 0; displayId < displayCount; ++displayId ) {
                    const int displayModeCount = SDL_GetNumDisplayModes( displayId );
                    if ( displayModeCount >= 1 ) {
                        for ( int i = 0; i < displayModeCount; ++i ) {
                            SDL_DisplayMode videoMode;
                            const int returnCode = SDL_GetDisplayMode( displayId, i, &videoMode );
                            if ( returnCode != 0 ) {
                                ERROR_LOG( "Failed to get display mode on display " << displayId << ". The error value: " << returnCode
                                                                                    << ", description: " << SDL_GetError() )
                            }
                            else {
                                resolutionSet.emplace( videoMode.w, videoMode.h );
                            }
                        }
                    }
                    else {
                        ERROR_LOG( "Failed to get the number of display modes for display" << displayId << ". The error value: " << displayModeCount
                                                                                           << ", description: " << SDL_GetError() )
                    }
                }
            }
            else {
                ERROR_LOG( "Failed to get the number of displays. The error value: " << displayCount << ", description: " << SDL_GetError() )
            }

#if defined( TARGET_NINTENDO_SWITCH )
            // Nintendo Switch supports arbitrary resolutions via the HW scaler
            // 848x480 is the smallest resolution supported by fheroes2
            resolutionSet.emplace( 848, 480 );
#endif
            resolutionSet = FilterResolutions( resolutionSet );

            if ( displayCount < 1 ) {
                return std::vector<fheroes2::ResolutionInfo>{ resolutionSet.rbegin(), resolutionSet.rend() };
            }

            if ( !shouldUseFullscreenDesktopMode() ) {
                // If software emulation is not enabled it means that we need to use resolutions supported
                // by the hardware.
                return std::vector<fheroes2::ResolutionInfo>{ resolutionSet.rbegin(), resolutionSet.rend() };
            }

            // We should limit all available resolutions to the one which is currently chosen on the system
            // to avoid ending up having application window which is bigger than the screen resolution.
            SDL_DisplayMode maxDisplayMode{};

            for ( int displayId = 0; displayId < displayCount; ++displayId ) {
                SDL_DisplayMode displayMode;

                const int returnValue = SDL_GetCurrentDisplayMode( displayId, &displayMode );
                if ( returnValue < 0 ) {
                    ERROR_LOG( "Failed to retrieve the current display mode for display " << displayId << ". The error value: " << returnValue
                                                                                          << ", description: " << SDL_GetError() )
                    continue;
                }

                // There is no an ideal formula of how to choose the biggest resolution among multiple displays
                // so let's use a simple and well-known approach.
                maxDisplayMode.w = std::max( maxDisplayMode.w, displayMode.w );
                maxDisplayMode.h = std::max( maxDisplayMode.h, displayMode.h );
            }

            if ( maxDisplayMode.w == 0 || maxDisplayMode.h == 0 ) {
                // None of displays returned a value display mode.
                return std::vector<fheroes2::ResolutionInfo>{ resolutionSet.rbegin(), resolutionSet.rend() };
            }

            // If the current display resolution is somehow very small, ignore it.
            // It could happen when a device has smaller than the required by the engine resolution.
            if ( maxDisplayMode.w < fheroes2::Display::DEFAULT_WIDTH || maxDisplayMode.h < fheroes2::Display::DEFAULT_HEIGHT ) {
                return std::vector<fheroes2::ResolutionInfo>{ resolutionSet.rbegin(), resolutionSet.rend() };
            }

            std::vector<fheroes2::ResolutionInfo> temp;
            for ( auto iter = resolutionSet.rbegin(); iter != resolutionSet.rend(); ++iter ) {
                if ( iter->screenWidth <= maxDisplayMode.w && iter->screenHeight <= maxDisplayMode.h ) {
                    temp.emplace_back( *iter );
                }
            }

            return temp;
        }

        void setTitle( const std::string & title ) override
        {
            if ( _window == nullptr ) {
                return;
            }

            SDL_SetWindowTitle( _window, System::encLocalToUTF8( title ).c_str() );
        }

        void setIcon( const fheroes2::Image & icon ) override
        {
            if ( _window == nullptr )
                return;

            SDL_Surface * surface = generateIconSurface( icon );
            if ( surface == nullptr )
                return;

            SDL_SetWindowIcon( _window, surface );

            SDL_FreeSurface( surface );
        }

        fheroes2::Rect getActiveWindowROI() const override
        {
            return _activeWindowROI;
        }

        fheroes2::Size getCurrentScreenResolution() const override
        {
            return _currentScreenResolution;
        }

        static RenderEngine * create()
        {
            return new RenderEngine;
        }

        void setVSync( const bool enable ) override
        {
            _isVSyncEnabled = enable;

            if ( _renderer == nullptr ) {
                return;
            }

            _toggleVSync();
        }

        fheroes2::Point getWindowPos() const override
        {
            if ( isFullScreen() ) {
                return _prevWindowPos;
            }
            if ( _window == nullptr ) {
                return { -1, -1 };
            }
            fheroes2::Point result;
            SDL_GetWindowPosition( _window, &result.x, &result.y );
            return result;
        }

        void setWindowPos( const fheroes2::Point pos ) override
        {
            if ( pos == fheroes2::Point{ -1, -1 } ) {
                _prevWindowPos = { SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED };
            }
            else {
                _prevWindowPos = pos;
            }
        }

    private:
        SDL_Window * _window{ nullptr };
        SDL_Surface * _surface{ nullptr };
        SDL_Renderer * _renderer{ nullptr };
        SDL_Texture * _texture{ nullptr };
        int _driverIndex{ -1 };

        std::string _previousWindowTitle;
        fheroes2::Point _prevWindowPos{ SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED };
        fheroes2::Size _currentScreenResolution;
        fheroes2::Rect _activeWindowROI;

        fheroes2::Size _windowedSize;

        bool _isVSyncEnabled{ false };

        RenderEngine() = default;

        void clear() override
        {
            if ( _texture != nullptr ) {
                SDL_DestroyTexture( _texture );
                _texture = nullptr;
            }

            if ( _renderer != nullptr ) {
                SDL_DestroyRenderer( _renderer );
                _renderer = nullptr;
            }

            if ( _window != nullptr ) {
                // Let's collect needed info about previous setup
                if ( !isFullScreen() ) {
                    SDL_GetWindowPosition( _window, &_prevWindowPos.x, &_prevWindowPos.y );
                }
                _previousWindowTitle = System::encUTF8ToLocal( SDL_GetWindowTitle( _window ) );

                SDL_DestroyWindow( _window );
                _window = nullptr;
            }

            if ( _surface != nullptr ) {
                SDL_FreeSurface( _surface );
                _surface = nullptr;
            }

            _driverIndex = -1;
            _windowedSize = {};
        }

        void render( const fheroes2::Display & display, const fheroes2::Rect & roi ) override
        {
            if ( _surface == nullptr ) {
                return;
            }

            assert( _renderer != nullptr && _texture != nullptr );

            copyImageToSurface( display, _surface, roi );

            const bool fullFrame = ( roi.width == display.width() ) && ( roi.height == display.height() );
            if ( fullFrame ) {
                const int returnCode = SDL_UpdateTexture( _texture, nullptr, _surface->pixels, _surface->pitch );
                if ( returnCode < 0 ) {
                    ERROR_LOG( "Failed to update texture. The error value: " << returnCode << ", description: " << SDL_GetError() )
                }
            }
            else {
                SDL_Rect area;
                area.x = roi.x;
                area.y = roi.y;
                area.w = roi.width;
                area.h = roi.height;

                const int returnCode = SDL_UpdateTexture( _texture, &area, _surface->pixels, _surface->pitch );
                if ( returnCode < 0 ) {
                    ERROR_LOG( "Failed to update texture. The error value: " << returnCode << ", description: " << SDL_GetError() )
                }
            }

            int returnCode = SDL_RenderClear( _renderer );
            if ( returnCode < 0 ) {
                ERROR_LOG( "Failed to clear renderer. The error value: " << returnCode << ", description: " << SDL_GetError() )
                return;
            }

            returnCode = SDL_RenderCopy( _renderer, _texture, nullptr, nullptr );
            if ( returnCode < 0 ) {
                ERROR_LOG( "Failed to copy render.The error value: " << returnCode << ", description: " << SDL_GetError() )
                return;
            }

            SDL_RenderPresent( _renderer );
        }

        bool allocate( fheroes2::ResolutionInfo & resolutionInfo, bool isFullScreen ) override
        {
            clear();

            const std::vector<fheroes2::ResolutionInfo> resolutions = getAvailableResolutions();
            assert( !resolutions.empty() );
            if ( !resolutions.empty() ) {
                resolutionInfo = GetNearestResolution( resolutionInfo, resolutions );
            }

#if defined( ANDROID ) || defined( __IPHONEOS__ )
            // Same as ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE
            if ( SDL_SetHint( SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight" ) == SDL_FALSE ) {
                ERROR_LOG( "Failed to set the " SDL_HINT_ORIENTATIONS " hint." )
            }
#endif

            uint32_t flags = SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE;
            if ( isFullScreen ) {
#if defined( _WIN32 )
                // We force fullscreen at desktop resolution for nearest scaling to disable hardware scaling of game resolution by the monitor.
                if ( isNearestScaling() || fheroes2::cursor().isSoftwareEmulation() ) {
                    flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
                }
                else {
                    flags |= SDL_WINDOW_FULLSCREEN;
                }
#else
                flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
#endif
            }

            std::optional<bool> isInDisplay = isWindowInAnyDisplay( resolutionInfo, _prevWindowPos );

            // check if the previous window position is within display or error occured
            if ( !isInDisplay || !*isInDisplay ) {
                // reset position if it is not within the bounds of any display
                _prevWindowPos = { SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED };
            }

            _window = SDL_CreateWindow( System::encLocalToUTF8( _previousWindowTitle ).c_str(), _prevWindowPos.x, _prevWindowPos.y, resolutionInfo.screenWidth,
                                        resolutionInfo.screenHeight, flags );
            if ( _window == nullptr ) {
                ERROR_LOG( "Failed to create an application window of " << resolutionInfo.screenWidth << " x " << resolutionInfo.screenHeight
                                                                        << " size. The error: " << SDL_GetError() )
                clear();
                return false;
            }

            _syncFullScreen();

            bool isPaletteModeSupported = false;

            SDL_RendererInfo rendererInfo;
            _driverIndex = -1;

            if ( const int driverCount = SDL_GetNumRenderDrivers(); driverCount >= 0 ) {
                const uint32_t requiredFlags = SDL_RENDERER_ACCELERATED;

                for ( int driverId = 0; driverId < driverCount; ++driverId ) {
                    const int returnCode = SDL_GetRenderDriverInfo( driverId, &rendererInfo );
                    if ( returnCode < 0 ) {
                        ERROR_LOG( "Failed to get renderer driver info. The error value: " << returnCode << ", description: " << SDL_GetError() )
                        continue;
                    }

                    if ( ( rendererInfo.flags & requiredFlags ) != requiredFlags ) {
                        continue;
                    }

                    for ( uint32_t i = 0; i < rendererInfo.num_texture_formats; ++i ) {
                        if ( rendererInfo.texture_formats[i] == SDL_PIXELFORMAT_INDEX8 ) {
                            // Bingo! This is the best driver and format.
                            isPaletteModeSupported = true;
                            _driverIndex = driverId;
                            break;
                        }
                    }

                    if ( isPaletteModeSupported ) {
                        break;
                    }

                    if ( _driverIndex < 0 ) {
                        _driverIndex = driverId;
                    }
                }
            }
            else {
                ERROR_LOG( "Failed to get the number of render drivers. The error value: " << driverCount << ", description: " << SDL_GetError() )
            }

            _surface = SDL_CreateRGBSurface( 0, resolutionInfo.gameWidth, resolutionInfo.gameHeight, isPaletteModeSupported ? 8 : 32, 0, 0, 0, 0 );
            if ( _surface == nullptr ) {
                ERROR_LOG( "Failed to create a surface of " << resolutionInfo.gameWidth << " x " << resolutionInfo.gameHeight << " size. The error: " << SDL_GetError() )
                clear();
                return false;
            }

            if ( _surface->w <= 0 || _surface->h <= 0 || _surface->w != resolutionInfo.gameWidth || _surface->h != resolutionInfo.gameHeight ) {
                clear();
                return false;
            }

            _createPalette();

            _renderer = SDL_CreateRenderer( _window, _driverIndex, SDL_RENDERER_ACCELERATED );
            if ( _renderer == nullptr ) {
                ERROR_LOG( "Failed to create a window renderer of " << resolutionInfo.gameWidth << " x " << resolutionInfo.gameHeight
                                                                    << " size. The error: " << SDL_GetError() )
                clear();
                return false;
            }

            if ( const int returnCode = SDL_SetRenderDrawColor( _renderer, 0, 0, 0, SDL_ALPHA_OPAQUE ); returnCode < 0 ) {
                ERROR_LOG( "Failed to set default color for renderer. The error value: " << returnCode << ", description: " << SDL_GetError() )
            }

            if ( const int returnCode = SDL_SetRenderTarget( _renderer, nullptr ); returnCode < 0 ) {
                ERROR_LOG( "Failed to set render target to window. The error value: " << returnCode << ", description: " << SDL_GetError() )
            }

            if ( SDL_SetHint( SDL_HINT_RENDER_SCALE_QUALITY, ( isNearestScaling() ? "nearest" : "linear" ) ) == SDL_FALSE ) {
                ERROR_LOG( "Failed to set the " SDL_HINT_RENDER_SCALE_QUALITY " hint." )
            }

            // Setting this hint prevents the window to regain focus after losing it in fullscreen mode.
            // It also fixes issues when SDL_UpdateTexture() calls fail because of refocusing.
            if ( SDL_SetHint( SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0" ) == SDL_FALSE ) {
                ERROR_LOG( "Failed to set the " SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS " hint." )
            }

            if ( const int returnCode = SDL_RenderSetLogicalSize( _renderer, resolutionInfo.gameWidth, resolutionInfo.gameHeight ); returnCode < 0 ) {
                ERROR_LOG( "Failed to create logical size of " << resolutionInfo.gameWidth << " x " << resolutionInfo.gameHeight
                                                               << " size. The error value: " << returnCode << ", description: " << SDL_GetError() )
                clear();
                return false;
            }

            _texture = SDL_CreateTextureFromSurface( _renderer, _surface );
            if ( _texture == nullptr ) {
                ERROR_LOG( "Failed to create a texture from a surface of " << resolutionInfo.gameWidth << " x " << resolutionInfo.gameHeight
                                                                           << " size. The error: " << SDL_GetError() )
                clear();
                return false;
            }

            if ( !_retrieveWindowInfo() ) {
                clear();
                return false;
            }

            _toggleMouseCaptureMode();
            _toggleVSync();

            return true;
        }

        void updatePalette( const std::vector<uint8_t> & colorIds ) override
        {
            if ( _surface == nullptr || colorIds.size() != 256 )
                return;

            generatePalette( colorIds, _surface );
            if ( _surface->format->BitsPerPixel == 8 ) {
                const int returnCode = SDL_SetPaletteColors( _surface->format->palette, _palette8Bit.data(), 0, 256 );
                if ( returnCode < 0 ) {
                    ERROR_LOG( "Failed to set palette color. The error value: " << returnCode << ", description: " << SDL_GetError() )
                }
            }
        }

        bool isMouseCursorActive() const override
        {
            return ( _window != nullptr ) && ( ( SDL_GetWindowFlags( _window ) & SDL_WINDOW_MOUSE_FOCUS ) == SDL_WINDOW_MOUSE_FOCUS );
        }

        void _createPalette()
        {
            if ( _surface == nullptr )
                return;

            updatePalette( StandardPaletteIndexes() );

            if ( _surface->format->BitsPerPixel == 8 ) {
                if ( !SDL_MUSTLOCK( _surface ) ) {
                    // copy the image from display buffer to SDL surface
                    const fheroes2::Display & display = fheroes2::Display::instance();
                    if ( _surface->w == display.width() && _surface->h == display.height() ) {
                        memcpy( _surface->pixels, display.image(), static_cast<size_t>( display.width() * display.height() ) );
                    }

                    // Display class doesn't have support for image pitch so we mustn't link display to surface if width is not divisible by 4.
                    if ( _surface->w % 4 == 0 ) {
                        linkRenderSurface( static_cast<uint8_t *>( _surface->pixels ) );
                    }
                }
            }
        }

        bool _retrieveWindowInfo()
        {
            assert( _window != nullptr );

            const int displayIndex = SDL_GetWindowDisplayIndex( _window );
            if ( displayIndex < 0 ) {
                ERROR_LOG( "Failed to get window display index. The error value: " << displayIndex << ", description: " << SDL_GetError() )
                return false;
            }

            SDL_DisplayMode displayMode;

            const int returnCode = SDL_GetCurrentDisplayMode( displayIndex, &displayMode );
            if ( returnCode < 0 ) {
                ERROR_LOG( "Failed to retrieve current display mode. The error value: " << returnCode << ", description: " << SDL_GetError() )
                return false;
            }

            _currentScreenResolution.width = displayMode.w;
            _currentScreenResolution.height = displayMode.h;

#if defined( TARGET_NINTENDO_SWITCH )
            // On a Nintendo Switch the game is always fullscreen
            _activeWindowROI = { 0, 0, _currentScreenResolution.width, _currentScreenResolution.height };
#else
            SDL_GetWindowPosition( _window, &_activeWindowROI.x, &_activeWindowROI.y );
            SDL_GetWindowSize( _window, &_activeWindowROI.width, &_activeWindowROI.height );
#endif

            return true;
        }

        void _toggleVSync()
        {
            assert( _renderer != nullptr );

#if !SDL_VERSION_ATLEAST( 2, 0, 18 )
#error SDL_RenderSetVSync() is only supported since SDL 2.0.18
#endif

            if ( const int returnCode = SDL_RenderSetVSync( _renderer, _isVSyncEnabled ? SDL_ENABLE : SDL_DISABLE ); returnCode != 0 ) {
                ERROR_LOG( "Failed to " << ( _isVSyncEnabled ? "enable" : "disable" ) << " vsync mode for renderer. The error value: " << returnCode
                                        << ", description: " << SDL_GetError() )
            }
        }

        void _toggleMouseCaptureMode()
        {
            assert( _window != nullptr );

            // To properly support fullscreen mode on devices with multiple displays or devices with notch,
            // it is important to lock the mouse in the application window area.
            SDL_SetWindowGrab( _window, isFullScreen() ? SDL_TRUE : SDL_FALSE );
        }

        void _syncFullScreen()
        {
            if ( isFullScreen() == BaseRenderEngine::isFullScreen() ) {
                return;
            }

            BaseRenderEngine::toggleFullScreen();

            assert( isFullScreen() == BaseRenderEngine::isFullScreen() );
        }
    };
#endif
}

namespace fheroes2
{
    static bool adventure3DSLayout = false;
    static unsigned standard3DSLayoutDepth = 0;
    static bool battle3DSActive = false;
    static unsigned battle3DSStandardBaseline = 0;
    static Point battle3DSCamera;
    static Rect battle3DSFooter{ 0, 430, 640, 50 };
    static float battle3DSZoom = 0.0f;
    static const uint8_t * battle3DSBottomPanel = nullptr;
    static int battle3DSBottomW = 0;
    static int battle3DSBottomH = 0;
    static Point battle3DSBottomTouchPos{ -1, -1 };
    static bool battle3DSBottomTouchHeld = false;
    static bool battle3DSBottomTouchPressed = false;
    static bool battle3DSBottomTouchReleased = false;
    static Point adventure3DSEdgeScroll;
    static const uint8_t * adventure3DSOverlayPixels = nullptr;
    static const uint8_t * adventure3DSOverlayTransform = nullptr;
    static int adventure3DSOverlayW = 0;
    static int adventure3DSOverlayH = 0;
    struct Castle3DSState
    {
        bool fullTop{ false };
        bool nativeDual{ false };
        unsigned baseline{ 0 };
    };
    static std::vector<Castle3DSState> castle3DSStack;
    static std::vector<uint8_t> castle3DSFooterPixels;
    static int castle3DSFooterWidth = 0;
    static int castle3DSFooterHeight = 0;
    static Rect castle3DSFooterExitRect;
    static std::vector<uint8_t> castle3DSBannerPixels;
    static int castle3DSBannerW = 0;
    static int castle3DSBannerH = 0;
    static int castle3DSBannerX = 0;
    static int castle3DSBannerY = 0;
    static bool native3DSCursorVisible = false;
    static bool native3DSCursorOnBottom = false;
    static int native3DSCursorX = 0;
    static int native3DSCursorY = 0;
    static unsigned video3DSDepth = 0;
    static Rect video3DSROI;
    static const uint8_t * video3DSSubtitleMask = nullptr;
    static bool last3DSInputTouch = false;
#if defined( TARGET_NINTENDO_3DS )
    static std::vector<uint8_t> adventure3DSSnapshot;
    static std::vector<uint8_t> battle3DSSnapshot;
#endif

    void set3DSAdventureLayout( const bool enabled )
    {
        adventure3DSLayout = enabled;
        if ( !enabled ) {
            adventure3DSEdgeScroll = {};
        }
    }
    bool is3DSAdventureLayout()
    {
        return !battle3DSActive && adventure3DSLayout && standard3DSLayoutDepth == 0 && video3DSDepth == 0;
    }
    void set3DSAdventureEdgeScroll( const Point direction )
    {
        adventure3DSEdgeScroll = direction;
    }
    Point get3DSAdventureEdgeScroll()
    {
        return is3DSAdventureLayout() ? adventure3DSEdgeScroll : Point();
    }
    void set3DSAdventureResourceOverlay( const uint8_t * pixels, const uint8_t * transform, const int width, const int height )
    {
        adventure3DSOverlayPixels = pixels;
        adventure3DSOverlayTransform = transform;
        adventure3DSOverlayW = width;
        adventure3DSOverlayH = height;
    }
    const uint8_t * get3DSAdventureResourceOverlay( int & width, int & height, const uint8_t *& transform )
    {
        width = adventure3DSOverlayW;
        height = adventure3DSOverlayH;
        transform = adventure3DSOverlayTransform;
        return adventure3DSOverlayPixels;
    }
    void set3DSLastInputTouch( const bool touch )
    {
        last3DSInputTouch = touch;
    }
    bool was3DSLastInputTouch()
    {
        return last3DSInputTouch;
    }
    void enterBattle3DSView()
    {
        battle3DSActive = true;
        battle3DSStandardBaseline = standard3DSLayoutDepth;
        battle3DSCamera = { 0, 0 };
        battle3DSZoom = 0.0f;
        battle3DSBottomTouchPos = { -1, -1 };
        battle3DSBottomTouchHeld = false;
        battle3DSBottomTouchPressed = false;
        battle3DSBottomTouchReleased = false;
    }
    void leaveBattle3DSView()
    {
        battle3DSActive = false;
        battle3DSZoom = 0.0f;
        battle3DSBottomPanel = nullptr;
        battle3DSBottomW = 0;
        battle3DSBottomH = 0;
        battle3DSBottomTouchPos = { -1, -1 };
        battle3DSBottomTouchHeld = false;
        battle3DSBottomTouchPressed = false;
        battle3DSBottomTouchReleased = false;
#if defined( TARGET_NINTENDO_3DS )
        battle3DSSnapshot.clear();
#endif
    }
    bool is3DSBattleView()
    {
        return battle3DSActive && standard3DSLayoutDepth == battle3DSStandardBaseline && video3DSDepth == 0;
    }
    Point get3DSBattleCamera()
    {
        return battle3DSCamera;
    }
    void pan3DSBattleCamera( const Point delta )
    {
        battle3DSCamera.x = std::clamp<int32_t>( battle3DSCamera.x + delta.x, 0, 240 );
        battle3DSCamera.y = std::clamp<int32_t>( battle3DSCamera.y + delta.y, 0, std::max<int32_t>( 0, battle3DSFooter.y - 240 ) );
    }
    void focus3DSBattleCamera( const Point sourceCenter )
    {
        Point delta;
        if ( sourceCenter.x < battle3DSCamera.x + 40 )
            delta.x = sourceCenter.x - battle3DSCamera.x - 40;
        else if ( sourceCenter.x >= battle3DSCamera.x + 360 )
            delta.x = sourceCenter.x - battle3DSCamera.x - 359;
        if ( sourceCenter.y < battle3DSCamera.y + 40 )
            delta.y = sourceCenter.y - battle3DSCamera.y - 40;
        else if ( sourceCenter.y >= battle3DSCamera.y + 200 )
            delta.y = sourceCenter.y - battle3DSCamera.y - 199;
        pan3DSBattleCamera( delta );
    }
    void set3DSBattleZoom( const float zoom )
    {
        battle3DSZoom = std::clamp( zoom, 0.0f, 1.0f );
    }
    float get3DSBattleZoom()
    {
        return battle3DSZoom;
    }
    void set3DSBattleBottomPanel( const uint8_t * pixels, const int width, const int height )
    {
        battle3DSBottomPanel = pixels;
        battle3DSBottomW = width;
        battle3DSBottomH = height;
    }
    const uint8_t * get3DSBattleBottomPanel( int & width, int & height )
    {
        width = battle3DSBottomW;
        height = battle3DSBottomH;
        return battle3DSBottomPanel;
    }
    void set3DSBattleBottomTouch( const Point pos, const bool held, const bool pressed, const bool released )
    {
        battle3DSBottomTouchPos = pos;
        battle3DSBottomTouchHeld = held;
        if ( pressed )
            battle3DSBottomTouchPressed = true;
        if ( released )
            battle3DSBottomTouchReleased = true;
    }
    void poll3DSBattleBottomTouch( Point & pos, bool & held, bool & pressed, bool & released )
    {
        pos = battle3DSBottomTouchPos;
        held = battle3DSBottomTouchHeld;
        pressed = battle3DSBottomTouchPressed;
        released = battle3DSBottomTouchReleased;
        battle3DSBottomTouchPressed = false;
        battle3DSBottomTouchReleased = false;
    }
    Point map3DSBattlePointer( const Point viewportPoint )
    {
        int vx = 0;
        int vy = 0;
        int vw = 400;
        int vh = 240;
        threeDS::computeBattleViewport( battle3DSCamera.x, battle3DSCamera.y, battle3DSFooter.y, battle3DSZoom, vx, vy, vw, vh );
        const int32_t px = std::clamp<int32_t>( viewportPoint.x, 0, 399 );
        const int32_t py = std::clamp<int32_t>( viewportPoint.y, 0, 239 );
        return { std::clamp<int32_t>( vx + ( 2 * px + 1 ) * vw / 800, 0, 639 ),
                 std::clamp<int32_t>( vy + ( 2 * py + 1 ) * vh / 480, 0, std::max<int32_t>( 0, battle3DSFooter.y - 1 ) ) };
    }
    void set3DSBattleFooter( const Rect sourceFooter )
    {
        battle3DSFooter = { 0, std::clamp<int32_t>( sourceFooter.y, 0, 479 ), 640, std::clamp<int32_t>( sourceFooter.height, 1, 120 ) };
        battle3DSFooter.height = std::min( battle3DSFooter.height, 480 - battle3DSFooter.y );
        pan3DSBattleCamera( {} );
    }
    Rect get3DSBattleFooter()
    {
        return battle3DSFooter;
    }
    Point map3DSBattleTouch( const Point )
    {
        return { -1, -1 };
    }
    const uint8_t * get3DSBattleSnapshot()
    {
#if defined( TARGET_NINTENDO_3DS )
        if ( battle3DSActive && !is3DSBattleView() && !battle3DSSnapshot.empty() )
            return battle3DSSnapshot.data();
#endif
        return nullptr;
    }
    void pushCastle3DSView( const bool fullTop )
    {
        castle3DSStack.push_back( { fullTop, false, standard3DSLayoutDepth } );
    }
    void pushCastle3DSNativeDual()
    {
        castle3DSStack.push_back( { false, true, standard3DSLayoutDepth } );
    }
    void popCastle3DSView()
    {
        assert( !castle3DSStack.empty() );
        castle3DSStack.pop_back();
        if ( castle3DSStack.empty() ) {
            castle3DSFooterPixels.clear();
            castle3DSFooterWidth = 0;
            castle3DSFooterHeight = 0;
            castle3DSFooterExitRect = {};
            castle3DSBannerPixels.clear();
            castle3DSBannerW = 0;
            castle3DSBannerH = 0;
            castle3DSBannerX = 0;
            castle3DSBannerY = 0;
        }
    }
    void set3DSCastleFooter( const uint8_t * pixels, const int width, const int height, const Rect exitRect )
    {
        if ( !pixels || width <= 0 || height <= 0 ) {
            castle3DSFooterPixels.clear();
            castle3DSFooterWidth = 0;
            castle3DSFooterHeight = 0;
            castle3DSFooterExitRect = {};
            return;
        }
        castle3DSFooterWidth = width;
        castle3DSFooterHeight = height;
        castle3DSFooterExitRect = exitRect;
        castle3DSFooterPixels.assign( pixels, pixels + static_cast<size_t>( width ) * height );
    }
    const uint8_t * get3DSCastleFooter( int & width, int & height )
    {
        width = castle3DSFooterWidth;
        height = castle3DSFooterHeight;
        return castle3DSFooterPixels.empty() ? nullptr : castle3DSFooterPixels.data();
    }
    void set3DSCastleTopBanner( const uint8_t * pixels, const int width, const int height, const int x, const int y )
    {
        if ( !pixels || width <= 0 || height <= 0 ) {
            castle3DSBannerPixels.clear();
            castle3DSBannerW = 0;
            castle3DSBannerH = 0;
            return;
        }
        castle3DSBannerW = width;
        castle3DSBannerH = height;
        castle3DSBannerX = x;
        castle3DSBannerY = y;
        castle3DSBannerPixels.assign( pixels, pixels + static_cast<size_t>( width ) * height );
    }
    const uint8_t * get3DSCastleTopBanner( int & width, int & height, int & x, int & y )
    {
        width = castle3DSBannerW;
        height = castle3DSBannerH;
        x = castle3DSBannerX;
        y = castle3DSBannerY;
        return castle3DSBannerPixels.empty() ? nullptr : castle3DSBannerPixels.data();
    }
    void set3DSNativeCursor( const bool visible, const bool onBottom, const int x, const int y )
    {
        native3DSCursorVisible = visible;
        native3DSCursorOnBottom = onBottom;
        native3DSCursorX = x;
        native3DSCursorY = y;
    }
    bool get3DSNativeCursor( bool & onBottom, int & x, int & y )
    {
        onBottom = native3DSCursorOnBottom;
        x = native3DSCursorX;
        y = native3DSCursorY;
        return native3DSCursorVisible;
    }
    void pushVideo3DSView( const Rect roi )
    {
        ++video3DSDepth;
        video3DSROI = roi;
        video3DSSubtitleMask = nullptr;
    }
    void popVideo3DSView()
    {
        assert( video3DSDepth > 0 );
        --video3DSDepth;
        if ( video3DSDepth == 0 ) {
            video3DSROI = {};
            video3DSSubtitleMask = nullptr;
        }
    }
    bool is3DSVideoView()
    {
        return video3DSDepth > 0;
    }
    Rect get3DSVideoROI()
    {
        return video3DSROI;
    }
    void set3DSVideoSubtitleMask( const uint8_t * mask )
    {
        video3DSSubtitleMask = mask;
    }
    const uint8_t * get3DSVideoSubtitleMask()
    {
        return video3DSSubtitleMask;
    }
    bool is3DSCastleView()
    {
        return !castle3DSStack.empty() && !castle3DSStack.back().fullTop && !castle3DSStack.back().nativeDual && !battle3DSActive && video3DSDepth == 0
               && standard3DSLayoutDepth == castle3DSStack.back().baseline;
    }
    bool is3DSCastleSubView()
    {
        return !castle3DSStack.empty() && castle3DSStack.back().fullTop && !castle3DSStack.back().nativeDual && !battle3DSActive && video3DSDepth == 0
               && standard3DSLayoutDepth == castle3DSStack.back().baseline;
    }
    bool is3DSCastleNativeDual()
    {
        return !castle3DSStack.empty() && castle3DSStack.back().nativeDual && !battle3DSActive && video3DSDepth == 0
               && standard3DSLayoutDepth == castle3DSStack.back().baseline;
    }
    Point map3DSCastleTopPointer( const Point viewportPoint )
    {
        const int32_t vx = std::clamp<int32_t>( viewportPoint.x, 0, 399 );
        const int32_t vy = std::clamp<int32_t>( viewportPoint.y, 0, 239 );
        return { std::clamp<int32_t>( ( vx * 2 + 1 ) * 640 / 800, 0, 639 ), std::clamp<int32_t>( ( vy * 2 + 1 ) * 256 / 480, 0, 255 ) };
    }
    Point map3DSCastleSubPointer( const Point viewportPoint )
    {
        const int32_t vx = std::clamp<int32_t>( viewportPoint.x, 0, 399 );
        const int32_t vy = std::clamp<int32_t>( viewportPoint.y, 0, 239 );
        return { std::clamp<int32_t>( ( vx * 2 + 1 ) * 640 / 800, 0, 639 ), std::clamp<int32_t>( ( vy * 2 + 1 ) * 480 / 480, 0, 479 ) };
    }
    Point map3DSCastleTouch( const Point bottomPoint )
    {
        if ( !is3DSCastleView() || bottomPoint.x < 0 || bottomPoint.x >= 320 || bottomPoint.y < 0 || bottomPoint.y >= 240 )
            return { -1, -1 };
        if ( !castle3DSFooterPixels.empty() && castle3DSFooterHeight > 0 && castle3DSFooterHeight < 240 ) {
            const int splitY = 240 - castle3DSFooterHeight;
            if ( bottomPoint.y >= splitY ) {
                const Point footerPoint{ bottomPoint.x, bottomPoint.y - splitY };
                if ( castle3DSFooterExitRect & footerPoint ) {
                    return { 553 + castle3DSFooterExitRect.width / 2, 428 + castle3DSFooterExitRect.height / 2 };
                }
                return { 552 + 41, 262 + 80 };
            }
            return { std::clamp<int32_t>( ( bottomPoint.x * 2 + 1 ) * 552 / 640, 0, 551 ),
                     std::clamp<int32_t>( 256 + ( bottomPoint.y * 2 + 1 ) * 204 / ( 2 * splitY ), 256, 459 ) };
        }
        return { std::clamp<int32_t>( ( bottomPoint.x * 2 + 1 ) * 552 / 640, 0, 551 ),
                 std::clamp<int32_t>( 256 + ( bottomPoint.y * 2 + 1 ) * 204 / 480, 256, 459 ) };
    }
    const uint8_t * get3DSAdventureSnapshot()
    {
#if defined( TARGET_NINTENDO_3DS )
        if ( !battle3DSActive && standard3DSLayoutDepth > 0 && !adventure3DSSnapshot.empty() )
            return adventure3DSSnapshot.data();
#endif
        return nullptr;
    }
    struct NativeDialogFrame
    {
        std::vector<uint8_t> savedCanvas;
        std::vector<uint8_t> frozenTop;
        Size canvasSize;
        Point crop{ 0, 240 };
        bool enabled{ false };
        bool explicitLayout{ false };
        bool topOverlay{ false };
        bool dimBackground{ true };
        std::vector<std::pair<const void *, Rect>> buttons;
        const void * focus{ nullptr };
        size_t scopeId{ 0 };
        std::optional<bool> closable;
        Rect registeredROI;
        bool hasRegisteredROI{ false };
        bool stickScrollsText{ false };
        bool customNav{ false };
    };
    static std::vector<NativeDialogFrame> nativeDialogFrames;
    static size_t nextNativeDialogScopeId = 1;
    bool is3DSNativeDialog()
    {
        return !nativeDialogFrames.empty() && nativeDialogFrames.back().enabled && !is3DSBattleView() && video3DSDepth == 0;
    }
    bool is3DSDialogExplicitLayout()
    {
        return is3DSNativeDialog() && nativeDialogFrames.back().explicitLayout;
    }
    size_t get3DSDialogScopeId()
    {
        return is3DSNativeDialog() ? nativeDialogFrames.back().scopeId : 0;
    }
    void set3DSNativeDialogEnabled( const bool enabled )
    {
        if ( !nativeDialogFrames.empty() )
            nativeDialogFrames.back().enabled = enabled;
    }
    bool is3DSDialogClosable()
    {
        if ( !is3DSNativeDialog() )
            return true;
        const auto & frame = nativeDialogFrames.back();
        return frame.closable.value_or( frame.buttons.size() != 1 );
    }
    void set3DSDialogClosable( const bool enabled )
    {
        if ( is3DSNativeDialog() )
            nativeDialogFrames.back().closable = enabled;
    }
    void set3DSDialogCancelable( const bool enabled )
    {
        set3DSDialogClosable( enabled );
    }
    void set3DSDialogStickScrollsText( const bool enabled )
    {
        if ( is3DSNativeDialog() )
            nativeDialogFrames.back().stickScrollsText = enabled;
    }
    bool is3DSDialogStickScrollsText()
    {
        return is3DSNativeDialog() && nativeDialogFrames.back().stickScrollsText;
    }
    void set3DSDialogCustomNav( const bool enabled )
    {
        if ( is3DSNativeDialog() )
            nativeDialogFrames.back().customNav = enabled;
    }
    bool is3DSDialogCustomNav()
    {
        return is3DSNativeDialog() && nativeDialogFrames.back().customNav;
    }
    Rect get3DSDialogViewport()
    {
        if ( !is3DSNativeDialog() )
            return {};
        const auto p = nativeDialogFrames.back().crop;
        return { p.x, p.y, 320, 240 };
    }
    void pan3DSDialogViewport( const Point delta )
    {
        if ( !is3DSNativeDialog() || nativeDialogFrames.back().explicitLayout )
            return;
        auto & frame = nativeDialogFrames.back();
        frame.crop.x = std::clamp<int32_t>( frame.crop.x + delta.x, 0, std::max<int32_t>( 0, frame.canvasSize.width - 320 ) );
        frame.crop.y = std::clamp<int32_t>( frame.crop.y + delta.y, 0, std::max<int32_t>( 0, frame.canvasSize.height - 240 ) );
    }
    void register3DSDialogROI( const Rect roi )
    {
        if ( nativeDialogFrames.empty() )
            return;
        auto & frame = nativeDialogFrames.back();
        if ( frame.explicitLayout )
            return;
        if ( frame.hasRegisteredROI && frame.registeredROI.x == roi.x && frame.registeredROI.y == roi.y && frame.registeredROI.width == roi.width
             && frame.registeredROI.height == roi.height )
            return;
        frame.registeredROI = roi;
        frame.hasRegisteredROI = true;
        // Full-screen legacy backgrounds (town and persistent battlefield) keep
        // their existing presentation. Smaller windows become native dialogs.
        if ( roi.width >= 640 && roi.height >= 480 ) {
            frame.enabled = false;
            return;
        }
#if defined( TARGET_NINTENDO_3DS )
        if ( !frame.enabled ) {
            auto & display = Display::instance();
            if ( display.empty() )
                return;
            frame.canvasSize = { display.width(), display.height() };
            frame.savedCanvas.assign( display.image(), display.image() + static_cast<size_t>( display.width() ) * display.height() );
            frame.frozenTop.assign( 400 * 240, 0 );
            if ( !castle3DSStack.empty() ) {
                if ( castle3DSStack.back().nativeDual ) {
                    for ( int y = 0; y < 240; ++y )
                        std::copy_n( display.image() + y * display.width(), std::min<int32_t>( 400, display.width() ),
                                     frame.frozenTop.data() + y * 400 );
                }
                else {
                    const int srcHeight = castle3DSStack.back().fullTop ? 480 : 256;
                    threeDS::copyScaledIndexed( display.image(), display.width(), display.height(), 0, 0, 640, srcHeight, frame.frozenTop.data() );
                }
            }
            else {
                // The unchanged city screen is currently letterboxed at half size.
                // Preserve those exact visible pixels before its popup is drawn.
                for ( int y = 0; y < 240; ++y )
                    for ( int x = 40; x < 360; ++x ) {
                        const int sx = ( x - 40 ) * 2, sy = y * 2;
                        if ( sx < display.width() && sy < display.height() )
                            frame.frozenTop[y * 400 + x] = display.image()[sy * display.width() + sx];
                    }
            }
            frame.enabled = true;
        }
#endif
        frame.crop = { roi.x + ( roi.width - 320 ) / 2, roi.y + ( roi.height - 240 ) / 2 };
        pan3DSDialogViewport( {} );
    }
    Point map3DSDialogTouch( const Point p )
    {
        if ( !is3DSNativeDialog() || p.x < 0 || p.y < 0 || p.x >= 320 || p.y >= 240 )
            return { -1, -1 };
        const auto crop = nativeDialogFrames.back().crop;
        return { p.x + crop.x, p.y + crop.y };
    }
    const uint8_t * get3DSDialogFrozenTop()
    {
        return is3DSNativeDialog() && !nativeDialogFrames.back().frozenTop.empty() ? nativeDialogFrames.back().frozenTop.data() : nullptr;
    }
    bool has3DSDialogTopOverlay()
    {
        return is3DSNativeDialog() && nativeDialogFrames.back().topOverlay;
    }
    void set3DSDialogDimBackground( const bool enabled )
    {
        if ( is3DSNativeDialog() )
            nativeDialogFrames.back().dimBackground = enabled;
    }
    bool get3DSDialogDimBackground()
    {
        return is3DSNativeDialog() && nativeDialogFrames.back().dimBackground;
    }
    void set3DSNativeDialogTopOverlay( const bool enabled )
    {
        if ( is3DSNativeDialog() )
            nativeDialogFrames.back().topOverlay = enabled;
    }
    void register3DSDialogButton( const void * id, const Rect area, const bool enabled )
    {
        if ( !is3DSNativeDialog() )
            return;
        auto & frame = nativeDialogFrames.back();
        const auto item = std::find_if( frame.buttons.begin(), frame.buttons.end(), [id]( const auto & value ) { return value.first == id; } );
        if ( !enabled ) {
            if ( item != frame.buttons.end() )
                frame.buttons.erase( item );
            if ( frame.focus == id )
                frame.focus = nullptr;
        }
        else if ( item == frame.buttons.end() )
            frame.buttons.emplace_back( id, area );
        else
            item->second = area;
        if ( !frame.focus && !frame.buttons.empty() )
            frame.focus = frame.buttons.front().first;
    }
    void unregister3DSDialogButton( const void * id )
    {
        for ( auto & frame : nativeDialogFrames ) {
            frame.buttons.erase( std::remove_if( frame.buttons.begin(), frame.buttons.end(), [id]( const auto & item ) { return item.first == id; } ),
                                 frame.buttons.end() );
            if ( frame.focus == id )
                frame.focus = frame.buttons.empty() ? nullptr : frame.buttons.front().first;
        }
    }
    std::vector<std::pair<const void *, Rect>> get3DSDialogButtons()
    {
        return is3DSNativeDialog() ? nativeDialogFrames.back().buttons : std::vector<std::pair<const void *, Rect>>{};
    }
    const void * get3DSDialogFocus()
    {
        return is3DSNativeDialog() ? nativeDialogFrames.back().focus : nullptr;
    }
    Rect get3DSDialogFocusRect()
    {
        if ( !is3DSNativeDialog() )
            return {};
        const auto & frame = nativeDialogFrames.back();
        for ( const auto & item : frame.buttons )
            if ( item.first == frame.focus )
                return item.second;
        return {};
    }
    void focus3DSDialogButton( const Rect area )
    {
        if ( !is3DSNativeDialog() )
            return;
        const auto roi = get3DSDialogViewport();
        Point delta;
        if ( area.x < roi.x )
            delta.x = area.x - roi.x;
        else if ( area.x + area.width > roi.x + roi.width )
            delta.x = area.x + area.width - roi.x - roi.width;
        if ( area.y < roi.y )
            delta.y = area.y - roi.y;
        else if ( area.y + area.height > roi.y + roi.height )
            delta.y = area.y + area.height - roi.y - roi.height;
        pan3DSDialogViewport( delta );
    }
    void set3DSDialogFocus( const void * id )
    {
        if ( !is3DSNativeDialog() )
            return;
        for ( const auto & item : nativeDialogFrames.back().buttons )
            if ( item.first == id ) {
                nativeDialogFrames.back().focus = id;
                focus3DSDialogButton( item.second );
                return;
            }
    }
    static void pushNativeDialogFrame( const bool explicitLayout, const bool overlay )
    {
        NativeDialogFrame frame;
        frame.scopeId = nextNativeDialogScopeId++;
        // A legacy child still draws at its original logical ROI, even when
        // its parent uses authored bottom-screen coordinates. Only an explicit
        // native scope owns the fixed (0,240) viewport.
        frame.explicitLayout = explicitLayout;
        frame.topOverlay = overlay;
        const bool wasCastleView = is3DSCastleView();
        const bool wasCastleSubView = is3DSCastleSubView();
        const bool wasCastleBuildView = is3DSCastleNativeDual();
        frame.enabled = explicitLayout || is3DSNativeDialog() || is3DSAdventureLayout() || is3DSBattleView() || wasCastleView || wasCastleSubView
                        || wasCastleBuildView;
#if defined( TARGET_NINTENDO_3DS )
        auto & display = Display::instance();
        if ( frame.enabled && !display.empty() ) {
            frame.canvasSize = { display.width(), display.height() };
            frame.savedCanvas.assign( display.image(), display.image() + static_cast<size_t>( display.width() ) * display.height() );
            frame.frozenTop.resize( 400 * 240, 0 );
            const auto * previousTop = get3DSDialogFrozenTop();
            const bool nativeBattle = is3DSBattleView();
            if ( nativeBattle ) {
                int vx = 0;
                int vy = 0;
                int vw = 400;
                int vh = 240;
                threeDS::computeBattleViewport( battle3DSCamera.x, battle3DSCamera.y, battle3DSFooter.y, battle3DSZoom, vx, vy, vw, vh );
                if ( vw == 400 && vh == 240 )
                    threeDS::copyBattleTopIndexed( display.image(), display.width(), display.height(), battle3DSFooter.y, frame.frozenTop.data(), vx, vy );
                else
                    threeDS::copyScaledIndexed( display.image(), display.width(), display.height(), vx, vy, vw,
                                                std::min<int>( vh, std::max<int>( 1, battle3DSFooter.y - vy ) ), frame.frozenTop.data() );
            }
            else if ( wasCastleView )
                threeDS::copyScaledIndexed( display.image(), display.width(), display.height(), 0, 0, 640, 256, frame.frozenTop.data() );
            else if ( wasCastleSubView )
                threeDS::copyScaledIndexed( display.image(), display.width(), display.height(), 0, 0, 640, 480, frame.frozenTop.data() );
            const Point camera{};
            if ( !nativeBattle && !wasCastleView && !wasCastleSubView ) {
                const bool wasAdventure = is3DSAdventureLayout();
                if ( previousTop && !has3DSDialogTopOverlay() ) {
                    std::copy_n( previousTop, 400 * 240, frame.frozenTop.data() );
                }
                else if ( previousTop || wasAdventure || wasCastleBuildView ) {
                    const int copyW = std::min<int32_t>( 400, display.width() );
                    const int copyH = std::min<int32_t>( 240, display.height() );
                    for ( int y = 0; y < copyH; ++y ) {
                        std::copy_n( display.image() + static_cast<size_t>( y ) * display.width(), copyW,
                                     frame.frozenTop.data() + static_cast<size_t>( y ) * 400 );
                    }
                }
                else {
                    // Standard 640x480 screen (Main Menu, New Game, Load Game, etc.):
                    // downscale 2x into letterboxed 320x240 at x=40..359 without mutating savedCanvas.
                    const int maxX = std::min<int>( 320, ( display.width() + 1 ) / 2 );
                    for ( int y = 0; y < 240; ++y ) {
                        const int sy = y * 2;
                        if ( sy >= display.height() ) {
                            break;
                        }
                        const uint8_t * srcRow = display.image() + static_cast<size_t>( sy ) * display.width();
                        uint8_t * dstRow = frame.frozenTop.data() + static_cast<size_t>( y ) * 400 + 40;
                        for ( int x = 0; x < maxX; ++x ) {
                            dstRow[x] = srcRow[x * 2];
                        }
                    }
                }
            }
            if ( explicitLayout )
                for ( int y = 0; y < 240; ++y )
                    std::copy_n( frame.frozenTop.data() + y * 400, std::min<int32_t>( 400, display.width() ), display.image() + y * display.width() );
            if ( !frame.explicitLayout )
                frame.crop = { 160, 120 };
        }
#endif
        nativeDialogFrames.emplace_back( std::move( frame ) );
        ++standard3DSLayoutDepth;
    }
    void push3DSNativeDialog( const bool topOverlay )
    {
        pushNativeDialogFrame( true, topOverlay );
    }
    void push3DSStandardLayout()
    {
        pushNativeDialogFrame( false, false );
    }
    void pop3DSStandardLayout()
    {
        assert( standard3DSLayoutDepth > 0 && !nativeDialogFrames.empty() );
        auto frame = std::move( nativeDialogFrames.back() );
        nativeDialogFrames.pop_back();
        --standard3DSLayoutDepth;
#if defined( TARGET_NINTENDO_3DS )
        auto & display = Display::instance();
        if ( display.width() == frame.canvasSize.width && display.height() == frame.canvasSize.height && !frame.savedCanvas.empty() ) {
            std::copy( frame.savedCanvas.begin(), frame.savedCanvas.end(), display.image() );
            display.render();
        }
#endif
    }

    void BaseRenderEngine::linkRenderSurface( uint8_t * surface ) const
    {
        Display::instance().linkRenderSurface( surface );
    }

    Display::Display()
        : _engine( RenderEngine::create() )
        , _cursor( RenderCursor::create() )
    {
        _disableTransformLayer();
    }

    void Display::resize( int32_t width_, int32_t height_ )
    {
        assert( width_ == width() && height_ == height() );

#ifdef NDEBUG
        (void)width_;
        (void)height_;
#endif
    }

    void Display::setResolution( ResolutionInfo info )
    {
        if ( width() > 0 && height() > 0 && info.gameWidth == width() && info.gameHeight == height() && info.screenWidth == _screenSize.width
             && info.screenHeight == _screenSize.height ) // nothing to resize
            return;

        const bool isFullScreen = _engine->isFullScreen();

        // deallocate engine resources
        _engine->clear();

        _prevRoi = {};

        // allocate engine resources
        if ( !_engine->allocate( info, isFullScreen ) ) {
            clear();
        }

        Image::resize( info.gameWidth, info.gameHeight );
        Image::reset();

        _screenSize = { info.screenWidth, info.screenHeight };
    }

    void Display::resetRenderer()
    {
        const bool isFullScreen = _engine->isFullScreen();

        // deallocate engine resources
        _engine->clear();

        _prevRoi = {};

        ResolutionInfo res( width(), height(), _screenSize.width, _screenSize.height );

        // allocate engine resources
        if ( !_engine->allocate( res, isFullScreen ) ) {
            clear();
        }
    }

    void Display::setWindowPos( const Point point )
    {
        _engine->setWindowPos( point );
    }

    Display & Display::instance()
    {
        static Display display;
        return display;
    }

    void Display::render( const Rect & roi )
    {
        Rect temp( roi );
        if ( !getActiveArea( temp, width(), height() ) ) {
            return;
        }

        bool drawSoftwareCursor = true;
        int32_t maxCursorBottomY = height();
        int32_t maxCursorRightX = width();
#if defined( TARGET_NINTENDO_3DS )
        if ( is3DSVideoView() || is3DSBattleView() || is3DSCastleView() || is3DSCastleSubView() || is3DSCastleNativeDual() ) {
            drawSoftwareCursor = false;
        }
        else if ( is3DSNativeDialog() ) {
            if ( !get3DSDialogButtons().empty() || is3DSDialogExplicitLayout() || was3DSLastInputTouch() || !( hidKeysHeld() & KEY_L ) ) {
                if ( !get3DSDialogButtons().empty() || is3DSDialogExplicitLayout() || was3DSLastInputTouch() ) {
                    drawSoftwareCursor = false;
                }
            }
        }
        else if ( is3DSAdventureLayout() ) {
            maxCursorBottomY = 240;
            maxCursorRightX = 400;
        }
#endif
        if ( drawSoftwareCursor && _cursor->isVisible() && _cursor->isSoftwareEmulation() && !_cursor->_image.empty() ) {
            const Sprite & cursorImage = _cursor->_image;
            Rect cursorROI( cursorImage.x(), cursorImage.y(), cursorImage.width(), cursorImage.height() );

            if ( _cursor->_keepInScreenArea ) {
                cursorROI.x = std::clamp<int32_t>( cursorROI.x, 0, width() - cursorROI.width );
                cursorROI.y = std::clamp<int32_t>( cursorROI.y, 0, height() - cursorROI.height );
            }

#if defined( TARGET_NINTENDO_3DS )
            if ( cursorROI.y >= maxCursorBottomY || cursorROI.x >= maxCursorRightX ) {
                cursorROI.width = 0;
                cursorROI.height = 0;
            }
            else {
                cursorROI.width = std::min<int32_t>( cursorROI.width, maxCursorRightX - cursorROI.x );
                cursorROI.height = std::min<int32_t>( cursorROI.height, maxCursorBottomY - cursorROI.y );
            }
#endif
            if ( cursorROI.width > 0 && cursorROI.height > 0 && getActiveArea( cursorROI, width(), height() ) ) {
                static Image cursorBackup;
                if ( cursorBackup.empty() || !cursorBackup.singleLayer() || cursorBackup.width() < cursorROI.width || cursorBackup.height() < cursorROI.height ) {
                    cursorBackup._disableTransformLayer();
                    cursorBackup.resize( std::max<int32_t>( cursorBackup.width(), cursorROI.width ), std::max<int32_t>( cursorBackup.height(), cursorROI.height ) );
                }
                Copy( *this, cursorROI.x, cursorROI.y, cursorBackup, 0, 0, cursorROI.width, cursorROI.height );
                Blit( cursorImage, 0, 0, *this, cursorROI.x, cursorROI.y, cursorROI.width, cursorROI.height );

                // ROI must include cursor's area as well, otherwise cursor won't be rendered.
                temp = getBoundaryRect( temp, cursorROI );

                _renderFrame( temp );

                if ( _postprocessing ) {
                    _postprocessing();
                }

                Copy( cursorBackup, 0, 0, *this, cursorROI.x, cursorROI.y, cursorROI.width, cursorROI.height );
            }
            else {
                _renderFrame( temp );

                if ( _postprocessing ) {
                    _postprocessing();
                }
            }
        }
        else {
            _renderFrame( temp );

            if ( _postprocessing ) {
                _postprocessing();
            }
        }

        _prevRoi = temp;
    }

    void Display::updateNextRenderRoi( const Rect & roi )
    {
        _prevRoi = getBoundaryRect( _prevRoi, roi );
        getActiveArea( _prevRoi, width(), height() );
    }

    void Display::_renderFrame( const Rect & roi ) const
    {
        bool updateImage = true;
        if ( _preprocessing ) {
            std::vector<uint8_t> palette;
            if ( _preprocessing( palette ) ) {
                _engine->updatePalette( palette );
                // when we change a palette for 8-bit image we unwillingly call render so we don't need to re-render the same frame again
                updateImage = ( _renderSurface == nullptr );
                if ( updateImage ) {
                    // Pre-processing step is applied to the whole image so we forcefully render the full frame.
                    _engine->render( *this, { 0, 0, width(), height() } );
                    return;
                }
            }
        }

        if ( updateImage ) {
            // Make sure that we update the previously rendered area to avoid any ghost effect artefacts.
            _engine->render( *this, getBoundaryRect( roi, _prevRoi ) );
        }
    }

    uint8_t * Display::image()
    {
        return _renderSurface != nullptr ? _renderSurface : Image::image();
    }

    const uint8_t * Display::image() const
    {
        return _renderSurface != nullptr ? _renderSurface : Image::image();
    }

    void Display::release()
    {
        _preprocessing = nullptr;
        _postprocessing = nullptr;

        _cursor.reset();
        _engine->clear();
        _engine.reset();
        clear();

        _renderSurface = nullptr;
        _prevRoi = {};
    }

    void Display::changePalette( const RGB * palette, const bool forceDefaultPaletteUpdate ) const
    {
        if ( currentRGBPalette == palette || ( palette == nullptr && !forceDefaultPaletteUpdate && currentRGBPalette == RGBPalette() ) )
            return;

        currentRGBPalette = ( palette == nullptr ) ? RGBPalette( forceDefaultPaletteUpdate ) : palette;

        _engine->updatePalette( StandardPaletteIndexes() );
    }

    bool Cursor::isFocusActive()
    {
        return engine().isMouseCursorActive();
    }

    BaseRenderEngine & engine()
    {
        const fheroes2::Display & display = Display::instance();

        assert( display._engine );

        return *( display._engine );
    }

    Cursor & cursor()
    {
        const fheroes2::Display & display = Display::instance();

        assert( display._cursor );

        return *( display._cursor );
    }
}
