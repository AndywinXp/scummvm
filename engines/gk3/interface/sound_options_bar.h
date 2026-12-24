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

#ifndef GK3_INTERFACE_SOUND_OPTIONS_BAR_H
#define GK3_INTERFACE_SOUND_OPTIONS_BAR_H

#include "gk3/base/g_notify_target.h"
#include "gk3/game/std_deque.h"
#include "gk3/interface/button_array.h"
#include "gk3/interface/locked_drag_util.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/rc_bar_data.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class ClassInfo;
class Persist;
class SpriteControl;
class ToggleButton;

class SoundOptionsBar : public ParentControl, public GNotifyTarget {
public:
	explicit SoundOptionsBar(RefPtr<RCBarData> spec);
	explicit SoundOptionsBar(int dynamicCtor);
	~SoundOptionsBar() override;

	void hide() override;
	int onLeftClick(const Point *point, int buttons) override;
	void onEvent(int id) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	void onDisable(int time) override;
	void update(uint32 now) override;
	void onNotifyTarget(int code) override;

	void show();
	void updateSliders();
	void refreshControls();
	int dragSelectedSlider(int deltaX);
	int setSliderPosition(int index, int x);
	int setSliderPercent(int index, int percent);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SoundOptionsBar *object, Persist *persist, int version);
	static SoundOptionsBar *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	RefPtr<RCBarData> _spec;
	StdDeque<SpriteControl *> _sliders;
	LockedDragUtil _lockedDragUtil;
	ButtonArray _buttons;
	ToggleButton *_soundButtons[4];
	int _selected;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_SOUND_OPTIONS_BAR_H
