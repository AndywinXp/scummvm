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
#include "gk3/interface/menu_spec.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

MenuSpec::MenuSpec() : orient(0), normalFont(nullptr), selectedFont(nullptr), selectedColor(0xE0C09E), selectedOpacity(0.4f), lockedFont(nullptr), lockedColor(0x70604F), lockedOpacity(0.4f), fullLockedColor(0), fullLockedOpacity(0.2f), separatorColor(0), separatorThickness(2), backgroundColor(0x7B6A59), backgroundSprite(0), backgroundBorders(4, 4, 4, 4), outerBorders(8, 6, 8, 6), selectionBorders(4, 2, 4, 2), horizSubMenuString(" \\/"), vertSubMenuString(" >") {
	separatorSpace = selectionBorders.bottom + selectionBorders.top + 6;
}

MenuSpec::MenuSpec(const MenuSpec &other) : orient(other.orient), normalFont(other.normalFont), selectedFont(other.selectedFont), selectedColor(other.selectedColor), selectedOpacity(other.selectedOpacity), lockedFont(other.lockedFont), lockedColor(other.lockedColor), lockedOpacity(other.lockedOpacity), fullLockedColor(other.fullLockedColor), fullLockedOpacity(other.fullLockedOpacity), separatorColor(other.separatorColor), separatorThickness(other.separatorThickness), separatorSpace(other.separatorSpace), backgroundColor(other.backgroundColor), backgroundSprite(other.backgroundSprite), backgroundBorders(other.backgroundBorders), outerBorders(other.outerBorders), selectionBorders(other.selectionBorders), horizSubMenuString(other.horizSubMenuString), vertSubMenuString(other.vertSubMenuString) {
}

MenuSpec::~MenuSpec() {
}

MenuSpec &MenuSpec::operator=(const MenuSpec &other) {
	orient = other.orient;
	normalFont = other.normalFont;
	selectedFont = other.selectedFont;
	selectedColor = other.selectedColor;
	selectedOpacity = other.selectedOpacity;
	lockedFont = other.lockedFont;
	lockedColor = other.lockedColor;
	lockedOpacity = other.lockedOpacity;
	fullLockedColor = other.fullLockedColor;
	fullLockedOpacity = other.fullLockedOpacity;
	separatorColor = other.separatorColor;
	separatorThickness = other.separatorThickness;
	separatorSpace = other.separatorSpace;
	backgroundColor = other.backgroundColor;
	backgroundSprite = other.backgroundSprite;
	backgroundBorders = other.backgroundBorders;
	outerBorders = other.outerBorders;
	selectionBorders = other.selectionBorders;
	horizSubMenuString = other.horizSubMenuString;
	vertSubMenuString = other.vertSubMenuString;
	return *this;
}

bool MenuSpec::persistBody(Persist *persist) {
	const uint32 defaultZeroUnsigned = 0;
	const int32 defaultZeroInt = 0;
	const int defaultSpriteHandle = 0;
	bool result = Persist::persistValue(persist, "mOrient", &orient, &defaultZeroUnsigned);

	if (!Gk3Engine::persistFont(persist, "mNormalFont", &normalFont))
		result = false;

	if (!Gk3Engine::persistFont(persist, "mSelectedFont", &selectedFont))
		result = false;

	if (!Persist::persistHexValue(persist, "mSelectedColor", &selectedColor, &defaultZeroUnsigned))
		result = false;

	if (!Persist::persistValue(persist, "mSelectedOpacity", &selectedOpacity))
		result = false;

	if (!Gk3Engine::persistFont(persist, "mLockedFont", &lockedFont))
		result = false;

	if (!Persist::persistHexValue(persist, "mLockedColor", &lockedColor, &defaultZeroUnsigned))
		result = false;

	if (!Persist::persistValue(persist, "mLockedOpacity", &lockedOpacity))
		result = false;

	if (!Persist::persistHexValue(persist, "mFullLockedColor", &fullLockedColor, &defaultZeroUnsigned))
		result = false;

	if (!Persist::persistValue(persist, "mFullLockedOpacity", &fullLockedOpacity))
		result = false;

	if (!Persist::persistHexValue(persist, "mSeparatorColor", &separatorColor, &defaultZeroUnsigned))
		result = false;

	if (!Persist::persistValue(persist, "mSeparatorThickness", &separatorThickness))
		result = false;

	if (!Persist::persistValue(persist, "mSeparatorSpace", &separatorSpace, &defaultZeroInt))
		result = false;

	if (!Persist::persistHexValue(persist, "mBackgroundColor", &backgroundColor, &defaultZeroUnsigned))
		result = false;

	if (!persist->persistSpriteHandle("mBackgroundSprite", &backgroundSprite, &defaultSpriteHandle))
		result = false;

	if (!Persist::serializeRect(persist, "mBackgroundBorders", &backgroundBorders.left, &Rect::zero.left))
		result = false;

	if (!Persist::serializeRect(persist, "mOuterBorders", &outerBorders.left, &Rect::zero.left))
		result = false;

	if (!Persist::serializeRect(persist, "mSelectionBorders", &selectionBorders.left, &Rect::zero.left))
		result = false;

	if (!Persist::persistString(persist, "mHorizSubMenuString", &horizSubMenuString))
		result = false;

	if (!Persist::persistString(persist, "mVertSubMenuString", &vertSubMenuString))
		return false;

	return result;
}

} // End of namespace Gk3
