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

#ifndef GK3_INTERFACE_BUTTON_SPEC_H
#define GK3_INTERFACE_BUTTON_SPEC_H

#include "common/scummsys.h"

#include "gk3/base/point.h"

namespace Gk3 {

class CursorSpec;

class ButtonSpec {
public:
	ButtonSpec();
	ButtonSpec(int32 x, int32 y, int upSprite, int downSprite, int hoverSprite, int disabledSprite, const char *clickSound, CursorSpec *cursor, uint32 userData, bool active, bool visible, int notifyCode);
	ButtonSpec(int32 x, int32 y, const char *upName, const char *downName, const char *hoverName, const char *disabledName, const char *clickSound, const char *cursorName, uint32 userData, bool active, bool visible, int notifyCode);

	Point position;
	const char *upName;
	const char *downName;
	const char *hoverName;
	const char *disabledName;
	int upSprite;
	int downSprite;
	int hoverSprite;
	int disabledSprite;
	const char *clickSound;
	const char *cursorName;
	CursorSpec *cursor;
	uint32 userData;
	bool active;
	bool visible;
	int notifyCode;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_BUTTON_SPEC_H
