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

#ifndef GK3_INTERFACE_RC_BAR_H
#define GK3_INTERFACE_RC_BAR_H

#include "gk3/base/g_notify_target.h"
#include "gk3/base/ptr_array.h"
#include "gk3/interface/button.h"
#include "gk3/interface/camera_bar.h"
#include "gk3/interface/move_resize_util.h"
#include "gk3/interface/options_bar.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/rc_bar_data.h"
#include "gk3/interface/text_control.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class ClassInfo;
class Layer;
class MouseTrap;
class Persist;

class ButtonPtrArray : public PtrArray {
public:
	ButtonPtrArray();
	~ButtonPtrArray() override;

	void deleteItem(void *item) override;
};

class RCBar : public ParentControl, public GNotifyTarget {
public:
	RCBar(RefPtr<RCBarData> spec, const Point *point);
	explicit RCBar(int dynamicCtor);
	~RCBar() override;

	void onEnable(int time) override;
	void onDisable(int time) override;
	void onGameProgressEvent(int value) override;
	int onLeftDown(const Point *point) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	void setRect(const Rect *rect) override;
	void onNotifyTarget(int code) override;

	void hideMouseTrap();
	void showMouseTrap();
	void bringToFront();
	void initStatusTexts();
	void updateStatusTexts();
	void createButtons();
	void createCurrentItemButton();
	void addButton(int index, bool enabled);
	void setRectMovingChildren(const Rect *rect);
	void toggleCameraBar();
	void openInventory();
	void closeInventory();
	void exitLayer();
	void toggleOptions();
	void collapse();
	void useCurrentItem();

	OptionsBar *getOptionsBar() { return &_options; }

	static bool isBusy();
	static bool hasDialogueMgr();
	static void openGameHelp();
	static void toggleCinematics();
	static void showHint();
	static void playRadioButton();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(RCBar *object, Persist *persist, int version);
	static RCBar *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	void postPopperClose();

	OptionsBar _options;
	RefPtr<RCBarData> _spec;
	Layer *_owningLayer;
	int _topLayer;
	TextControl _scoreText;
	TextControl _dayText;
	TextControl _timeText;
	ButtonPtrArray _buttons;
	Button *_cameraButton;
	Button *_cinematicButton;
	Button *_gameHelpButton;
	Button *_inventoryButton;
	Button *_radioButton;
	Button *_hintButton;
	Button *_optionsButton;
	Button _currentItemButton;
	SpriteControl _cameraBarBack;
	CameraBar _cameraBar;
	bool _cameraBarDirty;
	MouseTrap *_trap;
	MoveResizeUtil _moveResize;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_RC_BAR_H
