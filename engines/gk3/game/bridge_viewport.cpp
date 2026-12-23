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
#include "common/str.h"

#include "gk3/gk3.h"
#include "gk3/base/vec3.h"
#include "gk3/game/bridge_scene.h"
#include "gk3/game/bridge_viewport.h"
#include "gk3/graphics/model_dirty_collector.h"
#include "gk3/graphics/model_rect_recorder.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

BridgeViewport::BridgeViewport(SceneData *sceneData, const Rect *rect) : Viewport(sceneData, rect), _scene(nullptr) {
}

BridgeViewport::BridgeViewport(int dynamicCtor) : Viewport(dynamicCtor), _scene(nullptr) {
}

BridgeViewport::~BridgeViewport() {
}

BridgeViewport *BridgeViewport::createInstance() {
	return new BridgeViewport(0);
}

void BridgeViewport::serializeFieldsCallback(BridgeViewport *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void BridgeViewport::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("pScene", (void **)&_scene, ClassInfo::findByName("BridgeScene"));
}

void BridgeViewport::addExtraModels(ModelDirtyCollector *collector) {
	for (uint32 i = 0; i < _scene->_bridgeBlocks.size(); i++)
		collector->addHandle(_scene->_bridgeBlocks[i], false);
}

void BridgeViewport::refreshExtraModels(ModelRectRecorder *recorder) {
	for (uint32 i = 0; i < _scene->_bridgeBlocks.size(); i++)
		recorder->recordHandle(_scene->_bridgeBlocks[i]);
}

int BridgeViewport::pickObject(const Point *point, Common::String *outName1, Common::String *outName2, Vec3 *outPosition) {
	int result = Viewport::pickObject(point, outName1, outName2, outPosition);
	Common::Array<int> blocks = _scene->_bridgeBlocks;
	const int *models = nullptr;
	Vec3 hit;

	if (!blocks.empty())
		models = &blocks[0];

	int picked = g_engine->pickModel(models, (int32)blocks.size(), point, &hit);

	if (picked && outName1) {
		char name[32];

		g_engine->getModelName(picked, name, 32);
		*outName1 = name;
		return 1;
	}

	return result;
}

} // End of namespace Gk3
