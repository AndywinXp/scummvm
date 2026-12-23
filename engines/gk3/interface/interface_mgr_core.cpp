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
#include "gk3/events/layer_event.h"
#include "gk3/interface/app.h"
#include "gk3/interface/control.h"
#include "gk3/interface/cursor.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/private_bottom_layer.h"
#include "gk3/interface/tool_tip.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

InterfaceMgr::InterfaceMgr() : _lastCursor(nullptr), _cursor(nullptr), _cursorDirty(true), _lastToolTip(nullptr), _toolTip(nullptr), _toolTipDirty(true), _globalLayer(nullptr), _pausingGlobalLayer(nullptr), _privateBottomLayer(nullptr), _pendingLayer(nullptr), _activatePairPending(false), _mouseCaptured(nullptr), _keyCaptured(nullptr), _updateOnLayerChange(true), _uiTranslator(nullptr), _mouseX(Point::kInvalidCoordinate), _mouseY(Point::kInvalidCoordinate) {
}

InterfaceMgr::InterfaceMgr(int dynamicCtor) : _lastCursor(nullptr), _cursor(nullptr), _cursorDirty(false), _lastToolTip(nullptr), _toolTip(nullptr), _toolTipDirty(false), _globalLayer(nullptr), _pausingGlobalLayer(nullptr), _privateBottomLayer(nullptr), _pendingLayer(nullptr), _activatePairPending(false), _mouseCaptured(nullptr), _keyCaptured(nullptr), _updateOnLayerChange(false), _uiTranslator(nullptr), _mouseX(Point::kInvalidCoordinate), _mouseY(Point::kInvalidCoordinate) {
}

InterfaceMgr::~InterfaceMgr() {
	delete _cursor;
	_cursor = nullptr;
	delete _toolTip;
	_toolTip = nullptr;
	delete _globalLayer;
	_globalLayer = nullptr;
	delete _pausingGlobalLayer;
	_pausingGlobalLayer = nullptr;
	delete _privateBottomLayer;
	_privateBottomLayer = nullptr;
	delete _uiTranslator;
	_uiTranslator = nullptr;
	_layerStack.clear();
}

InterfaceMgr *InterfaceMgr::createInstance() {
	return new InterfaceMgr(0);
}

void InterfaceMgr::serializeFieldsCallback(InterfaceMgr *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void InterfaceMgr::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	persist->persistInstanceReference("mLastCursor", (void **)&_lastCursor, ClassInfo::findByName("CursorSpec"));
	persist->persistInstanceReference("mCursor", (void **)&_cursor, ClassInfo::findByName("Cursor"));
	persist->persistInstanceReference("mLastToolTip", (void **)&_lastToolTip, ClassInfo::findByName("ToolTipSpec"));
	persist->persistInstanceReference("mToolTip", (void **)&_toolTip, ClassInfo::findByName("ToolTip"));
	persist->persistInstanceReference("mGlobalLayer", (void **)&_globalLayer, ClassInfo::findByName("Layer"));
	persist->persistInstanceReference("mPausingGlobalLayer", (void **)&_pausingGlobalLayer, ClassInfo::findByName("Layer"));
	persist->persistInstanceReference("mPrivateBottomLayer", (void **)&_privateBottomLayer, ClassInfo::findByName("Layer"));
	persist->persistDeque("mLayerStack", &_layerStack, kScopeObject);
	persist->persistInstanceReference("mPendingLayer", (void **)&_pendingLayer, ClassInfo::findByName("Layer"));
	Persist::persistBool(persist, "mActivatePairPending", &_activatePairPending);
	persist->persistInstanceReference("mMouseCaptured", (void **)&_mouseCaptured, ClassInfo::findByName("Control"));
	persist->persistInstanceReference("mKeyCaptured", (void **)&_keyCaptured, ClassInfo::findByName("EventHandler"));
	Persist::persistBool(persist, "mUpdateOnLayerChange", &_updateOnLayerChange, &defaultFalse);
	persist->persistInstanceReference("mUITranslator", (void **)&_uiTranslator, ClassInfo::findByName("UITranslator"));

	if (!persist->isSaving()) {
		_cursorDirty = true;
		_toolTipDirty = true;
		_mouseX = Point::kInvalidCoordinate;
		_mouseY = Point::kInvalidCoordinate;
	}
}

void InterfaceMgr::init() {
	_globalLayer = new Layer(g_engine->getScreenRect());

	if (Gk3Engine::isDeveloperMode())
		_globalLayer->_layerName = "GlobalLayer";

	_globalLayer->enable();
	_globalLayer->setVisible(true);
	_globalLayer->dispatchEvent(LayerEvent::makeOpeningEvent(nullptr, _globalLayer));
	_globalLayer->dispatchEvent(LayerEvent::makeActivatedEvent(nullptr, _globalLayer));

	_pausingGlobalLayer = new Layer(g_engine->getScreenRect());

	if (Gk3Engine::isDeveloperMode())
		_pausingGlobalLayer->_layerName = "PausingGlobalLayer";

	_pausingGlobalLayer->enable();
	_pausingGlobalLayer->setVisible(true);
	_pausingGlobalLayer->dispatchEvent(LayerEvent::makeOpeningEvent(nullptr, _pausingGlobalLayer));
	_pausingGlobalLayer->dispatchEvent(LayerEvent::makeActivatedEvent(nullptr, _pausingGlobalLayer));

	_privateBottomLayer = new PrivateBottomLayer();

	LayerStackEntry entry;

	entry.layer = _privateBottomLayer;
	_layerStack.push_back(entry);
	_privateBottomLayer->dispatchEvent(LayerEvent::makeOpeningEvent(nullptr, _privateBottomLayer));
	_privateBottomLayer->dispatchEvent(LayerEvent::makeActivatedEvent(nullptr, _privateBottomLayer));
	_lastCursor = g_engine->getApp()->getCursorMgr()->getSpec(nullptr, 1);
	_cursor = new Cursor();
	_cursor->setNormalSpec(_lastCursor);
	g_engine->setMousePosition(g_engine->getScreenCenter());
	_toolTip = new ToolTip();
	_uiTranslator = new UITranslator();
}

void InterfaceMgr::restartCursorFade() {
	_cursor->restartFadeTimer();
}

void InterfaceMgr::updateCursorAtMouse(bool force) {
	Point position;

	g_engine->getMousePosition(&position);
	updateCursor(&position, force);
}

void InterfaceMgr::updateToolTipAtMouse() {
	Point position;

	g_engine->getMousePosition(&position);
	updateToolTip(&position);
}

} // End of namespace Gk3
