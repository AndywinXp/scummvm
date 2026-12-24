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

#ifndef GK3_DEV_GIZMOS_H
#define GK3_DEV_GIZMOS_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/notify_targets.h"
#include "gk3/base/timers.h"
#include "gk3/dev/primitive_system.h"
#include "gk3/game/std_deque.h"
#include "gk3/graphics/auto_resources.h"

namespace Gk3 {

class CameraAngle;
class ClassInfo;
class Collision;
class Persist;
class Position;
class Primitive;

class Constrainer {
public:
	Constrainer();
	explicit Constrainer(int dynamicCtor);
	virtual ~Constrainer();

	virtual bool constrain(float *position, float *rotation, float *scale) = 0;

	static ClassInfo *initClassInfo();
};

class BasicConstrainer : public Constrainer {
public:
	BasicConstrainer();
	explicit BasicConstrainer(int dynamicCtor);
	~BasicConstrainer() override;

	int addPinConstraint(int flags, float value);
	int addConstraint(int flags, float value);
	int addPinConstraintXYZ(int flags, float value);
	int addConstraintNoValue(int flags);
	bool constrain(float *position, float *rotation, float *scale) override;

	void setModel(int model) { _model = model; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(BasicConstrainer *object, Persist *persist, int version);
	static BasicConstrainer *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	static bool snapPointToFloor(float *point);

	int32 _maxTries;
	Common::Array<uint32> _constraints;
	Common::Array<float> _data;
	int _model;
};

class GizmoBase : public Observer, public Subject, public PrimitiveOwner {
public:
	GizmoBase();
	explicit GizmoBase(bool dynamicCtor);
	~GizmoBase() override;

	static ClassInfo *initClassInfo();
	static void operator delete(void *block);
};

class Gizmo : public GizmoBase, public BroadcastTarget {
public:
	enum {
		kKindPosition = 0,
		kKindCameraAngle = 1,
		kKindWalkerBoundary = 2,
		kKindGlobalLight = 3,
		kKindCount = 4
	};

	Gizmo(const char *name, int kind);
	explicit Gizmo(int kind);
	explicit Gizmo(bool dynamicCtor);
	~Gizmo() override;

	void onSubjectUpdate(Subject *subject) override;
	void onSubjectChanged(Subject *subject) override;
	void onSubjectDestroyed(Subject *subject) override;
	Menu *createMenu(const MenuSpec *spec, Primitive *primitive) override;
	Common::String describe(Primitive *primitive) override;
	Common::String getName() override;

	virtual Common::String getMinimumText();
	virtual Common::String getNormalText();
	virtual Common::String getFullText();
	virtual void onPrimitiveChanged(Primitive *primitive, int index);
	virtual void onDataSubjectChanged(Subject *subject);

	void addPrimitive(Primitive *primitive);
	void deleteAllPrimitives();
	Common::String getDisplayName();
	Common::String describe();
	bool isSameGizmo(const Gizmo *other) const;
	Common::String &getNameString() { return _name; }

	uint32 getType() const { return _type; }
	Subject *getDataSubject() const { return _dataSubject; }

	static void deletePrimitive(Primitive *primitive);
	static void serializeStatics(Persist *persist);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Gizmo *object, Persist *persist, int version);
	static Gizmo *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	Common::String _name;
	uint32 _type;
	Common::Array<Primitive *> _primitives;
	Subject *_dataSubject;

private:
	static void hideAllPrimitives(Common::Array<Primitive *> *primitives);
};

template<>
struct StdDequeCompare<Gizmo *> {
	static bool same(Gizmo *const &first, Gizmo *const &second) {
		return first->isSameGizmo(second);
	}
};

template<>
struct StdDequeDescribe<Gizmo *> {
	static Common::String describe(Gizmo *const &value) {
		return value->describe();
	}
};

class CameraAngleGizmo : public Gizmo, public GNotifyTarget {
public:
	explicit CameraAngleGizmo(const char *angleName);
	explicit CameraAngleGizmo(int cameraAngleType);
	explicit CameraAngleGizmo(bool dynamicCtor);
	~CameraAngleGizmo() override;

