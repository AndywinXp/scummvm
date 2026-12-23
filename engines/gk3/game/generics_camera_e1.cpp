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

#include "common/array.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/notify.h"
#include "gk3/dev/report_scope.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_angle.h"
#include "gk3/game/camera_angle_mgr.h"
#include "gk3/game/conversation_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/game/model_object.h"
#include "gk3/game/noun_object.h"
#include "gk3/game/stage.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/graphics/g_model.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"

namespace Gk3 {

int Generics::setCameraBoundaryModelBlocked(const char *modelName, int blocked) {
	int model = Gk3Engine::getModelHandleByName(modelName);
	if (!model)
		return 1;

	GModel *modelObject = g_engine->getModel(model);
	modelObject->setDirtyFlags(modelObject->getDirtyFlags() | 2);

	if ((uint8)blocked)
		g_engine->getApp()->getCamera()->addExtraBoundaryModel(model, true);
	else
		g_engine->getApp()->getCamera()->removeExtraBoundaryModel(model);

	return 0;
}

int Generics::clearForcedCameraCuts() {
	g_engine->getApp()->getCamera()->setForceCameraCuts(false);
	return 0;
}

int Generics::cutToCameraAngle(const char *cameraName, int force) {
	if (!Gk3Engine::getCameraAngleByName(cameraName))
		return 1;

	bool forced = (uint8)force || g_engine->getApp()->getCamera()->getForceCameraCuts();
	g_engine->getApp()->getCameraAngleMgr()->cutTo(cameraName, !forced, true);
	return 0;
}

int Generics::cutToCameraAngleX(float horizAngle, float vertAngle, float x, float y, float z) {
	Camera *camera = g_engine->getApp()->getCamera();
	bool useBoundaries = camera->getUseBoundaries();
	camera->setUseBoundaries(false);

	float target[3];
	target[0] = x;
	target[1] = y;
	target[2] = z;

	float vert = (float)(vertAngle * 0.017453292);
	float horiz = (float)(horizAngle * 0.017453292);
	CameraAngle angle(horiz, vert, target, 1.0f, 0.0f, -1);
	camera->cutTo(&angle, false, true);
	camera->setUseBoundaries(useBoundaries);
	return 0;
}

int Generics::defaultInspect(const Notify *waitHandle, const char *noun) {
	ModelObject *object = Gk3Engine::getModelObjectByNoun(noun);
	if (!object)
		return 1;

	CameraAngle angle;
	object->fillInspectCameraAngle(&angle);
	g_engine->getApp()->getCamera()->glideTo(&angle, waitHandle, false, 0.0f, false);
	return 0;
}

int Generics::disableCameraBoundaries() {
	g_engine->getApp()->getCamera()->setUseBoundaries(false);
	return 0;
}

int Generics::dumpCamera() {
	int status = 1;

	if (Gk3Engine::hasCamera()) {
		status = 0;
		ReportScope scope(__FILE__, __LINE__, 7, nullptr);
		scope.print("Dumping camera...\n\n");
		g_engine->getApp()->getCamera()->printReport(&scope);
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Generics::dumpCamera(): cannot dump camera - camera does not exist");
	}

	return status;
}

int Generics::dumpCameraAngles() {
	int status = 1;

	if (Gk3Engine::hasCameraAngleMgr()) {
		status = 0;
		ReportScope scope(__FILE__, __LINE__, 7, nullptr);
		scope.print("Dumping camera angles...\n\n");
		g_engine->getApp()->getCameraAngleMgr()->dump(&scope);
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Generics::dumpCameraAngles(): cannot dump camera angles - camera angle mgr does not exist");
	}

	return status;
}

int Generics::enableCameraBoundaries() {
	g_engine->getApp()->getCamera()->setUseBoundaries(true);
	return 0;
}

int Generics::inspectModelUsingAngle(const char *modelName, const char *cameraName) {
	ModelObject *object = Gk3Engine::getModelObjectByNoun(modelName);
	CameraAngle *angle = Gk3Engine::getCameraAngleByName(cameraName);
	if (!object || !angle)
		return 1;

	g_engine->getApp()->getCamera()->inspectWithAngle(object, angle, nullptr);
	return 0;
}

int Generics::getCameraAngleCount(int *result) {
	*result = g_engine->getApp()->getCameraAngleMgr()->getAngleCount();
	return 0;
}

int Generics::setCameraAngleType(const char *cameraName, const char *type) {
	if (!Gk3Engine::hasCameraAngleMgr()) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::setCameraAngleType(): cannot set camera angle types - camera angle mgr does not exist");

		return 1;
	}

	CameraAngle *angle = g_engine->getApp()->getCameraAngleMgr()->getAngle(cameraName);
	if (!angle) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::setCameraAngleType(): named camera angle does not exist in this scene");

		return 1;
	}

	int angleType;
	Gk3Engine::stringToCameraAngleType(type, &angleType);
	angle->spec.type = angleType;
	angle->notifyObservers();
	return 0;
}

int Generics::getCameraClipBack(float *result) {
	*result = g_engine->getApp()->getCamera()->getBack();
	return 0;
}

