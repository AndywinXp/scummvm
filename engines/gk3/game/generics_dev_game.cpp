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

#include "common/file.h"
#include "common/stablemap.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/callback_mgr.h"
#include "gk3/base/generic_timer.h"
#include "gk3/base/notify.h"
#include "gk3/base/point.h"
#include "gk3/config/g_config_file.h"
#include "gk3/config/string_less_no_case.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/dev/dev_control.h"
#include "gk3/dev/report_mgr.h"
#include "gk3/dev/report_scope.h"
#include "gk3/dev/report_stream.h"
#include "gk3/dev/text_indicator.h"
#include "gk3/dev/viewport_indicator.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/camera_angle.h"
#include "gk3/game/camera_angle_mgr.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/game/driving_follow_opener.h"
#include "gk3/game/fingerprint_layer.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/game/layer_closer.h"
#include "gk3/game/noun_list.h"
#include "gk3/game/position.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/score_mgr.h"
#include "gk3/game/stage.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/game/verb_table.h"
#include "gk3/graphics/blit_fx.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/g_scene_sw.h"
#include "gk3/interface/app.h"
#include "gk3/interface/close_up_layer.h"
#include "gk3/interface/control.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/lsr_layer.h"
#include "gk3/interface/plate.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist_dump_writer.h"
#include "gk3/resources/barn_file_mgr.h"
#include "gk3/resources/path_file_mgr.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/sheep/s_object.h"
#include "gk3/sheep/s_object_data.h"
#include "gk3/sheep/sheep_code_cursor.h"
#include "gk3/sheep/sheep_dump_callback.h"
#include "gk3/sheep/sheep_engine.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/sidney_search_screen.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

static const char *const kBackgroundThreadNameSuffix = "_Background$";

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

int Generics::qaReport() {
	App *app = g_engine->getApp();

	g_engine->getSoundMgr()->playSound2D(1, "flush", 100.0f, false, 1000, nullptr);

	Common::String screenShotPath = Gk3Engine::makeScreenShotPath();
	if (!screenShotPath.empty())
		screenShotX(false, screenShotPath.c_str());

	Common::String dumpPath = Gk3Engine::makeUniqueFilePath("dump_", ".log", 0, 1000);
	if (!dumpPath.empty()) {
		ReportStream *stream = app->getReportMgr()->getStream(7);
		bool outputWasOn = (stream->getOutput() & 1) == 1;
		bool hadFileFlag = (stream->getOutput() & 0x10) == 16;
		Common::String oldFilename = stream->getFilename();

		if (!outputWasOn)
			stream->setOutput(stream->getOutput() | 1);

		if (hadFileFlag)
			stream->setOutput(stream->getOutput() & ~0x10u);

		stream->setFilename(dumpPath.c_str());

		ReportScope scope(__FILE__, __LINE__, 7, nullptr);

		scope.print("\n\n--- QAReport() dump BEGIN ---\n\n");
		dumpBuildInfo();
		scope.print("\n\n");
		dumpDriverInfo();
		scope.print("\n\n");
		dumpLayerStack();
		scope.print("\n\n");
		dumpAnimator();
		scope.print("\n\n");
		dumpCamera();
		scope.print("\n\n");
		dumpCameraAngles();
		scope.print("\n\n");
		dumpActionManager();
		scope.print("\n\n");
		dumpDebugFlags();
		scope.print("\n\nDumping file mgr...\n\n");
		dumpFileMgr();
		scope.print("\n\nDumping file sys tracker...\n\n");
		dumpFileSysTracker();
		scope.print("\n\n");
		dumpUIStates();
		scope.print("\n\n");
		dumpUsedPaths();
		scope.print("\n\nDumping Sheep engine...\n\n");
		app->getSheepEngine()->dumpState(&scope);
		scope.print("\n\nDumping executable journal...\n\n");
		Gk3Engine::reportExecutableJournal(&scope);
		scope.print("\n\n");

		Scene *scene = g_engine->getCurrentScene();
		if (scene) {
			const StdDeque<Actor *> &actors = scene->getSceneData()->getActors();
			for (uint32 i = 0; i < actors.size(); i++) {
				scope.print("Dumping actor %s...\n\n", actors[i]->getName());
				actors[i]->dumpWalker(&scope);
			}
		} else {
			scope.print("\n--- No current scene ---\n\n");
		}

		stream->setFilename(oldFilename.c_str());

		if (!outputWasOn)
			stream->setOutput(stream->getOutput() & ~1u);

		if (hadFileFlag)
			stream->setOutput(stream->getOutput() | 0x10);

		scope.print("\n\n--- QAReport() dump END ---\n\n");
	}

	Common::String savePath = Gk3Engine::makeSaveGamePath();
	if (!savePath.empty()) {
		Common::String description = "QAReport() dump file [" + savePath + "]";

		saveGameText(savePath.c_str(), description.c_str());
	}

	if (Gk3Engine::isDeveloperMode())
		warning("Reports have been dumped. Screen shot is at '%s', system dump is at '%s', and the save game is at '%s'", screenShotPath.c_str(), dumpPath.c_str(), savePath.c_str());

	return 0;
}

int Generics::removeTemplate(const char *templateName) {
	if (Gk3Engine::checkTemplateName(templateName)) {
		g_engine->getApp()->getDebugMgr()->removeTemplate(templateName);
		return 0;
	}

	return 1;
}

int Generics::setConsole(const char *command) {
	clearConsole();
	insertConsole(command);
	return 0;
}

int Generics::setDebugFlag(const char *flagName) {
	int debugMgrFlag;
	uint32 engineFlag;
	int crtFlag;
	bool flushSurfaceCache;
	bool refresh;

	if (Gk3Engine::parseDebugFlag(flagName, &debugMgrFlag, &engineFlag, &crtFlag, &flushSurfaceCache, &refresh)) {
		if (debugMgrFlag == -1) {
			if (engineFlag && (engineFlag & g_engine->getEngineFlags()) == 0) {
				g_engine->setEngineFlags(g_engine->getEngineFlags() | engineFlag);

				if (flushSurfaceCache)
					GSceneSW::flushSurfaceCache();

				if (refresh)
					g_engine->onSceneChanged(0);
			}
		} else {
			g_engine->getApp()->getDebugMgr()->setFlag(debugMgrFlag, true);
		}

		return 0;
	}

	return 1;
}

