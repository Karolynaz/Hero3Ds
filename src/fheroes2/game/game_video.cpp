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

#include "game_video.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <ostream>
#include <utility>
#include <vector>

#include "audio.h"
#include "cursor.h"
#include "dir.h"
#include "game_delays.h"
#include "game_video_type.h"
#include "localevent.h"
#include "logging.h"
#include "math_tools.h"
#include "screen.h"
#include "settings.h"
#include "smk_decoder.h"
#include "system.h"
#include "ui_text.h"
#include "ui_tool.h"

namespace
{
    // Anim2 directory is used in Russian Buka version of the game.
    std::array<std::string, 4> videoDir = { "anim", "anim2", System::concatPath( "heroes2", "anim" ), "data" };

    void playAudio( const std::vector<std::vector<uint8_t>> & audioChannels )
    {
        for ( const std::vector<uint8_t> & audio : audioChannels ) {
            if ( !audio.empty() ) {
                Mixer::Play( audio.data(), static_cast<uint32_t>( audio.size() ), false );
            }
        }
    }

    // Internal video state structure during playback.
    struct VideoState final
    {
        Video::VideoControl control{ Video::VideoControl::PLAY_NONE };
        fheroes2::Rect area;
        int32_t delayBetweenFramesInMs{ 0 };
        int32_t nextFrameInMs{ 0 };
    };

#if defined( TARGET_NINTENDO_3DS )
    void update3DSVideoSubtitles( const std::vector<Video::Subtitle> & subtitles, const uint32_t timeMs, std::vector<uint8_t> & maskBuf, std::string & lastText )
    {
        std::string combined;
        for ( const Video::Subtitle & subtitle : subtitles ) {
            if ( subtitle.needRender( timeMs ) && !subtitle.text().empty() ) {
                if ( !combined.empty() ) {
                    combined += '\n';
                }
                combined += subtitle.text();
            }
        }
        if ( combined == lastText ) {
            return;
        }
        lastText = combined;
        if ( combined.empty() ) {
            fheroes2::set3DSVideoSubtitleMask( nullptr );
            return;
        }

        constexpr int32_t maxW = 288;
        constexpr int32_t maxH = 216;
        fheroes2::FontType fontType = fheroes2::FontType::normalWhite();
        if ( fheroes2::isFontAvailable( combined, fheroes2::FontType::largeWhite() )
             && fheroes2::Text( combined, fheroes2::FontType::largeWhite() ).height( maxW ) <= maxH ) {
            fontType = fheroes2::FontType::largeWhite();
        }
        else if ( fheroes2::Text( combined, fheroes2::FontType::normalWhite() ).height( maxW ) > maxH ) {
            fontType = fheroes2::FontType::smallWhite();
        }

        fheroes2::Text text( combined, fontType );
        const int32_t textH = std::min<int32_t>( maxH, std::max<int32_t>( 1, text.height( maxW ) ) );
        fheroes2::Image img( maxW, textH );
        img.reset();
        text.draw( 0, 0, maxW, img );

        maskBuf.assign( 320 * 240, 0 );
        const int32_t ox = ( 320 - maxW ) / 2;
        const int32_t oy = ( 240 - textH ) / 2;
        const uint8_t * tr = img.transform();
        for ( int32_t y = 0; y < textH; ++y ) {
            const int32_t dy = oy + y;
            if ( dy < 0 || dy >= 240 ) {
                continue;
            }
            for ( int32_t x = 0; x < maxW; ++x ) {
                if ( tr[static_cast<size_t>( y ) * maxW + x] != 0 ) {
                    continue;
                }
                const int32_t dx = ox + x;
                if ( dx >= 0 && dx < 320 ) {
                    maskBuf[static_cast<size_t>( dy ) * 320 + dx] = 1;
                }
            }
        }
        for ( int32_t y = 0; y < 240; ++y ) {
            for ( int32_t x = 0; x < 320; ++x ) {
                if ( maskBuf[static_cast<size_t>( y ) * 320 + x] != 1 ) {
                    continue;
                }
                for ( int32_t ny = std::max<int32_t>( 0, y - 1 ); ny <= std::min<int32_t>( 239, y + 1 ); ++ny ) {
                    for ( int32_t nx = std::max<int32_t>( 0, x - 1 ); nx <= std::min<int32_t>( 319, x + 1 ); ++nx ) {
                        if ( maskBuf[static_cast<size_t>( ny ) * 320 + nx] == 0 ) {
                            maskBuf[static_cast<size_t>( ny ) * 320 + nx] = 2;
                        }
                    }
                }
            }
        }
        fheroes2::set3DSVideoSubtitleMask( maskBuf.data() );
    }
#endif
}

