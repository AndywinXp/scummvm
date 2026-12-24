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
#include "gk3/game/action_nodes.h"
#include "gk3/game/driving_hotspot.h"
#include "gk3/game/driving_layer.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/game/layer_actions.h"
#include "gk3/game/path_finding.h"
#include "gk3/game/scene.h"
#include "gk3/game/snd_track.h"
#include "gk3/game/stage.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/sprite.h"
#include "gk3/interface/app.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/rc_bar.h"
#include "gk3/interface/text_controls.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/resources/file_mgrs.h"
#include "gk3/sound/sound.h"

namespace Gk3 {

static const int kNounButhane = 179;
static const int kNounCar = 197;
static const int kNounEstelle = 416;
static const int kNounViewOfOrangeRock = 1277;
static const int kNounWilkes = 1306;
static const int kNounHanger = 583;
static const int kNounKneeIndents = 654;
static const int kNounJean = 645;
static const int kNounGraceNMose = 538;
static const int kNounMontreaux = 780;
static const int kNounHidingStone = 607;
static const int kNounTwoMen = 1249;
static const int kNounViewOfLhommeMore = 1275;
static const int kNounMarcie = 760;
static const int kNounArrivalsInCu = 75;
static const int kNounTaxiDriver = 1174;
static const int kNounLarry = 666;
static const int kNounClueNote1 = 267;
static const int kNounClueNote2 = 268;
static const int kNounClueNote3 = 269;
static const int kNounClueNote4 = 270;
static const int kNounManuscriptInHole = 755;

static const int kVerbBinoculars = 6;
static const int kVerbFollow = 71;
static const int kVerbHide = 97;
static const int kVerbPickup = 170;
static const int kVerbThink = 308;
static const int kVerbWallet = 335;
static const int kVerbTIntroduce = 252;
static const int kVerbTManuscript = 260;
static const int kVerbTTemplars = 285;
static const int kVerbTTrainFromNaples = 289;
static const int kVerbTWakeupCall = 299;
static const int kVerbTAbbe = 211;
static const int kVerbTBloodline = 216;
static const int kVerbTHolyGrail = 250;
static const int kVerbTPriory = 270;
static const int kVerbTTreasure = 291;
static const int kVerbTViticulture = 298;

static const int kFlagUseCoordLer = 59;
static const int kFlagTempleFloorplan = 86;
static const int kFlagPlacedWalls = 113;
static const int kFlagLockedHexagram = 114;
static const int kFlagPlacedTempleDivisions = 115;
static const int kFlagMarkedTheSite = 116;
static const int kFlagPlacedSerpent = 117;
static const int kFlagArcadiaComplete = 118;
static const int kFlagSavedArcadiaText = 129;

static const int kItemBinoculars = 4;
static const int kItemBloodlineManuscript = 8;
static const int kItemCoordinateFixingDevice = 28;
static const int kItemFakeIdNytRep = 38;
static const int kItemFakeIdReporter = 39;

static const int kEgoGabriel = 507;
static const int kEgoGrace = 529;

static const int kMapDestinationLocationIds[15] = {
	83, 41, 44, 22, 46, 5, 65, 53, 55, 15, 48, 37, 54, 57, 19
};

static const uint32 kMapColorWilkes = 0x3C97F4;
static const uint32 kMapColorButhane = 0xFBB7C4;
static const uint32 kMapColorTwoMen = 0x34931B;
static const uint32 kMapColorLadyHoward = 0x8B3827;
static const uint32 kMapColorMosely = 0xA11EB0;

DrivingLayer::DrivingLayer() : Layer(g_engine->getScreenRect()), GNotifyTarget(), _egoFollower(nullptr), _colorControl(0, 1.0f) {
	ClassInfo::registerObject("DrivingLayer", this);

	if (Gk3Engine::isDeveloperMode())
		setLayerName("DrivingLayer");

	_placeToGoToAfterDialogue = 47;

	_destinations[0] = new DrivingHotspot(44, 218, "dm_wod", "pl5", 84, 0);
	_destinations[1] = new DrivingHotspot(387, 258, "dm_ler", "pl4", 41, 0);
	_destinations[2] = new DrivingHotspot(458, 225, "dm_arm", "vgr", 44, 0);
	_destinations[3] = new DrivingHotspot(396, 187, "dm_csd", "pl2", 22, 0);
	_destinations[4] = new DrivingHotspot(442, 155, "dm_lhm", "pl1", 46, 0);
	_destinations[5] = new DrivingHotspot(499, 137, "dm_bmb", "pl3", 5, 0);
	_destinations[6] = new DrivingHotspot(94, 400, "dm_bec", "bec", 65, 0);
	_destinations[7] = new DrivingHotspot(555, 72, "dm_mcb", "mcb", 53, 0);
	_destinations[8] = new DrivingHotspot(578, 22, "dm_pou", "pou", 55, 0);
	_destinations[9] = new DrivingHotspot(520, 4, "dm_cse", "pl6", 15, 0);
	_destinations[10] = new DrivingHotspot(193, 119, "dm_rlc", "mop", 48, 1);
	_destinations[11] = new DrivingHotspot(454, 65, "dm_lhe", "lhe", 37, 1);
	_destinations[12] = new DrivingHotspot(447, 91, "dm_plo", "plo", 54, 1);
	_destinations[13] = new DrivingHotspot(487, 170, "dm_rl1", "rl1", 57, 1);
	_destinations[14] = new DrivingHotspot(54, 134, "dm_tr1", "tr1", 19, 1);
	_destinations[15] = new DrivingHotspot(506, 91, "dm_tre", "plo", 54, 0);

	_egoFollower = nullptr;
	_colorControl.setRect(g_engine->getScreenRectCopy());
	_colorControl.setVisible(true);

	int baseHandle = g_engine->getSprite("dm_base", 0, 0);

	g_engine->addSpriteRef(baseHandle);

	GSprite *baseSprite = g_engine->getSpriteObject(baseHandle);

	baseSprite->touch();

	if (baseSprite->getSurface()->getWidth() != g_engine->getScreenSize()->x)
		g_engine->resizeSprite(baseHandle, g_engine->getScreenSize(), false);

	Point origin(0, 0);

	_spriteControl.setSprite(&origin, baseHandle);
	_spriteControl.setVisible(true);

	for (int i = 0; i < 16; i++) {
		_destinations[i]->createControl();

		Common::String suffixedName = _destinations[i]->getSuffixedSpriteName();

		g_engine->addSpriteRef(g_engine->getSprite(suffixedName.c_str(), 0, 0));
		g_engine->addSpriteRef(g_engine->getSprite(_destinations[i]->_selectedName.c_str(), 0, 0));
		addChildLast(_destinations[i]->_mySprite, true);
	}

	syncHotspotControls();
	addChildLast(&_spriteControl, false);
	addChildLast(&_colorControl, false);
	addChildFirst(g_engine->getApp()->getLayerMgr()->getCaptionMgr(), false);
	addEventHandlerFirst(RCBarPopper::getInstance(), false);
	loadPathData();

	_lastDestination = -1;
	_startFollowClock = 0;
	_followClock = 0;
	_followMode = 0;
	_followModeToBe = 0;
	_noGo = false;
	_lastTime = 0;
	_hintUnBlink = 0;
	_commentedOnSedan = false;
	_timeblockChangeCheckInMap = false;
	_timeblockChangeCheckBeforeMap = false;
	Control::setVisible(true);
}

DrivingLayer::DrivingLayer(int dynamicCtor) : Layer(dynamicCtor), GNotifyTarget(dynamicCtor), _egoFollower(nullptr), _colorControl(dynamicCtor), _spriteControl(dynamicCtor), _followModeToBe(0), _followMode(0), _followClock(0), _startFollowClock(0), _lastDestination(0), _noGo(false), _commentedOnSedan(false), _lastTime(0), _hintUnBlink(0), _timeblockChangeCheckInMap(false), _timeblockChangeCheckBeforeMap(false), _textControl(dynamicCtor), _placeToGoToAfterDialogue(0) {
	ClassInfo::registerObject("DrivingLayer", this);

	for (int i = 0; i < 16; i++)
		_destinations[i] = nullptr;
}

DrivingLayer::~DrivingLayer() {
	ClassInfo::unregisterObject("DrivingLayer", this);

	for (int i = 0; i < 16; i++) {
		Common::String suffixedName = _destinations[i]->getSuffixedSpriteName();

		g_engine->releaseSpriteRef(g_engine->getSprite(suffixedName.c_str(), 0, 0));
		g_engine->releaseSpriteRef(g_engine->getSprite(_destinations[i]->_selectedName.c_str(), 0, 0));
		delete _destinations[i];
	}

	g_engine->releaseSpriteRef(_spriteControl.getSpriteHandle());

	for (uint32 i = 0; i < _segmentList.size(); i++)
		delete _segmentList[i];

	_segmentList.clear();

	for (uint32 i = 0; i < _followerList.size(); i++)
		delete _followerList[i];

	_followerList.clear();

	for (uint32 i = 0; i < _nodeList.size(); i++)
		delete _nodeList[i];

	_nodeList.clear();
}

void *DrivingLayer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "DrivingLayer", kInstanceKindHeap);
}

