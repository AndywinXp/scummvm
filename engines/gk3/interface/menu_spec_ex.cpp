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

#include "gk3/gk3.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/menu_spec_ex.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

MenuSpecEx::MenuSpecEx() : MenuSpec(), sameDimensions(false), lineHeight(0), maxSize(0, 0) {
}

MenuSpecEx::MenuSpecEx(const MenuSpec *spec) : MenuSpec(*spec), sameDimensions(false), lineHeight(0), maxSize(0, 0) {
}

MenuSpecEx::MenuSpecEx(const MenuSpecEx &other) : MenuSpec(other), sameDimensions(other.sameDimensions), lineHeight(other.lineHeight), maxSize(other.maxSize) {
}

void MenuSpecEx::loadFonts() {
	if (!normalFont)
		normalFont = g_engine->getFontMgr()->getFont("f_menu");

	if (!selectedFont)
		selectedFont = g_engine->getFontMgr()->getFont("f_menusel");

	if (!lockedFont)
		lockedFont = g_engine->getFontMgr()->getFont("f_menusellock");

	sameDimensions = *normalFont == *selectedFont && *normalFont == *lockedFont;
	lineHeight = normalFont->getLineHeight();

	if (!sameDimensions) {
		if (selectedFont->getLineHeight() > lineHeight)
			lineHeight = selectedFont->getLineHeight();

		if (lockedFont->getLineHeight() > lineHeight)
			lineHeight = lockedFont->getLineHeight();
	}
}

bool MenuSpecEx::persist(Persist *persist, const char *name) {
	const bool defaultFalse = false;
	const int32 defaultZeroInt = 0;
	const int32 defaultPoint[2] = { 0, 0 };

	persist->enterState4(name);

	bool result = persistBody(persist);

	if (!Persist::persistBool(persist, "mSameDimensions", &sameDimensions, &defaultFalse))
		result = false;

	if (!Persist::persistValue(persist, "mLineHeight", &lineHeight, &defaultZeroInt))
		result = false;

	if (!Persist::persistPointOrBytes(persist, "mMaxSize", &maxSize.x, defaultPoint))
		result = false;

	persist->leaveState4();
	return result;
}

} // End of namespace Gk3
