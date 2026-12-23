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
#include "gk3/base/point.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/dev/dev_control.h"
#include "gk3/dev/report_scope.h"
#include "gk3/dev/text_indicator.h"
#include "gk3/dev/viewport_indicator.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/camera_angle.h"
#include "gk3/game/camera_angle_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/game/position.h"
#include "gk3/game/scene.h"
#include "gk3/graphics/blit_fx.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/g_scene_sw.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist_dump_writer.h"
#include "gk3/resources/file_mgr.h"

namespace Gk3 {

int Generics::createCameraAngleGizmo(const char **result) {
	_resultText = g_engine->getApp()->getDevControl()->createCameraAngleGizmo(true);
	*result = _resultText.c_str();
	return 0;
}

int Generics::createCameraAngleGizmoX(const char **result, float horizAngle, float vertAngle, float x, float y, float z) {
	_resultText = g_engine->getApp()->getDevControl()->createCameraAngleGizmo(true);
	*result = _resultText.c_str();

	CameraAngle *angle = g_engine->getApp()->getCameraAngleMgr()->getAngle(*result);
	if (!angle) {
		warning("Generics::createCameraAngleGizmoX(): the camera angle '%s' does not exist", *result);
		return 0;
	}

	float position[3];
	position[0] = x;
	position[1] = y;
	position[2] = z;
	angle->spec.horizAngle = (float)(horizAngle * 0.017453292);
	angle->spec.vertAngle = (float)(vertAngle * 0.017453292);
	angle->spec.setTargetFromPosition(position);
	angle->notifyObservers();
	return 0;
}

int Generics::createPositionGizmo(const char **result) {
	_resultText = g_engine->getApp()->getDevControl()->createPositionGizmo();
	*result = _resultText.c_str();
	return 0;
}

int Generics::createPositionGizmoX(const char **result, float heading, float x, float z) {
	_resultText = g_engine->getApp()->getDevControl()->createPositionGizmo();
	*result = _resultText.c_str();

	Position *position = Gk3Engine::getPositionByName(*result);
	if (!position) {
		warning("Generics::createPositionGizmoX(): the position '%s' does not exist", *result);
		return 0;
	}

	position->setPlacement(x, z, (float)(heading * 0.017453292));
	position->notifyObservers();
	return 0;
}

int Generics::setSceneViewport(int xPercent, int yPercent, int widthPercent, int heightPercent) {
	if ((uint32)xPercent > 100 || (uint32)yPercent > 100 || (uint32)widthPercent > 100 || (uint32)heightPercent > 100) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::setSceneViewport(): invalid parameter(s) sent to SetSceneViewport()");

		return 1;
	}

	double scaleX = (double)g_engine->getScreenWidth() * 0.0099999998;
	float scaleY = (float)((double)g_engine->getScreenHeight() * 0.0099999998);

	Rect rect;
	rect.left = (int32)(int64)((double)xPercent * scaleX);
	rect.top = (int32)(int64)((double)yPercent * (double)scaleY);
	rect.right = (int32)(int64)((double)widthPercent * scaleX + (double)rect.left);
	rect.bottom = (int32)(int64)((double)heightPercent * (double)scaleY + (double)rect.top);

	if (!g_engine->getCurrentScene()) {
		warning("Generics::setSceneViewport(): there is no current scene");
		return 1;
	}

	g_engine->getCurrentScene()->setRect(&rect);
	return 0;
}

int Generics::setCameraAngleGizmoShown(const char *cameraName, int shown) {
	if (!Gk3Engine::getCameraAngleByName(cameraName))
		return 1;

	DevControl *devControl = g_engine->getApp()->getDevControl();

	if ((uint8)shown)
		devControl->showCameraAngleGizmo(cameraName);
	else
		devControl->hideCameraAngleGizmo(cameraName);

	return 0;
}

int Generics::setConstructionShown(int shown) {
	DevControl *devControl = g_engine->getApp()->getDevControl();

	if ((uint8)shown)
		devControl->enterConstructionMode();
	else
		devControl->exitConstructionMode();

	return 0;
}