namespace Video
{
    bool getVideoFilePath( const std::string & fileName, std::string & path )
    {
        for ( const std::string & rootDir : Settings::GetRootDirs() ) {
            for ( size_t dirIdx = 0; dirIdx < videoDir.size(); ++dirIdx ) {
                const std::string fullDirPath = System::concatPath( rootDir, videoDir[dirIdx] );

                if ( System::IsDirectory( fullDirPath ) ) {
                    ListFiles videoFiles;
                    videoFiles.FindFileInDir( fullDirPath, fileName );
                    if ( videoFiles.empty() ) {
                        continue;
                    }

                    std::swap( videoFiles.front(), path );

                    if ( dirIdx > 0 ) {
                        // Put the current directory at the first place to increase cache hit chance.
                        std::swap( videoDir[0], videoDir[dirIdx] );
                    }

                    return true;
                }
            }
        }

        return false;
    }

    bool ShowVideo( const std::vector<VideoInfo> & infos, const std::vector<Subtitle> & subtitles /* = {} */, const bool fadeColorsOnEnd /* = false */ )
    {
        if ( infos.empty() ) {
            // What it is expected from an empty video?
            return false;
        }

        // Stop any cycling animation.
        fheroes2::ScreenPaletteRestorer screenRestorer;

        // Do not allow users to close the application because of changed palette.
        const fheroes2::ApplicationClosureRestorer closureRestorer;

        std::vector<std::pair<VideoState, std::unique_ptr<SMKVideoSequence>>> sequences;
        // Minimal delay for playback in milliseconds.
        // The framerate of each video is reasonably low so let's put 1 FPS as a start point.
        int32_t minDelayInMs = 1000;

        fheroes2::Rect videoRoi;

        for ( const auto & info : infos ) {
            if ( info.fileName.empty() ) {
                // What do you expect from an empty entry?
                DEBUG_LOG( DBG_GAME, DBG_INFO, "An empty file entry has been provided." )
                return false;
            }

            if ( info.control == VideoControl::PLAY_NONE ) {
                // This entry has no action.
                DEBUG_LOG( DBG_GAME, DBG_INFO, info.fileName << " entry has no action." )
                return false;
            }

            std::string videoPath;
            if ( !getVideoFilePath( info.fileName, videoPath ) ) {
                // File doesn't exist, so no need to even try to load it.
                DEBUG_LOG( DBG_GAME, DBG_INFO, info.fileName << " video file does not exist." )
                return false;
            }
            auto video = std::make_unique<SMKVideoSequence>( videoPath );
            if ( video->frameCount() < 1 ) {
                // The file is corrupted.
                DEBUG_LOG( DBG_GAME, DBG_INFO, info.fileName << " video file has no frames." )
                return false;
            }
            const int32_t delay = static_cast<int32_t>( std::lround( video->microsecondsPerFrame() / 1000 ) );
            minDelayInMs = std::min( minDelayInMs, delay );

            const fheroes2::Rect frameRoi{ info.offset.x, info.offset.y, video->width(), video->height() };
            const VideoState state{ info.control, frameRoi, delay, delay };

            if ( videoRoi == fheroes2::Rect{} ) {
                videoRoi = frameRoi;
            }
            else {
                videoRoi = fheroes2::getBoundaryRect( videoRoi, frameRoi );
            }

            sequences.emplace_back( state, std::move( video ) );
        }

        // Center the video in the middle of the application.
        fheroes2::Display & display = fheroes2::Display::instance();
        const fheroes2::Point videoOffset{ ( display.width() - videoRoi.width ) / 2, ( display.height() - videoRoi.height ) / 2 };
        videoRoi = { videoOffset.x + videoRoi.x, videoOffset.y + videoRoi.y, videoRoi.width, videoRoi.height };

        for ( auto & [state, video] : sequences ) {
            state.area.x += videoOffset.x;
            state.area.y += videoOffset.y;
        }

        // TODO: if we need to play multiple videos with different framerate then we are going to slow down some of them
        //       due to invalid refresh time which is now set to the lowest value.
        //       We need to use a set of custom delays.

        // Hide mouse cursor.
        const CursorRestorer cursorRestorer( false );
#if defined( TARGET_NINTENDO_3DS )
        const fheroes2::Scope3DSVideoView videoScope3DS( videoRoi );
        std::vector<uint8_t> subtitleMask3DS;
        std::string lastSubtitleText3DS;
#endif

        display.fill( 0 );
        display.updateNextRenderRoi( { 0, 0, display.width(), display.height() } );

        std::vector<uint8_t> currPalette;
        std::vector<uint8_t> prevPalette;

        // Render the first frame.
        for ( auto & [state, video] : sequences ) {
            video->resetFrame();

            if ( state.control & VideoControl::PLAY_VIDEO ) {
                video->getNextFrame( display, state.area.x, state.area.y, state.area.width, state.area.height, prevPalette );
            }
            else {
                video->skipFrame();
            }
            screenRestorer.changePalette( prevPalette.data() );

            state.nextFrameInMs -= minDelayInMs;
        }

        // Render subtitles on the first frame.
#if defined( TARGET_NINTENDO_3DS )
        update3DSVideoSubtitles( subtitles, 0, subtitleMask3DS, lastSubtitleText3DS );
#else
        for ( const Subtitle & subtitle : subtitles ) {
            if ( subtitle.needRender( 0 ) ) {
                subtitle.render( display, videoRoi );
            }
        }
#endif

        LocalEvent & le = LocalEvent::Get();

        Game::passCustomAnimationDelay( minDelayInMs );
        // Make sure that the first run is passed immediately.
        assert( !Game::isCustomDelayNeeded( minDelayInMs ) );

        // Play audio just before rendering the frame. This is important to minimize synchronization issues between audio and video.
        if ( Audio::isValid() ) {
            for ( const auto & [state, video] : sequences ) {
                if ( state.control & VideoControl::PLAY_AUDIO ) {
                    playAudio( video->getAudioChannels() );
                }
            }
        }

        bool endVideo = false;
        int32_t timePassed = 0;
        while ( le.HandleEvents( Game::isCustomDelayNeeded( minDelayInMs ) ) ) {
            if ( le.isAnyKeyPressed() || le.MouseClickLeft() || le.MouseClickMiddle() || le.MouseClickRight() ) {
                Mixer::Stop();
                break;
            }

            if ( Game::validateCustomAnimationDelay( minDelayInMs ) ) {
                // Render the prepared frame.
                display.render( videoRoi );

                for ( auto & [state, video] : sequences ) {
                    if ( video->getCurrentFrameId() < video->frameCount() ) {
                        if ( video->getCurrentFrameId() + 1 == video->frameCount() ) {
                            // This is the last frame in the video sequence.
                            if ( state.control & VideoControl::PLAY_LOOP ) {
                                // Since the video is in a loop, we need to restart its video and audio.
                                video->resetFrame();

                                if ( Audio::isValid() && ( state.control & VideoControl::PLAY_AUDIO ) ) {
                                    playAudio( video->getAudioChannels() );
                                }
                            }
                            else {
                                // Play last frame as long as possible.
                                if ( minDelayInMs > state.nextFrameInMs ) {
                                    endVideo = true;
                                }
                            }
                        }

                        // Prepare the next frame for render.
                        if ( state.nextFrameInMs <= minDelayInMs ) {
                            if ( state.control & VideoControl::PLAY_VIDEO ) {
                                video->getNextFrame( display, state.area.x, state.area.y, state.area.width, state.area.height, currPalette );
                            }
                            else {
                                video->skipFrame();
                            }
                            state.nextFrameInMs = state.delayBetweenFramesInMs;
                        }
                        else {
                            if ( state.control & VideoControl::PLAY_VIDEO ) {
                                video->getCurrentFrame( display, state.area.x, state.area.y, state.area.width, state.area.height, currPalette );
                            }
                            state.nextFrameInMs -= minDelayInMs;
                        }

                        if ( prevPalette != currPalette ) {
                            screenRestorer.changePalette( currPalette.data() );
                            std::swap( currPalette, prevPalette );
                        }
                    }
                    else if ( !( state.control & VideoControl::PLAY_WAIT ) ) {
                        endVideo = true;
                    }
                }

                timePassed += minDelayInMs;
                // Render subtitles on the prepared frame.
#if defined( TARGET_NINTENDO_3DS )
                update3DSVideoSubtitles( subtitles, static_cast<uint32_t>( timePassed ), subtitleMask3DS, lastSubtitleText3DS );
#else
                for ( const Subtitle & subtitle : subtitles ) {
                    if ( subtitle.needRender( timePassed ) ) {
                        subtitle.render( display, videoRoi );
                    }
                }
#endif
            }

            if ( endVideo ) {
                break;
            }
        }

        if ( fadeColorsOnEnd ) {
            // Do color fade for 1 second with 15 FPS.
            fheroes2::colorFade( currPalette, videoRoi, 1000, 15.0 );
        }
        else {
            display.fill( 0 );
        }
        display.updateNextRenderRoi( { 0, 0, display.width(), display.height() } );

        return true;
    }