int Generics::setForceNativeLocal(int set) {
	BarnFileMgr *barnFileMgr = g_engine->getBarnFileMgr();
	if (barnFileMgr)
		barnFileMgr->setForceNativeLocal(set != 0);

	return 0;
}

int Generics::setFullReadOnOpen(int mgr, int set) {
	if (mgr == 0 || mgr == 2) {
		PathFileMgr *pathMgr = mgr == 0 ? g_engine->getCustomPathMgr() : g_engine->getDefaultPathMgr();
		if (pathMgr)
			pathMgr->setCopyToMemory(set != 0);

		return 0;
	}

	if (mgr != 1) {
		if (Gk3Engine::isDeveloperMode())
			warning("Error: mgr %d is not valid, must be 0, 1, or 2", mgr);

		return 1;
	}

	BarnFileMgr *barnFileMgr = g_engine->getBarnFileMgr();
	if (barnFileMgr)
		barnFileMgr->setEagerDecode(set != 0);

	return 0;
}

int Generics::setTimeMultiplier(float multiplier) {
	if (!(multiplier > 0.0f)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Multiplier must be greater than 0.0 (value of %.2f is invalid)", multiplier);

		return 1;
	}

	g_engine->setTimeMultiplier(multiplier);
	return 0;
}

int Generics::toggleConsole() {
	g_engine->getApp()->getDebugMgr()->toggleConsole(false);
	return 0;
}

int Generics::toggleDebugFlag(const char *flagName) {
	int debugMgrFlag;
	uint32 engineFlag;
	int crtFlag;
	bool flushSurfaceCache;
	bool refresh;

	if (Gk3Engine::parseDebugFlag(flagName, &debugMgrFlag, &engineFlag, &crtFlag, &flushSurfaceCache, &refresh)) {
		if (debugMgrFlag == -1) {
			if (engineFlag) {
				if ((engineFlag & g_engine->getEngineFlags()) != 0)
					g_engine->setEngineFlags(g_engine->getEngineFlags() & ~engineFlag);
				else
					g_engine->setEngineFlags(g_engine->getEngineFlags() | engineFlag);

				if (flushSurfaceCache)
					GSceneSW::flushSurfaceCache();

				if (refresh)
					g_engine->onSceneChanged(0);
			}
		} else {
			DebugMgr *debugMgr = g_engine->getApp()->getDebugMgr();

			debugMgr->setFlag(debugMgrFlag, !debugMgr->getFlag(debugMgrFlag));
		}

		return 0;
	}

	return 1;
}

int Generics::unalias(const char *aliasName) {
	if (Gk3Engine::checkAliasName(aliasName)) {
		g_engine->getApp()->getDebugMgr()->removeAlias(aliasName);
		return 0;
	}

	return 1;
}

int Generics::unbindDebugKey(const char *keyName) {
	int key = Gk3Engine::getKeyByName(keyName);
	if (key) {
		g_engine->getApp()->getDebugMgr()->unbindDebugKey(key);
		return 0;
	}

	return 1;
}

int Generics::uuDecode(const char *inFile, const char *inSection, const char *outFile) {
	int result = 1;
	GConfigFile config(inFile);
	if (config.load(nullptr)) {
		Common::DumpFile output;

		if (output.open(Common::Path(outFile))) {
			config.setSection(inSection);

			bool first = true;
			bool found = false;
			GConfigEntry *iterator = nullptr;

			while (true) {
				const char *key = first ? config.getFirstKey(&iterator) : GConfigFile::getNextKey(&iterator);
				if (!key)
					break;

				first = false;
				found = true;

				byte buffer[100];
				int32 length = (int32)strlen(key);
				if (length > (int32)sizeof(buffer)) {
					warning("Generics::uuDecode(): the encoded line is longer than %d bytes", (int)sizeof(buffer));
					length = sizeof(buffer);
				}

				int32 decoded = Gk3Engine::base64Decode(key, buffer, length);

				output.write(buffer, decoded);
			}

			if (found)
				result = 0;
			else if (Gk3Engine::isDeveloperMode())
				warning("Error: nothing in section '%s' or it didn't exist...", inSection);
		} else if (Gk3Engine::isDeveloperMode()) {
			warning("Unable to create file '%s'", outFile);
		}
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Unable to open file '%s'", inFile);
	}

	return result;
}

int Generics::dumpActiveSheepObjects() {
	CallbackMgr *callbackMgr = g_engine->getApp()->getCallbackMgr();
	Notify notify(callbackMgr->getHandle(), callbackMgr->addCallback(new SheepDumpCallback(0)));

	g_engine->postNotify(&notify);
	return 0;
}

int Generics::dumpActiveSheepThreads() {
	CallbackMgr *callbackMgr = g_engine->getApp()->getCallbackMgr();
	Notify notify(callbackMgr->getHandle(), callbackMgr->addCallback(new SheepDumpCallback(1)));

	g_engine->postNotify(&notify);
	return 0;
}

int Generics::dumpSheepEngine() {
	CallbackMgr *callbackMgr = g_engine->getApp()->getCallbackMgr();
	Notify notify(callbackMgr->getHandle(), callbackMgr->addCallback(new SheepDumpCallback(2)));

	g_engine->postNotify(&notify);
	return 0;
}

int Generics::dumpCommands() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);

	scope.print("Dumping commands...\n\n");
	g_engine->getApp()->getSheepEngine()->dumpCommands(&scope);
	return 0;
}

int Generics::dumpRawSheep(const char *sheepName) {
	int result = 1;
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);
	int sheep = Gk3Engine::loadSheepFile(sheepName);
	if (sheep != kInvalidSheepHandle) {
		Common::String text;

		scope.print("Dumping sheep '%s'...\n\n", sheepName);
		g_engine->getApp()->getSheepEngine()->getSheep(sheep)->getData()->dump(&text);
		scope.writeRaw(text.c_str(), text.size());
		result = 0;
	}

	return result;
}

