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
#include "gk3/game/action_mgr.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/noun_list.h"
#include "gk3/game/noun_object.h"
#include "gk3/interface/app.h"
#include "gk3/interface/caption_mgr.h"
#include "gk3/interface/close_up_layer.h"
#include "gk3/interface/inventory_layer.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/plate.h"
#include "gk3/interface/plate_spec.h"
#include "gk3/interface/rc_bar_popper.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const int kCloseUpKeyCloseExemptItems[30] = {
	19, 20, 21, 65, 66, 67, 68, 69, 76, 140, 84, 95, 97, 98, 99, 100, 101, 102, 103, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 96
};

CloseUpLayer::CloseUpLayer() : Layer(g_engine->getScreenRect()), _item(0), _closeUp(nullptr), _control(0, 1.0f) {
	if (Gk3Engine::isDeveloperMode())
		setLayerName("CloseUpLayer");

	_control.setRect(g_engine->getScreenRect());
	_control.setVisible(true);
	addEventHandlerFirst(RCBarPopper::getInstance(), false);
	addChildFirst(g_engine->getApp()->getLayerMgr()->getCaptionMgr(), false);

	for (int i = 0; i < 4; i++)
		_pages[i] = nullptr;

	Point position;

	getCloseButtonPosition(&position);

	ButtonSpec spec(5, 445, "exitn", "exitd", "exithov", "exitdis", nullptr, nullptr, 27, true, true, 0);

	_closeButton.initFromSpecNames(&spec, this);
	_closeButton.setPosition(&position);
	addChildLast(&_closeButton, true);
	_closeButton.setToolTipFromConfig("closeupexit");
	setVisible(true);
}

CloseUpLayer::CloseUpLayer(int dynamicCtor) : Layer(dynamicCtor), GNotifyTarget(dynamicCtor), _item(0), _closeUp(nullptr), _control(dynamicCtor), _closeButton(dynamicCtor) {
	for (int i = 0; i < 4; i++)
		_pages[i] = nullptr;
}

CloseUpLayer::~CloseUpLayer() {
	delete _closeUp;
	_closeUp = nullptr;
}

CloseUpLayer *CloseUpLayer::createInstance() {
	return new CloseUpLayer(0);
}

void CloseUpLayer::serializeFieldsCallback(CloseUpLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void CloseUpLayer::serializeFields(Persist *persist, int version) {
	const int defaultItemNone = 0;

	persist->persistItemText("mItem", &_item, &defaultItemNone);
	persist->comment("member: type=%s, owner type=%s", "ColorControl", "CloseUpLayer");
	persist->persistInstanceReference("mCloseUp", (void **)&_closeUp, ClassInfo::findByName("Plate"));
	persist->persistPlatePtrArray("pages", &_pages[0], &_pages[4], false);
	persist->comment("member: type=%s, owner type=%s", "Button", "CloseUpLayer");
}

void CloseUpLayer::onLayerOpening(Layer *layer, Layer *other) {
	if (!_item && Gk3Engine::isDeveloperMode())
		warning("No item specified for inventory close up screen.");
}

void CloseUpLayer::onLayerActivated(Layer *layer, Layer *other) {
	Layer::onLayerActivated(layer, other);

	PlateSpec spec;

	Gk3Engine::getInvItemNoun(_item, &spec.noun);
	spec.name = g_engine->getInventoryLayer()->getItemSpriteName6Alpha(_item);
	spec.hidden = false;
	spec.pos = Point(g_engine->getScreenRectCopy()->left, g_engine->getScreenRectCopy()->top);

	_closeUp = new Plate(spec);
	_closeUp->centerIn(g_engine->getScreenRect());
	addChildLast(_closeUp, true);
	addChildLast(&_control, true);
}

void CloseUpLayer::onLayerDeactivated(Layer *layer, Layer *other) {
	removeChild(_closeUp);
	removeChild(&_control);
	delete _closeUp;
	_closeUp = nullptr;
}

void CloseUpLayer::onNotifyTarget(int code) {
	if (!code)
		g_engine->getApp()->getLayerMgr()->popIfTopMode1(1);
}

int CloseUpLayer::onLeftClick(const Point *point, int buttons) {
	if ((buttons & 0x10) == 0)
		return forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick);

	if (!_closeUp->containsPoint(point))
		return forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick);

	ActionMgr *actionMgr = g_engine->getApp()->getActionMgr();
	int noun = _closeUp->getNoun();
	NounObject *nounObject = actionMgr->getTopNounList()->findNounById(noun);
	if (!nounObject->hasAction(109))
		return forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick);

	actionMgr->playAction(noun, 109, nounObject, true, false);
	return 1;
}

int CloseUpLayer::onKeyDown(int key, int modifiers) {
	return forwardKeyEvent(key, modifiers, &EventHandler::onKeyDown);
}

void CloseUpLayer::onGameEvent(int value) {
	if (value == 8) {
		if (!g_engine->getApp()->getFlagMgr()->egoHasItem(_item)) {
			for (int i = 0; i < 30; i++) {
				if (_item == kCloseUpKeyCloseExemptItems[i])
					return;
			}

			popIfTopMode1();
		}
	}
}

void CloseUpLayer::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	Layer::onScreenSizeChanged(size, designRect, screenRect);

	Point position;

	getCloseButtonPosition(&position);
	_closeButton.setPosition(&position);
	_control.setRect(g_engine->getScreenRect());

	if (_closeUp)
		_closeUp->centerIn(g_engine->getScreenRect());

	for (int i = 0; i < 4; i++) {
		if (_pages[i])
			_pages[i]->centerIn(g_engine->getScreenRect());
	}
}

Point *CloseUpLayer::getCloseButtonPosition(Point *position) {
	position->x = 5;
	position->y = 445;
	position->y += g_engine->getScreenSize()->y - 480;
	return position;
}

InventoryLayer *Gk3Engine::getInventoryLayer() const {
	return static_cast<InventoryLayer *>(*_app->getLayerMgr()->getLayerSlot(8, true));
}

} // End of namespace Gk3
