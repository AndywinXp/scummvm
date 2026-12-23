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
#include "gk3/interface/alpha_fader.h"
#include "gk3/interface/control.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

AlphaFader::AlphaFader() : _control(nullptr), _useSystemTime(false), _maxOpacity(1.0f), _minOpacity(0.0f), _hideTime(1000), _showTime(500), _state(3), _startTime(0) {
}

AlphaFader::AlphaFader(int dynamicCtor) : _control(nullptr), _useSystemTime(false), _maxOpacity(1.0f), _minOpacity(0.0f), _hideTime(0), _showTime(0), _state(0), _startTime(0) {
}

AlphaFader::~AlphaFader() {
}

AlphaFader *AlphaFader::createInstance() {
	return new AlphaFader(0);
}

void AlphaFader::serializeFieldsCallback(AlphaFader *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void AlphaFader::serializeFields(Persist *persist, int version) {
	const float defaultMinOpacity = 0.0f;
	const uint32 defaultZero = 0;
	const BlitFx defaultBlitFx;

	persist->persistInstanceReference("mControl", (void **)&_control, ClassInfo::findByName("Control"));
	Persist::persistBool(persist, "mUseSystemTime", &_useSystemTime);
	Persist::persistValue(persist, "mMaxOpacity", &_maxOpacity);
	Persist::persistValue(persist, "mMinOpacity", &_minOpacity, &defaultMinOpacity);
	Persist::persistValue(persist, "mHideTime", &_hideTime, &defaultZero);
	Persist::persistValue(persist, "mShowTime", &_showTime, &defaultZero);
	Persist::persistHexValue(persist, "mState", &_state, &defaultZero);
	Persist::persistBlitFx(persist, "mBlitFx", &_blitFx, &defaultBlitFx);
	Persist::persistValue(persist, "mStartTime", &_startTime, &defaultZero);
}

void AlphaFader::setControl(Control *control) {
	_control = control;
	_state = control->isVisible() ? 3 : 0;
}

void AlphaFader::setParams(const BlitFx *blitFx, int32 hideTime, int32 showTime) {
	finish();
	_blitFx = *blitFx;
	_blitFx.function = 1;
	_maxOpacity = _blitFx.srcOpacity;
	_minOpacity = _blitFx.dstOpacity;
	_hideTime = hideTime;
	_showTime = showTime;
}

void AlphaFader::update(uint32 now) {
	if (_state != 1 && _state != 2)
		return;

	double ratio;

	if (_state == 2) {
		if (now > _showTime + _startTime) {
			finish();
			return;
		}

		ratio = (double)(now - _startTime) / (double)(int32)_showTime;
	} else {
		if (now > _hideTime + _startTime) {
			finish();
			return;
		}

		ratio = 1.0 - (double)(now - _startTime) / (double)(int32)_hideTime;
	}

	setOpacity((float)(ratio * _maxOpacity));
}

void AlphaFader::show(bool immediate) {
	if (immediate) {
		_state = 3;

		if (!_control->isVisible())
			_control->setVisible(true);

		return;
	}

	uint32 now = _useSystemTime ? g_engine->getSystemTime() : g_engine->getLayerTime();

	if (_state != 0) {
		if (_state != 1)
			return;

		if (now > _startTime)
			now -= (uint32)(int64)((1.0 - (double)(now - _startTime) / (double)(int32)_hideTime) * (double)(int32)_showTime);
	}

	if (!_control->isVisible())
		_control->setVisible(true);

	_state = 2;
	_startTime = now;
	update(now);
}

void AlphaFader::hide(bool immediate) {
	if (!immediate) {
		uint32 now = _useSystemTime ? g_engine->getSystemTime() : g_engine->getLayerTime();

		if (_state == 2) {
			if (now > _startTime)
				now -= (uint32)(int64)((1.0 - (double)(now - _startTime) / (double)(int32)_showTime) * (double)(int32)_hideTime);
		} else if (_state != 3) {
			return;
		}

		_state = 1;
		_startTime = now;
		update(now);
		return;
	}

	_state = 0;

	if (_control->isVisible())
		_control->hide();
}

void AlphaFader::finish() {
	if (_state == 1) {
		setOpacity(0.0f);

		if (_control->isVisible())
			_control->hide();

		_state = 0;
	} else if (_state == 2) {
		setOpacity(_maxOpacity);
		_state = 3;
	}
}

void AlphaFader::setOpacity(float opacity) {
	double clamped = opacity;

	if (opacity >= 0.0f) {
		if (clamped > _maxOpacity)
			clamped = _maxOpacity;
	} else {
		clamped = 0.0;
	}

	_blitFx.srcOpacity = (float)clamped;

	if (_blitFx.alphaChannel == 0)
		_blitFx.dstOpacity = (float)(1.0 - clamped / _maxOpacity * _minOpacity);
	else
		_blitFx.dstOpacity = _minOpacity;

	_control->invalidate();
}

} // End of namespace Gk3