int Generics::setPositionGizmoShown(const char *positionName, int shown) {
	if (!Gk3Engine::getPositionByName(positionName))
		return 1;

	DevControl *devControl = g_engine->getApp()->getDevControl();

	if ((uint8)shown)
		devControl->showPositionGizmo(positionName);
	else
		devControl->hidePositionGizmo(positionName);

	return 0;
}

int Generics::setWalkerBoundaryGizmoShown(int shown) {
	DevControl *devControl = g_engine->getApp()->getDevControl();

	if ((uint8)shown)
		devControl->showWalkerBoundaryGizmo();
	else
		devControl->hideWalkerBoundaryGizmo();

	return 0;
}

int Generics::textInspectCameraGizmo(const char *cameraName) {
	if (!Gk3Engine::getCameraAngleByName(cameraName))
		return 1;

	DevControl *devControl = g_engine->getApp()->getDevControl();
	devControl->showCameraAngleGizmo(cameraName);
	devControl->createTextIndicator(devControl->findCameraAngleGizmo(cameraName));
	return 0;
}

int Generics::textInspectCameraGizmoX(const char *cameraName, int xPercent, int yPercent, int fontSize) {
	Font *font = Gk3Engine::getIndicatorFont(fontSize);
	if (!Gk3Engine::getCameraAngleByName(cameraName) || !font)
		return 1;

	if ((uint32)xPercent > 100 || (uint32)yPercent > 100) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::textInspectCameraGizmoX(): invalid parameter(s) sent to TextInspectCameraGizmoX()");

		return 1;
	}

	DevControl *devControl = g_engine->getApp()->getDevControl();
	devControl->showCameraAngleGizmo(cameraName);
	TextIndicator *indicator = devControl->createTextIndicator(devControl->findCameraAngleGizmo(cameraName));

	Rect rect;
	devControl->getClientRect(&rect);
	rect.left += (int32)(int64)((double)(rect.right - rect.left) * 0.0099999998 * (double)xPercent);
	rect.top += (int32)(int64)((double)yPercent * ((double)(rect.bottom - rect.top) * 0.0099999998));

	Point origin(rect.left, rect.top);
	indicator->moveTo(&origin);
	indicator->setFont(font);
	return 0;
}

int Generics::textInspectPositionGizmo(const char *positionName) {
	if (!Gk3Engine::getPositionByName(positionName))
		return 1;

	DevControl *devControl = g_engine->getApp()->getDevControl();
	devControl->showPositionGizmo(positionName);
	devControl->createTextIndicator(devControl->findPositionGizmo(positionName));
	return 0;
}

int Generics::textInspectPositionGizmoX(const char *positionName, int xPercent, int yPercent, int fontSize) {
	Font *font = Gk3Engine::getIndicatorFont(fontSize);
	if (!Gk3Engine::getPositionByName(positionName) || !font)
		return 1;

	if ((uint32)xPercent > 100 || (uint32)yPercent > 100) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::textInspectPositionGizmoX(): invalid parameter(s) sent to TextInspectPositionGizmoX()");

		return 1;
	}

	DevControl *devControl = g_engine->getApp()->getDevControl();
	devControl->showPositionGizmo(positionName);
	TextIndicator *indicator = devControl->createTextIndicator(devControl->findPositionGizmo(positionName));

	Rect rect;
	devControl->getClientRect(&rect);
	rect.left += (int32)(int64)((double)(rect.right - rect.left) * 0.0099999998 * (double)xPercent);
	rect.top += (int32)(int64)((double)yPercent * ((double)(rect.bottom - rect.top) * 0.0099999998));

	Point origin(rect.left, rect.top);
	indicator->moveTo(&origin);
	indicator->setFont(font);
	return 0;
}

