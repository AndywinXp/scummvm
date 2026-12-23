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
#include "gk3/base/callback_mgr.h"
#include "gk3/base/notify.h"
#include "gk3/dev/dev_control.h"
#include "gk3/dev/dev_indicator.h"
#include "gk3/dev/kill_indicator.h"
#include "gk3/interface/app.h"
#include "gk3/interface/menu.h"
#include "gk3/interface/menu_spec.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

DevIndicator::DevIndicator(int modes, int options) : _moveResizeUtil(0xFFFF, 0xFFFF) {
	initMoveResize(modes, options);
}

DevIndicator::DevIndicator(const Point &size, int modes, int options) : _moveResizeUtil(0xFFFF, 0xFFFF) {
	_rect = Rect(0, 0, size.x, size.y);
	initMoveResize(modes, options);
}

DevIndicator::DevIndicator(int dynamicCtor) : ParentControl(dynamicCtor), Observer(dynamicCtor), GNotifyTarget(dynamicCtor), _moveResizeUtil(dynamicCtor), _contextMenu(nullptr) {
}

DevIndicator::~DevIndicator() {
	destroyContextMenu();
}

DevIndicator *DevIndicator::createInstance() {
	return new DevIndicator(0);
}

void DevIndicator::serializeFieldsCallback(DevIndicator *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void DevIndicator::serializeFields(Persist *persist, int version) {
	persist->comment("member: type=%s, owner type=%s", "MoveResizeUtil", "DevIndicator");
	persist->persistInstanceReference("mContextMenu", (void **)&_contextMenu, ClassInfo::findByName("Menu"));
}

void DevIndicator::onDisable(int value) {
	_isActive = false;
	_moveResizeUtil.onCaptureLost(value);
}

int DevIndicator::onLeftDown(const Point *point) {
	if (forwardPointEvent(point, &EventHandler::onLeftDown))
		return 1;

	int result = _moveResizeUtil.startResize(point);
	if (result)
		return 1;

	return result;
}

int DevIndicator::onDragBegin(const Point *point, const Point *delta, int buttons) {
	if (forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDragBegin))
		return 1;

	int result = _moveResizeUtil.startMove(point, delta, buttons);
	if (result)
		return 1;

	return result;
}

int DevIndicator::onDrag(const Point *point, const Point *delta, int buttons) {
	if (forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDrag))
		return 1;

	int result = _moveResizeUtil.updateDrag(point, delta, buttons);
	if (result)
		return 1;

	return result;
}

int DevIndicator::onDragEnd(const Point *point, int buttons) {
	if (forwardPointButtonsEvent(point, buttons, &EventHandler::onDragEnd))
		return 1;

	int result = _moveResizeUtil.onMouseUp(point, buttons);
	if (result)
		return 1;

	return result;
}

void DevIndicator::draw(int surface, const RectList *clip) {
	ParentControl::draw(surface, clip);
	_moveResizeUtil.drawStats(surface, clip);
}

void DevIndicator::setRect(const Rect *rect) {
	Rect constrained;

	_moveResizeUtil.getConstrainedRect(&constrained, rect);
	Control::setRect(&constrained);
}

void DevIndicator::onGizmoChanged(Subject *gizmo) {
}

Menu *DevIndicator::buildMenu(MenuSpec *spec) {
	return nullptr;
}

void DevIndicator::requestRemoval() {
	KillIndicator *kill = new KillIndicator(this);
	CallbackMgr *callbackMgr = g_engine->getApp()->getCallbackMgr();
	Notify notify(callbackMgr->getHandle(), callbackMgr->addCallback(kill));

	g_engine->postNotify(&notify);
}

int DevIndicator::onRightClick(const Point *point, int buttons) {
	MenuSpec spec;

	g_engine->getApp()->getDevControl()->setMenuSpec(&spec);
	spec.orient = 1;
	destroyContextMenu();

	Menu *menu = buildMenu(&spec);
	if (!menu) {
		const Point origin(0, 0);

		menu = new Menu(&origin, &spec, nullptr, true);
	}

	_contextMenu = menu;
	menu->addTitleItem("Inspector", 0);
	menu->addSeparator(1);
	menu->addNotifyItem("Remove", GNotifyTarget::getHandle(), 1, -1);
	menu->moveTo(point);
	g_engine->getApp()->getDevControl()->addChildFirst(menu, true);

	if (!menu->isVisible())
		menu->setVisible(true);

	return 1;
}

CursorSpec *DevIndicator::getCursorAt(const Point *point) {
	CursorSpec *result = ParentControl::getCursorAt(point);
	if (!result)
		return _moveResizeUtil.getCursorAt(point);

	return result;
}

void DevIndicator::onNotifyTarget(int code) {
	if (code == 1)
		requestRemoval();
}

void DevIndicator::onSubjectDestroyed(Subject *subject) {
	requestRemoval();
}

void DevIndicator::onSubjectChanged(Subject *subject) {
	onGizmoChanged(subject);
}

void DevIndicator::initMoveResize(int modes, int options) {
	Rect clientRect;

	_moveResizeUtil.setControl(this);
	_moveResizeUtil.setModes(modes);
	_moveResizeUtil.setOptions(options);
	g_engine->getApp()->getDevControl()->getClientRect(&clientRect);
	_moveResizeUtil.setConstrainRect(&clientRect);
	_contextMenu = nullptr;
	_sparseRects = true;
}

void DevIndicator::destroyContextMenu() {
	if (_contextMenu) {
		g_engine->getApp()->getDevControl()->removeChild(_contextMenu);
		delete _contextMenu;
		_contextMenu = nullptr;
	}
}

} // End of namespace Gk3
