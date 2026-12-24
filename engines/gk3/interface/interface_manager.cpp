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
#include "common/keyboard.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/rect.h"
#include "gk3/dev/dev_control.h"
#include "gk3/dev/report_scope.h"
#include "gk3/events/game_progress_event.h"
#include "gk3/events/interface_event.h"
#include "gk3/events/layer_event.h"
#include "gk3/game/generics.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/host/g_mouse.h"
#include "gk3/interface/app.h"
#include "gk3/interface/control.h"
#include "gk3/interface/cursor.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/private_bottom_layer.h"
#include "gk3/interface/tool_tip.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

InterfaceMgr::InterfaceMgr() : _lastCursor(nullptr), _cursor(nullptr), _cursorDirty(true), _lastToolTip(nullptr), _toolTip(nullptr), _toolTipDirty(true), _globalLayer(nullptr), _pausingGlobalLayer(nullptr), _privateBottomLayer(nullptr), _pendingLayer(nullptr), _activatePairPending(false), _mouseCaptured(nullptr), _keyCaptured(nullptr), _updateOnLayerChange(true), _uiTranslator(nullptr), _mouseX(Point::kInvalidCoordinate), _mouseY(Point::kInvalidCoordinate) {
	ClassInfo::registerObject("InterfaceMgr", this);
}

InterfaceMgr::InterfaceMgr(int dynamicCtor) : _lastCursor(nullptr), _cursor(nullptr), _cursorDirty(false), _lastToolTip(nullptr), _toolTip(nullptr), _toolTipDirty(false), _globalLayer(nullptr), _pausingGlobalLayer(nullptr), _privateBottomLayer(nullptr), _pendingLayer(nullptr), _activatePairPending(false), _mouseCaptured(nullptr), _keyCaptured(nullptr), _updateOnLayerChange(false), _uiTranslator(nullptr), _mouseX(Point::kInvalidCoordinate), _mouseY(Point::kInvalidCoordinate) {
	ClassInfo::registerObject("InterfaceMgr", this);
}

