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
#include <functional>
#include <string>
#include <vector>

#include "math_base.h"
#include "ui_button.h"
namespace fheroes2
{
    class Image;
    class Sprite;
    void draw3DSPanelTo( Image & dst, const Rect & area, const std::string & title = {} );
    void draw3DSPanel( const Rect & area, const std::string & title = {} );
    void draw3DSScrollbar( Image & dst, const Rect & track, int32_t scrollPos, int32_t maxScroll, int32_t viewSize, int32_t contentSize );
    void draw3DSButtonText( const std::string & label, Image & dst, int32_t padX, int32_t offsetY, uint8_t inkColor, uint8_t embossColor, bool emboss );
    void make3DSButtonSprites( const std::string & label, int32_t width, int32_t height, Sprite & outDefault, Sprite & outFocused, Sprite & outPressed,
                               Sprite & outDisabled );
    ButtonSprite make3DSButton( const std::string & label, const Rect & area );
    void drawFittedSprite3DS( const Image & src, Image & dst, const Rect & area );
    int show3DSMenu( const std::string & title, const std::vector<std::string> & labels, const std::vector<bool> & enabled = {}, bool cancel = true,
                     const std::string & information = {}, int initialSelection = 0, const std::function<std::string( int )> & infoForIndex = {},
                     bool allowXAction = false, int * outSelectedIndex = nullptr );
    void show3DSSettings( bool fromAdventureMap );
    bool show3DSAudioSettings( bool fromAdventureMap );
}
