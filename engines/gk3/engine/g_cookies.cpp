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

#include "gk3/engine/g_cache_cookie.h"
#include "gk3/engine/g_pause_cookie.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

GCacheCookie::GCacheCookie(int dynamicCtor) {
	ClassInfo::registerObject("GPauseCookie", this);
}

GCacheCookie::~GCacheCookie() {
	ClassInfo::unregisterObject("GPauseCookie", this);
}

ClassInfo *GCacheCookie::initClassInfo() {
	return new ClassInfo("GCacheCookie", 1, 4, 500, reinterpret_cast<CreateInstanceFunction>(&GCacheCookie::createInstance), reinterpret_cast<PersistCallbackFunction>(&GCacheCookie::serializeFieldsCallback), nullptr, 0, nullptr);
}

GCacheCookie *GCacheCookie::createInstance() {
	GCacheCookie *cookie = new GCacheCookie(0);

	ClassInfo::findByName("GPauseCookie")->registerHeapInstance(cookie, kInstanceKindHeap);
	return cookie;
}

void GCacheCookie::serializeFieldsCallback(GCacheCookie *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GCacheCookie::serializeFields(Persist *persist, int version) {
}

GPauseCookie::GPauseCookie(bool stopInstead) : _stopInstead(stopInstead) {
	ClassInfo::registerObject("GPauseCookie", this);
}

GPauseCookie::GPauseCookie(int dynamicCtor) : _stopInstead(false) {
	ClassInfo::registerObject("GPauseCookie", this);
}

GPauseCookie::~GPauseCookie() {
	ClassInfo::unregisterObject("GPauseCookie", this);
}

ClassInfo *GPauseCookie::initClassInfo() {
	return new ClassInfo("GPauseCookie", 1, 40, 500, reinterpret_cast<CreateInstanceFunction>(&GPauseCookie::createInstance), reinterpret_cast<PersistCallbackFunction>(&GPauseCookie::serializeFieldsCallback), nullptr, 0, nullptr);
}

bool GPauseCookie::shouldPauseAnim(int animHandle) {
	return true;
}

bool GPauseCookie::shouldPause(int soundHandle) {
	return true;
}

bool GPauseCookie::shouldResumeAnim(int animHandle) {
	return true;
}

bool GPauseCookie::shouldResumeSound(int soundHandle) {
	return true;
}

void GPauseCookie::unregisterPersist() {
	ClassInfo *classInfo = ClassInfo::findByName("GPauseCookie");
	if (!classInfo) {
		warning("GPauseCookie::unregisterPersist(): the class GPauseCookie is not registered");
		return;
	}

	classInfo->unregisterInstance(this);
}

GPauseCookie *GPauseCookie::createInstance() {
	GPauseCookie *cookie = new GPauseCookie(0);

	ClassInfo::findByName("GPauseCookie")->registerHeapInstance(cookie, kInstanceKindHeap);
	return cookie;
}

void GPauseCookie::serializeFieldsCallback(GPauseCookie *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GPauseCookie::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	if (!persist->isSaving())
		_pausedSoundHandles.clear();

	Persist::persistBool(persist, "mStopInstead", &_stopInstead, &defaultFalse);
	persist->persistAnimHandleVector("mAnims", &_anims, kScopeMember);
}

} // End of namespace Gk3