	void update(uint32 now) override;
	Menu *createMenu(const MenuSpec *spec, Primitive *primitive) override;
	Common::String describe(Primitive *primitive) override;
	Common::String getName() override;
	Common::String getMinimumText() override;
	Common::String getNormalText() override;
	Common::String getFullText() override;
	void onNotifyTarget(int code) override;
	void onPrimitiveChanged(Primitive *primitive, int index) override;
	void onDataSubjectChanged(Subject *subject) override;

	void init(const char *angleName);
	void initFromMainCamera(int cameraAngleType);
	void updateAngleFromPrimitive();
	void updatePrimitiveFromAngle();
	void updateBoundsStatus(bool updateBounds);

	CameraAngle *getCameraAngle() const { return _cameraAngle; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(CameraAngleGizmo *object, Persist *persist, int version);
	static CameraAngleGizmo *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Primitive *_primitive;
	CameraAngle *_cameraAngle;
	Timer _flashTimer;
	uint32 _bounds;
	bool _flash;
};

class GlobalLightGizmo : public Gizmo, public GNotifyTarget {
public:
	GlobalLightGizmo();
	explicit GlobalLightGizmo(int dynamicCtor);
	~GlobalLightGizmo() override;

	void update(uint32 now) override;
	Menu *createMenu(const MenuSpec *spec, Primitive *primitive) override;
	Common::String getNormalText() override;
	Common::String getFullText() override;
	void onNotifyTarget(int code) override;
	void onPrimitiveChanged(Primitive *primitive, int index) override;
	void onDataSubjectChanged(Subject *subject) override;

	void init(const char *name);
	void updateLightFromPrimitive();
	void updatePrimitiveFromLight();

	static const char *getDefaultName();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GlobalLightGizmo *object, Persist *persist, int version);
	static GlobalLightGizmo *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Primitive *_primitive;
};

class KillGizmo : public Callback {
public:
	explicit KillGizmo(bool dynamicCtor);
	explicit KillGizmo(Gizmo *gizmo);
	~KillGizmo() override;

	void execute() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(KillGizmo *object, Persist *persist, int version);
	static KillGizmo *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Gizmo *_gizmo;
};

class PositionGizmo : public Gizmo, public GNotifyTarget {
public:
	PositionGizmo();
	explicit PositionGizmo(const char *positionName);
	explicit PositionGizmo(bool dynamicCtor);
	~PositionGizmo() override;

	void update(uint32 now) override;
	Menu *createMenu(const MenuSpec *spec, Primitive *primitive) override;
	Common::String getMinimumText() override;
	Common::String getNormalText() override;
	Common::String getFullText() override;
	void onNotifyTarget(int code) override;
	void onPrimitiveChanged(Primitive *primitive, int index) override;
	void onDataSubjectChanged(Subject *subject) override;

	void init(const char *positionName);
	void initFromMainCamera();
	void updatePositionFromPrimitive();
	void updatePrimitiveFromPosition();
	void updateBoundsAndColor(bool updateBounds);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(PositionGizmo *object, Persist *persist, int version);
	static PositionGizmo *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Primitive *_primitive;
	Position *_position;
	Timer _flashTimer;
	bool _isIllegal;
	bool _flash;
};

class WalkerBoundaryGizmo : public Gizmo, public GNotifyTarget {
public:
	WalkerBoundaryGizmo();
	explicit WalkerBoundaryGizmo(int dynamicCtor);
	~WalkerBoundaryGizmo() override;

	Menu *createMenu(const MenuSpec *spec, Primitive *primitive) override;
	void onNotifyTarget(int code) override;
	void onDataSubjectChanged(Subject *subject) override;

	void init(const char *name);
	void updateSprite();

	static const char *getDefaultName();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(WalkerBoundaryGizmo *object, Persist *persist, int version);
	static WalkerBoundaryGizmo *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	static void constrainPrimitiveToFloorMap(Primitive *primitive, const Collision *floorMap);

	Primitive *_primitive;
	Collision *_walkerBoundary;
	bool _useOriginalBoundary;
	GAutoSprite _sprite;
};

} // End of namespace Gk3

#endif // GK3_DEV_GIZMOS_H