void DrivingLayer::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *DrivingLayer::initClassInfo() {
	static const char *const parents[] = {"Layer", "GNotifyTarget"};

	return new ClassInfo("DrivingLayer", 10, 796, 500, reinterpret_cast<CreateInstanceFunction>(&DrivingLayer::createInstance), reinterpret_cast<PersistCallbackFunction>(&DrivingLayer::serializeFieldsCallback), nullptr, 2, parents);
}

DrivingLayer *DrivingLayer::createInstance() {
	return new DrivingLayer(0);
}

void DrivingLayer::serializeFieldsCallback(DrivingLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void DrivingLayer::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;
	const int defaultLocation = 0;
	const bool defaultFalse = false;

	persist->persistInstanceReference("egoFollower", (void **)&_egoFollower, ClassInfo::findByName("PathFollower"));
	persist->comment("member: type=%s, owner type=%s", "ColorControl", "DrivingLayer");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "DrivingLayer");
	Persist::persistValue(persist, "followModeToBe", (int32 *)&_followModeToBe, &defaultZeroInt);
	Persist::persistValue(persist, "followMode", (int32 *)&_followMode, &defaultZeroInt);
	Persist::persistValue(persist, "followClock", (int32 *)&_followClock, &defaultZeroInt);
	Persist::persistValue(persist, "startFollowClock", (int32 *)&_startFollowClock);
	Persist::persistValue(persist, "lastDestination", (int32 *)&_lastDestination);
	Persist::persistBool(persist, "fNoGo", &_noGo);
	Persist::persistValue(persist, "lastTime", (int32 *)&_lastTime);
	Persist::persistValue(persist, "hintUnBlink", (int32 *)&_hintUnBlink);
	Persist::persistBool(persist, "mCommentedOnSedan", &_commentedOnSedan);
	persist->persistPointerDeque("nodeList", &_nodeList, false, "PathNode");
	persist->persistPointerDeque("segmentList", &_segmentList, false, "PathSegment");
	persist->persistPointerDeque("followerList", &_followerList, false, "PathFollower");
	Persist::persistBool(persist, "mTimeblockChangeCheckInMap", &_timeblockChangeCheckInMap);
	Persist::persistBool(persist, "mTimeblockChangeCheckBeforeMap", &_timeblockChangeCheckBeforeMap, &defaultFalse);
	persist->persistPointerArray("Destinations", &_destinations[0], &_destinations[16], false);
	persist->comment("member: type=%s, owner type=%s", "TextControl", "DrivingLayer");
	persist->persistLocationName("placeToGoToAfterDialogue", &_placeToGoToAfterDialogue, &defaultLocation);

	if (!persist->isSaving()) {
		int baseHandle = g_engine->getSprite("dm_base", 0, 0);
		GSprite *baseSprite = g_engine->getSpriteObject(baseHandle);

		baseSprite->touch();

		if (baseSprite->getSurface()->getWidth() != g_engine->getScreenSize()->x)
			g_engine->resizeSprite(baseHandle, g_engine->getScreenSize(), false);
	}
}

void DrivingLayer::scaleToScreen() {
	int baseHandle = g_engine->getSprite("dm_base", 0, 0);
	GSprite *baseSprite = g_engine->getSpriteObject(baseHandle);
	const Point *screenSize = g_engine->getScreenSize();

	if (baseSprite->isLoaded()) {
		baseSprite->touch();

		const Point *spriteSize = baseSprite->getSurface()->getSize();

		if (spriteSize->x != screenSize->x || spriteSize->y != screenSize->y) {
			baseSprite->touch();

			spriteSize = baseSprite->getSurface()->getSize();

			if (spriteSize->x != Gk3Engine::kDesignScreenWidth || spriteSize->y != Gk3Engine::kDesignScreenHeight) {
				baseSprite->unlock();
				baseSprite->unload();
				baseSprite->lock();
			}
		}
	}

	baseSprite->touch();

	if (baseSprite->getSurface()->getWidth() != screenSize->x)
		g_engine->resizeSprite(baseHandle, screenSize, false);

	Point position(_spriteControl.getRect().left, _spriteControl.getRect().top);

	_spriteControl.setSprite(&position, baseHandle);

	for (int i = 0; i < 16; i++) {
		DrivingHotspot *hotspot = _destinations[i];
		int selectedHandle = g_engine->getSprite(hotspot->_selectedName.c_str(), 0, 0);
		Common::String suffixedName = hotspot->getSuffixedSpriteName();
		int suffixedHandle = g_engine->getSprite(suffixedName.c_str(), 0, 0);
		GSprite *selectedSprite = g_engine->getSpriteObject(selectedHandle);

		if (selectedSprite->isLoaded()) {
			selectedSprite->unlock();
			selectedSprite->unload();
			selectedSprite->lock();
		}

		GSprite *suffixedSprite = g_engine->getSpriteObject(suffixedHandle);

		if (suffixedSprite->isLoaded()) {
			suffixedSprite->unlock();
			suffixedSprite->unload();
			suffixedSprite->lock();
		}

		Point size;

		selectedSprite->touch();
		size.x = selectedSprite->getSurface()->getWidth() * screenSize->x / 640;
		selectedSprite->touch();
		size.y = selectedSprite->getSurface()->getHeight() * screenSize->y / 480;
		g_engine->resizeSprite(selectedHandle, &size, false);
		g_engine->resizeSprite(suffixedHandle, &size, false);
		hotspot->_highlighted = (hotspot->_highlighted == 0);
		hotspot->setHighlighted(hotspot->_highlighted == 0);
	}

	invalidate();
}