int Generics::viewportInspectCameraGizmo(const char *cameraName) {
	if (!Gk3Engine::getCameraAngleByName(cameraName))
		return 1;

	DevControl *devControl = g_engine->getApp()->getDevControl();
	devControl->showCameraAngleGizmo(cameraName);
	devControl->createViewportIndicator(devControl->findCameraAngleGizmo(cameraName));
	return 0;
}

int Generics::viewportInspectCameraGizmoX(const char *cameraName, int xPercent, int yPercent, int widthPercent, int heightPercent) {
	if (!Gk3Engine::getCameraAngleByName(cameraName))
		return 1;

	if ((uint32)xPercent > 100 || (uint32)yPercent > 100 || (uint32)widthPercent > 100 || (uint32)heightPercent > 100) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::viewportInspectCameraGizmoX(): invalid parameter(s) sent to ViewportInspectCameraGizmoX()");

		return 1;
	}

	DevControl *devControl = g_engine->getApp()->getDevControl();
	devControl->showCameraAngleGizmo(cameraName);
	Control *indicator = devControl->createViewportIndicator(devControl->findCameraAngleGizmo(cameraName));

	Rect rect;
	devControl->getClientRect(&rect);

	double scaleX = (double)(rect.right - rect.left) * 0.0099999998;
	float scaleY = (float)((double)(rect.bottom - rect.top) * 0.0099999998);
	rect.left += (int32)(int64)((double)xPercent * scaleX);
	rect.top += (int32)(int64)((double)yPercent * (double)scaleY);
	rect.right = (int32)(int64)((double)widthPercent * scaleX + (double)rect.left);
	rect.bottom = (int32)(int64)((double)heightPercent * (double)scaleY + (double)rect.top);
	indicator->setRect(&rect);
	return 0;
}

int Generics::addTemplate(const char *templateName, const char *expandedText, int removeTemplate) {
	if (!Gk3Engine::checkTemplateName(templateName))
		return 1;

	g_engine->getApp()->getDebugMgr()->addTemplate(templateName, expandedText, removeTemplate != 0);
	return 0;
}

int Generics::alias(const char *aliasName, const char *sheepCommand) {
	if (!Gk3Engine::checkAliasName(aliasName))
		return 1;

	if (g_engine->getApp()->getDebugMgr()->addAlias(aliasName, sheepCommand))
		return 0;

	if (Gk3Engine::isDeveloperMode())
		warning("Generics::alias(): alias '%s' ('%s') has invalid syntax. Alias registration request ignored", aliasName, sheepCommand);

	return 1;
}

int Generics::bindDebugKey(const char *keyName, const char *sheepCommand) {
	int key = Gk3Engine::getKeyByName(keyName);
	if (!key)
		return 1;

	if (g_engine->getApp()->getDebugMgr()->bindDebugKey((char)key, sheepCommand))
		return 0;

	if (Gk3Engine::isDeveloperMode())
		warning("Generics::bindDebugKey(): debug key binding for '%s' ('%s') has invalid syntax. Binding request ignored", keyName, sheepCommand);

	return 1;
}

int Generics::blit(const char *bitmapName, int x, int y, int blitFunc, float srcFactor, float dstFactor) {
	Point position(x, y);
	int sprite = g_engine->getSprite(bitmapName, 0, 0);
	const Point *size = g_engine->getSpriteSize(sprite);

	Rect source(0, 0, size->x, size->y);
	BlitFx fx;
	fx.function = blitFunc;
	fx.srcOpacity = srcFactor;
	fx.dstOpacity = dstFactor;

	g_engine->blitSprite(g_engine->getPrimarySprite(), g_engine->getSprite(bitmapName, 0, 0), &position, &source, &fx);

	position.x += g_engine->getWindowOrigin()->x;
	position.y += g_engine->getWindowOrigin()->y;
	g_engine->blitSprite(g_engine->getSecondarySprite(), g_engine->getSprite(bitmapName, 0, 0), &position, &source, &fx);
	return 0;
}

int Generics::clearConsole() {
	g_engine->getApp()->getDebugMgr()->clearConsole();
	return 0;
}

