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

#ifndef GK3_GRAPHICS_VIEWPORTS_H
#define GK3_GRAPHICS_VIEWPORTS_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"
#include "gk3/base/math_types.h"
#include "gk3/game/camera.h"
#include "gk3/graphics/auto_resources.h"
#include "gk3/interface/control.h"

namespace Gk3 {

class ClassInfo;
class GModel;
class ModelDirtyCollector;
class ModelObject;
class ModelRectRecorder;
class Persist;
class Point;
class SceneData;
class Vec3;

class SpriteViewport : public Control {
public:
	explicit SpriteViewport(const Rect *rect);
	explicit SpriteViewport(int dynamicCtor);
	~SpriteViewport() override;

	void draw(int surface, const RectList *clip) override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;

	void markDirty();
	void setMode(int mode);
	void setAntialiasScale(int32 scaleX, int32 scaleY);
	void setUserOptions(uint32 options);
	Point *getEffectiveScale(Point *out);
	Point *getScaledSize(Point *out);
	Point *getAlignedSize(Point *out);
	bool needsOffscreenRender();
	int renderScene(Rect *outRect);
	void getRenderRect(Rect *outRect);
	void renderOffscreenThumbnail();
	void updateSprites(bool force);

	CameraAngle *getCameraAngle() { return &_cameraAngle; }
	bool getNeedsRender() const { return _needsRender; }
	void setRenderOptions(uint32 options) { _renderOptions = options; }
	uint32 getUserOptions() const { return _userOptions; }
	uint32 getRenderOptions() const { return _renderOptions; }
	const Point &getAntialiasScale() const { return _antialiasScale; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SpriteViewport *object, Persist *persist, int version);
	static SpriteViewport *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	uint32 _mode;
	Point _antialiasScale;
	uint32 _userOptions;
	uint32 _renderOptions;
	CameraAngle _cameraAngle;
	GAutoSprite _viewport;
	GAutoSprite _backingStore;
	bool _needsRender;
};

class Viewport : public Control {
public:
	Viewport(SceneData *sceneData, const Rect *rect);
	explicit Viewport(int dynamicCtor);
	~Viewport() override;

	virtual void addExtraModels(ModelDirtyCollector *collector);
	virtual void refreshExtraModels(ModelRectRecorder *recorder);

	void invalidate() override;
	void draw(int surface, const RectList *clip) override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;

	virtual int pickObject(const Point *point, Common::String *outName1, Common::String *outName2, Vec3 *outPosition);

	void setIncrementalRendering(bool enable);
	void setSceneHandle(int handle, bool force, bool activate);

	int getIncrementalRenderState() const { return _incrementalRenderState; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Viewport *object, Persist *persist, int version);
	static Viewport *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

	static int updateModelLightFromFloor(GModel *model, void *argument);

private:
	friend class Scene;

	static int collectTextureFlag(const Common::String *name, int visible, void *entries);
	static void collectPickedHandle(ModelObject *object, const Point *point, Common::Array<int> *handles);

	int _sceneHandle;
	SceneData *_sceneData;
	int _incrementalRenderState;
};

class ViewportStateGuard {
public:
	ViewportStateGuard(const Rect *rect, float fov, bool rebuildSurfaces);
	~ViewportStateGuard();

	void capture();

private:
	bool _rebuildSurfaces;
	Rect _viewportRect;
	float _savedNearDist;
	float _savedFarDist;
	float _savedFov;
	Vec3 _globalLight;
	float _savedCameraHeading;
	float _savedCameraPitch;
	Vec3 _savedCameraTarget;
	float _savedCameraDistance;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_VIEWPORTS_H