void DrivingLayer::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	Layer::onScreenSizeChanged(size, designRect, screenRect);
	scaleToScreen();
}

void DrivingLayer::update(uint32 now) {
	if (_startFollowClock) {
		_startFollowClock--;

		if (_startFollowClock < 1)
			_egoFollower->startMoving();
	}

	uint32 currentTime = now;

	if (currentTime - _lastTime > 200) {
		_lastTime = currentTime;

		for (uint32 i = 0; i < _followerList.size(); i++)
			_followerList[i]->step();

		for (int i = 0; i < 16; i++) {
			DrivingHotspot *hotspot = _destinations[i];

			if (hotspot->_blinking && hotspot->_visible) {
				if (hotspot->_highlighted)
					hotspot->setHighlighted(false);
				else
					hotspot->setHighlighted(true);
			}
		}

		currentTime = now;
	}

	if (currentTime >= (uint32)_hintUnBlink) {
		for (int i = 0; i < 16; i++) {
			if (_destinations[i]->_blinking) {
				_destinations[i]->setHighlighted(false);
				_destinations[i]->_blinking = 0;
			}
		}
	}
}

void DrivingLayer::storeDestinationIndex(int location) {
	int index = 0;

	while (location != kMapDestinationLocationIds[index]) {
		index++;

		if (index >= 15) {
			g_engine->getApp()->getFlagMgr()->setGlobalIntVar(41, 15);
			return;
		}
	}

	g_engine->getApp()->getFlagMgr()->setGlobalIntVar(41, index);
}

void DrivingLayer::onNotifyTarget(int code) {
	App *app = g_engine->getApp();

	switch (code) {
	case 0xFFFD:
		_noGo = false;
		break;
	case 0xFFFE:
		setupMap();
		break;
	case 0xFFFF:
		storeDestinationIndex(_placeToGoToAfterDialogue);
		_timeblockChangeCheckInMap = app->getFlagMgr()->canAdvanceTimeblock(&_placeToGoToAfterDialogue, 47, app->getStageMgr()->getCurrentTime(), false);
		app->getStageMgr()->setLocation(_placeToGoToAfterDialogue, app->getStageMgr()->getCurrentTime(), false, nullptr);

		if (!_timeblockChangeCheckInMap)
			app->getSoundTrackMgr()->playTrack("MAPHarleyArrive", true);

		break;
	default:
		break;
	}
}

int DrivingLayer::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	if (forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onMouseMoveWithButtons))
		return 1;

	if (_followMode)
		return 0;

	int hit = -1;

	for (int i = 0; i < 16; i++) {
		DrivingHotspot *hotspot = _destinations[i];

		if (hotspot->_visible) {
			if (hotspot->_mySprite->containsPoint(point))
				hit = i;
			else if (!hotspot->_blinking)
				hotspot->setHighlighted(false);
		}
	}

	if (hit < 0) {
		setCursorByName("c_point");
	} else {
		setCursorByName("c_zoom");

		if (_lastDestination != hit) {
			_destinations[hit]->setHighlighted(true);
			g_engine->getSoundMgr()->playSound2D(1, "MapSwoosh", 100.0f, false, 10, nullptr);
		}
	}

	_lastDestination = hit;
	return 0;
}

void DrivingLayer::setHotspotHint(int location, bool hint) {
	for (int i = 0; i < 16; i++) {
		if (_destinations[i]->_locationTag == location) {
			_destinations[i]->_blinking = hint;
			return;
		}
	}
}