InterfaceMgr::~InterfaceMgr() {
	ClassInfo::unregisterObject("InterfaceMgr", this);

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

ClassInfo *InterfaceMgr::initClassInfo() {
	return new ClassInfo("InterfaceMgr", 3, 120, 200, reinterpret_cast<CreateInstanceFunction>(&InterfaceMgr::createInstance), reinterpret_cast<PersistCallbackFunction>(&InterfaceMgr::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *InterfaceMgr::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "InterfaceMgr", kInstanceKindHeap);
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
	persist->persistDeque("mLayerStack", &_layerStack, kScopeMember);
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

int32 InterfaceMgr::getTopLayerTime(int32 currentTime) {
	if (_layerStack.empty()) {
		warning("InterfaceMgr::getTopLayerTime(): the layer stack is empty");
		return currentTime;
	}

	Layer *layer = _layerStack.back().layer;
	if (!layer->_isActive)
		currentTime = layer->_savedTime;

	return currentTime - layer->_timeDelay;
}

Layer *InterfaceMgr::getTopOrPendingLayer() {
	InterfaceMgr *interfaceMgr = Gk3Engine::getInterfaceMgr();
	if (!interfaceMgr) {
		warning("InterfaceMgr::getTopOrPendingLayer(): no interface manager");
		return nullptr;
	}

	if (interfaceMgr->_pendingLayer)
		return interfaceMgr->_pendingLayer;

	if (interfaceMgr->_layerStack.empty()) {
		warning("InterfaceMgr::getTopOrPendingLayer(): the layer stack is empty");
		return nullptr;
	}

	return interfaceMgr->_layerStack.back().layer;
}

void InterfaceMgr::setMouseCapture(Control *control) {
	Control *previous = _mouseCaptured;

	_mouseCaptured = control;

	if (previous)
		previous->dispatchEvent(InterfaceEvent::create(1026));
}

void InterfaceMgr::releaseMouseCapture() {
	Control *previous = _mouseCaptured;

	_mouseCaptured = nullptr;

	if (previous)
		previous->dispatchEvent(InterfaceEvent::create(1026));
}

void InterfaceMgr::releaseMouseCaptureIf(Control *control) {
	if (_mouseCaptured == control)
		releaseMouseCapture();
}

void InterfaceMgr::setKeyCapture(Control *control) {
	EventHandler *previous = _keyCaptured;

	_keyCaptured = control;

	if (previous)
		previous->dispatchEvent(InterfaceEvent::create(1027));
}

void InterfaceMgr::releaseKeyCapture() {
	EventHandler *previous = _keyCaptured;

	_keyCaptured = nullptr;

	if (previous)
		previous->dispatchEvent(InterfaceEvent::create(1027));
}

void InterfaceMgr::releaseKeyCaptureIf(Control *control) {
	if (_keyCaptured == control)
		releaseKeyCapture();
}

bool InterfaceMgr::isLayerOnStack(Layer *layer) {
	for (int32 i = (int32)_layerStack.size() - 1; i >= 0; i--) {
		if (_layerStack[i].layer == layer)
			return true;
	}

	return false;
}

void InterfaceMgr::removeLayerFromStack(Layer *layer) {
	for (uint32 i = 0; i < _layerStack.size(); i++) {
		if (_layerStack[i].layer == layer) {
			_layerStack.remove_at(i);
			return;
		}
	}
}

void InterfaceMgr::invalidateCursorAndToolTip(Control *control) {
	_cursorDirty = true;

	if ((void *)control != (void *)_toolTip) {
		_lastToolTip = nullptr;
		_toolTipDirty = true;
	}
}

void InterfaceMgr::dispatchEvent(const RefPtr<InterfaceEvent> &event) {
	InterfaceEvent *action = event.get();
	if (action->getCategory() == 6) {
		if (static_cast<GameProgressEvent *>(action)->getValue() == 3) {
			releaseMouseCapture();
			releaseKeyCapture();
			g_engine->resetMouseState();
		}
	}

	int id = action->getId();
	bool broadcastToAll = id > 1124;

	if (id >= 1024 && id <= 1025 && _activatePairPending)
		return;

	_toolTip->dispatchEvent(event);
	_globalLayer->dispatchEvent(event);

	if (_pausingGlobalLayer->_isActive || id == 1024 || broadcastToAll) {
		_pausingGlobalLayer->dispatchEvent(event);

		if (broadcastToAll) {
			Common::Array<Layer *> targets;

			for (uint32 i = 0; i < _layerStack.size(); i++) {
				Layer *layer = _layerStack[i].layer;
				bool found = false;

				for (uint32 j = 0; j < targets.size(); j++) {
					if (targets[j] == layer) {
						found = true;
						break;
					}
				}

				if (!found)
					targets.push_back(layer);
			}

			LayerMgr *layerMgr = g_engine->getApp()->getLayerMgr();

			for (int i = 0; i != LayerMgr::kLayerCount; i++) {
				if (layerMgr->hasLayer(i)) {
					Layer *layer = *layerMgr->getLayerSlot(i, true);
					bool found = false;

					for (uint32 j = 0; j < targets.size(); j++) {
						if (targets[j] == layer) {
							found = true;
							break;
						}
					}

					if (!found)
						targets.push_back(layer);
				}
			}

			for (uint32 i = 0; i < targets.size(); i++)
				targets[i]->dispatchEvent(event);

			if (Gk3Engine::isDeveloperMode() && g_engine->getApp()->getDevControl())
				g_engine->getApp()->getDevControl()->dispatchEvent(event);

			return;
		}
	}

	_layerStack.back().layer->dispatchEvent(event);
}

int InterfaceMgr::pollKeys() {
	int result = _globalLayer->pollKeys();
	if (!result) {
		if (!_pausingGlobalLayer->_isActive || !(result = _pausingGlobalLayer->pollKeys())) {
			result = _uiTranslator->pollKeys();
			if (!result)
				return _layerStack.back().layer->pollKeys();
		}
	}

	return result;
}

void InterfaceMgr::draw(int surface, const RectList *clip) {
	if (_cursorDirty) {
		_cursorDirty = false;
		updateCursorAtMouse(false);
	}

	if (_toolTipDirty) {
		_toolTipDirty = false;
		updateToolTipAtMouse();
	}

	if (_layerStack.size() > 1)
		_layerStack[_layerStack.size() - 2].layer->drawBorders(surface, clip);

	_layerStack.back().layer->draw(surface, clip);

	if (_pausingGlobalLayer->_isActive)
		_pausingGlobalLayer->draw(surface, clip);

	_globalLayer->draw(surface, clip);
	_toolTip->draw(surface, clip);
}

int InterfaceMgr::onMiddleClick(const Point *point, int buttons) {
	return onKeyDown(Common::KEYCODE_ESCAPE, 0);
}

int InterfaceMgr::onMouseMove(const Point *point) {
	updateCursor(point, false);
	updateToolTip(point);
	_toolTip->onMouseMove(point);
	return dispatchMouseEvent(point, &EventHandler::onMouseMove);
}

int InterfaceMgr::dispatchMouseEvent(const Point *point, PointEventFunction function) {
	if (_mouseX != point->x || _mouseY != point->y) {
		_mouseX = point->x;
		_mouseY = point->y;
		restartCursorFade();
	}

	if (_mouseCaptured) {
		int result = (_mouseCaptured->*function)(point);
		if (result)
			return result;
	}

	int result = (_globalLayer->*function)(point);
	if (!result) {
		if (!_pausingGlobalLayer->_isActive || !(result = (_pausingGlobalLayer->*function)(point)))
			return (_layerStack.back().layer->*function)(point);
	}

	return result;
}

int InterfaceMgr::dispatchMouseButtonEvent(const Point *point, int buttons, PointButtonsEventFunction function) {
	int result = 0;
	if (!_mouseCaptured || !(result = (_mouseCaptured->*function)(point, buttons))) {
		result = (_globalLayer->*function)(point, buttons);
		if (!result) {
			if (!_pausingGlobalLayer->_isActive || !(result = (_pausingGlobalLayer->*function)(point, buttons)))
				return (_layerStack.back().layer->*function)(point, buttons);
		}
	}

	return result;
}

int InterfaceMgr::dispatchDragStart(const Point *point, const Point *delta, int buttons, PointDeltaButtonsEventFunction function) {
	int result = 0;
	if (!_mouseCaptured || !(result = (_mouseCaptured->*function)(point, delta, buttons))) {
		result = (_globalLayer->*function)(point, delta, buttons);
		if (!result) {
			if (!_pausingGlobalLayer->_isActive || !(result = (_pausingGlobalLayer->*function)(point, delta, buttons)))
				return (_layerStack.back().layer->*function)(point, delta, buttons);
		}
	}

	return result;
}

int InterfaceMgr::dispatchMouseMoveWithButtons(const Point *point, const Point *delta, int buttons, PointDeltaButtonsEventFunction function) {
	int result = 0;
	if (!_mouseCaptured || !(result = (_mouseCaptured->*function)(point, delta, buttons))) {
		result = (_globalLayer->*function)(point, delta, buttons);
		if (!result) {
			if (!_pausingGlobalLayer->_isActive || !(result = (_pausingGlobalLayer->*function)(point, delta, buttons)))
				return (_layerStack.back().layer->*function)(point, delta, buttons);
		}
	}

	return result;
}

int InterfaceMgr::dispatchKeyEvent(int key, int modifiers, KeyEventFunction function) {
	int result = 0;

	restartCursorFade();

	if (!_keyCaptured || !(result = (_keyCaptured->*function)(key, modifiers))) {
		result = (_globalLayer->*function)(key, modifiers);
		if (!result) {
			if (!_pausingGlobalLayer->_isActive || !(result = (_pausingGlobalLayer->*function)(key, modifiers))) {
				result = (_uiTranslator->*function)(key, modifiers);
				if (!result)
					return (_layerStack.back().layer->*function)(key, modifiers);
			}
		}
	}

	return result;
}

void InterfaceMgr::activateLayer(Layer *layer) {
	_activatePairPending = false;
	restartCursorFade();

	if (layer)
		layer->enable();

	_toolTip->enable();

	Point position;

	g_engine->getMousePosition(&position);
	updateCursor(&position, true);
	updateToolTip(&position);

	if (_updateOnLayerChange)
		g_engine->invalidateScreen();
}

void InterfaceMgr::beginLayerChange(Layer *newLayer, Layer *oldLayer) {
	_activatePairPending = true;
	releaseMouseCapture();
	releaseKeyCapture();
	_toolTip->disable();
	restartCursorFade();
	oldLayer->disable();

	if (newLayer) {
		Rect rect = newLayer->getRect();
		const Rect *screenRect = g_engine->getScreenRect();
		if (rect.left != screenRect->left || rect.top != screenRect->top || rect.right != screenRect->right || rect.bottom != screenRect->bottom) {
			GAutoSprite capture;

			g_engine->doFrame(0, 0, 0);
			oldLayer->captureBorders(g_engine->acquireScreenCapture(&capture, false), &rect);
			capture.release();
		}
	}
}

void InterfaceMgr::updateCursor(const Point *point, bool force) {
	CursorSpec *spec;

	if (force || !_mouseCaptured) {
		spec = _globalLayer->getCursorAt(point);
		if (!spec) {
			if (_pausingGlobalLayer->_isActive)
				spec = _pausingGlobalLayer->getCursorAt(point);

			if (!spec) {
				spec = _layerStack.back().layer->getCursorAt(point);
				if (!spec)
					spec = g_engine->getApp()->getCursorMgr()->getSpec(nullptr, 1);
			}
		}
	} else {
		spec = _mouseCaptured->getCursorAt(point);
		if (!spec)
			spec = _lastCursor;
	}

	if (_lastCursor != spec) {
		_lastCursor = spec;
		_cursor->setNormalSpec(spec);
	}
}

void InterfaceMgr::updateToolTip(const Point *point) {
	ToolTipSpec *spec = nullptr;

	if (GMouse::instance().getShowCount() > 0) {
		spec = _globalLayer->getToolTipAt(point);
		if (!spec) {
			if (_pausingGlobalLayer->_isActive)
				spec = _pausingGlobalLayer->getToolTipAt(point);

			if (!spec)
				spec = _layerStack.back().layer->getToolTipAt(point);
		}
	}

	if (_lastToolTip != spec || !spec) {
		_lastToolTip = spec;

		if (spec)
			_toolTip->setSpec(spec);
		else
			_toolTip->resetSpec();
	}
}

int InterfaceMgr::onKeyDown(int key, int modifiers) {
	if (key == Common::KEYCODE_F11) {
		int frontBuffer = (g_engine->getButtonAndModifierState(0) >> 3) & 1;
		return g_engine->getApp()->getGenerics()->screenShot(frontBuffer);
	}

	if (Gk3Engine::isDeveloperMode() && key == Common::KEYCODE_F9)
		return g_engine->getApp()->getGenerics()->qaReport();

	_toolTip->resetSpec();
	return dispatchKeyEvent(key, modifiers, &EventHandler::onKeyDown);
}

int InterfaceMgr::onLeftDown(const Point *point) {
	_toolTip->resetSpec();
	return dispatchMouseEvent(point, &EventHandler::onLeftDown);
}

int InterfaceMgr::onMiddleDown(const Point *point) {
	_toolTip->resetSpec();
	return dispatchMouseEvent(point, &EventHandler::onMiddleDown);
}

int InterfaceMgr::onRightDown(const Point *point) {
	_toolTip->resetSpec();
	return dispatchMouseEvent(point, &EventHandler::onRightDown);
}

int InterfaceMgr::onChar(int key, int modifiers) {
	return dispatchKeyEvent(key, modifiers, &EventHandler::onChar);
}

void InterfaceMgr::dumpLayerInfo(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	int32 count = (int32)_layerStack.size();
	for (int32 position = count; position > 0; position--) {
		const LayerStackEntry &entry = _layerStack[position - 1];
		const char *ambient = "'do not save'";

		if (entry.sndPauseCookie.get())
			ambient = "'save'";

		const Rect &rect = entry.layer->getRect();

		scope.print("Layer %02d (%s): ambient=%s, rect={%d,%d,%d,%d}\n", count - position, entry.layer->getLayerName().c_str(), ambient, rect.left, rect.top, rect.right, rect.bottom);
	}
}

void InterfaceMgr::dumpInputState(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	scope.print("mouse capture is %s\n", _mouseCaptured ? "on" : "off");
	scope.print("keyboard capture is %s\n", _keyCaptured ? "on" : "off");
	scope.print("current modifiers:\n");

	uint32 state = g_engine->getButtonAndModifierState(0);
	if (state) {
		if ((state & 1) == 1)
			scope.print("left mouse button\n");

		if ((state & 2) == 2)
			scope.print("middle mouse button\n");

		if ((state & 4) == 4)
			scope.print("right mouse button\n");

		if ((state & 8) == 8)
			scope.print("shift key\n");

		if ((state & 0x10) == 0x10)
			scope.print("control key\n");

		if ((state & 0x20) == 0x20)
			scope.print("alt key\n");
	} else {
		scope.print("none\n");
	}
}

void Gk3Engine::scaleRect(Rect *rect, const Rect *design, const Rect *screen) {
	if (*design != *screen) {
		double scaleX = (double)(screen->right - screen->left) / (double)(design->right - design->left);
		double scaleY = (double)(screen->bottom - screen->top) / (double)(design->bottom - design->top);

		rect->left = (int32)((double)rect->left * scaleX);
		rect->top = (int32)((double)rect->top * scaleY);
		rect->right = (int32)((double)rect->right * scaleX);
		rect->bottom = (int32)((double)rect->bottom * scaleY);
	}
}

void Gk3Engine::scaleRectToDisplay(Rect *rect) {
	Rect design(0, 0, kDesignScreenWidth, kDesignScreenHeight);

	scaleRect(rect, &design, g_engine->getScreenRect());
}

void Gk3Engine::scaleControlToDisplay(Control *control) {
	if (g_engine->getScreenSize()->x != kDesignScreenWidth || g_engine->getScreenSize()->y != kDesignScreenHeight) {
		Rect rect = control->getRect();
		Rect scaled = rect;

		scaleRectToDisplay(&scaled);
		rect.centerOn(&scaled);
		control->setRect(&rect);
	}
}

} // End of namespace Gk3
