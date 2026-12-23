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

#ifndef GK3_INTERFACE_TITLE_BAR_H
#define GK3_INTERFACE_TITLE_BAR_H

#include "gk3/base/g_notify_target.h"
#include "gk3/interface/button.h"
#include "gk3/interface/color_control.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/text_box.h"

namespace Gk3 {

class ClassInfo;
class Font;
class Persist;

class TitleBar : public ParentControl, public GNotifyTarget {
public:
	TitleBar();
	explicit TitleBar(int dynamicCtor);
	~TitleBar() override;

	void onNotifyTarget(int code) override;

	void init(const char *text, const Rect *rect, Font *font, Control *owner, int closeMessage, GNotifyTarget *target);
	void setText(const char *text);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(TitleBar *object, Persist *persist, int version);
	static TitleBar *createInstance();
	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();

protected:
	Control *_parentControl;
	GNotifyTarget *_target;
	ColorControl _background;
	Button _closeButton;
	TextBox _caption;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_TITLE_BAR_H
