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

#ifndef GK3_SIDNEY_SIDNEY_MENU_NAME_H
#define GK3_SIDNEY_SIDNEY_MENU_NAME_H

#include "common/str.h"

#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/interface/sprite_control.h"

namespace Gk3 {

class ClassInfo;
class Persist;
class SidneyMenu;

class SidneyMenuName : public SpriteControl {
public:
	SidneyMenuName();
	SidneyMenuName(const Rect *rect, int mode);
	explicit SidneyMenuName(int dynamicCtor);
	~SidneyMenuName() override;

	int onMouseMove(const Point *point) override;

	void setText(const char *text);
	void showDisabled();
	void showEnabled();
	void setMenu(SidneyMenu *menu);
	void createSprites();
	void renderSprites();

	int getMode() const { return _mode; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyMenuName *object, Persist *persist, int version);
	static SidneyMenuName *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	int _mode;
	SidneyMenu *_menu;
	Common::String _text;
	GAutoSprite _enabledSprite;
	GAutoSprite _disabledSprite;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_MENU_NAME_H
