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

#ifndef GK3_GAME_MODEL_OBJECT_H
#define GK3_GAME_MODEL_OBJECT_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"
#include "common/util.h"

#include "gk3/base/geometry_types.h"
#include "gk3/base/math_types.h"
#include "gk3/game/camera.h"

namespace Gk3 {

class CameraAngle;
class ClassInfo;
class GModel;
class ModelSpec;
class Persist;

class ModelObject {
public:
	ModelObject(const ModelSpec *spec, int scene, bool isActor);
	explicit ModelObject(int dynamicCtor);
	virtual ~ModelObject();

	virtual void fillInspectCameraAngle(CameraAngle *angle);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ModelObject *object, Persist *persist, int version);
	static void serializeStatics(Persist *persist);
	static ModelObject *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

	bool hasSameName(const ModelObject *other) const;
	Common::String describe() const;
	void setShadowEnabled(bool enabled);
	void setShadowTexture(const char *name);
	void setInspectCamera(const CameraAngleSpec *spec);
	bool isVisible();
	const Rect *getScreenRect();

	const char *getName() const { return _name.c_str(); }
	int getType() const { return _type; }
	int getNoun() const { return _noun; }
	bool isInitHidden() const { return _initHidden; }
	const Common::String &getInitAnim() const { return _initAnim; }
	int getHandle() const { return _handle; }
	bool isHitTest() const { return _hitTest; }
	void setHitTestEnabled(bool enable) { _hitTest = enable; }
	const CameraAngleSpec *getInspectCamera() const { return &_inspectCamera; }
	int getDefVerb() const { return _defVerb; }

protected:
	Common::String _name;
	int _type;
	int _noun;
	bool _initHidden;
	Common::String _initAnim;
	CameraAngleSpec _inspectCamera;
	int _handle;
	bool _hitTest;
	int _defVerb;
};

class ModelTransformList {
public:
	void capture(GModel *model);

private:
	Common::Array<Matrix4x3> _transforms;
};

class ModelVisibilityScope {
public:
	ModelVisibilityScope();
	~ModelVisibilityScope();

	void set(int model, bool visible, bool force);

private:
	Common::Array<Common::Pair<int, int> > _saved;
};

} // End of namespace Gk3

#endif // GK3_GAME_MODEL_OBJECT_H
