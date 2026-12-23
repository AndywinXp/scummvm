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

#include "gk3/game/auto_script.h"
#include "gk3/game/cleanup_script.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

CleanupScript::CleanupScript(AutoScript *script, bool isNormal) : CScript(0, &script->_cleanupNotify, nullptr), _script(script), _isNormal(isNormal) {
}

CleanupScript::CleanupScript(int dynamicCtor) : CScript(dynamicCtor), _script(nullptr), _isNormal(false) {
}

CleanupScript::~CleanupScript() {
}

CleanupScript *CleanupScript::createInstance() {
	return new CleanupScript(0);
}

void CleanupScript::serializeFieldsCallback(CleanupScript *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void CleanupScript::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	persist->persistInstanceReference("mScript", (void **)&_script, ClassInfo::findByName("AutoScript"));
	Persist::persistBool(persist, "mIsNormal", &_isNormal, &defaultFalse);
}

int CleanupScript::runStep(int step) {
	return _script->runCleanupStep(step, _isNormal);
}

} // End of namespace Gk3
