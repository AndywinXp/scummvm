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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/notify.h"
#include "gk3/interface/button_spec.h"
#include "gk3/interface/title_bar.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const int32 kTitleBarTextOffsetY = 1;
static const int32 kTitleBarCloseButtonOffsetX = 2;

TitleBar::TitleBar() : ParentControl(), GNotifyTarget(), _parentControl(nullptr), _target(nullptr), _background(0, 1.0f) {
}

TitleBar::TitleBar(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _parentControl(nullptr), _target(nullptr), _background(dynamicCtor), _closeButton(dynamicCtor), _caption(dynamicCtor) {
}

TitleBar::~TitleBar() {
}

TitleBar *TitleBar::createInstance() {
	return new TitleBar(0);
}

void TitleBar::serializeFieldsCallback(TitleBar *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void TitleBar::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("parentControl", (void **)&_parentControl, ClassInfo::findByName("Control"));
	persist->persistInstanceReference("mpTarget", (void **)&_target, ClassInfo::findByName("GNotifyTarget"));

	if (Gk3Engine::isDeveloperMode()) {
		persist->comment("member: type=%s, owner type=%s", "ColorControl", "TitleBar");
		persist->comment("member: type=%s, owner type=%s", "Button", "TitleBar");
		persist->comment("member: type=%s, owner type=%s", "TextBox", "TitleBar");
	}
}

void TitleBar::init(const char *text, const Rect *rect, Font *font, Control *owner, int closeMessage, GNotifyTarget *target) {
	_parentControl = owner;
	_target = target;
	setRect(rect);
	_caption.setup(text, rect, font);

	Point captionPosition(rect->left, rect->top + kTitleBarTextOffsetY);

	_caption.moveTo(&captionPosition);
	addChildFirst(&_caption, true);
	_caption.setVisible(true);

	ButtonSpec spec(rect->left, rect->top, "closewin_up", "closewin_down", "closewin_hover", nullptr, nullptr, nullptr, 0, true, true, closeMessage);

	_closeButton.initFromSpecNames(&spec, this);
	addChildLast(&_closeButton, true);

	int32 difference = _rect.bottom - _rect.top - (_closeButton.getRect().bottom - _closeButton.getRect().top);
	Point closePosition(kTitleBarCloseButtonOffsetX + _rect.left, _rect.top + difference / 2);

	_closeButton.moveTo(&closePosition);

	if (!_closeButton.isVisible())
		_closeButton.setVisible(true);

	setVisible(true);
}

void TitleBar::onNotifyTarget(int code) {
	if (code) {
		if (!_target) {
			warning("TitleBar::onNotifyTarget(): no notify target");
			return;
		}

		Notify notify(_target, code);

		g_engine->postNotify(&notify);
	} else if (_parentControl) {
		_parentControl->hide();
	}
}

void TitleBar::setText(const char *text) {
	_caption.setText(text);
	_caption.invalidate();
}

} // End of namespace Gk3
