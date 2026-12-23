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

#include "gk3/gk3.h"
#include "gk3/base/rect_list.h"
#include "gk3/graphics/font.h"
#include "gk3/interface/fading_text_control.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

FadingTextControl::FadingTextControl() : TextControl(), _fadeTime(0), _timeLeft(0), _lastUpdate(0), _backColor(0), _backOpacity(0.0f) {
}

FadingTextControl::FadingTextControl(int dynamicCtor) : TextControl(dynamicCtor), _fadeTime(0), _timeLeft(0), _lastUpdate(0), _backColor(0), _backOpacity(0.0f) {
}

FadingTextControl::~FadingTextControl() {
}

FadingTextControl *FadingTextControl::createInstance() {
	return new FadingTextControl(0);
}

void FadingTextControl::serializeFieldsCallback(FadingTextControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void FadingTextControl::serializeFields(Persist *persist, int version) {
	const BlitFx defaultBlitFx;
	const uint32 defaultZeroUnsigned = 0;
	const float defaultZeroFloat = 0.0f;

	Persist::persistBlitFx(persist, "blitFx", &_blitFx, &defaultBlitFx);
	Persist::persistValue(persist, "fadeTime", &_fadeTime, &defaultZeroUnsigned);
	Persist::persistValue(persist, "timeLeft", &_timeLeft, &defaultZeroUnsigned);
	Persist::persistValue(persist, "lastUpdate", &_lastUpdate, &defaultZeroUnsigned);
	_notify.persistWithoutAutoSend(persist, "mNotify");
	Persist::persistHexValue(persist, "mBackColor", &_backColor, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mBackOpacity", &_backOpacity, &defaultZeroFloat);
}

void FadingTextControl::startFade(uint32 fadeTime, const Notify *notify) {
	_fadeTime = fadeTime;
	_timeLeft = fadeTime;

	if (notify) {
		_notify.setTarget(notify->getTarget());
		_notify.setCode(notify->getCode());
	} else {
		_notify.setTarget(0);
		_notify.setCode(0);
	}

	_blitFx.function = 1;
	_blitFx.srcOpacity = 1.0f;
	_blitFx.dstOpacity = 0.0f;
}

void FadingTextControl::stopFade() {
	float sourceOpacity = _blitFx.srcOpacity;

	_timeLeft = 0;
	_lastUpdate = 0;
	_fadeTime = 0;
	_blitFx.function = 0;

	if (sourceOpacity > 0.0f)
		_backOpacity = _backOpacity / _blitFx.srcOpacity;

	_blitFx.srcOpacity = 1.0f;
	_blitFx.dstOpacity = 1.0f;
}

void FadingTextControl::update(uint32 now) {
	if (!_fadeTime)
		return;

	if (!_lastUpdate) {
		_lastUpdate = now;
		return;
	}

	uint32 elapsed = now - _lastUpdate;
	if (elapsed < _timeLeft) {
		if (_blitFx.srcOpacity > 0.0f)
			_backOpacity = _backOpacity / _blitFx.srcOpacity;

		uint32 remaining = _timeLeft - elapsed;
		double fraction;

		_timeLeft = remaining;
		fraction = (double)remaining / (double)(int32)_fadeTime;
		_blitFx.srcOpacity = fraction;
		_blitFx.dstOpacity = 1.0 - fraction;
		_backOpacity = fraction * _backOpacity;
	} else {
		_timeLeft = 0;
		_backOpacity = 0.0f;
		_lastUpdate = 0;
		_fadeTime = 0;
		_blitFx.srcOpacity = 0.0f;
		_blitFx.dstOpacity = 1.0f;
		g_engine->postNotify(&_notify);
	}

	_lastUpdate = now;
	refresh();
}

void FadingTextControl::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	const char *text = _text.c_str();
	int32 fitLength = getFittingLength(text, -1);
	if (fitLength <= 0)
		return;

	Rect rect = _rect;
	Point position(rect.left + _borderWidth, rect.top);
	RectList clipped;
	if (clip->clip(&rect, &clipped)) {
		for (uint32 i = 0; i < clipped.getCount(); i++) {
			g_engine->fillSpriteRectFactor(surface, _backColor, &clipped.getRect(i), _backOpacity);
			_font->drawString(surface, &position, 4, text, fitLength, &clipped.getRect(i), &_blitFx);
		}
	}

	clipped.clear();
}

} // End of namespace Gk3
