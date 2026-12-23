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

#ifndef GK3_INTERFACE_APPEARANCE_UTIL_H
#define GK3_INTERFACE_APPEARANCE_UTIL_H

#include "gk3/graphics/g_auto_sprite.h"

namespace Gk3 {

class ClassInfo;
class Control;
class Persist;
class RectList;

class AppearanceUtil {
public:
	AppearanceUtil();
	explicit AppearanceUtil(int dynamicCtor);
	virtual ~AppearanceUtil();

	void setControl(Control *control);
	void setBorderSprites(const char *upperLeft, const char *lowerRight, const char *lowerLeft, const char *upperRight, const char *vertical, const char *horizontal);
	void setBackground(uint32 color, float opacity);
	void renderBox();
	void draw(int surface, const RectList *clip);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AppearanceUtil *object, Persist *persist, int version);
	static AppearanceUtil *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	Control *_control;
	int _upperLeftCorner;
	int _lowerRightCorner;
	int _lowerLeftCorner;
	int _upperRightCorner;
	int _verticalBorder;
	int _horizontalBorder;
	int _tileBackground;
	uint32 _colorBackground;
	float _opacity;
	GAutoSprite _cachedSurface;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_APPEARANCE_UTIL_H
