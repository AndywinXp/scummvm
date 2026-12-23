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

#include "common/debug.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/rect_list.h"
#include "gk3/base/vector3.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/animator.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_angle.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/dev/dev_control.h"
#include "gk3/game/model_object.h"
#include "gk3/game/noun_list.h"
#include "gk3/game/noun_object.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/verb_chooser.h"
#include "gk3/game/verb_table.h"
#include "gk3/graphics/viewport.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"

namespace Gk3 {

static const uint32 kHotSpotInterval = 100;
static const int kInspectVerb = 108;
static const int kUninspectVerb = 109;
static const int kWalkDone = 5;

bool Scene::isViewportDragMode() {
	return _isDragMode && Gk3Engine::getExecutableMode() == kExecutableModeRelease && g_engine->getApp()->getDevControl()->isConstructionModeActive();
}

void Scene::update(uint32 time) {
	Point point;

	g_engine->getMousePosition(&point);

	if ((_hotSpotInvalid || point.x != _lastCursorUpdate.x || point.y != _lastCursorUpdate.y) && _lastHotSpotUpdate < time - kHotSpotInterval) {
		_hotSpotInvalid = false;
		_lastCursorUpdate = point;
		_lastHotSpotUpdate = time;
		updateCursorAtPoint(&point);
	}
}

int Scene::onLeftClick(const Point *point, int buttons) {
	App *app = g_engine->getApp();
	bool developer = Gk3Engine::getExecutableMode() == kExecutableModeRelease;

	if (_hook && _hook->onLeftClick(point, buttons))
		return 1;

	if (developer && buttons == 16 && app->getDevControl()->isConstructionModeActive()) {
		_isDragMode = !_isDragMode;
		app->getInterfaceMgr()->_cursorDirty = true;
		return 1;
	}

	if (isViewportDragMode())
		return 1;

	Common::String modelName;
	Common::String textureName;
	Vec3 hitPosition;
	if (!_viewport->pickObject(point, &modelName, &textureName, &hitPosition))
		return 0;

	if (developer && (g_engine->getDebugManagerFlag(27) || (buttons & 8))) {
		Vector3 offset;
		const char *shownModel = modelName.empty() ? "<no model name>" : modelName.c_str();
		const char *shownTexture = textureName.empty() ? "<unknown texture>" : textureName.c_str();

		Vector3::subtract(&offset.x, &hitPosition.x, &g_engine->getCameraPosition()->x);
		debug("clicked '%s' (noun: %s, tex: %s) at pos=(%.2f,%.2f,%.2f), dist = %.2f", shownModel, Gk3Engine::nounToString(app->getActionMgr()->getTopNounList()->getNounIdByName(modelName.c_str())).c_str(), shownTexture, hitPosition.x, hitPosition.y, hitPosition.z, offset.length());

		if (buttons & 8)
			return 1;
	}

	if (onModelClick(point, buttons, &modelName, &hitPosition) || handleModelClick(point, buttons, &modelName, &hitPosition))
		return 1;

	return 0;
}

bool Scene::handleModelClick(const Point *point, int buttons, const Common::String *modelName, const Vec3 *hitPosition) {
	App *app = g_engine->getApp();
	bool controlOnly = (buttons & 0x38) == 0x10;

	if (modelName->compareToIgnoreCase(_sceneData->getFloorName()) == 0) {
		if (!controlOnly) {
			app->getActionMgr()->startFloorClickAction(hitPosition);
			return true;
		}

		return false;
	}

	NounList *nouns = app->getActionMgr()->getTopNounList();
	int nounId = nouns->getNounIdByName(modelName->c_str());
	if (!nounId)
		return false;

	NounObject *noun = nouns->findNounByName(modelName->c_str());
	int verb = noun->getDefaultVerb();
	if (!controlOnly && verb) {
		app->getActionMgr()->playAction(nounId, verb, noun, 1, 0);
		return true;
	}

	if (!noun->hasActiveAction())
		return false;

	if (!controlOnly) {
		VerbChooser::create(noun, point, false);
		return true;
	}

	bool blockWalking = false;
	Actor *actor = app->getAnimator()->findActorById(nounId);
	if (actor)
		blockWalking = actor->getWalkerMgr()->getCurWalkState() != kWalkDone;

	bool inBounds = true;
	CameraAngle angle;
	ModelObject *model = g_engine->getCurrentScene()->getSceneData()->getModelFromNoun(nounId);
	if (model) {
		Vec3 position;

		model->fillInspectCameraAngle(&angle);
		angle.spec.getPosition(&position.x);
		inBounds = app->getCamera()->isPathInBounds(&position.x);
	}

	Camera *camera = app->getCamera();
	if (camera->_forceCameraCuts || blockWalking || !inBounds)
		return true;

	ModelObject *last = camera->_lastObject;
	if (last && Gk3Engine::stringsEqualIgnoreCase(noun->getName(), last->getName()))
		app->getActionMgr()->playAction(nounId, kUninspectVerb, noun, 1, 0);
	else if (noun->hasAction(kInspectVerb))
		app->getActionMgr()->playAction(nounId, kInspectVerb, noun, 1, 0);

	return true;
}

int Scene::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	if (isViewportDragMode())
		return 1;

