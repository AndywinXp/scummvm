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

#ifndef GK3_DEV_MINI_CONSOLE_DISPLAY_H
#define GK3_DEV_MINI_CONSOLE_DISPLAY_H

#include "common/scummsys.h"

#include "gk3/interface/text_control.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class MiniConsoleDisplay : public TextControl {
public:
	explicit MiniConsoleDisplay(int32 width);
	explicit MiniConsoleDisplay(uint32 dynamicCtor);
	~MiniConsoleDisplay() override;

	void init(int32 width);
	void setOuterPosition(const Point *position);
	void getOuterRect(Rect *rect) const;
	void setDisplayText(const char *text);
	void showVersionString();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(MiniConsoleDisplay *object, Persist *persist, int version);
	static MiniConsoleDisplay *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	int32 _originalWidth;
	int32 _displayBorderWidth;
};

} // End of namespace Gk3

#endif // GK3_DEV_MINI_CONSOLE_DISPLAY_H