int Generics::findCommand(const char *commandGuess) {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);

	scope.print("Finding commands like '%s'...\n", commandGuess);
	g_engine->getApp()->getSheepEngine()->dumpCommandsMatching(commandGuess, &scope);
	return 0;
}

int Generics::findHelp(const char *helpGuess) {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);

	scope.print("Finding commands with '%s' for help...\n", helpGuess);
	g_engine->getApp()->getSheepEngine()->dumpCommandsMatching(helpGuess, &scope);
	return 0;
}

int Generics::helpCommand(const char *commandName) {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);

	g_engine->getApp()->getSheepEngine()->dumpCommandHelp(commandName, &scope);
	return 0;
}

int Generics::helpConsole() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);

	scope.writeRaw(
		"** Help for using the console **\n"
		"\n"
		"COMMAND LINE: The command line accepts common Windows editing keys. Try LEFT and RIGHT to move the cursor a character at a time, CTRL-LEFT and CTRL-RIGHT to move the cursor a word at a time, HOME and END to move to the beginning or end of the line. CTRL-C, CTRL-X, CTRL-V will copy, cut, and paste the entire line, respectively. The UP and DOWN keys will scroll backwards and forwards through the command history. The mouse pointer can also be used to place the cursor.\n"
		"\n"
		"SHEEP COMMANDS: You can type Sheep commands into the command line just by entering them and hitting ENTER. To enter an entire Sheep script into the console, prefix it with the '#' character. For a list of all available Sheep functions, type DumpCommands() and hit ENTER. To find a specific command, use the FindCommand() function. To find a specific command by searching the help for functions, use the FindHelp() function. To get help on a particular command, use the HelpCommand() function. To have the console fill out a Sheep function call with some default parameters for you, type the name of the function and then hit SPACE, then fill in the parameters.\n"
		"\n"
		"CONSOLE WINDOW MOTION: To move the entire console up and down, hold down the ALT key and then press the UP, DOWN, HOME, END, PAGEUP, or PAGEDOWN keys.\n"
		"\n"
		"CONSOLE SCROLLBACK TEXT: To scroll through the text in the console, hold down the CTRL key and then press the UP, DOWN, HOME, END, PAGEUP, or PAGEDOWN keys. Use the I-bar mouse pointer to drag and select text, which can be copied to the clipboard with the CTRL-ALT-C key combination.\n"
		"\n"
		"** Hold down the CTRL key and hit the UP key to see the above text **\n",
		-1);
	return 0;
}

int Generics::dumpCaseCode() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);

	scope.print("Dumping case evaluation logic...\n\n");
	g_engine->getApp()->getFlagMgr()->printCaseLogic(&scope);
	return 0;
}

int Generics::dumpFlags() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);

	scope.print("Dumping game flags...\n\n");

	for (int flag = -1; flag <= 185; flag++) {
		if (Gk3Engine::isValidFlag(flag) && flag != -1)
			scope.print("flag \"%s\" is %s\n", Gk3Engine::getFlagName(flag), Gk3Engine::toString(g_engine->getApp()->getFlagMgr()->isFlagSet(flag)));
	}

	return 0;
}

int Generics::dumpNouns() {
	int result = 1;
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);
	Common::StableMap<Common::String, int, StringLessNoCase> names;

	scope.print("Dumping current nouns...\n\n");

	NounList *nounList = g_engine->getApp()->getActionMgr()->getTopNounList();
	if (nounList) {
		nounList->resetCursor();

		for (int32 count = nounList->getCount(); count > 0; count--) {
			Common::String name = Gk3Engine::nounToString(nounList->getCurrentNounId());
			if (names.find(name) == names.end())
				names[name] = 0;

			nounList->nextNoun();
		}

		for (Common::StableMap<Common::String, int, StringLessNoCase>::iterator it = names.begin(); it != names.end(); ++it)
			scope.print("%s\n", it->first.c_str());

		result = 0;
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Error: no noun list found!");
	}

	return result;
}

int Generics::execNounVerbFiles(const char *nounFile, const char *verbFile) {
	if (g_engine->getFileMgr()->fileExists(nounFile) && g_engine->getFileMgr()->fileExists(verbFile))
		return !g_engine->getApp()->getActionMgr()->loadTriggerLists(nounFile, verbFile);

	if (Gk3Engine::isDeveloperMode())
		warning("Error: unable to load noun and verb files: %s, %s", nounFile, verbFile);

	return 1;
}

int Generics::addStreamContent(const char *streamName, const char *content) {
	ReportStream *stream = Gk3Engine::getReportStreamByName(streamName);
	if (stream) {
		uint32 mask = Gk3Engine::getStreamContentByName(content);
		if (mask) {
			stream->setContent(stream->getContent() | mask);
			return 0;
		}
	}

	return 1;
}

int Generics::addStreamOutput(const char *streamName, const char *output) {
	ReportStream *stream = Gk3Engine::getReportStreamByName(streamName);
	if (stream) {
		uint32 mask = Gk3Engine::getStreamOutputByName(output);
		if (mask) {
			stream->setOutput(mask | stream->getOutput());
			return 0;
		}
	}

	return 1;
}

int Generics::clearStreamContent(const char *streamName) {
	ReportStream *stream = Gk3Engine::getReportStreamByName(streamName);
	if (stream) {
		stream->setContent(0);
		return 0;
	}

	return 1;
}

int Generics::clearStreamOutput(const char *streamName) {
	ReportStream *stream = Gk3Engine::getReportStreamByName(streamName);
	if (stream) {
		stream->setOutput(0);
		return 0;
	}

	return 1;
}

int Generics::disableStream(const char *streamName) {
	ReportStream *stream = Gk3Engine::getReportStreamByName(streamName);
	if (stream) {
		stream->setEnabled(false);
		return 0;
	}

	return 1;
}

int Generics::enableStream(const char *streamName) {
	ReportStream *stream = Gk3Engine::getReportStreamByName(streamName);
	if (stream) {
		stream->setEnabled(true);
		return 0;
	}

	return 1;
}

int Generics::removeStreamContent(const char *streamName, const char *content) {
	ReportStream *stream = Gk3Engine::getReportStreamByName(streamName);
	if (stream) {
		uint32 mask = Gk3Engine::getStreamContentByName(content);
		if (mask) {
			stream->setContent(stream->getContent() & ~mask);
			return 0;
		}
	}

	return 1;
}

