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
#include "gk3/base/g_notify_target.h"
#include "gk3/base/g_notify_target_list.h"
#include "gk3/base/notify.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

Notify::Notify() {
	_target = 0;
	_code = 0;
	_autoSend = true;
}

Notify::Notify(int dynamicCtor) {
	_target = 0;
	_code = 0;
	_autoSend = true;
}

Notify::Notify(Notify *source) {
	int target = source->_target;
	int code = source->_code;

	source->_target = 0;
	source->_code = 0;
	_target = target;
	_code = code;
	_autoSend = true;
}

Notify::Notify(const Notify *source) {
	if (source) {
		_target = source->_target;
		_code = source->_code;
	} else {
		_target = 0;
		_code = 0;
	}

	_autoSend = true;
}

Notify::Notify(const GNotifyTarget *target, int code) {
	_target = target->getHandle();
	_code = code;
	_autoSend = true;
}

Notify::Notify(int target, int code) {
	_target = target;
	_code = code;
	_autoSend = true;
}

bool Notify::isValid() const {
	return _target && GNotifyTargetList::getInstance()->isValidHandle(_target);
}

bool Notify::isValid(const Notify *notify) {
	return notify && notify->isValid();
}

void Notify::deliver() const {
	GNotifyTargetList::getInstance()->deliver(_target, _code);
}

void Notify::postAndClear() {
	if (isValid())
		g_engine->postNotify(this);

	_target = 0;
	_code = 0;
}

void Notify::postAndAssign(const Notify *source) {
	if (isValid())
		g_engine->postNotify(this);

	if (source) {
		_target = source->_target;
		_code = source->_code;
	} else {
		_target = 0;
		_code = 0;
	}
}

Notify *Notify::moveTo(Notify *destination) {
	int target = _target;
	int code = _code;

	_target = 0;
	_code = 0;
	destination->_target = target;
	destination->_code = code;
	return destination;
}

Notify *Notify::assignFrom(const Notify *source) {
	if (source) {
		_target = source->_target;
		_code = source->_code;
	} else {
		_target = 0;
		_code = 0;
	}

	return this;
}

void Notify::send(const Notify *notify) {
	if (isValid(notify)) {
		if (notify->_target)
			notify->deliver();
	}
}

bool Notify::persistWithoutAutoSend(Persist *persist, const char *name) {
	persist->beginObject(name);

	bool result = persistTargetAndCode(persist);

	persist->endObject();
	return result;
}

bool Notify::persistTargetAndCode(Persist *persist) {
	const int defaultZeroHandle = 0;
	const int32 defaultZeroInt = 0;
	bool targetResult = persist->persistHandleText("m_Target", &_target, &defaultZeroHandle);
	bool codeResult;

	if (persist->isTextFormat()) {
		codeResult = persist->persistTextValue("m_Code", &_code, &defaultZeroInt);
	} else {
		codeResult = persist->persistBinary("m_Code", &_code, 4);

		if (!codeResult)
			_code = defaultZeroInt;
	}

	if (!codeResult)
		return false;

	return targetResult;
}

bool Notify::persist(Persist *persist, const char *name) {
	const bool defaultBoolFalse = false;
	bool codeResult = true;

	persist->beginObject(name);

	bool result = persistTargetAndCode(persist);

	if (persist->isTextFormat()) {
		codeResult = persist->persistBoolText("mAutoSend", &_autoSend, &defaultBoolFalse);
	} else if (!persist->persistBinary("mAutoSend", &_autoSend, 1)) {
		codeResult = false;
		_autoSend = defaultBoolFalse;
	}

	if (!codeResult)
		result = false;

	persist->endObject();
	return result;
}

} // End of namespace Gk3
