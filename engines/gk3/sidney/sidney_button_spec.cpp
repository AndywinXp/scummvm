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

#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_button_spec.h"

namespace Gk3 {

SidneyButtonSpec::SidneyButtonSpec() : origin(0, 0), font("sid_pdn_10_ul"), fontOn("sid_pdn_10_l"), sideSprite("s_but_side"), middleSprite("s_but_stretch"), sideSpriteOn("s_but_side_l"), middleSpriteOn("s_but_stretch_l"), width(-1), shortcutKey(0), center(true), enabled(true), visible(true), commandId(0) {
}

bool SidneyButtonSpec::persist(Persist *persist, const char *name) {
	const int32 defaultZero = 0;
	const bool defaultFalse = false;

	persist->beginObject(name);

	bool result = Persist::persistPointWithDefault(persist, "mOrigin", &origin.x);

	if (!Persist::persistString(persist, "mText", &text))
		result = false;

	if (!Persist::persistString(persist, "mFont", &font))
		result = false;

	if (!Persist::persistString(persist, "mFontOn", &fontOn))
		result = false;

	if (!Persist::persistString(persist, "mSideSprite", &sideSprite))
		result = false;

	if (!Persist::persistString(persist, "mMiddleSprite", &middleSprite))
		result = false;

	if (!Persist::persistString(persist, "mSideSpriteOn", &sideSpriteOn))
		result = false;

	if (!Persist::persistString(persist, "mMiddleSpriteOn", &middleSpriteOn))
		result = false;

	if (!Persist::persistString(persist, "mClickSound", &clickSound))
		result = false;

	if (!Persist::persistString(persist, "mCursor", &cursor))
		result = false;

	if (!Persist::persistValue(persist, "mWidth", &width, &defaultZero))
		result = false;

	if (!Persist::persistValue(persist, "mShortcutKey", &shortcutKey, &defaultZero))
		result = false;

	if (!Persist::persistBool(persist, "mCenter", &center, &defaultFalse))
		result = false;

	if (!Persist::persistBool(persist, "mEnabled", &enabled, &defaultFalse))
		result = false;

	if (!Persist::persistBool(persist, "mVisible", &visible, &defaultFalse))
		result = false;

	if (!Persist::persistValue(persist, "mCommandID", &commandId, &defaultZero))
		result = false;

	persist->endObject();
	return result;
}

} // End of namespace Gk3
