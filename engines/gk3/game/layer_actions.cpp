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

#include "gk3/gk3.h"
#include "gk3/base/notify_targets.h"
#include "gk3/game/layer_actions.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layers.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

LayerOpener::LayerOpener(int layerId, int mode) : GenericWaiterAction() {
	ClassInfo::registerObject("LayerOpener", this);

	_layer = layerId;
	_saveAmbient = mode;
}

LayerOpener::LayerOpener(int dynamicCtor) : GenericWaiterAction(dynamicCtor) {
	ClassInfo::registerObject("LayerOpener", this);
}

LayerOpener::~LayerOpener() {
	ClassInfo::unregisterObject("LayerOpener", this);
}

void *LayerOpener::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "LayerOpener", kInstanceKindHeap);
}

void LayerOpener::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *LayerOpener::initClassInfo() {
	static const char *const parents[] = {"GenericWaiterAction"};

	return new ClassInfo("LayerOpener", 1, 16, 500, reinterpret_cast<CreateInstanceFunction>(&LayerOpener::createInstance), reinterpret_cast<PersistCallbackFunction>(&LayerOpener::serializeFieldsCallback), nullptr, 1, parents);
}

LayerOpener *LayerOpener::createInstance() {
	return new LayerOpener(0);
}

void LayerOpener::serializeFieldsCallback(LayerOpener *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void LayerOpener::serializeFields(Persist *persist, int version) {
	const int defaultLayerType = -1;
	const int defaultSaveAmbient = 0;

	persist->persistLayerTypeText("mLayer", &_layer, &defaultLayerType);
	persist->persistBoolTextInt("mSaveAmbient", &_saveAmbient, &defaultSaveAmbient);
}

void LayerOpener::execute(const Notify *notify) {
	g_engine->getApp()->getLayerMgr()->push(_layer, _saveAmbient);

	Notify result(notify);
	g_engine->postNotify(&result);
}

LayerCloser::LayerCloser(int layerId) : GenericWaiterAction() {
	ClassInfo::registerObject("LayerCloser", this);

	_layer = layerId;
}

LayerCloser::LayerCloser(uint32 dynamicCtor) : GenericWaiterAction((int)dynamicCtor) {
	ClassInfo::registerObject("LayerCloser", this);
}

LayerCloser::~LayerCloser() {
	ClassInfo::unregisterObject("LayerCloser", this);
}

void *LayerCloser::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "LayerCloser", kInstanceKindHeap);
}

void LayerCloser::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *LayerCloser::initClassInfo() {
	static const char *const parents[] = {"GenericWaiterAction"};

	return new ClassInfo("LayerCloser", 1, 12, 500, reinterpret_cast<CreateInstanceFunction>(&LayerCloser::createInstance), reinterpret_cast<PersistCallbackFunction>(&LayerCloser::serializeFieldsCallback), nullptr, 1, parents);
}

LayerCloser *LayerCloser::createInstance() {
	return new LayerCloser((uint32)0);
}

void LayerCloser::serializeFieldsCallback(LayerCloser *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void LayerCloser::serializeFields(Persist *persist, int version) {
	const int defaultLayerType = -1;

	persist->persistLayerTypeText("mLayer", &_layer, &defaultLayerType);
}

void LayerCloser::execute(const Notify *notify) {
	g_engine->getApp()->getLayerMgr()->popIfTopMode1(_layer);

	Notify result(notify);
	g_engine->postNotify(&result);
}

} // End of namespace Gk3
