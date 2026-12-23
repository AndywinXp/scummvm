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

#ifndef GK3_GAME_CAMERA_H
#define GK3_GAME_CAMERA_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/base/ptr_array.h"
#include "gk3/base/rect.h"
#include "gk3/game/camera_angle.h"
#include "gk3/game/std_deque.h"
#include "gk3/interface/stacked_hook_control.h"

namespace Gk3 {

class BoundaryMesh;
class CameraController;
class CameraControllerPopper;
class ClassInfo;
class ModelObject;
class Notify;
class Persist;
class ReportScope;

class Camera : public StackedHookControl {
public:
	Camera();
	explicit Camera(int dynamicCtor);
	~Camera() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Camera *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static Camera *createInstance();
	static ClassInfo *initClassInfo();

	void invalidate() override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;

	void printReport(const ReportScope *parent) const;
	void dumpCurrentAngle(const ReportScope *stream) const;

	void captureCurrentView();
	void glideTo(const CameraAngle *angle, const Notify *notify, bool requireCinematics, float steps, bool remember);
	float *getFocusPoint(float *out);
	void inspect(ModelObject *object, const Notify *notify);
	void restoreInspectAngle(const Notify *notify);
	void inspectWithAngle(ModelObject *object, const CameraAngle *angle, const Notify *notify);
	void cutTo(const CameraAngle *angle, bool requireCinematics, bool remember);
	void moveToAngle(const CameraAngle *angle);
	void translate(int mask, float amount, bool apply);
	static bool isReverseDirection(int mask);
	void translateTowardTarget(int mask, float amount, bool apply);
	void rotateView(int mask, float amount, bool apply);
	void setUseBoundaries(bool enable);
	void resetPitchAndClampHeight();
	void applyAngle(bool alreadyConstrained, bool isCut);
	void setFov(float fov);
	void setFront(float front);
	void setBack(float back);
	void syncAndRefresh();
	void setViewRect(const Rect *rect, bool force);
	void setDefaultDialogueAngle(const char *name);
	void setCinematicsEnabled(bool value, bool sendEvent);

	void pushController(CameraController *controller, bool owned);
	void popControllersThrough(CameraController *controller);
	void popAllControllers();
	void popToBaseController();
	void addControllerPopper(CameraControllerPopper *popper);
	void detachPoppersOf(CameraController *controller);
	void removePopper(CameraControllerPopper *popper);
	void popController();

	void addExtraBoundaryModel(int model, bool isStatic);
	void removeExtraBoundaryModel(int model);
	void clearExtraBoundaryModels();
	bool hasBoundaryModel(int model, bool extraOnly);
	void constrainToBoundaries(float *position, const float *target);
	bool isPositionInBounds(const float *position);
	bool isPathInBounds(const float *end);
	void setForceCameraCuts(bool force);

	bool getSmoothMotion() const { return _smoothMotion; }
	void setSmoothMotion(bool enable) { _smoothMotion = enable; }
	bool isCinematicsEnabled() const { return _cinematicsEnabled; }
	bool getUseBoundaries() const { return _useBoundaries; }
	float getFront() const { return _front; }
	float getBack() const { return _back; }
	bool getForceCameraCuts() const { return _forceCameraCuts; }
	ModelObject *getLastObject() const { return _lastObject; }
	CameraAngle *getDefaultDialogueAngle() const { return _defaultDialogueAngle; }
	void clearDefaultDialogueAngle() { _defaultDialogueAngle = nullptr; }
	const CameraAngle &getCurrentAngle() const { return _currentAngle; }
	const CameraAngle &getTargetAngle() const { return _targetAngle; }
	CameraController *getCameraOnlyController() const { return _cameraOnlyController; }
	void setCameraOnlyController(CameraController *controller) { _cameraOnlyController = controller; }

private:
	friend class GlideController;
	friend class InspectGlideController;
	friend class Scene;
	friend class UserCameraController;
	friend class UserSceneController;

	class BoundaryMeshArray : public PtrArray {
	public:
		BoundaryMeshArray() : PtrArray(20) {}
		void deleteItem(void *item) override;
	};

	class ModelHandleArray : public PtrArray {
	public:
		ModelHandleArray() : PtrArray(20) {}
		void deleteItem(void *item) override {}
	};

	static bool isPointEnclosedByModels(const float *point, PtrArray *models);
	static bool segmentCrossingsMatch(const float *start, const float *end, PtrArray *models);

	Common::Array<bool> _ownedStack;
	bool _smoothMotion;
	bool _useBoundaries;
	BoundaryMeshArray _boundaryModels;
	ModelHandleArray _extraBoundaryModels;
	Common::Array<bool> _extraIsStatics;
	CameraAngle _currentAngle;
	CameraAngle _targetAngle;
	CameraAngle _sceneAngle;
	CameraAngle _dialogueAngle;
	CameraAngle *_defaultDialogueAngle;
	float _front;
	float _back;
	Rect _viewRect;
	bool _cinematicsEnabled;
	bool _forceCameraCuts;
	bool _lastInspectCut;
	CameraController *_cinematicsController;
	ModelObject *_lastObject;
	CameraAngle _preInspectAngle;
	CameraController *_cameraOnlyController;
	StdDeque<CameraControllerPopper *> _controllerPoppers;
};

} // End of namespace Gk3

#endif // GK3_GAME_CAMERA_H
