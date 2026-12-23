/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "gk3/interface/button_spec.h"

namespace Gk3 {

ButtonSpec::ButtonSpec() : position(0, 0), upName(nullptr), downName(nullptr), hoverName(nullptr), disabledName(nullptr), upSprite(0), downSprite(0), hoverSprite(0), disabledSprite(0), clickSound(nullptr), cursorName(nullptr), cursor(nullptr), userData(0), active(false), visible(false), notifyCode(0) {
}

ButtonSpec::ButtonSpec(int32 x, int32 y, int upHandle, int downHandle, int hoverHandle, int disabledHandle, const char *sound, CursorSpec *cursorSpec, uint32 data, bool isActive, bool isVisible, int code)
	: position(x, y), upName(nullptr), downName(nullptr), hoverName(nullptr), disabledName(nullptr), upSprite(upHandle), downSprite(downHandle), hoverSprite(hoverHandle), disabledSprite(disabledHandle), clickSound(sound), cursorName(nullptr), cursor(cursorSpec), userData(data), active(isActive), visible(isVisible), notifyCode(code) {
}

ButtonSpec::ButtonSpec(int32 x, int32 y, const char *upSpriteName, const char *downSpriteName, const char *hoverSpriteName, const char *disabledSpriteName, const char *sound, const char *cursorSpecName, uint32 data, bool isActive, bool isVisible, int code)
	: position(x, y), upName(upSpriteName), downName(downSpriteName), hoverName(hoverSpriteName), disabledName(disabledSpriteName), upSprite(0), downSprite(0), hoverSprite(0), disabledSprite(0), clickSound(sound), cursorName(cursorSpecName), cursor(nullptr), userData(data), active(isActive), visible(isVisible), notifyCode(code) {
}

} // End of namespace Gk3
