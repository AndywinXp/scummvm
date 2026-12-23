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

#ifndef GK3_SIDNEY_SIDNEY_MENU_H
#define GK3_SIDNEY_SIDNEY_MENU_H

#include "gk3/game/std_deque.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/interface/parent_control.h"
#include "gk3/sidney/sidney_button_spec.h"

namespace Gk3 {

class ClassInfo;
class GNotifyTarget;
class Persist;
class SidneyButton;
class SidneyMenuName;

class SidneyMenu : public ParentControl {
public:
	enum {
		kSpacerCount = 20
	};

	SidneyMenu();
	explicit SidneyMenu(int dynamicCtor);
	~SidneyMenu() override;

	int onLeftUp(const Point *point) override;
	int onMouseMove(const Point *point) override;

	void init(const SidneyButtonSpec *specs, int count, GNotifyTarget *target);
	void addButton(const SidneyButtonSpec *spec);
	void clearButtons();
	bool hasCommandId(int commandId);
	int createButtons();
	void layoutItems();
	void setMenuName(SidneyMenuName *menuName);
	void enableButton(int index);
	void disableButton(int index);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyMenu *object, Persist *persist, int version);
	static SidneyMenu *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	static void tileSprite(GAutoSprite *destination, int sprite, int32 width);

	StdDeque<SidneyButton *> _buttons;
	StdDeque<SidneyButtonSpec> _buttonSpecs;
	int32 _totalNumButtons;
	int32 _numButtons;
	int32 _menuWidth;
	int32 _buttonHeight;
	GNotifyTarget *_target;
	int _smallSpacer;
	int _largeSpacer;
	StdDeque<SpriteControl *> _spacers;
	GAutoSprite _spacerSprites[kSpacerCount];
	SidneyMenuName *_menuName;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_MENU_H
