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

#ifndef GK3_GAME_BRIDGE_VIEWPORT_H
#define GK3_GAME_BRIDGE_VIEWPORT_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/graphics/viewport.h"

namespace Gk3 {

class BridgeScene;
class ClassInfo;
class ModelDirtyCollector;
class ModelRectRecorder;
class Persist;
class SceneData;

class BridgeViewport : public Viewport {
public:
	BridgeViewport(SceneData *sceneData, const Rect *rect);
	explicit BridgeViewport(int dynamicCtor);
	~BridgeViewport() override;

	void addExtraModels(ModelDirtyCollector *collector) override;
	void refreshExtraModels(ModelRectRecorder *recorder) override;
	int pickObject(const Point *point, Common::String *outName1, Common::String *outName2, Vec3 *outPosition) override;

	void setScene(BridgeScene *scene) { _scene = scene; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(BridgeViewport *object, Persist *persist, int version);
	static BridgeViewport *createInstance();
	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();

private:
	BridgeScene *_scene;
};

} // End of namespace Gk3

#endif // GK3_GAME_BRIDGE_VIEWPORT_H
