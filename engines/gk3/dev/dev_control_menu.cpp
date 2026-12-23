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

#include "common/stablemap.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/dev/dev_control.h"
#include "gk3/dev/primitive_mgr.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_angle_mgr.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/graphics/g_scene_sw.h"
#include "gk3/interface/app.h"
#include "gk3/interface/menu.h"
#include "gk3/interface/menu_spec.h"

namespace Gk3 {

static const char kHorizSubMenuIndicator[] = "\x20\xDA";
static const char kVertSubMenuIndicator[] = "\x20\xD8";

void DevControl::menuCmdOptions(int cmd, int arg) {
	switch (cmd) {
	case 2:
		g_engine->setIncrementalRendering(arg != 0, true);
		break;
	case 3:
		g_engine->getApp()->getCamera()->setCinematicsEnabled(arg != 0, true);
		break;
	case 4:
		g_engine->getApp()->getCamera()->setSmoothMotion(arg != 0);
		break;
	case 5:
		g_engine->getApp()->getDebugMgr()->setFlag((uint8)arg, ((arg >> 8) & 0xFF) != 0);
		break;
	case 6: {
		uint32 mask;
		bool refresh;

		if ((uint8)arg == 255)
			mask = 0xFFFF;
		else
			mask = Gk3Engine::flagMask(arg);

		if ((arg >> 8) & 0xFF)
			g_engine->setEngineFlags(g_engine->getEngineFlags() | mask);
		else
			g_engine->setEngineFlags(g_engine->getEngineFlags() & ~mask);

		if (Gk3Engine::classifyGEngineDebugFlag(mask, &refresh))
			GSceneSW::flushSurfaceCache();

		if (refresh)
			g_engine->onSceneChanged(0);

		break;
	}
	default:
		break;
	}
}

void DevControl::menuCmdSelection(int cmd, int arg) {
	if (cmd == 9)
		g_engine->getApp()->getPrimitiveMgr()->selectAll();
	else if (cmd == 10)
		g_engine->getApp()->getPrimitiveMgr()->deselectAll();
	else if (cmd == 11)
		g_engine->getApp()->getPrimitiveMgr()->invertSelection();
}

void DevControl::menuCmdGizmos(int cmd, int arg) {
	if (cmd == 14)
		removeAllGizmos();
}

void DevControl::menuCmdIndicators(int cmd, int arg) {
	if (cmd == 17)
		removeAllIndicators();
}

void DevControl::menuCmdPositions(int cmd, int arg) {
	if (cmd == 20) {
		showAllPositions(true);
	} else if (cmd == 21) {
		if ((uint32)arg >= _positions.size()) {
			warning("DevControl::menuCmdPositions(): position index %d is out of range", arg);
			return;
		}

		showPositionGizmo(_positions[arg].c_str());
	} else if (cmd == 22) {
		showAllPositions(false);
	} else if (cmd == 23) {
		if ((uint32)arg >= _positions.size()) {
			warning("DevControl::menuCmdPositions(): position index %d is out of range", arg);
			return;
		}

		hidePositionGizmo(_positions[arg].c_str());
	} else if (cmd == 24) {
		createPositionGizmo();
	}
}

void DevControl::menuCmdCameraAngles(int cmd, int arg) {
	switch (cmd) {
	case 27:
		showCameraAnglesOfType(-1, true);
		break;
	case 28:
		showCameraAnglesOfType(2, true);
		break;
	case 29:
		showCameraAnglesOfType(3, true);
		break;
	case 30:
		showCameraAnglesOfType(0, true);
		break;
	case 31:
		showCameraAnglesOfType(1, true);
		break;
	case 32:
		if ((uint32)arg >= _cameraAngles.size()) {
			warning("DevControl::menuCmdCameraAngles(): camera angle index %d is out of range", arg);
			return;
		}

		showCameraAngleGizmo(_cameraAngles[arg].c_str());
		break;
	case 33:
		showCameraAnglesOfType(-1, false);
		break;
	case 34:
		showCameraAnglesOfType(2, false);
		break;
	case 35:
		showCameraAnglesOfType(3, false);
		break;
	case 36:
		showCameraAnglesOfType(0, false);
		break;
	case 37:
		showCameraAnglesOfType(1, false);
		break;
	case 38:
		if ((uint32)arg >= _cameraAngles.size()) {
			warning("DevControl::menuCmdCameraAngles(): camera angle index %d is out of range", arg);
			return;
		}

		hideCameraAngleGizmo(_cameraAngles[arg].c_str());
		break;
	case 39:
		createCameraAngleGizmo(2);
		break;
	case 40:
		createCameraAngleGizmo(3);
		break;
	case 41:
		createCameraAngleGizmo(0);
		break;
	case 42:
		createCameraAngleGizmo(1);
		break;
	default:
		break;
	}
}

void DevControl::menuCmdWalkerBoundary(int cmd, int arg) {
	if (cmd == 45)
		showWalkerBoundaryGizmo();
	else if (cmd == 46)
		hideWalkerBoundaryGizmo();
}

void DevControl::menuCmdGlobalLight(int cmd, int arg) {
	if (cmd == 49) {
		showGlobalLightGizmo();
	} else if (cmd == 50) {
		hideGlobalLightGizmo();
	} else if (cmd == 51) {
		float out[3];

		g_engine->getApp()->getCamera()->getCurrentAngle().spec.getPosition(out);

		Vec3 position = { out[0], out[1], out[2] };

		g_engine->setGlobalLight(&position);
	}
}

void DevControl::showAllPositions(bool show) {
	Scene *scene = g_engine->getCurrentScene();

	for (uint32 i = 0; i < _positions.size(); i++) {
		if (!scene) {
			warning("DevControl::showAllPositions(): there is no current scene");
			return;
		}

		scene->findPosition(_positions[i].c_str());

		if (show)
			showPositionGizmo(_positions[i].c_str());
		else
			hidePositionGizmo(_positions[i].c_str());
	}
}

void DevControl::showCameraAnglesOfType(int type, bool show) {
	for (uint32 i = 0; i < _cameraAngles.size(); i++) {
		CameraAngle *angle = g_engine->getApp()->getCameraAngleMgr()->getAngle(_cameraAngles[i].c_str());
		if (!angle) {
			warning("DevControl::showCameraAnglesOfType(): camera angle '%s' does not exist", _cameraAngles[i].c_str());
			continue;
		}

		if (type == -1 || type == angle->spec.type) {
			if (show)
				showCameraAngleGizmo(_cameraAngles[i].c_str());
			else
				hideCameraAngleGizmo(_cameraAngles[i].c_str());
		}
	}
}

void DevControl::createMenu() {
	const Rect *screenRect = g_engine->getScreenRectCopy3();
	Point position(_size.x + screenRect->left + 4, _size.x + screenRect->top + 4);
	MenuSpec spec;

	spec.horizSubMenuString = kHorizSubMenuIndicator;
	spec.vertSubMenuString = kVertSubMenuIndicator;
	spec.backgroundSprite = g_engine->getSprite("menubackground", 0, 0);

	_menu = new Menu(&position, &spec, nullptr, false);
	addChildLast(_menu, true);

	int constructIndex = _menu->addSubMenu("Construct", -1);
	Menu *constructMenu = _menu->getSubMenu(constructIndex);
	int commandsIndex = constructMenu->addSubMenu("Commands", -1);
	Menu *commandsMenu = constructMenu->getSubMenu(commandsIndex);

	commandsMenu->addNotifyItem("Enable Incremental Rendering", getHandle(), 65538, -1);
	commandsMenu->addNotifyItem("Disable Incremental Rendering", getHandle(), 2, -1);
	commandsMenu->addNotifyItem("Enable Cinematics", getHandle(), 65539, -1);
	commandsMenu->addNotifyItem("Disable Cinematics", getHandle(), 3, -1);
	commandsMenu->addNotifyItem("Enable Camera Glide", getHandle(), 65540, -1);
	commandsMenu->addNotifyItem("Disable Camera Glide", getHandle(), 4, -1);

	int setFlagIndex = commandsMenu->addSubMenu("Set Debug Flag", -1);
	Menu *setFlagMenu = commandsMenu->getSubMenu(setFlagIndex);

	for (int flag = 0; flag <= 32; flag++)
		setFlagMenu->addNotifyItem(Gk3Engine::debugFlagToString(flag), getHandle(), ((uint8)flag << 16) | 0x1000005, -1);

	int clearFlagIndex = commandsMenu->addSubMenu("Clear Debug Flag", -1);
	Menu *clearFlagMenu = commandsMenu->getSubMenu(clearFlagIndex);

	for (int flag = 0; flag <= 32; flag++)
		clearFlagMenu->addNotifyItem(Gk3Engine::debugFlagToString(flag), getHandle(), ((uint8)flag << 16) | 5, -1);

	int setEngineFlagIndex = commandsMenu->addSubMenu("Set GEngine Debug Flag", -1);
	Menu *setEngineFlagMenu = commandsMenu->getSubMenu(setEngineFlagIndex);
	int flagCount = Gk3Engine::getDebugFlagCount();
	for (int flag = 0; flag < flagCount; flag++)
		setEngineFlagMenu->addNotifyItem(Gk3Engine::debugFlagsToString(Gk3Engine::flagMask(flag)).c_str(), getHandle(), ((uint8)flag << 16) | 0x1000006, -1);

	setEngineFlagMenu->addSeparator(-1);
	setEngineFlagMenu->addNotifyItem("Set All", getHandle(), 33488902, -1);

	int clearEngineFlagIndex = commandsMenu->addSubMenu("Clear GEngine Debug Flag", -1);
	Menu *clearEngineFlagMenu = commandsMenu->getSubMenu(clearEngineFlagIndex);

	flagCount = Gk3Engine::getDebugFlagCount();
	for (int flag = 0; flag < flagCount; flag++)
		clearEngineFlagMenu->addNotifyItem(Gk3Engine::debugFlagsToString(Gk3Engine::flagMask(flag)).c_str(), getHandle(), ((uint8)flag << 16) | 6, -1);

	clearEngineFlagMenu->addSeparator(-1);
	clearEngineFlagMenu->addNotifyItem("Clear All", getHandle(), 16711686, -1);

	constructMenu->addSeparator(-1);

	int selectionIndex = constructMenu->addSubMenu("Selection", -1);
	Menu *selectionMenu = constructMenu->getSubMenu(selectionIndex);

	selectionMenu->addNotifyItem("Select All", getHandle(), 9, -1);
	selectionMenu->addNotifyItem("Select None", getHandle(), 10, -1);
	selectionMenu->addNotifyItem("Invert Selection", getHandle(), 11, -1);

	int gizmosIndex = constructMenu->addSubMenu("Gizmos", -1);
	Menu *gizmosMenu = constructMenu->getSubMenu(gizmosIndex);

	gizmosMenu->addNotifyItem("Remove All", getHandle(), 14, -1);

	int indicatorsIndex = constructMenu->addSubMenu("Indicators", -1);
	Menu *indicatorsMenu = constructMenu->getSubMenu(indicatorsIndex);

	indicatorsMenu->addNotifyItem("Remove All", getHandle(), 17, -1);
	constructMenu->addSeparator(-1);

	int positionsIndex = constructMenu->addSubMenu("Positions", -1);
	Menu *positionsMenu = constructMenu->getSubMenu(positionsIndex);

	positionsMenu->addNotifyItem("Show All", getHandle(), 20, -1);

	int showSpecificIndex = positionsMenu->addSubMenu("Show Specific", -1);

	_positionShowSpecific = positionsMenu->getSubMenu(showSpecificIndex);
	positionsMenu->addSeparator(-1);
	positionsMenu->addNotifyItem("Hide All", getHandle(), 22, -1);

	int hideSpecificIndex = positionsMenu->addSubMenu("Hide Specific", -1);

	_positionHideSpecific = positionsMenu->getSubMenu(hideSpecificIndex);
	positionsMenu->addSeparator(-1);
	positionsMenu->addNotifyItem("Create", getHandle(), 24, -1);

	int cameraAnglesIndex = constructMenu->addSubMenu("Camera Angles", -1);
	Menu *cameraAnglesMenu = constructMenu->getSubMenu(cameraAnglesIndex);

	cameraAnglesMenu->addNotifyItem("Show All", getHandle(), 27, -1);

	int showSomeIndex = cameraAnglesMenu->addSubMenu("Show Some", -1);
	Menu *showSomeMenu = cameraAnglesMenu->getSubMenu(showSomeIndex);

	showSomeMenu->addNotifyItem("Show Cinematic Camera Angles", getHandle(), 28, -1);
	showSomeMenu->addNotifyItem("Show Dialogue Camera Angles", getHandle(), 29, -1);
	showSomeMenu->addNotifyItem("Show Inspect Camera Angles", getHandle(), 30, -1);
	showSomeMenu->addNotifyItem("Show Room Camera Angles", getHandle(), 31, -1);

	int showSpecificAngleIndex = cameraAnglesMenu->addSubMenu("Show Specific", -1);

	_cameraAngleShowSpecific = cameraAnglesMenu->getSubMenu(showSpecificAngleIndex);
	cameraAnglesMenu->addSeparator(-1);
	cameraAnglesMenu->addNotifyItem("Hide All", getHandle(), 33, -1);

	int hideSomeIndex = cameraAnglesMenu->addSubMenu("Hide Some", -1);
	Menu *hideSomeMenu = cameraAnglesMenu->getSubMenu(hideSomeIndex);

	hideSomeMenu->addNotifyItem("Hide Cinematic Camera Angles", getHandle(), 34, -1);
	hideSomeMenu->addNotifyItem("Hide Dialogue Camera Angles", getHandle(), 35, -1);
	hideSomeMenu->addNotifyItem("Hide Inspect Camera Angles", getHandle(), 36, -1);
	hideSomeMenu->addNotifyItem("Hide Room Camera Angles", getHandle(), 37, -1);

	int hideSpecificAngleIndex = cameraAnglesMenu->addSubMenu("Hide Specific", -1);

	_cameraAngleHideSpecific = cameraAnglesMenu->getSubMenu(hideSpecificAngleIndex);
	cameraAnglesMenu->addSeparator(-1);

	int createIndex = cameraAnglesMenu->addSubMenu("Create", -1);
	Menu *createAngleMenu = cameraAnglesMenu->getSubMenu(createIndex);

	createAngleMenu->addNotifyItem("Cinematic", getHandle(), 39, -1);
	createAngleMenu->addNotifyItem("Dialogue", getHandle(), 40, -1);
	createAngleMenu->addNotifyItem("Inspect", getHandle(), 41, -1);
	createAngleMenu->addNotifyItem("Room", getHandle(), 42, -1);

	int specialsIndex = constructMenu->addSubMenu("Specials", -1);
	Menu *specialsMenu = constructMenu->getSubMenu(specialsIndex);
	int walkerIndex = specialsMenu->addSubMenu("Walker Boundary", -1);
	Menu *walkerMenu = specialsMenu->getSubMenu(walkerIndex);

	walkerMenu->addNotifyItem("Show", getHandle(), 45, -1);
	walkerMenu->addNotifyItem("Hide", getHandle(), 46, -1);

	int lightIndex = specialsMenu->addSubMenu("Global Light", -1);
	Menu *lightMenu = specialsMenu->getSubMenu(lightIndex);

	lightMenu->addNotifyItem("Show", getHandle(), 49, -1);
	lightMenu->addNotifyItem("Hide", getHandle(), 50, -1);
	lightMenu->addSeparator(-1);
	lightMenu->addNotifyItem("Copy From Camera", getHandle(), 51, -1);
	constructMenu->addSeparator(-1);
	constructMenu->addNotifyItem("Exit Construction Mode", getHandle(), 53, -1);
	_menu->setVisible(true);
}

void DevControl::addEngineControl() {
	PrimitiveMgr *primitiveMgr = g_engine->getApp()->getPrimitiveMgr();

	addChildLast(primitiveMgr, true);

	if (!primitiveMgr->isVisible())
		primitiveMgr->setVisible(true);
}

void DevControl::rebuildPositionMenus() {
	Scene *scene = g_engine->getCurrentScene();

	_positions.clear();

	if (!scene) {
		warning("DevControl::rebuildPositionMenus(): there is no current scene");
		return;
	}

	Common::StableMap<Common::String, Position *, StringLessNoCase> &positions = scene->getSceneData()->getPositions();

	for (Common::StableMap<Common::String, Position *, StringLessNoCase>::iterator it = positions.begin(); it != positions.end(); ++it)
		_positions.push_back(it->first);

	int32 count = _positions.size();
	if (count) {
		for (int32 i = 0; i < count; i++) {
			_positionShowSpecific->addNotifyItem(_positions[i].c_str(), getHandle(), ((uint16)i << 16) | 21, -1);
			_positionHideSpecific->addNotifyItem(_positions[i].c_str(), getHandle(), ((uint16)i << 16) | 23, -1);
		}
	} else {
		_positionShowSpecific->addTitleItem("<No Camera Angles>", -1);
		_positionHideSpecific->addTitleItem("<No Camera Angles>", -1);
	}
}

void DevControl::rebuildCameraAngleMenus() {
	static const int kAngleTypes[4] = { 2, 3, 0, 1 };
	static const char *const kAngleMenuNames[4] = {
		"Cinematic Camera Angles", "Dialogue Camera Angles", "Inspect Camera Angles", "Room Camera Angles"
	};
	int32 counts[4];

	_cameraAngles.clear();

	for (int i = 0; i < 4; i++)
		counts[i] = g_engine->getApp()->getCameraAngleMgr()->getAngleNamesByType(&_cameraAngles, kAngleTypes[i], true);

	if (_cameraAngles.size()) {
		int32 base = 0;

		for (int type = 0; type < 4; type++) {
			if (counts[type] <= 0)
				continue;

			int showIndex = _cameraAngleShowSpecific->addSubMenu(kAngleMenuNames[type], -1);
			Menu *showMenu = _cameraAngleShowSpecific->getSubMenu(showIndex);
			int hideIndex = _cameraAngleHideSpecific->addSubMenu(kAngleMenuNames[type], -1);
			Menu *hideMenu = _cameraAngleHideSpecific->getSubMenu(hideIndex);

			for (int32 i = base; i < base + counts[type]; i++) {
				showMenu->addNotifyItem(_cameraAngles[i].c_str(), getHandle(), ((uint16)i << 16) | 32, -1);
				hideMenu->addNotifyItem(_cameraAngles[i].c_str(), getHandle(), ((uint16)i << 16) | 0x26, -1);
			}

			base += counts[type];
		}
	} else {
		_cameraAngleShowSpecific->addTitleItem("<No Camera Angles>", -1);
		_cameraAngleHideSpecific->addTitleItem("<No Camera Angles>", -1);
	}
}

} // End of namespace Gk3
