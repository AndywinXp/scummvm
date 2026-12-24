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
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"
#include "gk3/base/math_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/base/ptr_containers.h"
#include "gk3/base/timers.h"
#include "gk3/config/config.h"
#include "gk3/game/look_targets.h"
#include "gk3/game/std_deque.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/specs.h"

namespace Gk3 {

class BoundaryMesh;
class CameraController;
class CameraControllerPopper;
class ClassInfo;
class ModelObject;
class Notify;
class Persist;
class ReportScope;
class Subject;

class CameraAngleSpec {
public:
	CameraAngleSpec();
	CameraAngleSpec(float horiz, float vert, const float *targetPosition, float cameraDistance, float cameraFov, int angleType);
	explicit CameraAngleSpec(int dynamicCtor);
	~CameraAngleSpec();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(CameraAngleSpec *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static CameraAngleSpec *createInstance();
	static ClassInfo *initClassInfo();

	Common::String toSifString() const;
	void getPosition(float *out) const;
	float getEffectiveFov() const;
	void setTargetFromPosition(const float *position);
	bool operator==(const CameraAngleSpec &other) const;

	void dump(const ReportScope *parent) const;
	void dumpShort(const ReportScope *parent) const;

	float horizAngle;
	float vertAngle;
	Vec3 target;
	float distance;
	float fov;
	int type;
};

class CameraAngle : public Subject {
public:
	CameraAngle();
	explicit CameraAngle(const CameraAngleSpec &angleSpec);
	CameraAngle(float horiz, float vert, const float *targetPosition, float cameraDistance, float cameraFov, int angleType);
	explicit CameraAngle(int dynamicCtor);
	~CameraAngle() override;

	static void *operator new(size_t size);
	static void operator delete(void *block);
	static CameraAngle *createInstance();
	static ClassInfo *initClassInfo();

	void setTarget(const float *targetPosition, bool notify);
	void setDistance(float cameraDistance, bool notify);
	void setFov(float cameraFov, bool notify);
	CameraAngle *copySpecFrom(const CameraAngle *other);

	CameraAngleSpec spec;
};

class Camera : public StackedHookControl {
public:
	Camera();
	explicit Camera(int dynamicCtor);
	~Camera() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Camera *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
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

class CameraAngleLookTarget : public LookTarget, public Observer {
public:
	explicit CameraAngleLookTarget(CameraAngle *subject);
	~CameraAngleLookTarget() override;

	void updatePosition() override;
	void onSubjectChanged(Subject *subject) override;

private:
	CameraAngle *_cameraAngle;
};

class CameraAngleMgr {
public:
	CameraAngleMgr();
	explicit CameraAngleMgr(int dynamicCtor);
	virtual ~CameraAngleMgr();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(CameraAngleMgr *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static CameraAngleMgr *createInstance();
	static ClassInfo *initClassInfo();

	void glideTo(const char *name, const Notify *notify, bool requireCinematics, float steps, bool remember);
	void cutTo(const char *name, bool requireCinematics, bool remember);
	void addAngle(const char *name, const CameraAngle *angle);
	void setAngle(const char *name, const CameraAngle *angle);
	CameraAngle *getAngle(const char *name);
	int32 getAngleNamesByType(Common::Array<Common::String> *outNames, int type, bool includeOutOfBounds);
	int32 getAngleCount() const;
	Common::String getAngleName(int32 index);
	void clear();

	void dump(const ReportScope *parent) const;

private:
	Common::StableMap<Common::String, CameraAngle *, StringLessNoCase> _angles;
};

class CameraBounds {
public:
	bool persist(Persist *persist, const char *name);

	StdDeque<Common::String> names;
	Common::Array<bool> isDynamics;
};

class CameraController : public ParentControl {
public:
	explicit CameraController(const char *name);
	explicit CameraController(int dynamicCtor);
	~CameraController() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(CameraController *object, Persist *persist, int version);
	static ClassInfo *initClassInfo();

