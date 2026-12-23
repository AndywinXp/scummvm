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

#ifndef GK3_GRAPHICS_VIEWPORT_H
#define GK3_GRAPHICS_VIEWPORT_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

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

	static int updateModelLightFromFloor(GModel *model, void *argument);

private:
	friend class Scene;

	static int collectTextureFlag(const Common::String *name, int visible, void *entries);
	static void collectPickedHandle(ModelObject *object, const Point *point, Common::Array<int> *handles);

	int _sceneHandle;
	SceneData *_sceneData;
	int _incrementalRenderState;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_VIEWPORT_H