int Generics::clearConsoleBuffer() {
	g_engine->getApp()->getDebugMgr()->clearConsoleBuffer();
	return 0;
}

int Generics::clearDebugFlag(const char *flagName) {
	int debugMgrFlag;
	uint32 engineFlag;
	int crtFlag;
	bool flushCache;
	bool restart;

	if (!Gk3Engine::parseDebugFlag(flagName, &debugMgrFlag, &engineFlag, &crtFlag, &flushCache, &restart))
		return 1;

	if (debugMgrFlag == -1) {
		if (engineFlag && (engineFlag & g_engine->getEngineFlags()) != 0) {
			g_engine->setEngineFlags(g_engine->getEngineFlags() & ~engineFlag);

			if (flushCache)
				GSceneSW::flushSurfaceCache();

			if (restart)
				g_engine->onSceneChanged(0);
		}
	} else {
		g_engine->getApp()->getDebugMgr()->clearFlag(debugMgrFlag);
	}

	return 0;
}

int Generics::dumpActionManager() {
	int status = 1;

	if (Gk3Engine::hasActionMgr()) {
		status = 0;
		ReportScope scope(__FILE__, __LINE__, 7, nullptr);
		scope.print("Dumping Action Manager...\n\n");
		g_engine->getApp()->getActionMgr()->dumpState(&scope);
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Generics::dumpActionManager(): cannot dump action manager - action manager does not exist");
	}

	return status;
}

int Generics::dumpDebugFlags() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);
	scope.print("Dumping debug flags...\n\n");

	for (int flag = -1; flag <= 32; flag++) {
		if (Gk3Engine::isValidDebugFlag(flag) && flag != -1)
			scope.print("flag \"%s\" is %s\n", Gk3Engine::debugFlagToString(flag), Gk3Engine::boolToTrueFalse(g_engine->getApp()->getDebugMgr()->getFlag(flag)));
	}

	int count = Gk3Engine::getDebugFlagCount();
	for (int i = 0; i < count; i++) {
		uint32 mask = Gk3Engine::flagMask(i);
		Common::String text = Gk3Engine::debugFlagsToString(mask);
		scope.print("flag \"%s\" is %s\n", text.c_str(), Gk3Engine::boolToTrueFalse((mask & g_engine->getEngineFlags()) != 0));
	}

	return 0;
}

int Generics::dumpFile(const char *fileName) {
	FileMgr *fileMgr = g_engine->getFileMgr();
	int handleSlot = 0;
	int fileHandle = *fileMgr->open(&handleSlot, fileName, 1);
	if (fileHandle) {
		ReportScope scope(__FILE__, __LINE__, 7, nullptr);
		scope.print("Dumping file '%s'...\n\n", fileName);

		char text[500];

		while (fileMgr->readLine(fileHandle, text, 500))
			scope.writeRaw(text, -1);

		scope.writeRaw("\n\n", -1);
		fileMgr->close(fileHandle);
		return 0;
	}

	char buffer[260];

	if (fileMgr->findResourcePath(fileName, buffer, 260)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::dumpFile(): unable to open file '%s'", buffer[0] ? buffer : fileName);
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Generics::dumpFile(): unable to find file '%s'", fileName);
	}

	return 1;
}

int Generics::dumpFileMgr() {
	g_engine->getFileMgr()->dump();
	return 0;
}

int Generics::dumpFileSysTracker() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);
	Gk3Engine::dumpFileSystemTrackerCommand(&scope);
	return 0;
}

int Generics::dumpRttiClass(const char *className) {
	ClassInfo *classInfo = Gk3Engine::getClassInfoByName(className);
	if (!classInfo)
		return 1;

	ReportScope scope(__FILE__, __LINE__, 7, nullptr);
	scope.print("Dumping instance serials for RTTI class '%s'...\n\n", classInfo->getName());

	InstanceMap *instances = classInfo->getInstanceMap();
	for (InstanceMap::iterator it = instances->begin(); it != instances->end(); ++it) {
		scope.print("serial=%5d, creation=%10s", it->second.instanceSerial, Gk3Engine::getCreationModeName(it->second.kind));
		scope.print("\n");
	}

	return 0;
}