	virtual void applyRect(const Rect *rect);
	virtual bool getCanAbort() const;
	virtual Common::String getName() const;
	virtual void onAborted();

protected:
	Common::String _name;
	bool _canAbort;
};

class CameraControllerPopper : public Callback {
public:
	explicit CameraControllerPopper(CameraController *controller);
	explicit CameraControllerPopper(int dynamicCtor);
	~CameraControllerPopper() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(CameraControllerPopper *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static CameraControllerPopper *createInstance();
	static ClassInfo *initClassInfo();

	void execute() override;

private:
	friend class Camera;

	CameraController *_controller;
};

class CameraSpec {
public:
	CameraSpec();

	bool persist(Persist *persist, const char *name);
	bool persistFields(Persist *persist);
	bool operator==(const CameraSpec &other) const;

	Common::String label;
	Vec2 angle;
	Vec3 position;
	float fov;
};

class DialogueCamSpec {
public:
	DialogueCamSpec();

	bool persist(Persist *persist, const char *name);
	bool operator==(const DialogueCamSpec &other) const;

	CameraSpec spec;
	Common::String dialogue;
	bool isFinal;
	bool isInitial;
};

class GlideController : public CameraController {
public:
	GlideController(const CameraAngle *angle, const Notify *notify, float steps);
	explicit GlideController(int dynamicCtor);
	~GlideController() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GlideController *object, Persist *persist, int version);
	static GlideController *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

	void invalidate() override;
	void onEnable(int value) override;
	void onDisable(int value) override;
	void update(uint32 now) override;
	int onKeyDown(int key, int modifiers) override;
	void onGameProgressEvent(int value) override;

	static void advanceComponent(float *current, float target, float *rate, bool reciprocal);
	static void computeRate(float from, float to, float *out, float steps, bool reciprocal);
	static double stepsNeeded(float from, float to, float maxRate);

	void checkArrival();
	void advance(uint32 now);
	void completeNow();
	void computeRates();
	virtual void finish();

private:
	static void wrapAngles(CameraAngle *angle);

protected:
	CameraAngle _startAngle;
	CameraAngle _targetAngle;
	CameraAngle _currentAngle;
	CameraAngle _rateAngle;
	CameraAngle _previousAngle;
	Notify _notify;
	bool _done;
	float _steps;
	float _maxDistanceError;
};

class InspectCamSpec {
public:
	InspectCamSpec();

	bool persist(Persist *persist, const char *name);
	bool operator==(const InspectCamSpec &other) const;

	CameraSpec spec;
	int noun;
	Common::String model;
};

class InspectGlideController : public GlideController {
public:
	InspectGlideController(const CameraAngle *angle, ModelObject *object, const Notify *notify);
	explicit InspectGlideController(int dynamicCtor);
	~InspectGlideController() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(InspectGlideController *object, Persist *persist, int version);
	static InspectGlideController *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

	void finish() override;

private:
	ModelObject *_target;
};

class UserCameraController : public CameraController {
public:
	explicit UserCameraController(const char *name);
	explicit UserCameraController(int dynamicCtor);
	~UserCameraController() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(UserCameraController *object, Persist *persist, int version);
	static UserCameraController *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

	void invalidate() override;
	void onDisable(int value) override;
	void onGameProgressEvent(int value) override;
	int pollKeys() override;

	void beginMouseMotion();
	void endMouseMotion();
	void beginKeyMotion();
	void endKeyMotion();
	void applyInputMotion(int32 dx, int32 dy, int flags);

private:
	bool _keyMotion;
	bool _mouseMotion;
	Point _keyHistory[2];
	float _motionScale;
	float _rotateFactor;
	float _translateFactor;
	uint32 _lastKeyPoll;
};

class UserSceneController : public UserCameraController {
public:
	UserSceneController();
	explicit UserSceneController(int dynamicCtor);
	~UserSceneController() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(UserSceneController *object, Persist *persist, int version);
	static UserSceneController *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

	void invalidate() override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	void onEvent(int id) override;
	void onGameProgressEvent(int value) override;
	void onDisable(int value) override;
	void update(uint32 now) override;
	int onChar(int key, int modifiers) override;

private:
	LockedDragUtil _lockedDrag;
};

} // End of namespace Gk3

#endif // GK3_GAME_CAMERA_H