void DrivingLayer::showHints() {
	App *app = g_engine->getApp();
	FlagMgr *flagMgr = app->getFlagMgr();
	int timeblock = app->getStageMgr()->getCurrentTime();

	if (timeblock > 11) {
		switch (timeblock) {
		case 12: {
			if (!flagMgr->egoHasItem(kItemCoordinateFixingDevice))
				_destinations[10]->_blinking = 1;

			bool coordinateHint;

			if (flagMgr->isFlagSet(kFlagUseCoordLer) && flagMgr->getNounVerbCount(kNounClueNote1, kVerbPickup)) {
				coordinateHint = true;
			} else {
				coordinateHint = false;
				_destinations[1]->_blinking = 1;
			}

			if (!flagMgr->isFlagSet(kFlagTempleFloorplan) || !flagMgr->isFlagSet(kFlagLockedHexagram) || !flagMgr->isFlagSet(kFlagSavedArcadiaText) || !flagMgr->isFlagSet(kFlagPlacedWalls))
				_destinations[10]->_blinking = 1;
			else if (coordinateHint)
				_destinations[10]->_blinking = 1;

			break;
		}
		case 13: {
			int location = 0;

			Gk3Engine::parseLocationCode("wdb", &location);

			bool visitedWdb = flagMgr->getEgoLocationCount(location, 13) > 0;

			if (!visitedWdb)
				_destinations[4]->_blinking = 1;

			bool askedLarry = flagMgr->getTopicCount(kNounLarry, kVerbTManuscript) > 0;

			if (!askedLarry)
				_destinations[11]->_blinking = 1;

			if (visitedWdb && askedLarry)
				_destinations[10]->_blinking = 1;

			break;
		}
		case 14: {
			if (!flagMgr->getNounVerbCount(kNounClueNote2, kVerbPickup))
				_destinations[7]->_blinking = 1;

			if (!flagMgr->getNounVerbCount(kNounClueNote4, kVerbPickup))
				_destinations[6]->_blinking = 1;

			bool gotNote3 = flagMgr->getNounVerbCount(kNounClueNote3, kVerbPickup) > 0;

			if (flagMgr->isFlagSet(kFlagMarkedTheSite) && !gotNote3)
				_destinations[15]->_blinking = 1;

			bool viewedRock = flagMgr->getNounVerbCount(kNounViewOfOrangeRock, kVerbBinoculars) > 0;

			if (gotNote3) {
				if (!viewedRock)
					_destinations[12]->_blinking = 1;
			}

			if (viewedRock)
				_destinations[10]->_blinking = 1;

			int actor = 0;
			int bet = 0;

			Gk3Engine::findActorByName("prince_james", &actor);
			Gk3Engine::parseLocationCode("bet", &bet);

			if (gotNote3 && flagMgr->getActorLocation(actor) != bet)
				_destinations[10]->_blinking = 1;

			if (!flagMgr->isFlagSet(kFlagMarkedTheSite) || !flagMgr->isFlagSet(kFlagPlacedTempleDivisions) || !flagMgr->isFlagSet(kFlagArcadiaComplete) || !flagMgr->isFlagSet(kFlagPlacedSerpent))
				_destinations[10]->_blinking = 1;

			bool hasBinoculars = flagMgr->egoHasItem(kItemBinoculars);

			if (gotNote3 && !hasBinoculars)
				_destinations[0]->_blinking = 1;

			break;
		}
		case 15: {
			bool noManuscript = flagMgr->getNounVerbCount(kNounManuscriptInHole, kVerbPickup) == 0;
			int bet = 0;

			Gk3Engine::parseLocationCode("bet", &bet);

			bool visitedBet = flagMgr->getEgoLocationCount(bet, 15) > 0;

			if (noManuscript)
				_destinations[5]->_blinking = 1;

			if (!visitedBet)
				_destinations[10]->_blinking = 1;
			else
				_destinations[9]->_blinking = 1;

			break;
		}
		default:
			break;
		}
	} else if (timeblock == 11) {
		if (flagMgr->egoHasItem(kItemBloodlineManuscript))
			_destinations[10]->_blinking = 1;
		else
			_destinations[12]->_blinking = 1;
	} else {
		switch (timeblock) {
		case 3: {
			if (!flagMgr->getNounVerbCount(kNounWilkes, kVerbFollow))
				_destinations[12]->_blinking = 1;

			if (!flagMgr->getNounVerbCount(kNounButhane, kVerbFollow))
				_destinations[12]->_blinking = 1;

			bool taxiHint = (flagMgr->getTopicCount(kNounMarcie, kVerbTTrainFromNaples) || flagMgr->getNounVerbCount(kNounArrivalsInCu, kVerbThink)) && flagMgr->getNounVerbCount(kNounTaxiDriver, kVerbWallet);
			bool askedLarry = flagMgr->getTopicCount(kNounLarry, kVerbTTemplars) != 0;

			if (!taxiHint && !askedLarry) {
				_destinations[11]->_blinking = 1;
				_destinations[14]->_blinking = 1;
			}

			break;
		}
		case 4: {
			uint8 viewCount = flagMgr->getNounVerbCount(kNounViewOfLhommeMore, kVerbBinoculars);
			bool viewedLhomme = viewCount != 0;

			if (!viewedLhomme)
				_destinations[12]->_blinking = 1;

			bool taxiHint;

			if ((flagMgr->getTopicCount(kNounMarcie, kVerbTTrainFromNaples) || flagMgr->getNounVerbCount(kNounArrivalsInCu, kVerbThink)) && flagMgr->getNounVerbCount(kNounTaxiDriver, kVerbWallet)) {
				taxiHint = true;
			} else {
				taxiHint = false;
				_destinations[14]->_blinking = 1;
			}

			bool askedLarry = flagMgr->getTopicCount(kNounLarry, kVerbTTemplars) != 0;

			if (!askedLarry)
				_destinations[11]->_blinking = 1;

			bool askedWilkes = flagMgr->getTopicCount(kNounWilkes, kVerbTIntroduce) != 0;

			if (!askedWilkes)
				_destinations[12]->_blinking = 1;

			if (viewedLhomme && taxiHint && askedLarry && askedWilkes)
				_destinations[10]->_blinking = 1;

			break;
		}
		case 5: {
			if (!flagMgr->getNounVerbCount(kNounHidingStone, kVerbHide))
				_destinations[10]->_blinking = 1;

			int twoMenState = flagMgr->getGlobalIntVar(1);
			bool followedTwoMen = flagMgr->getNounVerbCount(kNounTwoMen, kVerbFollow) > 0;

			if (twoMenState == 4 && !followedTwoMen)
				_destinations[12]->_blinking = 1;

			bool twoMenDone = twoMenState == 6;

			if (twoMenDone)
				_destinations[10]->_blinking = 1;
			else if (followedTwoMen)
				_destinations[11]->_blinking = 1;

			break;
		}
		case 9: {
			bool askedThink = flagMgr->getNounVerbCount(kNounHanger, kVerbPickup) == 0;

			if (askedThink)
				_destinations[10]->_blinking = 1;

			bool knee = flagMgr->getNounVerbCount(kNounKneeIndents, kVerbThink) > 1;

			if (!knee)
				_destinations[2]->_blinking = 1;

			bool montreaux = flagMgr->getGlobalIntVar(5) > 5;

			if (!montreaux)
				_destinations[11]->_blinking = 1;

			bool followedEstelle = flagMgr->getNounVerbCount(kNounEstelle, kVerbFollow) > 0;
			int actor = 0;

			Gk3Engine::findActorByName("estelle", &actor);

			if ((flagMgr->isActorOnMap(actor) || flagMgr->getActorLocation(actor) == 47) && !followedEstelle)
				_destinations[12]->_blinking = 1;

			bool wakeup = flagMgr->getTopicCount(kNounJean, kVerbTWakeupCall) > 0;

			if (montreaux && !wakeup)
				_destinations[10]->_blinking = 1;

			bool hasFakeId = flagMgr->egoHasItem(kItemFakeIdReporter) || flagMgr->egoHasItem(kItemFakeIdNytRep);

			if (knee && montreaux && !hasFakeId)
				_destinations[10]->_blinking = 1;

			bool graceTopics = flagMgr->getTopicCount(kNounGraceNMose, kVerbTAbbe) > 1 && flagMgr->getTopicCount(kNounGraceNMose, kVerbTBloodline) > 1 && flagMgr->getTopicCount(kNounGraceNMose, kVerbTHolyGrail) && flagMgr->getTopicCount(kNounGraceNMose, kVerbTPriory) > 1 && flagMgr->getTopicCount(kNounGraceNMose, kVerbTTreasure);
			bool viticulture = flagMgr->getTopicCount(kNounMontreaux, kVerbTViticulture) == 3;

			if (!graceTopics) {
				if (viticulture)
					_destinations[10]->_blinking = 1;
			} else if (viticulture) {
				_destinations[10]->_blinking = 1;
			} else {
				_destinations[9]->_blinking = 1;
			}

			break;
		}
		default:
			break;
		}
	}

	_hintUnBlink = _lastTime + 2200;
}

