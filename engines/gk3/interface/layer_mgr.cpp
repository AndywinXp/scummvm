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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/interface/app.h"
#include "gk3/interface/caption_mgr.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/rc_bar_popper.h"
#include "gk3/interface/wait_cursor.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

LayerMgr::LayerMgr() : _captionMgr(nullptr), _invalidSlot(nullptr) {
	for (int i = 0; i < kLayerCount; i++)
		_layers[i] = nullptr;

	RCBarPopper::getInstance();
}

LayerMgr::LayerMgr(int dynamicCtor) : _captionMgr(nullptr), _invalidSlot(nullptr) {
	for (int i = 0; i < kLayerCount; i++)
		_layers[i] = nullptr;
}

LayerMgr::~LayerMgr() {
	if (RCBarPopper::hasInstance())
		RCBarPopper::destroyInstance();

	delete _captionMgr;
	_captionMgr = nullptr;

	for (int i = 0; i < kLayerCount; i++) {
		delete _layers[i];
		_layers[i] = nullptr;
	}
}

LayerMgr *LayerMgr::createInstance() {
	return new LayerMgr(0);
}

void LayerMgr::serializeFieldsCallback(LayerMgr *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void LayerMgr::serializeFields(Persist *persist, int version) {
	persist->persistLayerPtrRange("mLayers", _layers, _layers + kLayerCount, true);
	persist->persistInstanceReference("mCaptionMgr", (void **)&_captionMgr, ClassInfo::findByName("CaptionMgr"));
}

void LayerMgr::push(int index, int mode) {
	Layer *layer = *getLayerSlot(index, true);
	if (!layer) {
		warning("LayerMgr::push(): there is no layer %d", index);
		return;
	}

	layer->push(mode);
}

void LayerMgr::popIfTopMode1(int index) {
	Layer *layer = *getLayerSlot(index, false);
	if (!layer) {
		warning("LayerMgr::popIfTopMode1(): there is no layer %d", index);
		return;
	}

	layer->popIfTopMode1();
}

void LayerMgr::popIfTopMode0(int index) {
	Layer *layer = *getLayerSlot(index, false);
	if (!layer) {
		warning("LayerMgr::popIfTopMode0(): there is no layer %d", index);
		return;
	}

	layer->popIfTopMode0();
}

void LayerMgr::popAboveMode1(int index) {
	WaitCursor waitCursor;
	InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();
	bool updateOnLayerChange = interfaceMgr->_updateOnLayerChange;

	interfaceMgr->_updateOnLayerChange = false;

	while (!g_engine->getApp()->getInterfaceMgr()->_layerStack.empty() && !isTop(index))
		popIfTopMode1(getTopLayerIndex());

	g_engine->getApp()->getInterfaceMgr()->_updateOnLayerChange = updateOnLayerChange;
}

void LayerMgr::popAboveMode0(int index) {
	WaitCursor waitCursor;

	g_engine->getApp()->getInterfaceMgr()->_updateOnLayerChange = false;

	while (!g_engine->getApp()->getInterfaceMgr()->_layerStack.empty() && !isTop(index))
		popIfTopMode0(getTopLayerIndex());
}

int LayerMgr::indexOf(Layer *layer) {
	for (int index = 0; index <= kLayerCount; index++) {
		const void *slot = index < kLayerCount ? (const void *)_layers[index] : (const void *)_captionMgr;
		if (slot == (const void *)layer)
			return index;
	}

	return -1;
}

int LayerMgr::getTopLayerIndex() {
	return indexOf(InterfaceMgr::getTopOrPendingLayer());
}

bool LayerMgr::hasLayer(int index) {
	if (index < 0 || index >= kLayerCount) {
		warning("LayerMgr::hasLayer(): layer index %d out of range", index);
		return false;
	}

	return _layers[index] != nullptr;
}

bool LayerMgr::isTop(int index) {
	Layer *layer = *getLayerSlot(index, false);
	if (layer)
		return layer->isTop();

	return false;
}

bool LayerMgr::isOpen(int index) {
	Layer *layer = *getLayerSlot(index, false);
	if (layer)
		return layer->isOpen();

	return false;
}

void LayerMgr::destroySidneyMgr() {
	if (hasLayer(16)) {
		delete _layers[16];
		_layers[16] = nullptr;
	}
}

void LayerMgr::destroyTitleLayer() {
	if (hasLayer(18)) {
		g_engine->getApp()->getInterfaceMgr()->removeLayerFromStack(_layers[18]);
		delete _layers[18];
		_layers[18] = nullptr;
	}
}

CaptionMgr *LayerMgr::getCaptionMgr() {
	if (!_captionMgr)
		_captionMgr = new CaptionMgr();

	return _captionMgr;
}

bool LayerMgr::hasCaptionMgr() {
	return _captionMgr != nullptr;
}

} // End of namespace Gk3
