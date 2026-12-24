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

#ifndef GK3_INTERFACE_OPTIONS_BAR_H
#define GK3_INTERFACE_OPTIONS_BAR_H

#include "gk3/base/g_notify_target.h"
#include "gk3/interface/advanced_options_bar.h"
#include "gk3/interface/button_array.h"
#include "gk3/interface/locked_drag_util.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/rc_bar_data.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class Button;
class ClassInfo;
class Persist;

class OptionsBar : public ParentControl, public GNotifyTarget {
public:
	explicit OptionsBar(RefPtr<RCBarData> spec);
	explicit OptionsBar(int dynamicCtor);
	~OptionsBar() override;

	void moveTo(const Point *position) override;
	void hide() override;
	int onLeftClick(const Point *point, int buttons) override;
	void onEvent(int id) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	void onDisable(int time) override;
	void update(uint32 now) override;
	void onNotifyTarget(int code) override;

	void refreshState();
	void refreshSoundControls();
	int dragVolumeSlider(int deltaX);
	int setSliderPosition(int x);
	int setSliderPercent(int percent);
	void toggleAdvancedPanel();

	static void openSaveGameLayer();
	static void openLoadGameLayer();
	static bool requestQuit();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(OptionsBar *object, Persist *persist, int version);
	static OptionsBar *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	AdvancedOptionsBar _advanced;
	RefPtr<RCBarData> _spec;
	ButtonArray _buttons;
	SpriteControl _volumeSlider;
	LockedDragUtil _sliderDrag;
	Button *_restore;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_OPTIONS_BAR_H