int Generics::getCameraClipFront(float *result) {
	*result = g_engine->getApp()->getCamera()->getFront();
	return 0;
}

int Generics::getCameraFOV(float *result) {
	*result = (float)(g_engine->getApp()->getCamera()->getTargetAngle().spec.getEffectiveFov() * 57.295776);
	return 0;
}

int Generics::getIndexedCameraAngle(const char **result, int index) {
	int status = 0;
	CameraAngleMgr *mgr = g_engine->getApp()->getCameraAngleMgr();
	int count = mgr->getAngleCount();
	if (index < 0 || index > count - 1) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::getIndexedCameraAngle(): illegal indexed camera angle %d. Must be between 0 and %d", index, count - 1);

		index = 0;
		status = 1;
	}

	_resultText = mgr->getAngleName(index);
	*result = _resultText.c_str();
	return status;
}

int Generics::glideToCameraAngle(const Notify *waitHandle, const char *cameraName, float numSteps) {
	if (!Gk3Engine::getCameraAngleByName(cameraName))
		return 1;

	g_engine->getApp()->getCameraAngleMgr()->glideTo(cameraName, waitHandle, true, numSteps, true);
	return 0;
}

int Generics::inspectObject(const Notify *waitHandle) {
	NounObject *current = g_engine->getApp()->getActionMgr()->getCurrentObject();
	if (!current) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::inspectObject(): there is no current object in InspectObject()");

		return 1;
	}

	ModelObject *object = Gk3Engine::getModelObjectByName(current->getName());
	if (!object)
		return 1;

	g_engine->getApp()->getCamera()->inspect(object, waitHandle);
	return 0;
}

int Generics::isCameraGlideEnabled(int *result) {
	*result = g_engine->getApp()->getCamera()->getSmoothMotion();
	return 0;
}

int Generics::setCameraClipBack(float distance) {
	g_engine->getApp()->getCamera()->setBack(distance);
	return 0;
}

int Generics::setCameraClipFront(float distance) {
	g_engine->getApp()->getCamera()->setFront(distance);
	return 0;
}

int Generics::setCameraFOV(float fieldOfView) {
	int status = 0;

	if (fieldOfView < 1.0f || fieldOfView > 180.0f) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::setCameraFOV(): camera FOV must be between 1 and 180. clamping to fit");

		status = 1;
	}

	if (fieldOfView >= 1.0f) {
		if (fieldOfView > 180.0f)
			fieldOfView = 180.0f;
	} else {
		fieldOfView = 1.0f;
	}

	g_engine->getApp()->getCamera()->setFov((float)(fieldOfView * 0.017453292));
	return status;
}

int Generics::setCameraGlide(int glide) {
	g_engine->getApp()->getCamera()->setSmoothMotion(glide != 0);
	g_engine->getRegistry()->setCameraGlide(glide != 0);
	return 0;
}

int Generics::clearDefaultDialogueCamera() {
	g_engine->getApp()->getCamera()->clearDefaultDialogueAngle();
	return 0;
}

int Generics::clearDialogueCameras() {
	if (g_engine->hasCurrentConversation()) {
		g_engine->getApp()->getStageMgr()->getStage()->getConversationMgr()->clearDialogueCameras();
		return 0;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("Generics::clearDialogueCameras(): ClearDialogueCameras() called before Stage constructed");

	return 1;
}

int Generics::setDefaultDialogueCamera(const char *cameraName) {
	g_engine->getApp()->getCamera()->setDefaultDialogueAngle(cameraName);
	return 0;
}

int Generics::setDialogueCameras(const char *cameraNames) {
	if (!g_engine->hasCurrentConversation()) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::setDialogueCameras(): SetDialogueCameras() called before Stage constructed");

		return 1;
	}

	ConversationMgr *conversations = g_engine->getApp()->getStageMgr()->getStage()->getConversationMgr();
	conversations->clearDialogueCameras();

	Common::Array<Common::String> tokens;
	Common::String text = cameraNames;
	uint32 position = 0;
	while (position < text.size()) {
		while (position < text.size() && (text[position] == ' ' || text[position] == ',' || text[position] == '\t'))
			position++;

		uint32 start = position;

		while (position < text.size() && text[position] != ' ' && text[position] != ',' && text[position] != '\t')
			position++;

		if (position > start)
			tokens.push_back(text.substr(start, position - start));
	}

	for (uint32 i = 0; i < tokens.size() && i < 6; i++)
		conversations->addDialogueCamera(tokens[i]);

	if (tokens.size() > 6 && Gk3Engine::isDeveloperMode())
		warning("Generics::setDialogueCameras(): more than %d cameras in call to SetDialogueCameras() - extra(s) ignored", 6);

	return 0;
}

int Generics::setForcedCameraCuts(int flag) {
	g_engine->getApp()->getCamera()->setForceCameraCuts(flag != 0);
	return 0;
}

int Generics::unInspect(const Notify *waitHandle) {
	Camera *camera = g_engine->getApp()->getCamera();
	if (camera->getLastObject()) {
		camera->restoreInspectAngle(waitHandle);
		return 0;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("Generics::unInspect(): UnInspect() called but no model is being inspected");

	return 1;
}

} // End of namespace Gk3