int DrivingLayer::onLeftClick(const Point *point, int buttons) {
	if (forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick))
		return 1;

	if (_noGo || _followMode)
		return 0;

	App *app = g_engine->getApp();
	int index = 0;

	for (;;) {
		DrivingHotspot *hotspot = _destinations[index];

		if (hotspot->_visible) {
			if (hotspot->_highlighted && hotspot->_mySprite->containsPoint(point))
				break;
		}

		index++;

		if (index >= 16)
			return 0;
	}

	g_engine->getSoundMgr()->playSound2D(1, "MapButton", 100.0f, false, 10, nullptr);

	int twoMenState = 0;

	app->getGenerics()->getGameVariableInt(&twoMenState, "TwoMenState");

	int locationTag = _destinations[index]->_locationTag;

	if (locationTag == 37 && ((twoMenState >= 5 && app->getStageMgr()->getCurrentTime() == 5) || app->getStageMgr()->getCurrentTime() == 11)) {
		playDialogueScript("21F4F625S1", nullptr, 1, 0);
		return 0;
	}

	if (app->getStageMgr()->getEgo() == kEgoGrace && locationTag == 19) {
		playDialogueScript("21LP362PF1", nullptr, 1, 0);
		return 0;
	}

	if (!_followMode) {
		if (locationTag == 15 && app->getStageMgr()->getCurrentTime() == 9)
			_placeToGoToAfterDialogue = 14;
		else
			_placeToGoToAfterDialogue = locationTag;

		Notify notify(static_cast<GNotifyTarget *>(this), 0xFFFF);

		g_engine->postNotify(&notify);
		return 0;
	}

	int previousDestination = _egoFollower->getDestination();

	_egoFollower->setDestination(locationTag);
	_egoFollower->startMoving();

	if (previousDestination) {
		for (int i = 0; i < 16; i++) {
			if (_destinations[i]->_locationTag == previousDestination)
				_destinations[index]->setHighlighted(false);
		}
	}

	_destinations[index]->setHighlighted(true);
	return 1;
}

void DrivingLayer::setupMap() {
	App *app = g_engine->getApp();
	FlagMgr *flagMgr = app->getFlagMgr();

	for (int i = 0; i < 16; i++) {
		_destinations[i]->_visible = 0;
		_destinations[i]->_highlighted = 0;
		_destinations[i]->_blinking = 0;
	}

	_destinations[10]->_visible = 1;
	_destinations[11]->_visible = 1;
	_destinations[12]->_visible = 1;
	_destinations[13]->_visible = 1;
	_destinations[14]->_visible = 1;

	int lastLocation = app->getStageMgr()->getLastLocation();

	app->getGenerics()->stopAllSoundTracks();

	int timeblock = app->getStageMgr()->getCurrentTime();
	bool showWilkesButhane = false;
	bool showSix = false;

	if (timeblock != 11 || _commentedOnSedan || flagMgr->getNounVerbCount(kNounCar, kVerbFollow) != 1) {
		app->getGenerics()->playSoundTrack("MAPHarleyAway.STK");

		if (timeblock == 14) {
			_destinations[6]->_visible = 1;
			_destinations[7]->_visible = 1;
			showSix = true;
		}
	}

	if (!showSix) {
		_destinations[6]->_visible = 0;
		_destinations[7]->_visible = 0;

		if (timeblock > 3) {
			showSix = true;
		} else {
			if (flagMgr->getNounVerbCount(kNounWilkes, kVerbFollow) > 1)
				_destinations[1]->_visible = 1;

			if (flagMgr->getNounVerbCount(kNounButhane, kVerbFollow) > 1)
				showWilkesButhane = true;
		}
	}

	if (showSix) {
		_destinations[1]->_visible = 1;
		showWilkesButhane = true;
	}

	if (showWilkesButhane) {
		_destinations[3]->_visible = 1;
		_destinations[4]->_visible = 1;
	}

	if (timeblock >= 9) {
		_destinations[2]->_visible = 1;
		_destinations[8]->_visible = 1;
		_destinations[9]->_visible = 1;
	}

	if (timeblock >= 12)
		_destinations[0]->_visible = 1;

	if (flagMgr->getNounVerbCount(kNounEstelle, kVerbFollow) > 1)
		_destinations[0]->_visible = 1;

	if (flagMgr->getNounVerbCount(kNounViewOfOrangeRock, kVerbBinoculars) || timeblock == 15)
		_destinations[5]->_visible = 1;

	if (timeblock == 14 && flagMgr->getGlobalIntVar(8) >= 10)
		_destinations[15]->_visible = 1;

	syncHotspotControls();
	clearFollowers();

	switch (timeblock) {
	case 3:
		if (!flagMgr->getNounVerbCount(kNounWilkes, kVerbFollow)) {
			PathFollower *follower = new PathFollower();

			follower->setDrivingLayer(this);
			follower->setColor(kMapColorWilkes);
			follower->setNode(findNode("lhe"));
			follower->setCircling(1);
			follower->setStatic(1);
			follower->setActorName("WilkesCircling");
			follower->buildStaticPath("circling/lhe/plo/pl3/rl1/in4/vgr/pl4/bec/pl5/tr1/in1/lhe");
			follower->startMoving();
			addFollower(follower);
		}

		if (!flagMgr->getNounVerbCount(kNounButhane, kVerbFollow)) {
			PathFollower *follower = new PathFollower();

			follower->setDrivingLayer(this);
			follower->setColor(kMapColorButhane);
			follower->setNode(findNode(Gk3Engine::locationToCode(44)));
			follower->setCircling(1);
			follower->setStatic(1);
			follower->setActorName("ButhaneCircling");
			follower->buildStaticPath("circling/plo/pl3/rl1/in4/vgr/pl4/bec/pl5/tr1/in1/lhe/plo");
			follower->startMoving();
			addFollower(follower);
		}

		break;
	case 5: {
		int twoMenState = 0;

		app->getGenerics()->getGameVariableInt(&twoMenState, "TwoMenState");

		if (twoMenState == 4) {
			PathFollower *follower = new PathFollower();

			follower->setDrivingLayer(this);
			follower->setColor(kMapColorTwoMen);
			follower->setNode(findNode("lhe"));
			follower->setCircling(1);
			follower->setStatic(1);
			follower->setActorName("TwoMenCircling");
			follower->buildStaticPath("circling/lhe/in1/tr1/pl5/bec/pl4/vgr/in4/rl1/pl3/plo/lhe");
			follower->startMoving();
			addFollower(follower);
		}

		break;
	}
	case 9: {
		int actor = 0;

		Gk3Engine::findActorByName("estelle", &actor);

		if (flagMgr->getNounVerbCount(kNounEstelle, kVerbFollow))
			break;

		if (!flagMgr->isActorOnMap(actor) && flagMgr->getActorLocation(actor) != 47)
			break;

		PathFollower *follower = new PathFollower();

		follower->setDrivingLayer(this);
		follower->setColor(kMapColorLadyHoward);
		follower->setNode(findNode(Gk3Engine::locationToCode(48)));
		follower->setCircling(1);
		follower->setStatic(1);
		follower->setActorName("EstelleCircling");
		follower->buildStaticPath("circling/plo/pl3/rl1/in4/vgr/pl4/bec/pl5/tr1/in1/lhe/plo");
		follower->startMoving();
		addFollower(follower);
		break;
	}
	default:
		if (!_commentedOnSedan && timeblock == 11 &&flagMgr->getNounVerbCount(kNounCar, kVerbFollow) == 1) {
			playDialogueScript("2136L3W3K1", nullptr, 2, 0);
			_commentedOnSedan = true;
		}

		break;
	}

	PathFollower *ego = new PathFollower();

	ego->setDrivingLayer(this);
	ego->setColor(0xFF00);

	PathNode *node = findNode(Gk3Engine::locationToCode(lastLocation));

	if (!node)
		node = findNode("mop");

	ego->setNode(node);
	ego->setActorName("EgoCircling");
	ego->setEgo(1);
	addFollower(ego);
	_egoFollower = ego;
	startFollowMode(_followModeToBe);
	_followModeToBe = 0;

	Point mousePosition;

	g_engine->getMousePosition(&mousePosition);
	g_engine->setMousePosition(&mousePosition);
}