int Generics::removeStreamOutput(const char *streamName, const char *output) {
	ReportStream *stream = Gk3Engine::getReportStreamByName(streamName);
	if (stream) {
		uint32 mask = Gk3Engine::getStreamOutputByName(output);
		if (mask) {
			stream->setOutput(~mask & stream->getOutput());
			return 0;
		}
	}

	return 1;
}

int Generics::setStreamAction(const char *streamName, const char *action) {
	ReportStream *stream = Gk3Engine::getReportStreamByName(streamName);
	if (stream) {
		int actionId = Gk3Engine::getStreamActionByName(action);
		if (actionId != -1) {
			stream->setAction(actionId);
			return 0;
		}
	}

	return 1;
}

int Generics::setStreamFilename(const char *streamName, const char *filename) {
	ReportStream *stream = Gk3Engine::getReportStreamByName(streamName);
	if (stream) {
		stream->setFilename(filename);
		return 0;
	}

	return 1;
}

int Generics::setStreamFileTruncate(const char *streamName, int truncate) {
	ReportStream *stream = Gk3Engine::getReportStreamByName(streamName);
	if (stream) {
		stream->setFileTruncate(truncate != 0);
		return 0;
	}

	return 1;
}

int Generics::setReportGraphShown(const char *graphType, int shown) {
	int graph = Gk3Engine::getReportGraphByName(graphType);
	if (graph != -1) {
		g_engine->getApp()->getReportMgr()->setGraphShown(graph, shown != 0);
		return 0;
	}

	return 1;
}

int Generics::playSheep(const char *sheepFileName, const char *functionName) {
	return !g_engine->getApp()->getActionMgr()->playSheepFunction(sheepFileName, functionName, false, nullptr);
}

int Generics::call(int preload, const Notify *wait, SheepCodeCursor *thread, const char *functionName) {
	return callSheep(preload, wait, thread->getSheep()->getData()->getName().c_str(), functionName, nullptr);
}

int Generics::callDefaultSheep(int preload, const Notify *wait, const char *sheepFileName) {
	return callSheep(preload, wait, sheepFileName, nullptr, nullptr);
}

int Generics::callGlobal(int preload, const Notify *wait, SheepCodeCursor *thread, const char *functionName) {
	return callGlobalSheep(preload, wait, thread->getSheep()->getData()->getName().c_str(), functionName);
}

int Generics::callGlobalSheep(int preload, const Notify *wait, const char *sheepFileName, const char *functionName) {
	return callSheep(preload, wait, sheepFileName, functionName, Gk3Engine::getInterfaceMgr()->getPausingGlobalLayer());
}

int Generics::callIndexedSheep(int preload, const Notify *wait, const char *sheepFileName, int sheepIndex, const char *functionName) {
	Common::String indexedName = Common::String::format("%s%d", sheepFileName, sheepIndex);
	return callSheep(preload, wait, indexedName.c_str(), functionName, nullptr);
}

int Generics::callSheep(int preload, const Notify *wait, const char *sheepFileName, const char *functionName, ParentControl *attachTarget) {
	int result = 1;
	int sheep = Gk3Engine::loadSheepFile(sheepFileName);
	if (sheep == kInvalidSheepHandle)
		return result;

	Common::String function;
	const char *name = functionName;

	if (functionName && *functionName) {
		function = functionName;
		if (function.lastChar() != '$')
			function += '$';

		name = function.c_str();
	}

	SheepEngine *sheepEngine = g_engine->getApp()->getSheepEngine();
	bool started;

	if (preload)
		started = sheepEngine->preloadFunction(sheep, name);
	else
		started = sheepEngine->runFunction(sheep, name, wait, attachTarget) != kInvalidSheepHandle;

	if (started) {
		result = 0;
	} else if (Gk3Engine::isDeveloperMode()) {
		if (function.empty()) {
			if (name)
				function = name;
			else
				function = "<default>";
		}

		if (!sheepEngine->hasFunction(sheep, name))
			warning("There is no sheep function '%s' in file '%s.shp'", function.c_str(), sheepFileName);
		else
			warning("Unable to execute sheep function '%s' in file '%s.shp' because there were one or more errors given by the sheep engine while attempting to run it", function.c_str(), sheepFileName);
	}

	return result;
}

int Generics::compileSheep(const char *sheepFileName) {
	return Gk3Engine::loadSheepFile(sheepFileName) == kInvalidSheepHandle;
}

int Generics::execCommand(int preload, const Notify *wait, const char *sheepCommand) {
	int result = 2;

	if (*sheepCommand) {
		SheepEngine *sheepEngine = g_engine->getApp()->getSheepEngine();
		bool ran;

		if (preload)
			ran = sheepEngine->runCommandOnce("Generics::ExecCommand", sheepCommand);
		else
			ran = sheepEngine->runCommand("Generics::ExecCommand", sheepCommand, wait, nullptr);

		if (ran)
			return 0;
	}

	return result;
}

int Generics::setSheepCachingEnabled(int enabled) {
	g_engine->getApp()->getSheepEngine()->setCachingEnabled(enabled != 0);
	return 0;
}

int Generics::nukeAllSheep() {
	g_engine->getApp()->getSheepEngine()->unloadAllSheep();

	if (Gk3Engine::isDeveloperMode())
		warning("all sheep nuked!");

	if (Gk3Engine::hasFlagMgr()) {
		if (Gk3Engine::isDeveloperMode())
			warning("rebuilding case evaluation logic...");

		g_engine->getApp()->getFlagMgr()->compileCaseLogic();
	}

	return 0;
}

int Generics::nukeSheep(const char *sheepName) {
	int result = 1;
	SheepEngine *sheepEngine = g_engine->getApp()->getSheepEngine();
	int sheep = sheepEngine->findSheepByName(sheepName);
	if (sheep == kInvalidSheepHandle) {
		if (Gk3Engine::isDeveloperMode())
			warning("Error: sheep file '%s.shp' not currently loaded", sheepName);
	} else {
		sheepEngine->forceUnloadSheep(sheep);
		result = 0;

		if (Gk3Engine::isDeveloperMode())
			warning("sheep file '%s.shp' nuked!", sheepName);
	}

	return result;
}