	int handled = 0;

	if (_hook)
		handled = _hook->onMouseMoveWithButtons(point, delta, buttons);

	if (!handled)
		_hotSpotInvalid = true;

	return 0;
}

void Scene::draw(int surface, const RectList *clip) {
	const Rect *screen = g_engine->getScreenRectCopy3();
	if (_rect.left != screen->left || _rect.top != screen->top || _rect.right != screen->right || _rect.bottom != screen->bottom) {
		for (uint32 i = 0; i < clip->getCount(); i++) {
			Rect part;
			if (part.intersect(&clip->getRect(i), &_leftBorder))
				g_engine->fillRects(0, &part, 1);

			if (part.intersect(&clip->getRect(i), &_topBorder))
				g_engine->fillRects(0, &part, 1);

			if (part.intersect(&clip->getRect(i), &_rightBorder))
				g_engine->fillRects(0, &part, 1);

			if (part.intersect(&clip->getRect(i), &_bottomBorder))
				g_engine->fillRects(0, &part, 1);
		}
	}

	_viewport->draw(surface, clip);
	_moveResize.drawStats(surface, clip);
	HookControl::draw(surface, clip);
}

void Scene::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);

	if (_viewport)
		_viewport->setRect(newRect);

	Rect screen = *g_engine->getScreenRectCopy3();

	screen.getBorderRects(newRect, &_leftBorder, &_topBorder, &_rightBorder, &_bottomBorder);
	g_engine->getApp()->getCamera()->setRect(g_engine->getScreenRectCopy3());
}

void Scene::onGameEvent(int eventId) {
	if (eventId == 2)
		g_engine->updateAllModelLights();
}

void Scene::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	applyConfiguredAspectRatio();
}

void Scene::onDisable(int time) {
	_isActive = false;

	if (isViewportDragMode())
		_moveResize.onCaptureLost(time);
}

int Scene::onLeftDown(const Point *point) {
	if (isViewportDragMode())
		return _moveResize.startResize(point);

	return HookControl::onLeftDown(point);
}

int Scene::onMouseMove(const Point *point) {
	if (isViewportDragMode())
		return 1;

	return HookControl::onMouseMove(point);
}

int Scene::onLeftUp(const Point *point) {
	if (isViewportDragMode())
		return 1;

	return HookControl::onLeftUp(point);
}

int Scene::onDragBegin(const Point *point, const Point *delta, int buttons) {
	if (isViewportDragMode())
		return _moveResize.startMove(point, delta, buttons);

	if (_hook)
		return _hook->onDragBegin(point, delta, buttons);

	return 0;
}

int Scene::onDrag(const Point *point, const Point *delta, int buttons) {
	if (isViewportDragMode())
		return _moveResize.updateDrag(point, delta, buttons);

	if (_hook)
		return _hook->onDrag(point, delta, buttons);

	return 0;
}

int Scene::onDragEnd(const Point *point, int buttons) {
	if (isViewportDragMode())
		return _moveResize.onMouseUp(point, buttons);

	if (_hook)
		return _hook->onDragEnd(point, buttons);

	return 0;
}

CursorSpec *Scene::getCursorAt(const Point *point) {
	if (isViewportDragMode())
		return _moveResize.getCursorAt(point);

	return HookControl::getCursorAt(point);
}

void Scene::updateCursorAtPoint(const Point *point) {
	Common::String modelName;
	if (_viewport->pickObject(point, &modelName, nullptr, nullptr)) {
		if (onModelHover(point, &modelName)) {
			_selectNoun = 0;
			_firstSelectCursor = false;
			return;
		}

		if (setCursorForModel(point, &modelName))
			return;
	}

	setCursor(g_engine->getApp()->getCursorMgr()->getSpec(nullptr, 1));
	_selectNoun = 0;
	_firstSelectCursor = false;
}

bool Scene::setCursorForModel(const Point *point, const Common::String *modelName) {
	App *app = g_engine->getApp();
	NounList *nouns = app->getActionMgr()->getTopNounList();
	if (!nouns->getNounIdByName(modelName->c_str()))
		return false;

	NounObject *noun = nouns->findNounByName(modelName->c_str());
	int verb = noun->getDefaultVerb();
	if (verb) {
		setCursor(app->getCursorMgr()->getSpec(VerbTable::getCursor(verb), 0));
		_selectNoun = 0;
		_firstSelectCursor = false;
		return true;
	}

	if (noun->hasMyScript()) {
		if (noun->getId() != _selectNoun) {
			if (!_firstSelectCursor) {
				setCursor(app->getCursorMgr()->getSpec("c_zoom", 0));
				_firstSelectCursor = true;
			} else {
				setCursor(app->getCursorMgr()->getSpec("c_zoom_2", 0));
				_firstSelectCursor = false;
			}

			_selectNoun = noun->getId();
		}

		return true;
	}

	return false;
}

} // End of namespace Gk3
