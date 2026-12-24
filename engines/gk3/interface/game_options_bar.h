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

#ifndef GK3_INTERFACE_GAME_OPTIONS_BAR_H
#define GK3_INTERFACE_GAME_OPTIONS_BAR_H

#include "gk3/base/g_notify_target.h"
#include "gk3/interface/button_array.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/rc_bar_data.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class ClassInfo;
class Persist;
class ToggleButton;

class GameOptionsBar : public ParentControl, public GNotifyTarget {
public:
	explicit GameOptionsBar(RefPtr<RCBarData> spec);
	explicit GameOptionsBar(int dynamicCtor);
	~GameOptionsBar() override;

	void hide() override;
	void onNotifyTarget(int code) override;

	void show();
	void onGlideToggled();
	void onCaptionsToggled();
	void refreshCaptionsButton();

	static void openControlsLayer();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GameOptionsBar *object, Persist *persist, int version);
	static GameOptionsBar *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	RefPtr<RCBarData> _spec;
	ButtonArray _buttons;
	ToggleButton *_glide;
	ToggleButton *_captions;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_GAME_OPTIONS_BAR_H
