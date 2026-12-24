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

#include "gk3/game/action_nodes.h"
#include "gk3/game/auto_script.h"
#include "gk3/game/cleanup.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

CleanupScript::CleanupScript(AutoScript *script, bool isNormal) : CScript(0, &script->_cleanupNotify, nullptr), _script(script), _isNormal(isNormal) {
	ClassInfo::registerObject("CleanupScript", this);
}

CleanupScript::CleanupScript(int dynamicCtor) : CScript(dynamicCtor), _script(nullptr), _isNormal(false) {
	ClassInfo::registerObject("CleanupScript", this);
}

CleanupScript::~CleanupScript() {
	ClassInfo::unregisterObject("CleanupScript", this);
}

void *CleanupScript::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "CleanupScript", kInstanceKindHeap);
}

void CleanupScript::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *CleanupScript::initClassInfo() {
	static const char *const parents[] = {"CScript"};

	return new ClassInfo("CleanupScript", 1, 72, 500, reinterpret_cast<CreateInstanceFunction>(&CleanupScript::createInstance), reinterpret_cast<PersistCallbackFunction>(&CleanupScript::serializeFieldsCallback), nullptr, 1, parents);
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

CleanupState::CleanupState() : _interruptPos(Vec3::zero), _endAnim(0), _setFlag(-1), _clearFlag(-1), _endAtIPos(false), _iPosExists(false), _clearMood(false) {
}

bool CleanupState::persist(Persist *persist, const char *name) {
	const Common::String defaultEmpty;
	const int defaultAnimRef = 0;
	const int defaultFlagIndex = -1;
	const bool defaultFalse = false;

	persist->beginObject(name);

	bool result = Persist::persistVec3(persist, "mg3InterruptPos", &_interruptPos) != 0;

	if (!Persist::persistString(persist, "msInterruptPos", &_interruptPosName, &defaultEmpty))
		result = false;

	if (!persist->persistAnimHandle("mhEndAnim", &_endAnim, &defaultAnimRef))
		result = false;

	if (!Persist::persistString(persist, "msNewIdle", &_newIdle, &defaultEmpty))
		result = false;

	if (!Persist::persistBool(persist, "mbEndAtIPos", &_endAtIPos))
		result = false;

	if (!persist->persistFlagName("msSetFlag", &_setFlag, &defaultFlagIndex))
		result = false;

	if (!persist->persistFlagName("msClearFlag", &_clearFlag, &defaultFlagIndex))
		result = false;

	if (!Persist::persistBool(persist, "mbIPosExists", &_iPosExists, &defaultFalse))
		result = false;

	if (!Persist::persistBool(persist, "mbClearMood", &_clearMood, &defaultFalse))
		result = false;

	persist->endObject();

	Common::String mapName = Common::String(name) + "-mAnimMap";

	persist->serializeMapStringToString(mapName.c_str(), &_animMap, 1);
	return result;
}

ClearMoodNode::ClearMoodNode() : ScrNode(kScrNodeClearMood) {
	ClassInfo::registerObject("ClearMoodNode", this);
}

ClearMoodNode::ClearMoodNode(uint32 dynamicCtor) : ScrNode(dynamicCtor) {
	ClassInfo::registerObject("ClearMoodNode", this);
}

ClearMoodNode::~ClearMoodNode() {
	ClassInfo::unregisterObject("ClearMoodNode", this);
}

void *ClearMoodNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ClearMoodNode", kInstanceKindHeap);
}

void ClearMoodNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *ClearMoodNode::initClassInfo() {
	static const char *const parents[] = {"ScrNode"};

	return new ClassInfo("ClearMoodNode", 1, 20, 500, reinterpret_cast<CreateInstanceFunction>(&ClearMoodNode::createInstance), nullptr, nullptr, 1, parents);
}

ClearMoodNode *ClearMoodNode::createInstance() {
	return new ClearMoodNode(0u);
}

} // End of namespace Gk3