int Generics::addCaseLogic(const char *caseName, const char *logic) {
	int caseId = Gk3Engine::getCaseByName(caseName);
	if (caseId) {
		FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
		if (flagMgr->getSheepContext() != kInvalidSheepHandle) {
			if (Gk3Engine::isDeveloperMode())
				warning("Forcing a reset of the case logic...next time call ResetCases() first");

			flagMgr->freeCaseLogic();
		}

		if (flagMgr->addCaseLogic(caseId, logic))
			return 0;

		if (Gk3Engine::isDeveloperMode())
			warning("Unable to use case '%s' {%s} - there was an error when attempting to check its syntax", Gk3Engine::getCaseName(caseId), logic);
	}

	return 1;
}

int Generics::changeScore(const char *scoreValue) {
	g_engine->getApp()->getScoreMgr()->increaseScore(scoreValue);
	return 0;
}

int Generics::checkCase(int *out, const char *noun, const char *verb, const char *caseName) {
	int result = 1;
	*out = 0;

	int nounId = Gk3Engine::getNounByName(noun);
	if (nounId) {
		int verbId = Gk3Engine::getVerbByName(verb);
		if (verbId) {
			int caseId = Gk3Engine::getCaseByName(caseName);
			if (caseId) {
				result = 0;
				*out = g_engine->getApp()->getFlagMgr()->evaluateCase(nounId, verbId, caseId);
			}
		}
	}

	return result;
}

int Generics::clearFlag(const char *flagName) {
	int flag = Gk3Engine::getFlagByName(flagName);
	if (flag != -1) {
		g_engine->getApp()->getFlagMgr()->setFlagFalse(flag);
		return 0;
	}

	return 1;
}

