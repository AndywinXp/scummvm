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

#ifndef GK3_SIDNEY_ZOOM_WINDOW_H
#define GK3_SIDNEY_ZOOM_WINDOW_H

#include "common/str.h"

#include "gk3/base/notify_targets.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/specs.h"
#include "gk3/interface/text_controls.h"
#include "gk3/sidney/sidney_buttons.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class MouseTrap;
class Persist;

class ZoomWindow : public ParentControl, public GNotifyTarget {
public:
	ZoomWindow();
	explicit ZoomWindow(int dynamicCtor);
	~ZoomWindow() override;

	void onNotifyTarget(int code) override;
	void draw(int surface, const RectList *clip) override;
	void setVisible(bool visible) override;
	void hide() override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;

	void setup(GNotifyTarget *target, ParentControl *owner);
	void setMargins(int32 hMargin, int32 vMargin);
	void setUseOkButton(bool useOkButton);
	void setContent(int sprite, const Common::String &text);
	void setSidneyFile(ConfigFile *sidneyFile);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ZoomWindow *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ZoomWindow *createInstance();
	static ClassInfo *initClassInfo();

private:
	SpriteControl _sprite;
	TextBox _textBox;
	SidneyButton _yesButton;
	SidneyButton _noButton;
	SidneyButton _okButton;
	AppearanceUtil _appearance;
	bool _useOkButton;
	int32 _hMargin;
	int32 _vMargin;
	int32 _width;
	ConfigFile *_sidneyFile;
	MouseTrap *_trap;
	ParentControl *_owner;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_ZOOM_WINDOW_H