int Generics::dumpRttiInstance(const char *className, int instanceId) {
	ClassInfo *classInfo = Gk3Engine::getClassInfoByName(className);
	if (!classInfo)
		return 1;

	void *instance = Gk3Engine::getInstanceBySerial(classInfo, instanceId);
	if (!instance)
		return 1;

	ReportScope scope(__FILE__, __LINE__, 7, nullptr);
	scope.print("Dumping instance info for serial ID %d of RTTI class '%s'...\n\n", instanceId, classInfo->getName());

	InstanceRecord *record = classInfo->findInstanceRecord(instance);
	scope.print("serial=%d, creation=%s", record->instanceSerial, Gk3Engine::getCreationModeName(record->kind));
	scope.print("\n\n");

	PersistDumpWriter writer(&scope);
	writer.enterState2(classInfo->getName());
	bool wroteData = false;

	if (classInfo->getPersistStatics()) {
		scope.print("--*-- static data --*--\n");
		classInfo->getPersistStatics()(&writer);
		wroteData = true;
	}

	writer.enterState3(0);

	if (classInfo->getPersistCallback()) {
		scope.print("--*-- instance data --*--\n");
		classInfo->getPersistCallback()(instance, &writer, classInfo->getVersion());
		wroteData = true;
	}

	writer.leaveState3();
	writer.leaveState2();

	if (wroteData)
		scope.print("--*-- end of xfer data --*--\n");
	else
		scope.print("<< Class has no xferable data >>\n");

	return 0;
}

int Generics::dumpUIStates() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);
	scope.print("Dumping UI States...\n\n");
	g_engine->getApp()->getInterfaceMgr()->dumpInputState(&scope);
	return 0;
}

int Generics::dumpPathFileMap() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);
	scope.print("Dumping path file manager's map...\n\n");
	g_engine->dumpPathFiles(&scope);
	return 0;
}

int Generics::dumpUsedPaths() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);
	scope.print("Dumping path file manager's used paths...\n\n");
	g_engine->dumpPaths(&scope);
	return 0;
}

int Generics::dumpUsedFiles() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);
	scope.print("Dumping path file manager's used files...\n\n");
	g_engine->dumpPathFilesNonEmpty(&scope);
	return 0;
}

int Generics::getDebugFlag(int *result, const char *flagName) {
	int status = 1;
	int debugMgrFlag;
	uint32 engineFlag;
	int crtFlag;
	*result = 0;

	if (Gk3Engine::parseDebugFlag(flagName, &debugMgrFlag, &engineFlag, &crtFlag, nullptr, nullptr)) {
		bool value;

		if (debugMgrFlag == -1) {
			if (!engineFlag) {
				status = 0;
				value = false;
			} else {
				value = (engineFlag & g_engine->getEngineFlags()) != 0;
				*result = value;
				status = 0;
			}
		} else {
			value = g_engine->getApp()->getDebugMgr()->getFlag(debugMgrFlag);
			*result = value;
			status = 0;
		}
	}

	if (*result)
		*result = 1;

	return status;
}

int Generics::getTimeMultiplier(float *result) {
	*result = (float)g_engine->getTimeMultiplier();
	return 0;
}

int Generics::insertConsole(const char *command) {
	if (*command)
		g_engine->getApp()->getDebugMgr()->insertIntoConsole(command);

	return 0;
}

int Generics::setConsoleOpen(int opened) {
	g_engine->getApp()->getDebugMgr()->setConsoleVisible(opened != 0, 0);
	return 0;
}

int Generics::playCommand(const char *sheepCommand) {
	return g_engine->getApp()->getActionMgr()->playSheepScript(sheepCommand, false, nullptr) == 0;
}

} // End of namespace Gk3