int Generics::commitCaseLogic() {
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
	if (flagMgr->getSheepContext() == kInvalidSheepHandle) {
		flagMgr->freeCaseLogic();
		return 0;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("Error: case logic is already committed. Ignoring request");

	return 1;
}

int Generics::getChatCount(int *out, const char *noun) {
	*out = 0;

	int nounId = Gk3Engine::getNounByName(noun);
	if (nounId) {
		*out = g_engine->getApp()->getFlagMgr()->getChatCount(nounId);
		return 0;
	}

	return 1;
}

int Generics::getChatCountInt(int *out, int nounEnum) {
	*out = 0;

	if (Gk3Engine::isValidNoun(nounEnum)) {
		*out = g_engine->getApp()->getFlagMgr()->getChatCount(nounEnum);
		return 0;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("Error: '%d' is not a valid noun", nounEnum);

	return 1;
}

int Generics::getFlag(int *out, const char *flagName) {
	*out = 0;

	int flag = Gk3Engine::getFlagByName(flagName);
	if (flag != -1) {
		if (g_engine->getApp()->getFlagMgr()->isFlagSet(flag))
			*out = 1;

		return 0;
	}

	return 1;
}

int Generics::getFlagInt(int *out, int flagEnum) {
	*out = 0;

	if (Gk3Engine::isValidFlag(flagEnum)) {
		if (g_engine->getApp()->getFlagMgr()->isFlagSet(flagEnum))
			*out = 1;

		return 0;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("Error: '%d' is not a valid game flag", flagEnum);

	return 1;
}

int Generics::getGameVariableInt(int *out, const char *varName) {
	*out = 0;

	int var = Gk3Engine::getGameVariableByName(varName);
	if (var == -1)
		return 1;

	*out = g_engine->getApp()->getFlagMgr()->getGlobalIntVar(var);
	return 0;
}

int Generics::getNounVerbCount(int *out, const char *noun, const char *verb) {
	*out = 0;

	int nounId = Gk3Engine::getNounByName(noun);
	int verbId = Gk3Engine::getNonTopicVerbByName(verb);
	if (nounId && verbId) {
		*out = g_engine->getApp()->getFlagMgr()->getNounVerbCount(nounId, verbId);
		return 0;
	}

	return 1;
}

int Generics::getNounVerbCountInt(int *out, int nounEnum, int verbEnum) {
	*out = 0;

	if (Gk3Engine::isValidNoun(nounEnum)) {
		if (VerbTable::isValid(verbEnum)) {
			if (!VerbTable::isTopic(verbEnum))
				*out = g_engine->getApp()->getFlagMgr()->getNounVerbCount(nounEnum, verbEnum);

			return 0;
		}

		if (Gk3Engine::isDeveloperMode())
			warning("Error: '%d' is not a valid non-topic verb", verbEnum);
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Error: '%d' is not a valid noun", nounEnum);
	}

	return 1;
}

int Generics::getTopicCount(int *out, const char *noun, const char *verb) {
	*out = 0;

	int nounId = Gk3Engine::getNounByName(noun);
	int verbId = Gk3Engine::getTopicVerbByName(verb);
	if (nounId && verbId) {
		*out = g_engine->getApp()->getFlagMgr()->getTopicCount(nounId, verbId);
		return 0;
	}

	return 1;
}

int Generics::getTopicCountInt(int *out, int nounEnum, int verbEnum) {
	*out = 0;

	if (Gk3Engine::isValidNoun(nounEnum)) {
		if (VerbTable::isValid(verbEnum)) {
			if (VerbTable::isTopic(verbEnum))
				*out = g_engine->getApp()->getFlagMgr()->getTopicCount(nounEnum, verbEnum);

			return 0;
		}

		if (Gk3Engine::isDeveloperMode())
			warning("Error: '%d' is not a valid topic verb", verbEnum);
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Error: '%d' is not a valid noun", nounEnum);
	}

	return 1;
}

int Generics::hasTopicsLeft(int *out, const char *noun) {
	*out = 0;

	int nounId = Gk3Engine::getNounByName(noun);
	if (nounId) {
		if (Gk3Engine::nounHasTopicsLeft(nounId))
			*out = 1;

		return 0;
	}

	return 1;
}

int Generics::incGameVariableInt(const char *varName) {
	int var = Gk3Engine::getGameVariableByName(varName);
	if (var != -1) {
		FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();

		flagMgr->setGlobalIntVar(var, flagMgr->getGlobalIntVar(var) + 1);
		return 0;
	}

	return 1;
}

int Generics::incNounVerbCount(const char *noun, const char *verb) {
	int nounId = Gk3Engine::getNounByName(noun);
	int verbId = Gk3Engine::getNonTopicVerbByName(verb);
	if (nounId && verbId) {
		g_engine->getApp()->getFlagMgr()->incNounVerbCount(nounId, verbId);
		return 0;
	}

	return 1;
}

int Generics::increaseScore(int value) {
	if (Gk3Engine::isDeveloperMode())
		warning("Error: IncreaseScore(int value) is nolonger supported");

	return 1;
}

int Generics::getScore(int *out) {
	*out = g_engine->getApp()->getScoreMgr()->getGameScore();
	return 0;
}

int Generics::isCurrentLocation(int *out, const char *location) {
	*out = 0;

	int locationId = Gk3Engine::getLocationByName(location, true);
	if (locationId) {
		if (locationId == g_engine->getApp()->getStageMgr()->getCurrentLocation())
			*out = 1;

		return 0;
	}

	return 1;
}

int Generics::isCurrentTime(int *out, const char *gameTime) {
	*out = 0;

	int timeblock = Gk3Engine::getTimeblockByName(gameTime);
	if (timeblock) {
		if (timeblock == g_engine->getApp()->getStageMgr()->getCurrentTime())
			*out = 1;

		return 0;
	}

	return 1;
}

int Generics::resetCaseLogic() {
	g_engine->getApp()->getFlagMgr()->freeCaseLogic();
	return 0;
}

int Generics::resetGameData() {
	App *app = g_engine->getApp();

	app->getFlagMgr()->reset();
	app->getDialogueMgr()->clearLinesPlayed();
	app->getScoreMgr()->reset(false);
	return 0;
}

int Generics::setChatCount(const char *noun, uint32 count) {
	int nounId = Gk3Engine::getNounByName(noun);
	if (nounId) {
		if (count >= 0x100) {
			if (Gk3Engine::isDeveloperMode())
				warning("Error: invalid topic count of '%d' (must be >= 0 and <= 255)", (int)count);
		} else {
			g_engine->getApp()->getFlagMgr()->setChatCount(nounId, count);
			return 0;
		}
	}

	return 1;
}

int Generics::setFlag(const char *flagName) {
	int flag = Gk3Engine::getFlagByName(flagName);
	if (flag != -1) {
		g_engine->getApp()->getFlagMgr()->setFlagTrue(flag);
		return 0;
	}

	return 1;
}

int Generics::setGameTimer(const char *noun, const char *verb, int milliseconds) {
	int nounId = Gk3Engine::getNounByName(noun);
	int verbId = Gk3Engine::getNonTopicVerbByName(verb);
	if (nounId && verbId) {
		if (milliseconds < 0) {
			if (Gk3Engine::isDeveloperMode())
				warning("Error: timer period must be >= 0. %d millisecond timer request ignored", milliseconds);
		} else {
			g_engine->getApp()->getStageMgr()->startTimer(nounId, verbId, milliseconds);
			return 0;
		}
	}

	return 1;
}

int Generics::setGameVariableInt(const char *varName, int value) {
	int var = Gk3Engine::getGameVariableByName(varName);
	if (var == -1)
		return 1;

	g_engine->getApp()->getFlagMgr()->setGlobalIntVar(var, value);
	return 0;
}

int Generics::setNounVerbCount(const char *noun, const char *verb, uint32 count) {
	int nounId = Gk3Engine::getNounByName(noun);
	int verbId = Gk3Engine::getNonTopicVerbByName(verb);
	if (nounId && verbId) {
		if (count >= 0x100) {
			if (Gk3Engine::isDeveloperMode())
				warning("Error: invalid noun-verb count of '%d' (must be >= 0 and <= 255)", (int)count);
		} else {
			g_engine->getApp()->getFlagMgr()->setNounVerbCount(nounId, verbId, count);
			return 0;
		}
	}

	return 1;
}

int Generics::setTopicCount(const char *noun, const char *verb, uint32 count) {
	int nounId = Gk3Engine::getNounByName(noun);
	int verbId = Gk3Engine::getTopicVerbByName(verb);
	if (nounId && verbId) {
		if (count >= 0x100) {
			if (Gk3Engine::isDeveloperMode())
				warning("Error: invalid topic count of '%d' (must be >= 0 and <= 255)", (int)count);
		} else {
			g_engine->getApp()->getFlagMgr()->setTopicCount(nounId, verbId, count);
			return 0;
		}
	}

	return 1;
}

int Generics::incNounVerbCountBoth(const char *noun, const char *verb) {
	int nounId = Gk3Engine::getNounByName(noun);
	int verbId = Gk3Engine::getNonTopicVerbByName(verb);
	if (nounId && verbId) {
		g_engine->getApp()->getFlagMgr()->incNounVerbCountBoth(nounId, verbId);
		return 0;
	}

	return 1;
}

int Generics::setNounVerbCountBoth(const char *noun, const char *verb, uint32 count) {
	int nounId = Gk3Engine::getNounByName(noun);
	int verbId = Gk3Engine::getNonTopicVerbByName(verb);
	if (nounId && verbId) {
		if (count >= 0x100) {
			if (Gk3Engine::isDeveloperMode())
				warning("Error: invalid noun-verb count of '%d' (must be >= 0 and <= 255)", (int)count);
		} else {
			g_engine->getApp()->getFlagMgr()->setNounVerbCountBoth(nounId, verbId, count);
			return 0;
		}
	}

	return 1;
}

int Generics::triggerNounVerb(const char *noun, const char *verb) {
	int nounId = Gk3Engine::getNounByName(noun);
	int verbId = Gk3Engine::getVerbByName(verb);
	if (nounId && verbId) {
		if (g_engine->getApp()->getActionMgr()->playAction(nounId, verbId, nullptr, false, false))
			return 0;

		if (Gk3Engine::isDeveloperMode())
			warning("Error: unable to trigger noun-verb combination %s:%s", noun, verb);
	}

	return 1;
}

int Generics::wasLastLocation(int *out, const char *location) {
	*out = 0;

	int locationId = Gk3Engine::getLocationByName(location, true);
	if (locationId) {
		if (locationId == g_engine->getApp()->getStageMgr()->getLastLocation())
			*out = 1;

		return 0;
	}

	return 1;
}

int Generics::wasLastTime(int *out, const char *gameTime) {
	*out = 0;

	int timeblock = Gk3Engine::getTimeblockByName(gameTime);
	if (timeblock) {
		if (timeblock == g_engine->getApp()->getStageMgr()->getLastTime())
			*out = 1;

		return 0;
	}

	return 1;
}

int Generics::drawFilledRect(int left, int top, int right, int bottom, uint8 red, uint8 green, uint8 blue) {
	Rect rect(left, top, right, bottom);
	uint32 color = red | (green << 8) | (blue << 16);

	g_engine->fillRects(color, &rect, 1);
	return 0;
}

int Generics::getRandomFloat(float *out, float lower, float upper) {
	*out = 0.0f;

	if (lower > upper) {
		if (Gk3Engine::isDeveloperMode())
			warning("Error: lower '%.2f' must be <= than upper '%.2f'", lower, upper);

		return 1;
	}

	*out = (float)((double)g_engine->getRandomValue() * 0.000030518509 * (upper - lower) + lower);
	return 0;
}

int Generics::getRandomInt(int *out, int lower, int upper) {
	*out = 0;

	if (lower > upper) {
		if (Gk3Engine::isDeveloperMode())
			warning("Error: lower '%d' must be <= than upper '%d'", lower, upper);

		return 1;
	}

	*out = lower + (int32)((double)g_engine->getRandomValue() * 0.000030518509 * (double)(upper - lower + 1));
	return 0;
}

int Generics::setTimerMs(const Notify *wait, SheepCodeCursor *thread, int milliseconds) {
	if (!wait) {
		if (Gk3Engine::isDeveloperMode()) {
			warning("Error: no point setting a timer if you don't wait for it to finish. %d millisecond timer request ignored", milliseconds);

			if (milliseconds < 0)
				warning("Error: timer period must be >= 0. %d millisecond timer request ignored", milliseconds);
		}

		return 1;
	}

	if (milliseconds < 0) {
		if (Gk3Engine::isDeveloperMode())
			warning("Error: timer period must be >= 0. %d millisecond timer request ignored", milliseconds);

		return 1;
	}

	GenericTimer *timer = nullptr;
	int32 count = _timers.getCount();
	for (int32 i = 0; i < count; i++) {
		GenericTimer *candidate = static_cast<GenericTimer *>(*_timers.elementAt(i));
		if (!candidate->isRunning()) {
			timer = candidate;
			break;
		}
	}

	if (!timer) {
		timer = new GenericTimer(false);
		timer->setAutoRestart(false);
		_timers.add(timer);
	}

	timer->setFromBackgroundSheep(thread->getSheep()->getData()->getName().contains(kBackgroundThreadNameSuffix));
	timer->setPeriod(milliseconds);
	timer->getNotify()->setTarget(wait->getTarget());
	timer->getNotify()->setCode(wait->getCode());
	timer->setParentToDefaultTimeSource();
	timer->start();
	return 0;
}

int Generics::setTimerSeconds(const Notify *wait, SheepCodeCursor *thread, float seconds) {
	return setTimerMs(wait, thread, (int32)(int64)((double)seconds * 1000.0));
}

void Generics::updateTimers(int gameTime) {
	int32 count = _timers.getCount();
	for (int32 i = 0; i < count; i++)
		static_cast<GenericTimer *>(*_timers.elementAt(i))->setNextUpdateIfFromBackgroundSheep(gameTime);
}

int Generics::followOnDrivingMap(int followState) {
	if (Gk3Engine::isDeveloperMode())
		warning("Trying to follow on the driving map, param: %d", followState);

	if (g_engine->getApp()->getLayerMgr()->isTop(4)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Driving interface is already shown");

		return 1;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("Showing driving interface...");

	_waiter.wait(new DrivingFollowOpener(followState));
	return 0;
}

int Generics::showFingerprintInterface(const char *nounName) {
	LayerMgr *layerMgr = g_engine->getApp()->getLayerMgr();
	if (layerMgr->isTop(5)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Fingerprint interface is already shown");
	} else {
		if (Gk3Engine::isDeveloperMode())
			warning("Showing fingerprint interface...");

		layerMgr->push(5, 1);
		static_cast<FingerprintLayer *>(*layerMgr->getLayerSlot(5, true))->showItem(nounName);
	}

	return 0;
}

int Generics::sidneySearchLoadSubject(const char *subject) {
	LayerMgr *layerMgr = g_engine->getApp()->getLayerMgr();
	SidneyMgr *sidneyMgr = static_cast<SidneyMgr *>(*layerMgr->getLayerSlot(16, true));
	SidneySearchScreen *screen = static_cast<SidneySearchScreen *>(sidneyMgr->getScreen(1));

	screen->loadSubject(Common::String(subject));
	return 0;
}

int Generics::dumpInsetNames() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);

	scope.print("Dumping inset names...\n\n");
	g_engine->getApp()->getStageMgr()->getStage()->reportInsets(nullptr);
	return 0;
}

int Generics::hideInset() {
	return !g_engine->getApp()->getStageMgr()->getStage()->hideInset();
}

int Generics::hidePlate(const char *plateName) {
	Plate *plate = Gk3Engine::getInsetPlateByName(plateName);
	if (plate) {
		if (plate->isVisible())
			plate->hide();

		return 0;
	}

	return 1;
}

int Generics::showInset(const char *insetName) {
	if (*insetName)
		return !g_engine->getApp()->getStageMgr()->getStage()->showInset(insetName);

	if (Gk3Engine::isDeveloperMode())
		warning("No inset specified");

	return 1;
}

int Generics::showPlate(const char *plateName) {
	Plate *plate = Gk3Engine::getInsetPlateByName(plateName);
	if (plate) {
		if (!plate->isVisible())
			plate->setVisible(true);

		return 0;
	}

	return 1;
}

int Generics::combineInvItems(const char *firstItem, const char *secondItem, const char *combinedItem) {
	if (!egoTakeInvItem(combinedItem) && !setInvItemStatus(firstItem, "USED"))
		return setInvItemStatus(secondItem, "USED") != 0;

	return 1;
}

int Generics::doesEgoHaveInvItem(int *out, const char *itemName) {
	*out = 0;

	if (Gk3Engine::getEgo()) {
		int item = 0;
		if (!Gk3Engine::findInvItemByName(itemName, &item))
			warning("Generics::doesEgoHaveInvItem(): the inventory item '%s' does not exist", itemName);

		*out = g_engine->getApp()->getFlagMgr()->egoHasItem(item);
		return 0;
	}

	return 1;
}

int Generics::doesGabeHaveInvItem(int *out, const char *itemName) {
	*out = 0;

	int item = Gk3Engine::getInventoryItemByName(itemName);
	if (item) {
		int status = g_engine->getApp()->getFlagMgr()->getInvStatus(item);

		*out = status == 3 || status == 4;
		return 0;
	}

	return 1;
}

int Generics::doesGraceHaveInvItem(int *out, const char *itemName) {
	*out = 0;

	int item = Gk3Engine::getInventoryItemByName(itemName);
	if (item) {
		int status = g_engine->getApp()->getFlagMgr()->getInvStatus(item);

		*out = status == 2 || status == 4;
		return 0;
	}

	return 1;
}

int Generics::dumpEgoActiveInvItem() {
	if (Gk3Engine::isDeveloperMode())
		warning("Ego active inventory item is '%s'", Gk3Engine::getInvItemName(g_engine->getApp()->getFlagMgr()->getEgoItem()).c_str());

	return 0;
}

int Generics::egoTakeInvItem(const char *itemName) {
	Actor *ego = Gk3Engine::getEgo();
	int item = Gk3Engine::getInventoryItemByName(itemName);

	if (ego) {
		FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
		int status = flagMgr->getInvStatus(item);
		if (status != 4) {
			int newStatus;

			if (ego->getNoun() == 507) {
				newStatus = (status == 2) + 3;
			} else if (ego->getNoun() == 529) {
				newStatus = status != 3 ? 2 : 4;
			} else {
				if (Gk3Engine::isDeveloperMode())
					warning("Ego is neither Grace nor Gabe!");

				return 1;
			}

			flagMgr->setInvStatus(item, newStatus, true);
			flagMgr->setEgoItem(item);
			return 0;
		}
	}

	return 1;
}

int Generics::hideInventory() {
	if (g_engine->getApp()->getLayerMgr()->isTop(8))
		_waiter.wait(new LayerCloser(8));
	else if (Gk3Engine::isDeveloperMode())
		warning("Inventory screen is already hidden");

	return 0;
}

int Generics::inventoryInspect(const char *itemName) {
	LayerMgr *layerMgr = g_engine->getApp()->getLayerMgr();
	if (layerMgr->isTop(10) || layerMgr->isTop(1)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Can't inspect from close up screen");

		return 1;
	}

	int item = Gk3Engine::getInventoryItemByName(itemName);
	if (item) {
		if (Gk3Engine::isDeveloperMode())
			warning("Going to inventory close up of '%s'...", itemName);

		if (item == 72) {
			layerMgr->push(10, 1);
		} else {
			static_cast<CloseUpLayer *>(*layerMgr->getLayerSlot(1, true))->setItem(item);
			layerMgr->push(1, 1);
		}

		return 0;
	}

	return 1;
}

int Generics::inventoryUnInspect() {
	LayerMgr *layerMgr = g_engine->getApp()->getLayerMgr();
	if (layerMgr->isTop(1)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Closing inventory close up...");

		layerMgr->popIfTopMode1(1);
	} else {
		if (!layerMgr->isTop(10)) {
			if (Gk3Engine::isDeveloperMode())
				warning("Can only un-inspect from close up screen");

			return 1;
		}

		if (Gk3Engine::isDeveloperMode())
			warning("Closing inventory close up...");

		layerMgr->popIfTopMode1(10);
	}

	return 0;
}

int Generics::isActiveInvItem(int *out, const char *itemName) {
	*out = 0;

	int item = Gk3Engine::getInventoryItemByName(itemName);
	if (item) {
		*out = item == g_engine->getApp()->getFlagMgr()->getEgoItem();
		return 0;
	}

	return 1;
}

int Generics::isTopLayerInventory(int *out) {
	*out = 0;

	int top = g_engine->getApp()->getLayerMgr()->getTopLayerIndex();
	if (top == 1 || top == 8 || top == 10)
		*out = 1;

	return 0;
}

int Generics::setEgoActiveInvItem(const char *itemName) {
	int item = Gk3Engine::getInventoryItemByName(itemName);
	if (item) {
		g_engine->getApp()->getFlagMgr()->setEgoItem(item);
		return 0;
	}

	return 1;
}

int Generics::setInvItemStatus(const char *itemName, const char *status) {
	int item = Gk3Engine::getInventoryItemByName(itemName);
	int statusId = Gk3Engine::getInventoryStatusByName(status);
	if (item && statusId != -1) {
		g_engine->getApp()->getFlagMgr()->setInvStatus(item, statusId, true);
		return 0;
	}

	return 1;
}

int Generics::setPamphletPage(int page) {
	if (Gk3Engine::isDeveloperMode())
		warning("Page Turning no longer supported");

	return 1;
}

int Generics::turnLSRPageLeft() {
	LSRLayer *layer = static_cast<LSRLayer *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(10, true));
	if (layer->isTop()) {
		layer->turnPage(true);
		return 0;
	}

	return 1;
}

int Generics::turnLSRPageRight() {
	LSRLayer *layer = static_cast<LSRLayer *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(10, true));
	if (layer->isTop()) {
		layer->turnPage(false);
		return 0;
	}

	return 1;
}

int Generics::showInventory() {
	LayerMgr *layerMgr = g_engine->getApp()->getLayerMgr();
	if (layerMgr->isTop(8)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Inventory screen is already shown");
	} else {
		layerMgr->push(8, 1);
	}

	return 0;
}

} // End of namespace Gk3