void DrivingLayer::onEvent(int id) {
	if (g_engine->isPortugueseBuild() || g_engine->isChineseBuild())
		return;

	if (!g_engine->getCurrentScene())
		return;

	if (id == 1037) {
		if (g_engine->isKoreanBuild())
			arriveOnMap(false, 0);
	} else if (id == 1038) {
		resetDestinations();
	}
}

void DrivingLayer::onLayerActivated(Layer *layer, Layer *other) {
	Layer::onLayerActivated(layer, other);

	if (g_engine->isKoreanBuild())
		return;

	arriveOnMap(!g_engine->isPortugueseBuild() && !g_engine->isChineseBuild(), 65534);
}

void DrivingLayer::onLayerDeactivated(Layer *layer, Layer *other) {
	if (g_engine->isPortugueseBuild() || g_engine->isChineseBuild())
		resetDestinations();
}

void DrivingLayer::arriveOnMap(bool guardLocation, int notifyCode) {
	App *app = g_engine->getApp();

	if (_timeblockChangeCheckInMap) {
		app->getSoundTrackMgr()->playTrack("MAPHarleyArrive", true);
		_timeblockChangeCheckInMap = false;
	} else if (_timeblockChangeCheckBeforeMap) {
		_timeblockChangeCheckBeforeMap = false;
	} else if (!guardLocation || app->getStageMgr()->getCurrentLocation() != 47) {
		int location = 47;

		if (app->getFlagMgr()->canAdvanceTimeblock(&location, app->getStageMgr()->getCurrentLocation(), app->getStageMgr()->getCurrentTime(), false))
			_timeblockChangeCheckBeforeMap = true;

		Notify notify(GNotifyTarget::getHandle(), notifyCode);

		app->getStageMgr()->setLocation(47, app->getStageMgr()->getCurrentTime(), false, &notify);
	}
}

void DrivingLayer::resetDestinations() {
	for (int i = 0; i < 16; i++) {
		_destinations[i]->setHighlighted(false);
		_destinations[i]->_visible = 0;
	}

	_lastDestination = -1;
}

void DrivingLayer::syncHotspotControls() {
	for (int i = 0; i < 16; i++) {
		SpriteControl *sprite = _destinations[i]->_mySprite;

		if (_destinations[i]->_visible) {
			if (!sprite->isVisible())
				sprite->setVisible(true);
		} else if (sprite->isVisible()) {
			sprite->hide();
		}
	}
}

void DrivingLayer::startFollowMode(int mode) {
	App *app = g_engine->getApp();
	FlagMgr *flagMgr = app->getFlagMgr();
	int lastLocation = app->getStageMgr()->getLastLocation();

	if (mode)
		_startFollowClock = 50;

	_followMode = mode;

	int timeblock = app->getStageMgr()->getCurrentTime();
	const char *soundTrack;

	if (mode) {
		if (mode == 5)
			soundTrack = "MAPFollow2men.STK";
		else
			soundTrack = "MAPFollowGen.STK";
	} else if (app->getStageMgr()->getEgo() == kEgoGabriel) {
		if (timeblock <= 11) {
			if (timeblock == 11)
				soundTrack = "MAP302a.STK";
			else if (timeblock <= 5)
				soundTrack = "MAPGabeGenDay1.STK";
			else
				soundTrack = "MAPGabeGenDay2.STK";
		} else if (flagMgr->getNounVerbCount(kNounCar, kVerbFollow) == 1) {
			soundTrack = "MAPFollowBlkSeddan.STK";
		} else {
			soundTrack = "MAPGabeGenDay3.STK";
		}
	} else {
		soundTrack = "MAPGraceGen.STK";
	}

	app->getGenerics()->playSoundTrack(soundTrack);

	if (mode != 4 && timeblock == 4) {
		PathFollower *follower = new PathFollower();

		follower->setDrivingLayer(this);
		follower->setColor(kMapColorLadyHoward);
		follower->setNode(findNode("lhe"));
		follower->setCircling(1);
		follower->setStatic(1);
		follower->setActorName("LHCircling");
		follower->buildStaticPath("circling/plo/pl3/rl1/in4/vgr/pl4/bec/pl5/tr1/in1/lhe/plo");
		follower->startMoving();
		addFollower(follower);
	}

	PathFollower *follower = nullptr;
	const char *path = nullptr;

	switch (mode) {
	case 1:
		follower = new PathFollower();
		follower->setDrivingLayer(this);
		follower->setColor(kMapColorButhane);

		if (lastLocation == 54) {
			follower->setNode(findNode("plo"));
			_egoFollower->setNode(findNode("plo"));
			follower->setNewLocation(22);
			follower->setActorName("Buthane");
			path = "plo2pl1/plo/pl3/rl1/in4/pl2";
		} else {
			follower->setNode(findNode("pl4"));
			_egoFollower->setNode(findNode("pl4"));
			follower->setNewLocation(22);
			follower->setActorName("Buthane");
			path = "pl42pl2/pl4/bec/pl5/tr1/in1/lhe/plo/pl3/rl1/in4/pl2";
		}

		follower->buildStaticPath(path);
		follower->setStatic(1);
		_egoFollower->buildStaticPath(path);
		_egoFollower->setStatic(1);
		break;
	case 2:
		follower = new PathFollower();
		follower->setDrivingLayer(this);
		follower->setColor(kMapColorWilkes);
		follower->setNode(findNode(Gk3Engine::locationToCode(lastLocation)));
		follower->setNewLocation(41);
		follower->setActorName("Wilkes");
		follower->buildStaticPath("plo2pl4/plo/pl3/rl1/in4/vgr/pl4");
		follower->setStatic(1);
		_egoFollower->buildStaticPath("plo2pl4/plo/pl3/rl1/in4/vgr/pl4");
		_egoFollower->setStatic(1);
		break;
	case 3:
		follower = new PathFollower();
		follower->setDrivingLayer(this);
		follower->setColor(kMapColorMosely);
		follower->setActorName("Mosely");
		follower->setNode(findNode(Gk3Engine::locationToCode(lastLocation)));
		follower->setDestination(48);
		_egoFollower->setDestination(48);
		break;
	case 4:
		follower = new PathFollower();
		follower->setDrivingLayer(this);
		follower->setColor(kMapColorLadyHoward);
		follower->setActorName("Lady_Howard");

		if (lastLocation == 54) {
			follower->setNode(findNode("plo"));
			path = "plo2plo/plo/pl3/rl1/in4/vgr/pl4/bec/pl5/tr1/in1/lhe/plo";
		} else {
			follower->setNode(findNode("pl4"));
			path = "pl42pl4/pl4/bec/pl5/tr1/in1/lhe/plo/pl3/rl1/in4/vgr/pl4";
		}

		follower->buildStaticPath(path);
		_egoFollower->buildStaticPath(path);
		follower->setStatic(1);
		_egoFollower->setStatic(1);
		break;
	case 5:
		follower = new PathFollower();
		follower->setDrivingLayer(this);
		follower->setColor(kMapColorTwoMen);
		follower->setActorName("TwoMen");
		follower->setNode(findNode(Gk3Engine::locationToCode(lastLocation)));
		follower->setStatic(1);
		_egoFollower->setStatic(1);

		if (lastLocation == 41)
			path = "twomen/pl4/vgr/in4/rl1/pl3/plo/lhe";
		else if (lastLocation == 54)
			path = "twomen/plo/lhe";
		else
			path = "twomen/mop/in2/in1/tr1/pl5/bec/pl4/vgr/in4/rl1/pl3/plo/lhe";

		follower->buildStaticPath(path);
		_egoFollower->buildStaticPath(path);
		break;
	case 6:
		flagMgr->incNounVerbCount(kNounEstelle, kVerbFollow);
		flagMgr->incNounVerbCount(kNounEstelle, kVerbFollow);

		follower = new PathFollower();
		follower->setDrivingLayer(this);
		follower->setColor(kMapColorLadyHoward);
		follower->setActorName("LH");
		follower->setNode(findNode(Gk3Engine::locationToCode(lastLocation)));
		follower->setStatic(1);
		_egoFollower->setStatic(1);

		if (lastLocation == 41)
			path = "estelle/pl4/bec/pl5";
		else if (lastLocation == 44)
			path = "estelle/vgr/pl4/bec/pl5";
		else if (lastLocation == 54)
			path = "estelle/plo/pl3/rl1/in4/vgr/pl4/bec/pl5";
		else
			path = "estelle/mop/in1/lhe/plo/pl3/rl1/in4/vgr/pl4/bec/pl5";

		follower->buildStaticPath(path);
		_egoFollower->buildStaticPath(path);
		follower->setNewLocation(84);
		break;
	case 7:
		_egoFollower->setMarkerVisible(0);

		follower = new PathFollower();
		follower->setDrivingLayer(this);
		follower->setColor(kMapColorButhane);
		follower->setActorName("Buthane");
		follower->setNode(findNode(Gk3Engine::locationToCode(48)));
		follower->setNewLocation(55);
		follower->setDestination(55);
		break;
	default:
		break;
	}

	if (follower) {
		follower->startMoving();
		addFollower(follower);
	}
}

