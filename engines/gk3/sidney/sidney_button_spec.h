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

#ifndef GK3_SIDNEY_SIDNEY_BUTTON_SPEC_H
#define GK3_SIDNEY_SIDNEY_BUTTON_SPEC_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/point.h"

namespace Gk3 {

class Persist;

struct SidneyButtonSpec {
	SidneyButtonSpec();

	bool persist(Persist *persist, const char *name);

	Point origin;
	Common::String text;
	Common::String font;
	Common::String fontOn;
	Common::String sideSprite;
	Common::String middleSprite;
	Common::String sideSpriteOn;
	Common::String middleSpriteOn;
	Common::String clickSound;
	Common::String cursor;
	int32 width;
	int shortcutKey;
	bool center;
	bool enabled;
	bool visible;
	int commandId;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_BUTTON_SPEC_H
