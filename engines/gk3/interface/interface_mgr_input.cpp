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

#include "gk3/gk3.h"
#include "gk3/events/action_event.h"
#include "gk3/events/game_event.h"
#include "gk3/dev/dev_control.h"
#include "gk3/game/generics.h"
#include "gk3/host/g_mouse.h"
#include "gk3/interface/app.h"
#include "gk3/interface/control.h"
#include "gk3/interface/cursor.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/tool_tip.h"
#include "gk3/interface/ui_translator.h"

namespace Gk3 {

void InterfaceMgr::dispatchEvent(const RefPtr<ActionEvent> &event) {
	ActionEvent *action = event.get();
	if (action->getCategory() == 6) {
		if (static_cast<GameEvent *>(action)->getValue() == 3) {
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
			g_engine->doFrame(0, 0, 0);
			oldLayer->captureBorders(g_engine->getPrimarySprite(), &rect);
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

} // End of namespace Gk3