void DrivingLayer::addSegment(PathSegment *segment) {
	_segmentList.push_back(segment);
}

void DrivingLayer::addNode(PathNode *node) {
	_nodeList.push_back(node);
}

void DrivingLayer::addFollower(PathFollower *follower) {
	_followerList.push_back(follower);
	addChildBefore(_destinations[0]->_mySprite, follower, true);
}

void DrivingLayer::clearFollowers() {
	for (uint32 i = 0; i < _followerList.size(); i++) {
		removeChild(_followerList[i]);
		delete _followerList[i];
	}

	_followerList.clear();
	_egoFollower = nullptr;
}

void DrivingLayer::loadPathData() {
	FileMgr *fileMgr = g_engine->getFileMgr();
	int storage = 0;
	int handle = *fileMgr->open(&storage, "pathdata.txt", 1);
	char line[255];
	int state = 0;
	PathSegment *segment = nullptr;
	PathNode *node = nullptr;

	if (fileMgr->readLine(handle, line, 255)) {
		do {
			if (line[0] == '/' && line[1] == '/')
				continue;

			if (state) {
				switch (state) {
				case 1: {
					char *token = g_engine->splitTokens(line, " \t\n\r");

					if (!token)
						break;

					if (!scumm_stricmp(token, "PointListBegin")) {
						state = 2;
						break;
					}

					if (scumm_stricmp(token, "SegmentEnd"))
						break;

					addSegment(segment);
					segment = nullptr;
					state = 0;
					break;
				}
				case 2: {
					char *token = g_engine->splitTokens(line, " \t\r\n");

					if (token) {
						if (scumm_stricmp(token, "Point")) {
							if (!scumm_stricmp(token, "PointListEnd"))
								state = 1;
						} else {
							char *xToken = g_engine->splitTokens(nullptr, " ,\t");
							char *yToken = g_engine->splitTokens(nullptr, " ,\t");

							if (!xToken || !yToken)
								warning("DrivingLayer::loadPathData(): missing coordinate in a point line");
							else
								segment->addPoint(atoi(xToken), atoi(yToken));
						}
					}

					break;
				}
				case 3: {
					char *token = g_engine->splitTokens(line, " \t\r\n");

					if (!token)
						break;

					char *current = token;

					if (!scumm_stricmp(token, "Location")) {
						char *xToken = g_engine->splitTokens(nullptr, " ,\t\r\n");
						char *yToken = g_engine->splitTokens(nullptr, " ,\t\r\n");

						if (!xToken || !yToken)
							warning("DrivingLayer::loadPathData(): missing coordinate in a location line");
						else
							node->setLocation(atoi(xToken), atoi(yToken));

						current = yToken;
					}

					if (!current)
						break;

					if (scumm_stricmp(current, "LinksBegin")) {
						if (!scumm_stricmp(current, "NodeEnd")) {
							addNode(node);
							node = nullptr;
							state = 0;
						}
					} else {
						state = 4;
					}

					break;
				}
				case 4: {
					char *token = g_engine->splitTokens(line, " \t\r\n");

					if (!token) {
						warning("DrivingLayer::loadPathData(): empty line in a link list");
						break;
					}

					if (scumm_stricmp(token, "LinksEnd")) {
						PathLink *link = new PathLink();

						link->setDestinationNode(Common::String(token));

						char *segmentToken = g_engine->splitTokens(nullptr, " \t\r\n");

						link->setDestinationSegment(Common::String(segmentToken ? segmentToken : ""));

						char *forwardToken = g_engine->splitTokens(nullptr, " \t\r\n");

						if (!segmentToken || !forwardToken)
							warning("DrivingLayer::loadPathData(): incomplete link line");

						if (forwardToken && !scumm_stricmp(forwardToken, "TRUE"))
							link->setForward(1);
						else
							link->setForward(0);

						node->addLink(link);
						break;
					}

					state = 3;
					break;
				}
				default:
					break;
				}
			} else {
				char *token = g_engine->splitTokens(line, " \t");

				if (token) {
					if (!scumm_stricmp(token, "SegmentBegin")) {
						char *name = g_engine->splitTokens(nullptr, " \t\n\r");

						if (!name)
							warning("DrivingLayer::loadPathData(): missing segment name");

						segment = new PathSegment();
						segment->setName(Common::String(name ? name : ""));
						state = 1;
						continue;
					}

					if (!scumm_stricmp(token, "NodeBegin")) {
						char *name = g_engine->splitTokens(nullptr, " \t\n\r");

						if (!name)
							warning("DrivingLayer::loadPathData(): missing node name");

						node = new PathNode();
						node->setName(Common::String(name ? name : ""));
						state = 3;
					}
				}
			}
		} while (fileMgr->readLine(handle, line, 255));
	}

	fileMgr->close(handle);
}

