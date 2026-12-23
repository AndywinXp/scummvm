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

#include "common/str.h"

#include "gk3/gk3.h"
#include "gk3/config/static_config.h"
#include "gk3/dev/mini_console_display.h"
#include "gk3/game/generics.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

MiniConsoleDisplay::MiniConsoleDisplay(int32 width) : TextControl(), _originalWidth(0), _displayBorderWidth(0) {
	init(width);
}

MiniConsoleDisplay::MiniConsoleDisplay(uint32 dynamicCtor) : TextControl((int)dynamicCtor), _originalWidth(0), _displayBorderWidth(0) {
}

MiniConsoleDisplay::~MiniConsoleDisplay() {
}

MiniConsoleDisplay *MiniConsoleDisplay::createInstance() {
	return new MiniConsoleDisplay(0u);
}

void MiniConsoleDisplay::serializeFieldsCallback(MiniConsoleDisplay *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void MiniConsoleDisplay::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "mOriginalWidth", &_originalWidth, &defaultZero);
	Persist::persistValue(persist, "mBorderWidth", &_displayBorderWidth, &defaultZero);
}

void MiniConsoleDisplay::init(int32 width) {
	StaticConfig *config = g_engine->getApp()->getStaticConfig();

	config->setSection("MiniConsole");

	Common::String fontName = config->ConfigFile::getString("Display Font", "f_mconsole_display");

	_displayBorderWidth = config->getInt("Display Border", 5);

	Font *font = g_engine->getFontMgr()->getFont(fontName.c_str());
	int32 doubleBorder = 2 * _displayBorderWidth;
	int32 lineBox = font->getLineExtra() + font->getLineHeight();

	_originalWidth = width - doubleBorder;

	Rect rect(0, 0, width - doubleBorder, lineBox);

	setRect(&rect);
	setFont(font);
}

void MiniConsoleDisplay::setOuterPosition(const Point *position) {
	Point inner(_displayBorderWidth + position->x, _displayBorderWidth + position->y);

	setPosition(&inner);
}

void MiniConsoleDisplay::getOuterRect(Rect *rect) const {
	*rect = _rect;
	rect->left -= _displayBorderWidth;
	rect->right += _displayBorderWidth;
	rect->top -= _displayBorderWidth;
	rect->bottom += _displayBorderWidth;
}

void MiniConsoleDisplay::setDisplayText(const char *text) {
	Point size(_originalWidth, _rect.bottom - _rect.top);

	setSize(&size);

	Common::String copy = text;
	int32 length = (int32)copy.size();
	int32 fitting = getFittingLength(copy.c_str(), length);

	if (length > fitting)
		copy = copy.substr(0, fitting);

	setText(copy.c_str());
}

void MiniConsoleDisplay::showVersionString() {
	setDisplayText(Generics::getBuildDescription().c_str());
}

} // End of namespace Gk3
