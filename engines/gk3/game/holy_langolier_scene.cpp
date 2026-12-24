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

#include "common/debug.h"

#include "gk3/gk3.h"
#include "gk3/base/notify_targets.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/anim_types.h"
#include "gk3/game/camera.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/puzzle_scenes.h"
#include "gk3/game/scene.h"
#include "gk3/game/stage.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursors.h"
#include "gk3/persist/class_info.h"

namespace Gk3 {

HolyScene::HolyScene() : Scene(), GNotifyTarget() {
	ClassInfo::registerObject("HolyScene", this);
}

HolyScene::HolyScene(int dynamicCtor) : Scene(dynamicCtor), GNotifyTarget(dynamicCtor) {
	ClassInfo::registerObject("HolyScene", this);
}

HolyScene::~HolyScene() {
	ClassInfo::unregisterObject("HolyScene", this);
}

void *HolyScene::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "HolyScene", kInstanceKindHeap);
}

void HolyScene::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *HolyScene::initClassInfo() {
	static const char *const parents[] = {"Scene", "GNotifyTarget"};

	return new ClassInfo("HolyScene", 1, 348, 500, reinterpret_cast<CreateInstanceFunction>(&HolyScene::createInstance), nullptr, nullptr, 2, parents);
}

HolyScene *HolyScene::createInstance() {
	return new HolyScene(0);
}

void HolyScene::setupCamera() {
	g_engine->getApp()->getCamera()->setFov(getSceneData()->getDefaultFov());
}

void HolyScene::init() {
	if (g_engine->isChineseBuild())
		return;

	WaitCursor waitCursor;
	Actor *actor = g_engine->getApp()->getAnimator()->findActorById(79);
	if (actor)
		actor->getWalker()->setFloorClamp(5);
}

bool HolyScene::onModelClick(const Point *point, int buttons, const Common::String *modelName, const Vec3 *hitPosition) {
	if (modelName->equalsIgnoreCase("te6_floor")) {
		g_engine->getApp()->getFlagMgr()->setFlagTrue(38);

		if (Gk3Engine::isDeveloperMode())
			debug("Clicked on the floor");

		return true;
	}

	if (!modelName->equalsIgnoreCase("dem") && !modelName->equalsIgnoreCase("te6_tomblid") && !modelName->equalsIgnoreCase("te6_sarc_walls")) {
		if (Gk3Engine::isDeveloperMode())
			debug("-------Clicked on invalid model(%s).", modelName->c_str());

		g_engine->getApp()->getActionMgr()->playSheepScript("StartDialogue(\"1SERM44V51\",1);", false, nullptr);
		return true;
	}

	return false;
}

bool HolyScene::onModelHover(const Point *point, const Common::String *modelName) {
	return false;
}

void HolyScene::callSceneFunction(Notify *notify, const char *name) {
	Scene::callSceneFunction(notify, name);

	if (Notify::isValid(notify))
		g_engine->postNotify(notify);
}

void HolyScene::onNotifyTarget(int code) {
}

LangolierScene::LangolierScene() : Scene() {
	ClassInfo::registerObject("LangolierScene", this);
}

LangolierScene::LangolierScene(int dynamicCtor) : Scene(dynamicCtor) {
	ClassInfo::registerObject("LangolierScene", this);
}

LangolierScene::~LangolierScene() {
	ClassInfo::unregisterObject("LangolierScene", this);
}

void *LangolierScene::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "LangolierScene", kInstanceKindHeap);
}

void LangolierScene::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *LangolierScene::initClassInfo() {
	static const char *const parents[] = {"Scene"};

	return new ClassInfo("LangolierScene", 1, 336, 500, reinterpret_cast<CreateInstanceFunction>(&LangolierScene::createInstance), nullptr, nullptr, 1, parents);
}

LangolierScene *LangolierScene::createInstance() {
	return new LangolierScene(0);
}

bool LangolierScene::onModelClick(const Point *point, int buttons, const Common::String *modelName, const Vec3 *hitPosition) {
	Common::String floorName = g_engine->getApp()->getStageMgr()->getStage()->getFloorName();
	if (floorName.equalsIgnoreCase(*modelName)) {
		g_engine->getApp()->getActionMgr()->playSheepFunction("glb_all", "FloorClick$", false, nullptr);
		return true;
	}

	return false;
}

} // End of namespace Gk3
