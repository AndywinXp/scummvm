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

#include "common/keyboard.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/noun_list.h"
#include "gk3/game/noun_object.h"
#include "gk3/interface/app.h"
#include "gk3/interface/caption_mgr.h"
#include "gk3/interface/hot_spot_spec.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/lsr_layer.h"
#include "gk3/interface/plate.h"
#include "gk3/interface/plate_spec.h"
#include "gk3/interface/rc_bar_popper.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

static const int32 kLsrPlatePageOf[13] = { 0, 0, 1, 1, 2, 2, 2, 3, 3, 4, 4, 5, 5 };
static const int32 kLsrPlatePositions[13][2] = {
	{ 150, 110 }, { 150, 250 }, { 165, 51 }, { 157, 235 }, { 170, 45 }, { 170, 180 }, { 154, 277 },
	{ 170, 45 }, { 155, 221 }, { 172, 45 }, { 155, 238 }, { 149, 42 }, { 135, 207 }
};
static const int32 kLsrPlateSizes[13][2] = {
	{ 305, 142 }, { 307, 178 }, { 294, 174 }, { 308, 183 }, { 299, 232 }, { 299, 97 }, { 311, 149 },
	{ 292, 176 }, { 309, 209 }, { 294, 191 }, { 312, 190 }, { 323, 166 }, { 340, 221 }
};
static const int32 kLsrPlateNounIds[13] = { 714, 723, 715, 726, 719, 716, 720, 727, 721, 725, 722, 724, 717 };
static const int32 kLsrPageFirstSecondPlate[6][2] = { { 0, 1 }, { 2, 3 }, { 4, 6 }, { 7, 8 }, { 9, 10 }, { 11, 12 } };
static const char *const kLsrZodiacAbbrevs[13] = { "Aqu", "Pis", "Ari", "Tau", "Gem", "Can", "Leo", "Vir", "Lib", "Sco", "Oph", "Sag", "Cap" };

LSRLayer::LSRLayer() : Layer(g_engine->getScreenRect()), _origin(0, 0), _background(0, 1.0f), _currentPage(0) {
	if (Gk3Engine::isDeveloperMode())
		setLayerName("LSRLayer");

	if (g_engine->getScreenSize()->x > 640) {
		_origin.x = (g_engine->getScreenSize()->x - 640) / 2;
		_origin.y = (g_engine->getScreenSize()->y - 480) / 2;
	}

	_background.setRect(g_engine->getScreenRect());
	_background.setVisible(true);
	addEventHandlerFirst(RCBarPopper::getInstance(), false);
	addChildFirst(g_engine->getApp()->getLayerMgr()->getCaptionMgr(), false);

	Point position;

	getExitButtonPosition(&position);

	ButtonSpec spec(5, 445, "exitn", "exitd", "exithov", "exitdis", nullptr, nullptr, 27, true, true, 0);

	_exitButton.initFromSpecNames(&spec, this);
	_exitButton.setPosition(&position);
	addChildLast(&_exitButton, true);
	_exitButton.setToolTipFromConfig("lsrexit");
	setVisible(true);
}

LSRLayer::LSRLayer(int dynamicCtor) : Layer(dynamicCtor), GNotifyTarget(dynamicCtor), _origin(0, 0), _background(dynamicCtor), _pageSprite(dynamicCtor), _exitButton(dynamicCtor), _currentPage(0) {
}

LSRLayer::~LSRLayer() {
	for (uint32 i = 0; i < _lsr.size(); i++)
		delete _lsr[i];

	_lsr.clear();
}

LSRLayer *LSRLayer::createInstance() {
	return new LSRLayer(0);
}

void LSRLayer::serializeFieldsCallback(LSRLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void LSRLayer::serializeFields(Persist *persist, int version) {
	Persist::persistPointWithDefault(persist, "mOrigin", &_origin.x);
	persist->comment("member: type=%s, owner type=%s", "ColorControl", "LSRLayer");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "LSRLayer");
	persist->persistPointerDeque("mLSR", &_lsr, false, "Plate");
	persist->comment("member: type=%s, owner type=%s", "Button", "LSRLayer");
}

void LSRLayer::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	Layer::onScreenSizeChanged(size, designRect, screenRect);

	Point position;

	getExitButtonPosition(&position);
	_exitButton.setPosition(&position);
	_origin.x = 0;
	_origin.y = 0;

	if (g_engine->getScreenSize()->x > 640) {
		_origin.x = (g_engine->getScreenSize()->x - 640) / 2;
		_origin.y = (g_engine->getScreenSize()->y - 480) / 2;
	}
}

Point *LSRLayer::getExitButtonPosition(Point *position) {
	position->x = 5;
	position->y = 445;
	position->y += g_engine->getScreenSize()->y - 480;
	return position;
}

void LSRLayer::onLayerOpening(Layer *layer, Layer *other) {
}

