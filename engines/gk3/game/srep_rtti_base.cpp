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

#include "gk3/game/srep_rtti_base.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

SRepRttiBase::SRepRttiBase() : _refCount(0), _runtimeClass(nullptr), _pointee(nullptr), _destroyPointee(nullptr), _registered(false) {
}

SRepRttiBase::SRepRttiBase(void *pointee, DestroyPointeeFunction destroyPointee, const char *className) : _refCount(1), _runtimeClass(nullptr), _pointee(pointee), _destroyPointee(destroyPointee), _registered(false) {
	if (className) {
		_runtimeClass = ClassInfo::findByName(className);
		registerBlock();
	}
}

SRepRttiBase::~SRepRttiBase() {
	unregisterBlock();
}

void SRepRttiBase::registerBlock() {
	ClassInfo *info = ClassInfo::findByName("SRepRttiBase");
	if (info && info->registerHeapInstance(this, kInstanceKindHeap))
		_registered = true;
}

void SRepRttiBase::unregisterBlock() {
	if (!_registered)
		return;

	ClassInfo *info = ClassInfo::findByName("SRepRttiBase");
	if (info && info->getInstanceMap())
		info->unregisterInstance(this);
}

void SRepRttiBase::release() {
	if (_refCount-- == 1) {
		if (_pointee) {
			if (_destroyPointee)
				_destroyPointee(_pointee);
			else
				warning("SRepRttiBase::release(): the pointee has no destroy function");
		}

		_pointee = nullptr;
		delete this;
	}
}

void SRepRttiBase::setDestroyPointee(DestroyPointeeFunction destroyPointee) {
	if (!_destroyPointee)
		_destroyPointee = destroyPointee;
}

ClassInfo *SRepRttiBase::initClassInfo() {
	return new ClassInfo("SRepRttiBase", 1, 12, 500, reinterpret_cast<CreateInstanceFunction>(&SRepRttiBase::createInstance), reinterpret_cast<PersistCallbackFunction>(&SRepRttiBase::serializeFieldsCallback), nullptr, 0, nullptr);
}

SRepRttiBase *SRepRttiBase::createInstance() {
	SRepRttiBase *block = new SRepRttiBase();
	block->registerBlock();
	return block;
}

void SRepRttiBase::serializeFieldsCallback(SRepRttiBase *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SRepRttiBase::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "mRefCount", &_refCount, &defaultZero);
	persist->persistClassInfo("mRuntimeClass", &_runtimeClass);

	if (!_runtimeClass) {
		warning("SRepRttiBase::serializeFields(): the runtime class is missing");
		return;
	}

	persist->persistInstanceReference("mPointee", &_pointee, _runtimeClass);
}

} // End of namespace Gk3