PathSegment *DrivingLayer::findSegment(const Common::String &name) {
	for (uint32 i = 0; i < _segmentList.size(); i++) {
		if (name.equalsIgnoreCase(_segmentList[i]->getName()))
			return _segmentList[i];
	}

	return nullptr;
}

PathNode *DrivingLayer::findNode(const Common::String &name) {
	for (uint32 i = 0; i < _nodeList.size(); i++) {
		if (name.equalsIgnoreCase(_nodeList[i]->getName()))
			return _nodeList[i];
	}

	if (_nodeList.empty()) {
		warning("DrivingLayer::findNode(): the node list is empty");
		return nullptr;
	}

	return _nodeList[0];
}

bool DrivingLayer::playDialogueScript(const char *dialogueId, Notify *notify, int count, int flag) {
	Common::String script = "wait StartDialogue(\"";

	script += dialogueId;
	script += "\", ";
	script += Gk3Engine::toString(count);
	script += ")";
	return g_engine->getApp()->getActionMgr()->playSheepScript(script.c_str(), flag != 0, notify);
}

DrivingFollowOpener::DrivingFollowOpener(int followMode) : LayerOpener(4, 2) {
	_followMode = followMode;
}

DrivingFollowOpener::~DrivingFollowOpener() {
}

void DrivingFollowOpener::execute(const Notify *notify) {
	LayerOpener::execute(notify);

	DrivingLayer *layer = static_cast<DrivingLayer *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(4, true));

	layer->setFollowModeToBe(_followMode);
}

DrivingHotspot::DrivingHotspot(int32 x, int32 y, const Common::String &spriteName, const Common::String &nodeName, int locationId, int visible) : _x(x), _y(y), _selectedName(spriteName), _locationName(nodeName) {
	ClassInfo::registerObject("DrivingHotspot", this);

	_tooltipName = g_engine->getStringDefaultSection(spriteName.c_str(), true);
	_locationTag = locationId;
	_visible = visible;
	_mySprite = nullptr;
	_highlighted = 0;
	_blinking = 0;
}

DrivingHotspot::DrivingHotspot(int dynamicCtor) : _mySprite(nullptr), _locationTag(0), _visible(0), _highlighted(0), _blinking(0), _x(0), _y(0) {
	ClassInfo::registerObject("DrivingHotspot", this);
}

DrivingHotspot::~DrivingHotspot() {
	ClassInfo::unregisterObject("DrivingHotspot", this);

	delete _mySprite;
}

void *DrivingHotspot::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "DrivingHotspot", kInstanceKindHeap);
}

void DrivingHotspot::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *DrivingHotspot::initClassInfo() {
	return new ClassInfo("DrivingHotspot", 4, 76, 500, reinterpret_cast<CreateInstanceFunction>(&DrivingHotspot::createInstance), reinterpret_cast<PersistCallbackFunction>(&DrivingHotspot::serializeFieldsCallback), nullptr, 0, nullptr);
}

DrivingHotspot *DrivingHotspot::createInstance() {
	return new DrivingHotspot(0);
}

void DrivingHotspot::serializeFieldsCallback(DrivingHotspot *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void DrivingHotspot::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;
	const int defaultLocation = 0;

	persist->persistInstanceReference("mySprite", (void **)&_mySprite, ClassInfo::findByName("SpriteControl"));
	persist->persistLocationName("locationTag", &_locationTag, &defaultLocation);
	Persist::persistValue(persist, "fVisible", (int32 *)&_visible);
	Persist::persistValue(persist, "fHighlighted", (int32 *)&_highlighted, &defaultZeroInt);
	Persist::persistValue(persist, "fBlinking", (int32 *)&_blinking, &defaultZeroInt);
	Persist::persistValue(persist, "x", &_x, &defaultZeroInt);
	Persist::persistValue(persist, "y", &_y, &defaultZeroInt);
	Persist::persistString(persist, "selectedName", &_selectedName);
	Persist::persistString(persist, "locationName", &_locationName);
	Persist::persistString(persist, "tooltipName", &_tooltipName);
}

Common::String DrivingHotspot::getSuffixedSpriteName() {
	Common::String name = _selectedName;

	name += "_ul";
	return name;
}

void DrivingHotspot::setHighlighted(bool highlighted) {
	if (highlighted) {
		if (!_highlighted) {
			Point position = getScaledPosition();

			_mySprite->setSprite(&position, g_engine->getSprite(_selectedName.c_str(), 0, 0));
			_highlighted = 1;
		}
	} else if (_highlighted) {
		Point position = getScaledPosition();
		Common::String name = getSuffixedSpriteName();

		_mySprite->setSprite(&position, g_engine->getSprite(name.c_str(), 0, 0));
		_highlighted = 0;
	}
}

void DrivingHotspot::createControl() {
	_mySprite = new SpriteControl();

	int handle = g_engine->getSprite(_selectedName.c_str(), 0, 0);
	GSprite *sprite = g_engine->getSpriteObject(handle);

	if (!g_engine->isChineseBuild() && sprite->isLoaded()) {
		sprite->unlock();
		sprite->unload();
	}

	Common::String suffixedName = getSuffixedSpriteName();
	int suffixedHandle = g_engine->getSprite(suffixedName.c_str(), 0, 0);

	sprite->touch();

	Point size;

	size.x = g_engine->getScreenSize()->x * sprite->getSurface()->getWidth() / 640;
	sprite->touch();
	size.y = g_engine->getScreenSize()->y * sprite->getSurface()->getHeight() / 480;
	g_engine->resizeSprite(handle, &size, false);
	g_engine->resizeSprite(suffixedHandle, &size, false);
	_highlighted = 0;

	Point position = getScaledPosition();

	_mySprite->setSprite(&position, suffixedHandle);
	_mySprite->setToolTipText(_tooltipName.c_str());
}

Point DrivingHotspot::getScaledPosition() {
	Point position;

	position.x = g_engine->getScreenSize()->x * _x / 640;
	position.y = g_engine->getScreenSize()->y * _y / 480;
	return position;
}

} // End of namespace Gk3