void LSRLayer::onLayerActivated(Layer *layer, Layer *other) {
	Layer::onLayerActivated(layer, other);
	_currentPage = -1;

	int count = g_engine->getApp()->getFlagMgr()->getGlobalIntVar(8);
	if (count < 0 || count > 12) {
		warning("LSRLayer::onLayerActivated(): plate count %d out of range", count);
		count = count < 0 ? 0 : 12;
	}

	int page = kLsrPlatePageOf[count];
	PlateSpec spec;

	for (int i = 0; i < count; i++) {
		spec.name = Common::String::format("lsr_pg%d_%s_fin", kLsrPlatePageOf[i] + 1, kLsrZodiacAbbrevs[i]);
		spec.hidden = true;
		spec.noun = kLsrPlateNounIds[i];
		spec.pos = Point(_origin.x + kLsrPlatePositions[i][0], _origin.y + kLsrPlatePositions[i][1]);

		Plate *plate = new Plate(spec);

		_lsr.push_back(plate);
		plate->setVisible(true);
	}

	spec.name = Common::String::format("lsr_pg%d_%s_lit", kLsrPlatePageOf[count] + 1, kLsrZodiacAbbrevs[count]);
	spec.noun = kLsrPlateNounIds[count];
	spec.pos = Point(_origin.x + kLsrPlatePositions[count][0], _origin.y + kLsrPlatePositions[count][1]);
	spec.hidden = true;

	Plate *litPlate = new Plate(spec);

	_lsr.push_back(litPlate);
	litPlate->setVisible(true);

	for (int i = count + 1; i < 13; i++) {
		HotSpotSpec hotSpot;

		hotSpot.type = 3;
		hotSpot.noun = kLsrPlateNounIds[i];

		int32 left = _origin.x + kLsrPlatePositions[i][0];
		int32 top = _origin.y + kLsrPlatePositions[i][1];

		hotSpot.rect = Rect(left, top, left + kLsrPlateSizes[i][0], top + kLsrPlateSizes[i][1]);
		hotSpot.disabled = true;

		Plate *hotSpotPlate = new Plate(hotSpot);

		_lsr.push_back(hotSpotPlate);
		hotSpotPlate->setVisible(true);
	}

	showPage(page);
}

void LSRLayer::onLayerDeactivated(Layer *layer, Layer *other) {
	removeChild(&_background);
	removeChild(&_pageSprite);
	removeChild(_lsr[kLsrPageFirstSecondPlate[_currentPage][0]]);
	removeChild(_lsr[kLsrPageFirstSecondPlate[_currentPage][1]]);

	for (uint32 i = 0; i < _lsr.size(); i++)
		delete _lsr[i];

	_lsr.clear();
}

int LSRLayer::onKeyDown(int key, int modifiers) {
	int result = forwardKeyEvent(key, modifiers, &EventHandler::onKeyDown);
	if (!result) {
		if (key == Common::KEYCODE_LEFT)
			turnPage(true);
		else if (key == Common::KEYCODE_RIGHT)
			turnPage(false);
	}

	return result;
}

void LSRLayer::turnPage(bool previous) {
	int page;

	if (previous) {
		if (_currentPage <= 0)
			return;

		page = _currentPage - 1;
	} else {
		if (_currentPage >= 5)
			return;

		page = _currentPage + 1;
	}

	showPage(page);
}

void LSRLayer::showPage(int page) {
	if (_currentPage >= 0) {
		removeChild(&_background);
		removeChild(&_pageSprite);
		removeChild(_lsr[kLsrPageFirstSecondPlate[_currentPage][0]]);
		removeChild(_lsr[kLsrPageFirstSecondPlate[_currentPage][1]]);
	}

	int first = kLsrPageFirstSecondPlate[page][0];
	int second = kLsrPageFirstSecondPlate[page][1];
	Common::String name = Common::String::format("lsr_pg%d_base", page + 1);
	Rect rect(_origin.x, _origin.y + 40, _origin.x + 640, _origin.y + 440);

	_pageSprite.setRect(&rect);

	int handle = g_engine->getSprite(name.c_str(), 0, 0);
	Point position(_pageSprite.getRect().left, _pageSprite.getRect().top);

	_pageSprite.setSprite(&position, handle);

	if (!_pageSprite.isVisible())
		_pageSprite.setVisible(true);

	_currentPage = page;
	addChildLast(_lsr[first], true);
	addChildLast(_lsr[second], true);
	addChildLast(&_pageSprite, true);
	addChildLast(&_background, true);
}

void LSRLayer::onNotifyTarget(int code) {
	if (!code)
		g_engine->getApp()->getLayerMgr()->popIfTopMode1(10);
}

int LSRLayer::onLeftClick(const Point *point, int buttons) {
	if ((buttons & 0x10) == 0)
		return forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick);

	Plate *first = _lsr[kLsrPageFirstSecondPlate[_currentPage][0]];
	Plate *second = _lsr[kLsrPageFirstSecondPlate[_currentPage][1]];
	Plate *plate;

	if (first->containsPoint(point)) {
		plate = first;
	} else if (second->containsPoint(point)) {
		plate = second;
	} else {
		return forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick);
	}

	if (plate) {
		ActionMgr *actionMgr = g_engine->getApp()->getActionMgr();
		NounObject *nounObject = actionMgr->getTopNounList()->findNounById(plate->getNoun());
		if (nounObject->hasAction(109)) {
			actionMgr->playAction(plate->getNoun(), 109, nounObject, true, false);
			return 1;
		}
	}

	return forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick);
}

} // End of namespace Gk3