    Subtitle::Subtitle( const fheroes2::TextBase & subtitleText, const uint32_t startTimeMS, const uint32_t durationMS,
                        const fheroes2::Point & position /* = { -1, -1 } */, const int32_t maxWidth /* = fheroes2::Display::DEFAULT_WIDTH */ )
        : _position( position )
        , _rawText( subtitleText.text() )
        , _startTimeMS( startTimeMS )
    {
        assert( maxWidth > 0 );
        const int32_t textWidth = subtitleText.width( maxWidth );

        // We add extra 1 to have space for contour.
        _subtitleImage.resize( textWidth + 1, subtitleText.height( textWidth ) + 1 );

        // Draw text and remove all shadow data if it could not be properly applied to video palette.
        // We use the black color with id = 36 so no shadow will be applied to it.
        const uint8_t blackColor = 36;
        _subtitleImage.fill( blackColor );

        // At the left and bottom there is space for contour left by original font shadows, we leave 1 extra pixel from the right and top.
        subtitleText.draw( 0, 1, textWidth, _subtitleImage );
        fheroes2::ReplaceColorIdByTransformId( _subtitleImage, blackColor, 1 );
        // Add black contour to the text.
        fheroes2::Blit( fheroes2::CreateContour( _subtitleImage, blackColor ), _subtitleImage );

        // This is made to avoid overflow when calculating the end frame.
        _endTimeMS = _startTimeMS + std::min( durationMS, UINT32_MAX - _startTimeMS );

        // If position has negative value: position subtitles at the bottom center by using default screen size (it is currently equal to video size).
        if ( ( _position.x < 0 ) || ( _position.y < 0 ) ) {
            _position.x = ( fheroes2::Display::DEFAULT_WIDTH - _subtitleImage.width() ) / 2;
            _position.y = fheroes2::Display::DEFAULT_HEIGHT - _subtitleImage.height();
        }
        else {
            _position.x -= _subtitleImage.width() / 2;
        }
    }
}
