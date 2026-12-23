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

#ifndef GK3_INTERFACE_ADVANCED_GRAPHICS_OPTIONS_BAR_H
#define GK3_INTERFACE_ADVANCED_GRAPHICS_OPTIONS_BAR_H

#include "gk3/base/g_notify_target.h"
#include "gk3/game/std_deque.h"
#include "gk3/interface/button_array.h"
#include "gk3/interface/locked_drag_util.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/rc_bar_data.h"
#include "gk3/interface/text_control.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class ClassInfo;
class Persist;
class SelectionDisplayBox;
class SpriteControl;
class ToggleButton;

class AdvancedGraphicsOptionsBar : public ParentControl, public GNotifyTarget {
public:
	explicit AdvancedGraphicsOptionsBar(RefPtr<RCBarData> spec);
	explicit AdvancedGraphicsOptionsBar(int dynamicCtor);
	~AdvancedGraphicsOptionsBar() override;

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
	void updateLodSlider();
	int dragLodSlider(int deltaX);
	int setSliderPosition(int x);
	int setSliderPercent(int percent);
	void toggleQualityPopup();
	void toggleLightingPopup();
	void onMipMappingToggled();
	void onInterpolationToggled();
	void onFilteringToggled();

	static int32 valueToLogPercent(float value);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AdvancedGraphicsOptionsBar *object, Persist *persist, int version);
	static AdvancedGraphicsOptionsBar *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	void closeSelectionBox();

	RefPtr<RCBarData> _spec;
	ButtonArray _buttons;
	StdDeque<SpriteControl *> _textSprites;
	SpriteControl _lodSliderKnob;
	LockedDragUtil _lockedDragUtil;
	TextControl _qualityText;
	TextControl _lightingText;
	ToggleButton *_mipMap;
	ToggleButton *_interpolation;
	ToggleButton *_triLinear;
	SelectionDisplayBox *_selectionBox;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_ADVANCED_GRAPHICS_OPTIONS_BAR_H
