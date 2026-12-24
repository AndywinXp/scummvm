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
#include "gk3/game/actor.h"
#include "gk3/game/fingerprint_layer.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/game/noun.h"
#include "gk3/game/scene.h"
#include "gk3/game/score_mgr.h"
#include "gk3/game/stage.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/sprite.h"
#include "gk3/interface/app.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/rc_bar.h"
#include "gk3/interface/text_controls.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/primitives.h"

namespace Gk3 {

struct FingerprintItem {
	int itemNoun;
	int printNoun;
	const char *spriteName;
	int spriteX;
	int spriteY;
	int printX;
	int printY;
};

static const FingerprintItem kFingerprintItems[16] = {
	{ 582, 627, "fp_lhomir", 415, 51, 550, 301 },
	{ 560, 184, "fp_colt45", 391, 151, 454, 176 },
	{ 1139, 171, "fp_suitca", 389, 48, 500, 82 },
	{ 646, 0, "fp_jesus", 405, 95, 0, 0 },
	{ 251, 5, "fp_cigs", 400, 146, 501, 229 },
	{ 345, 171, "fp_sqrshot", 425, 143, 539, 203 },
	{ 347, 1310, "fp_octshot", 429, 122, 470, 209 },
	{ 936, 0, "fp_soda", 444, 23, 539, 267 },
	{ 755, 668, "fp_bloman", 389, 33, 465, 356 },
	{ 137, 668, "fp_bloman", 389, 33, 0, 0 },
	{ 718, 419, "fp_lsrenv", 389, 56, 567, 129 },
	{ 597, 0, "fp_holygbook", 389, 102, 0, 0 },
	{ 522, 0, "fp_glass", 402, 82, 0, 0 },
	{ 1297, 417, "fp_watbtl", 444, 56, 519, 164 },
	{ 348, 171, "fp_buchglass", 389, 82, 471, 252 },
	{ 142, 781, "fp_bookimmortals", 389, 89, 502, 282 }
};

static const int kBlomanPrintPositions[6][2] = {
	{ 202, 142 }, { 209, 289 }, { 200, 39 }, { 30, 307 }, { 147, 289 }, { 206, 97 }
};

static const int kNounGlass = 522;
static const int kNounHbhgBook = 597;
static const int kNounJesusPicture = 646;
static const int kNounGunInCase = 560;
static const int kNounHandMirror = 582;
static const int kNounLsrEnvelopeInv = 718;
static const int kNounSuitcase = 1139;
static const int kNounBloodlineManuscript = 137;
static const int kNounBookInDrawer = 142;
static const int kNounCigPackInDrawer = 251;
static const int kNounDirtyGlassBuchelli = 345;
static const int kNounDirtyGlassWilkes = 347;
static const int kNounDirtyWineGlassBuchelli = 348;
static const int kNounManuscriptInHole = 755;
static const int kNounPopBottle = 936;
static const int kNounWaterBottleOnMoped = 1297;

static const int kFlagGotPMoselyPrint = 162;
static const int kFlagGotMLarryPrint = 163;
static const int kFlagGotMButhanePrint = 165;
static const int kFlagGotMBuchelliPrint = 166;
static const int kFlagGotMMoselyPrint = 167;
static const int kFlagGotLEstellePrint = 170;
static const int kFlagGotGunButhanePrint = 171;
static const int kFlagGotMirrorHowardPrint = 172;
static const int kFlagGotSuitcaseBuchelliPrint = 173;
static const int kFlagGotCigPackAbbePrint = 174;
static const int kFlagGotImmortalsMontreauxPrint = 175;
static const int kFlagGotWaterBottleEstellePrint = 176;
static const int kFlagGotWaterBottleEstellePrintGrace = 177;
static const int kFlagGotWineBuchelliPrint = 178;
static const int kFlagFountPrint0 = 179;
static const int kFlagFountPrint1 = 180;
static const int kFlagFountPrint2 = 181;

static const int kEgoGabriel = 507;

FingerprintLayer::FingerprintLayer() : Layer(g_engine->getScreenRect()), GNotifyTarget(), _cursorLocation(0, 0), _origin(0, 0), _borders{ ColorControl(0, 1.0f), ColorControl(0, 1.0f), ColorControl(0, 1.0f), ColorControl(0, 1.0f) }, _printState(0), _printItem(0), _printUncovered(false), _alreadyWarned(false), _numPrints(0), _whichPrint(0), _noPrintCounter(0), _hideCursor(nullptr) {
	ClassInfo::registerObject("FingerprintLayer", this);

	const Point *screenSize = g_engine->getScreenSize();

	if (screenSize->x > 640) {
		_origin.x = (screenSize->x - 640) / 2;
		_origin.y = (screenSize->y - 480) / 2;
	}

	Rect borderRect(0, 0, 1, 1);

	_borders[0].setRect(&borderRect);
	addChildLast(&_borders[0], true);
	_borders[1].setRect(&borderRect);
	addChildLast(&_borders[1], true);
	_borders[2].setRect(&borderRect);
	addChildLast(&_borders[2], true);
	_borders[3].setRect(&borderRect);
	addChildLast(&_borders[3], true);

	if (_origin.x > 0) {
		Point size(screenSize->x, _origin.y);

		_borders[0].setSize(&size);
		size.x = _borders[0].getRect().right - _borders[0].getRect().left;
		size.y = _borders[0].getRect().bottom - _borders[0].getRect().top;
		_borders[1].setSize(&size);
		size.x = _origin.x;
		size.y = screenSize->y - 2 * _origin.y;
		_borders[2].setSize(&size);
		size.x = _borders[2].getRect().right - _borders[2].getRect().left;
		size.y = _borders[2].getRect().bottom - _borders[2].getRect().top;
		_borders[3].setSize(&size);
		_borders[0].setVisible(true);

		Point position(0, screenSize->y - (_borders[1].getRect().bottom - _borders[1].getRect().top));

		_borders[1].moveTo(&position);
		_borders[1].setVisible(true);
		position.x = 0;
		position.y = _origin.y;
		_borders[2].moveTo(&position);
		_borders[2].setVisible(true);
		position.x = screenSize->x - (_borders[3].getRect().right - _borders[3].getRect().left);
		position.y = _origin.y;
		_borders[3].moveTo(&position);
		_borders[3].setVisible(true);
	}

	_baseSprite.setSprite(&_origin, g_engine->getSprite("fp_base", 0, 0));
	_baseSprite.setVisible(true);
	addChildLast(&_baseSprite, false);

	if (_hideCursor) {
		delete _hideCursor;
		_hideCursor = nullptr;
	}

	Point brushPosition(_origin.x + 128, _origin.y + 345);

	_restingBrushSprite.setSprite(&brushPosition, g_engine->getSprite("fp_brush", 0, 0));
	addChildFirst(&_restingBrushSprite, true);
	_restingBrushSprite.setVisible(true);
	addChildFirst(&_itemSprite, true);

	for (int i = 0; i < 7; i++)
		addChildFirst(&_printSprites[i], true);

	addChildFirst(&_cursorSprite, true);
	addChildFirst(g_engine->getApp()->getLayerMgr()->getCaptionMgr(), false);
	addEventHandlerFirst(RCBarPopper::getInstance(), false);

	ButtonSpec exitSpec(5, 445, "exitn", "exitd", "exithov", "exitdis", nullptr, nullptr, 27, true, true, 65535);

	_exitButton.initFromSpecNames(&exitSpec, this);
	addChildFirst(&_exitButton, true);
	_exitButton.setToolTipFromConfig("fingerprintexit");

	Point exitPosition(_exitButton.getRect().left + _origin.x, _exitButton.getRect().top + _origin.y);

	_exitButton.moveTo(&exitPosition);
	Control::setVisible(true);

	_numPrints = 0;
	_whichPrint = 0;
	_noPrintCounter = 0;
	_brushRect = Rect(128, 344, 299, 419);
	_tapeRect = Rect(268, 205, 385, 342);
	_powderRect = Rect(158, 242, 268, 330);
	_cardRect = Rect(11, 207, 128, 385);
	_interfaceRect = Rect(0, 0, 386, 477);
	_brushRect.offset(&_origin);
	_tapeRect.offset(&_origin);
	_powderRect.offset(&_origin);
	_cardRect.offset(&_origin);
	_interfaceRect.offset(&_origin);
	_alreadyWarned = false;

	if (Gk3Engine::isDeveloperMode())
		setLayerName("FingerprintLayer");
}

FingerprintLayer::FingerprintLayer(int dynamicCtor) : Layer(dynamicCtor), GNotifyTarget(dynamicCtor), _cursorLocation(0, 0), _origin(0, 0), _cursorSprite(dynamicCtor), _baseSprite(dynamicCtor), _restingBrushSprite(dynamicCtor), _printSprites{ SpriteControl(dynamicCtor), SpriteControl(dynamicCtor), SpriteControl(dynamicCtor), SpriteControl(dynamicCtor), SpriteControl(dynamicCtor), SpriteControl(dynamicCtor), SpriteControl(dynamicCtor) }, _itemSprite(dynamicCtor), _exitButton(dynamicCtor), _borders{ ColorControl(dynamicCtor), ColorControl(dynamicCtor), ColorControl(dynamicCtor), ColorControl(dynamicCtor) }, _printState(0), _printItem(0), _printUncovered(false), _alreadyWarned(false), _numPrints(0), _whichPrint(0), _noPrintCounter(0), _brushRect(0, 0, 0, 0), _tapeRect(0, 0, 0, 0), _powderRect(0, 0, 0, 0), _cardRect(0, 0, 0, 0), _interfaceRect(0, 0, 0, 0), _hideCursor(nullptr) {
	ClassInfo::registerObject("FingerprintLayer", this);
}

FingerprintLayer::~FingerprintLayer() {
	ClassInfo::unregisterObject("FingerprintLayer", this);
	delete _hideCursor;
	_hideCursor = nullptr;
}

ClassInfo *FingerprintLayer::initClassInfo() {
	static const char *const parents[] = {"Layer", "GNotifyTarget"};

	return new ClassInfo("FingerprintLayer", 4, 1752, 500, reinterpret_cast<CreateInstanceFunction>(&FingerprintLayer::createInstance), reinterpret_cast<PersistCallbackFunction>(&FingerprintLayer::serializeFieldsCallback), nullptr, 2, parents);
}

void *FingerprintLayer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "FingerprintLayer", kInstanceKindHeap);
}

void FingerprintLayer::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

FingerprintLayer *FingerprintLayer::createInstance() {
	return new FingerprintLayer(0);
}

void FingerprintLayer::serializeFieldsCallback(FingerprintLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void FingerprintLayer::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const bool defaultFalse = false;
	const BlitFx defaultBlitFx;

	Persist::persistPointWithDefault(persist, "mOrigin", &_origin.x);
	Persist::persistPointWithDefault(persist, "cursorLocation", &_cursorLocation.x);
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "FingerprintLayer");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "FingerprintLayer");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "FingerprintLayer");
	persist->comment("member: type=%s, owner type=%s", "Button", "FingerprintLayer");

	for (int i = 0; i < 4; i++)
		persist->comment("member: type=%s, owner type=%s", "ColorControl", "FingerprintLayer");

	for (int i = 0; i < 7; i++)
		persist->comment("member: type=%s, owner type=%s", "SpriteControl", "FingerprintLayer");

	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "FingerprintLayer");
	Persist::persistValue(persist, "printState", (int32 *)&_printState, &defaultZero);
	Persist::persistValue(persist, "printItem", (int32 *)&_printItem, &defaultZero);
	Persist::persistBool(persist, "printUncovered", &_printUncovered, &defaultFalse);
	Persist::persistBool(persist, "fAlreadyWarned", &_alreadyWarned, &defaultFalse);
	Persist::persistValue(persist, "numPrints", (int32 *)&_numPrints);
	Persist::persistValue(persist, "whichPrint", (int32 *)&_whichPrint);
	Persist::persistValue(persist, "noPrintCounter", (int32 *)&_noPrintCounter);

	for (int i = 0; i < 7; i++)
		Persist::persistBlitFx(persist, "blitFx[i]", &_blitFx[i], &defaultBlitFx);

	Persist::persistRectWithDefault(persist, "BrushRect", &_brushRect.left);
	Persist::persistRectWithDefault(persist, "TapeRect", &_tapeRect.left);
	Persist::serializeRect(persist, "PowderRect", &_powderRect.left, &Rect::zero.left);
	Persist::serializeRect(persist, "CardRect", &_cardRect.left, &Rect::zero.left);
	Persist::serializeRect(persist, "InterfaceRect", &_interfaceRect.left, &Rect::zero.left);
	persist->persistInstanceReference("pHideCursor", (void **)&_hideCursor, ClassInfo::findByName("HideCursor"));
}

void FingerprintLayer::recalcLayout() {
	const Point *screenSize = g_engine->getScreenSize();

	_origin.x = 0;
	_origin.y = 0;

	if (screenSize->x > 640) {
		_origin.x = (screenSize->x - 640) / 2;
		_origin.y = (screenSize->y - 480) / 2;
	}

	if (_origin.x <= 0) {
		for (int i = 0; i < 4; i++) {
			if (_borders[i].isVisible())
				_borders[i].hide();
		}
	} else {
		Point size(screenSize->x, _origin.y);
		Point position(_borders[0].getRect().left, _borders[0].getRect().top);
		Rect rect(&position, &size);

		_borders[0].setRect(&rect);
		_borders[0].getRect().getSize(&size);
		position = Point(_borders[1].getRect().left, _borders[1].getRect().top);
		rect = Rect(&position, &size);
		_borders[1].setRect(&rect);
		size = Point(_origin.x, screenSize->y - 2 * _origin.y);
		position = Point(_borders[2].getRect().left, _borders[2].getRect().top);
		rect = Rect(&position, &size);
		_borders[2].setRect(&rect);
		_borders[2].getRect().getSize(&size);
		position = Point(_borders[3].getRect().left, _borders[3].getRect().top);
		rect = Rect(&position, &size);
		_borders[3].setRect(&rect);

		if (!_borders[0].isVisible())
			_borders[0].setVisible(true);

		_borders[1].getRect().getSize(&size);
		position = Point(0, screenSize->y - size.y);
		_borders[1].moveTo(&position);

		if (!_borders[1].isVisible())
			_borders[1].setVisible(true);

		position = Point(0, _origin.y);
		_borders[2].moveTo(&position);

		if (!_borders[2].isVisible())
			_borders[2].setVisible(true);

		_borders[3].getRect().getSize(&size);
		position = Point(screenSize->x - size.x, _origin.y);
		_borders[3].moveTo(&position);

		if (!_borders[3].isVisible())
			_borders[3].setVisible(true);
	}

	_baseSprite.moveTo(&_origin);

	Point brushPosition(_origin.x + 128, _origin.y + 345);

	_restingBrushSprite.moveTo(&brushPosition);

	Point exitPosition(_origin.x + 5, _origin.y + 445);

	_exitButton.moveTo(&exitPosition);
	_brushRect = Rect(128, 344, 299, 419);
	_tapeRect = Rect(268, 205, 385, 342);
	_powderRect = Rect(158, 242, 268, 330);
	_cardRect = Rect(11, 207, 128, 385);
	_interfaceRect = Rect(0, 0, 386, 477);
	_brushRect.offset(&_origin);
	_tapeRect.offset(&_origin);
	_powderRect.offset(&_origin);
	_cardRect.offset(&_origin);
	_interfaceRect.offset(&_origin);
}

void FingerprintLayer::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	Layer::onScreenSizeChanged(size, designRect, screenRect);
	recalcLayout();
}

void FingerprintLayer::onLayerOpening(Layer *layer, Layer *other) {
	_printUncovered = false;
}

void FingerprintLayer::update(uint32 now) {
	g_engine->getMousePosition(&_cursorLocation);
	_cursorSprite.moveTo(&_cursorLocation);
}

int FingerprintLayer::findItemIndex(int noun) {
	int index = 0;

	while (kFingerprintItems[index].itemNoun != noun) {
		index++;

		if (index >= 16)
			return 0;
	}

	return index;
}

void FingerprintLayer::onDisable(int value) {
	_isActive = false;
	setState(0);
}

int FingerprintLayer::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	if (!_printState) {
		if (_restingBrushSprite.containsPoint(point) || (SidneyPrimitive::isPointStrictlyInsideRect(point, &_brushRect) && _printState == 1)) {
			setCursorByName("c_zoom");
			return 1;
		}

		setCursorByName("c_point");
	}

	return 0;
}

void FingerprintLayer::pickUpPrintWithTape(const Point *point) {
	int tapeHandle = g_engine->getSprite("c_fptape_nofp", 0, 0);
	const Point *tapeSize = g_engine->getSpriteSize(tapeHandle);
	Point center(point->x + tapeSize->x / 2, point->y + tapeSize->y / 2);

	for (int i = 0; i < _numPrints; i++) {
		if (_printSprites[i].containsPoint(&center) && _printSprites[i].isVisible() && _blitFx[i].srcOpacity > 0.5f) {
			setState(4);
			_whichPrint = i;
		}
	}
}

int FingerprintLayer::onDrag(const Point *point, const Point *delta, int buttons) {
	if (_printState != 2)
		return 0;

	dustWithBrush(point);
	return 1;
}

int FingerprintLayer::onLeftClick(const Point *point, int buttons) {
	switch (_printState) {
	case 0:
		if (_restingBrushSprite.containsPoint(point)) {
			setState(1);
			return 1;
		}

		if (SidneyPrimitive::isPointStrictlyInsideRect(point, &_tapeRect)) {
			setState(3);
			return 1;
		}

		return 0;
	case 1:
		if (SidneyPrimitive::isPointStrictlyInsideRect(point, &_powderRect)) {
			setState(2);
			return 1;
		}

		setState(0);
		return 1;
	case 2:
		if (!SidneyPrimitive::isPointStrictlyInsideRect(point, &_interfaceRect))
			return 0;

		setState(0);
		return 1;
	case 3:
		if (!SidneyPrimitive::isPointStrictlyInsideRect(point, &_tapeRect)) {
			pickUpPrintWithTape(point);
			return 0;
		}

		setState(0);
		return 1;
	default:
		break;
	}

	if (_printState == 4 && SidneyPrimitive::isPointStrictlyInsideRect(point, &_cardRect)) {
		setState(0);
		storeLiftedPrint();
		return 1;
	}

	return 0;
}

void FingerprintLayer::showItem(const char *itemNoun) {
	App *app = g_engine->getApp();
	FlagMgr *flagMgr = app->getFlagMgr();

	for (int i = 0; i < 7; i++) {
		if (_printSprites[i].isVisible())
			_printSprites[i].hide();
	}

	int noun = 0;

	Gk3Engine::stringToNoun(itemNoun, &noun);

	int itemIndex = findItemIndex(noun);
	const FingerprintItem &item = kFingerprintItems[itemIndex];
	Point itemPosition(_origin.x + item.spriteX, _origin.y + item.spriteY);

	_alreadyWarned = false;
	_itemSprite.setSprite(&itemPosition, g_engine->getSprite(item.spriteName, 0, 0));

	if (!_itemSprite.isVisible())
		_itemSprite.setVisible(true);

	switch (itemIndex) {
	case 0:
	case 1:
	case 2:
	case 4:
	case 5:
	case 6:
	case 7:
	case 10:
	case 13:
	case 14:
	case 15: {
		_numPrints = 1;

		Common::String printName = Common::String(item.spriteName) + "_p1";
		int printHandle = g_engine->getSprite(printName.c_str(), 0, 0);

		printName += "a";
		g_engine->getBitmap8(printName.c_str(), 0);

		GSprite *printSprite = g_engine->getSpriteObject(printHandle);

		printSprite->getSurface()->setTransparent(true);
		printSprite->getSurface()->setColorKey(0);

		Point printPosition(_origin.x + item.printX, _origin.y + item.printY);

		_printSprites[0].setSprite(&printPosition, printHandle);
		_blitFx[0].srcOpacity = 0.0f;
		_blitFx[0].dstOpacity = 1.0f;
		_blitFx[0].function = 1;
		_printSprites[0].setBlitFx(_blitFx[0]);

		if (!_printSprites[0].isVisible())
			_printSprites[0].setVisible(true);

		break;
	}
	case 3:
	case 11:
	case 12:
		_numPrints = 0;
		break;
	case 8: {
		bool flag166 = flagMgr->isFlagSet(kFlagGotMBuchelliPrint);
		bool flag165 = flagMgr->isFlagSet(kFlagGotMButhanePrint);
		bool flag167 = flagMgr->isFlagSet(kFlagGotMMoselyPrint);

		_numPrints = 6;

		for (int i = 0; i < _numPrints; i++) {
			Common::String printName = "fp_bloman_p" + Gk3Engine::toString(i + 1);
			int printHandle = g_engine->getSprite(printName.c_str(), 0, 0);
			GSprite *printSprite = g_engine->getSpriteObject(printHandle);

			printSprite->getSurface()->setTransparent(true);
			printSprite->getSurface()->setColorKey(0);

			Point printPosition(itemPosition.x + kBlomanPrintPositions[i][0], itemPosition.y + kBlomanPrintPositions[i][1]);

			_printSprites[i].setSprite(&printPosition, printHandle);
			_blitFx[i].function = 1;
			_blitFx[i].srcOpacity = 0.0f;
			_blitFx[i].dstOpacity = 1.0f;
			_printSprites[i].setBlitFx(_blitFx[i]);

			if (_printSprites[i].isVisible())
				_printSprites[i].hide();

			if (((i == 0 && !flag166) || (i == 1 && !flag165) || (i == 2 && !flag167)) && !_printSprites[i].isVisible())
				_printSprites[i].setVisible(true);
		}

		break;
	}
	case 9: {
		bool flag166 = flagMgr->isFlagSet(kFlagGotMBuchelliPrint);
		bool flag165 = flagMgr->isFlagSet(kFlagGotMButhanePrint);
		bool flag167 = flagMgr->isFlagSet(kFlagGotMMoselyPrint);
		bool flag163 = flagMgr->isFlagSet(kFlagGotMLarryPrint);
		bool isGabriel = app->getStageMgr()->getEgo() == kEgoGabriel;

		_numPrints = 6;

		for (int i = 0; i < _numPrints; i++) {
			Common::String printName = "fp_bloman_p" + Gk3Engine::toString(i + 1);
			int printHandle = g_engine->getSprite(printName.c_str(), 0, 0);
			GSprite *printSprite = g_engine->getSpriteObject(printHandle);

			printSprite->getSurface()->setTransparent(true);
			printSprite->getSurface()->setColorKey(0);

			Point printPosition(itemPosition.x + kBlomanPrintPositions[i][0], itemPosition.y + kBlomanPrintPositions[i][1]);

			_printSprites[i].setSprite(&printPosition, printHandle);
			_blitFx[i].function = 1;
			_blitFx[i].srcOpacity = 0.0f;
			_blitFx[i].dstOpacity = 1.0f;
			_printSprites[i].setBlitFx(_blitFx[i]);

			if (_printSprites[i].isVisible())
				_printSprites[i].hide();

			bool show;

			if (isGabriel)
				show = (i == 5 && !flag163);
			else
				show = (i == 0 && !flag166) || (i == 1 && !flag165) || (i == 2 && !flag167);

			if (show && !_printSprites[i].isVisible())
				_printSprites[i].setVisible(true);
		}

		break;
	}
	default:
		break;
	}

	setState(0);
	_printItem = itemIndex;
}

void FingerprintLayer::setState(int state) {
	_printState = state;

	switch (state) {
	case 0:
		delete _hideCursor;
		_hideCursor = nullptr;

		if (!_restingBrushSprite.isVisible())
			_restingBrushSprite.setVisible(true);

		setCursorByName("c_point");

		if (_cursorSprite.isVisible())
			_cursorSprite.hide();

		return;
	case 1: {
		HideCursor *hideCursor = new HideCursor(true);

		if (_hideCursor != hideCursor) {
			delete _hideCursor;
			_hideCursor = hideCursor;
		}

		Point origin(0, 0);

		_cursorSprite.setSprite(&origin, g_engine->getSprite("c_fpbrush", 0, 0));

		if (!_cursorSprite.isVisible())
			_cursorSprite.setVisible(true);

		if (_restingBrushSprite.isVisible())
			_restingBrushSprite.hide();

		return;
	}
	case 2:
		_cursorSprite.setSprite(&_cursorLocation, g_engine->getSprite("c_fpbrush_wdust", 0, 0));

		if (!_cursorSprite.isVisible())
			_cursorSprite.setVisible(true);

		return;
	case 3: {
		HideCursor *hideCursor = new HideCursor(true);

		if (_hideCursor != hideCursor) {
			delete _hideCursor;
			_hideCursor = hideCursor;
		}

		_cursorSprite.setSprite(&_cursorLocation, g_engine->getSprite("c_fptape_nofp", 0, 0));

		if (!_cursorSprite.isVisible())
			_cursorSprite.setVisible(true);

		return;
	}
	case 4:
		_cursorSprite.setSprite(&_cursorLocation, g_engine->getSprite("c_fptape_fp", 0, 0));

		if (!_cursorSprite.isVisible())
			_cursorSprite.setVisible(true);

		return;
	default:
		break;
	}
}

bool FingerprintLayer::playDialogue(const char *dialogueId, Notify *notify, int lineNo) {
	Common::String script = "wait StartDialogue(\"";

	script += dialogueId;
	script += "\", ";
	script += Gk3Engine::toString(lineNo);
	script += ")";
	return g_engine->getApp()->getActionMgr()->playSheepScript(script.c_str(), true, notify);
}

void FingerprintLayer::dustWithBrush(const Point *point) {
	App *app = g_engine->getApp();
	FlagMgr *flagMgr = app->getFlagMgr();

	_noPrintCounter++;

	if (_noPrintCounter > 400 && !_alreadyWarned) {
		switch (kFingerprintItems[_printItem].itemNoun) {
		case kNounGlass: {
			Notify notify(static_cast<GNotifyTarget *>(this), 0xFFFF);

			playDialogue("1EPXH59291", &notify, 1);
			_alreadyWarned = true;
			break;
		}
		case kNounHbhgBook: {
			Notify notify(static_cast<GNotifyTarget *>(this), 0xFFFF);
			int noun = 0;
			int verb = 0;

			playDialogue("10LCQ59291", &notify, 1);
			Gk3Engine::stringToNoun("HBHG_BOOK", &noun);
			Gk3Engine::stringToVerb("FINGERPRINT_KIT", &verb);

			if (noun && verb)
				flagMgr->incNounVerbCount(noun, verb);

			_alreadyWarned = true;
			break;
		}
		case kNounJesusPicture: {
			Notify notify(static_cast<GNotifyTarget *>(this), 0xFFFF);

			playDialogue("0K86F05PF1", &notify, 1);
			_alreadyWarned = true;
			break;
		}
		default:
			break;
		}
	}

	for (int i = 0; i < _numPrints; i++) {
		if (_printSprites[i].containsPoint(point) && _printSprites[i].isVisible()) {
			if (_blitFx[i].srcOpacity < 1.0f)
				_blitFx[i].srcOpacity = _blitFx[i].srcOpacity + 0.02f;

			if (_blitFx[i].dstOpacity > 0.0f)
				_blitFx[i].dstOpacity = _blitFx[i].dstOpacity - 0.02f;

			_printSprites[i].setBlitFx(_blitFx[i]);
			_printSprites[i].invalidate();

			if (!_alreadyWarned && _blitFx[i].srcOpacity > 0.5f) {
				int itemNoun = kFingerprintItems[_printItem].itemNoun;

				switch (itemNoun) {
				case kNounGunInCase:
					playDialogue("0J8ES05291", nullptr, 1);
					_alreadyWarned = true;
					break;
				case kNounHandMirror:
					playDialogue("2O8A805PF1", nullptr, 2);
					_alreadyWarned = true;
					break;
				case kNounLsrEnvelopeInv:
					playDialogue("10LEM59291", nullptr, 1);
					_alreadyWarned = true;
					break;
				case kNounSuitcase:
					playDialogue("0A89N052H1", nullptr, 1);
					_alreadyWarned = true;
					break;
				case kNounDirtyGlassWilkes:
				case kNounDirtyGlassBuchelli:
					playDialogue("0A89N052H2", nullptr, 1);
					_alreadyWarned = true;
					break;
				case kNounBookInDrawer:
					playDialogue("08BBY59411", nullptr, 1);
					_alreadyWarned = true;
					break;
				case kNounCigPackInDrawer:
					playDialogue("0D83M05ML1", nullptr, 1);
					_alreadyWarned = true;
					break;
				case kNounBloodlineManuscript:
					if (app->getStageMgr()->getEgo() != kEgoGabriel) {
						int flag;

						if (i == 0) {
							flag = kFlagFountPrint0;
						} else if (i == 1) {
							flag = kFlagFountPrint1;
						} else if (i == 2) {
							flag = kFlagFountPrint2;
						} else {
							break;
						}

						if (!flagMgr->isFlagSet(flag)) {
							flagMgr->setFlagTrue(flag);
							playDialogue(i == 0 ? "1EP02593L1" : "1077H59291", nullptr, 1);
						}
					}

					break;
				default:
					break;
				}
			}
		}
	}
}

void FingerprintLayer::storeLiftedPrint() {
	App *app = g_engine->getApp();
	FlagMgr *flagMgr = app->getFlagMgr();
	ScoreMgr *scoreMgr = app->getScoreMgr();
	Generics *generics = app->getGenerics();
	Notify notify(static_cast<GNotifyTarget *>(this), 0xFFFF);
	bool tookItem = false;
	bool closeLayer = false;
	int noun = kFingerprintItems[_printItem].printNoun;
	int itemNoun = kFingerprintItems[_printItem].itemNoun;
	int kit = Gk3Engine::getInventoryItemByName("fingerprint_kit");

	switch (itemNoun) {
	case kNounGunInCase:
		flagMgr->setFlagTrue(kFlagGotGunButhanePrint);
		playDialogue("0A89N052H2", &notify, 1);
		scoreMgr->increaseScore(110);
		break;
	case kNounBloodlineManuscript: {
		bool isGabriel = app->getStageMgr()->getEgo() == kEgoGabriel;
		bool giveItem = true;

		switch (_whichPrint) {
		case 0:
			if (!flagMgr->isFlagSet(kFlagGotMBuchelliPrint)) {
				flagMgr->setFlagTrue(kFlagGotMBuchelliPrint);
				scoreMgr->increaseScore(326);
			} else {
				giveItem = false;
			}

			break;
		case 1:
			if (!flagMgr->isFlagSet(kFlagGotMButhanePrint)) {
				flagMgr->setFlagTrue(kFlagGotMButhanePrint);
				scoreMgr->increaseScore(327);
			} else {
				giveItem = false;
			}

			break;
		case 2:
			if (!flagMgr->isFlagSet(kFlagGotMMoselyPrint)) {
				flagMgr->setFlagTrue(kFlagGotMMoselyPrint);
				scoreMgr->increaseScore(328);
			} else {
				giveItem = false;
			}

			break;
		case 5:
			if (!flagMgr->isFlagSet(kFlagGotMLarryPrint)) {
				flagMgr->setFlagTrue(kFlagGotMLarryPrint);
				scoreMgr->increaseScore(255);
			} else {
				giveItem = false;
			}

			break;
		default:
			break;
		}

		if (!giveItem) {
			if (isGabriel)
				playDialogue("2FL8S276M1", nullptr, 1);
			else
				playDialogue("2FL8S27SG1", nullptr, 1);

			break;
		}

		Common::String name;

		if (_whichPrint == 5)
			name = "LARRYS_FINGERPRINT";
		else
			name = "UNKNOWN_PRINT_" + Gk3Engine::toString(_whichPrint + 1);

		generics->egoTakeInvItem(name.c_str());
		flagMgr->setEgoItem(kit);

		if (isGabriel) {
			playDialogue("1037H59291", &notify, 1);
		} else {
			int count = flagMgr->getGlobalIntVar(43) + 1;

			flagMgr->setGlobalIntVar(43, count);

			if (count == 1)
				playDialogue("1077H59292", nullptr, 1);
			else if (count == 2)
				playDialogue("1077H59293", nullptr, 1);
			else if (count == 3)
				playDialogue("1077H59294", &notify, 1);

			tookItem = true;
		}

		break;
	}
	case kNounBookInDrawer:
		flagMgr->setFlagTrue(kFlagGotImmortalsMontreauxPrint);
		scoreMgr->increaseScore(168);
		closeLayer = true;
		break;
	case kNounCigPackInDrawer:
		flagMgr->setFlagTrue(kFlagGotCigPackAbbePrint);
		playDialogue("0A89N052H2", &notify, 1);
		scoreMgr->increaseScore(136);
		break;
	case kNounDirtyGlassBuchelli: {
		int state = flagMgr->getGlobalIntVar(42);

		tookItem = true;

		if (flagMgr->isFlagSet(kFlagGotSuitcaseBuchelliPrint)) {
			Notify glassNotify(static_cast<GNotifyTarget *>(this), 0xFFFF);

			playDialogue("1ek0259ns1", &glassNotify, 1);
			flagMgr->setGlobalIntVar(42, state == 2 ? 5 : 1);
		} else if (state == 2) {
			Common::String name = Gk3Engine::nounToString(noun);

			generics->egoTakeInvItem(name.c_str());
			flagMgr->setEgoItem(kit);
			flagMgr->setGlobalIntVar(42, 5);
			scoreMgr->increaseScore(181);
			closeLayer = true;
		} else if (state == 4) {
			generics->egoTakeInvItem("BUCHELLIS_FINGERPRINT_LABELED_WILKES");
			flagMgr->setEgoItem(kit);
			flagMgr->setGlobalIntVar(42, 5);
			closeLayer = true;
		} else {
			Notify glassNotify(static_cast<GNotifyTarget *>(this), 0xFFFE);

			playDialogue("1EK0259291", &glassNotify, 1);
		}

		break;
	}
	case kNounDirtyGlassWilkes: {
		int state = flagMgr->getGlobalIntVar(42);

		tookItem = true;

		if (flagMgr->isFlagSet(kFlagGotSuitcaseBuchelliPrint)) {
			Notify glassNotify(static_cast<GNotifyTarget *>(this), 0xFFFF);

			playDialogue("1ek4259ns1", &glassNotify, 1);

			Common::String name = Gk3Engine::nounToString(kFingerprintItems[_printItem].printNoun);

			generics->egoTakeInvItem(name.c_str());

			if (!g_engine->isChineseBuild()) {
				flagMgr->setEgoItem(kit);
				scoreMgr->increaseScore(180);
			}

			flagMgr->setGlobalIntVar(42, state != 1 ? 2 : 5);
		} else if (state == 1) {
			Common::String name = Gk3Engine::nounToString(noun);

			generics->egoTakeInvItem(name.c_str());
			flagMgr->setEgoItem(kit);
			flagMgr->setGlobalIntVar(42, 5);
			scoreMgr->increaseScore(180);
			closeLayer = true;
		} else if (state == 3) {
			generics->egoTakeInvItem("WILKES_FINGERPRINT_LABELED_BUCHELLI");
			flagMgr->setEgoItem(kit);
			flagMgr->setGlobalIntVar(42, 5);
			closeLayer = true;
		} else {
			Notify glassNotify(static_cast<GNotifyTarget *>(this), 0xFFFD);

			playDialogue("1EK0259291", &glassNotify, 1);
		}

		break;
	}
	case kNounDirtyWineGlassBuchelli:
		flagMgr->setFlagTrue(kFlagGotWineBuchelliPrint);
		playDialogue("1077h59291", &notify, 1);
		break;
	case kNounHandMirror:
		flagMgr->setFlagTrue(kFlagGotMirrorHowardPrint);
		scoreMgr->increaseScore(119);
		closeLayer = true;
		break;
	case kNounLsrEnvelopeInv:
		flagMgr->setFlagTrue(kFlagGotLEstellePrint);
		scoreMgr->increaseScore(225);
		closeLayer = true;
		break;
	case kNounManuscriptInHole: {
		Common::String name = "UNKNOWN_PRINT_" + Gk3Engine::toString(_whichPrint + 1);

		generics->egoTakeInvItem(name.c_str());
		flagMgr->setEgoItem(kit);
		tookItem = true;

		if (_whichPrint == 0) {
			flagMgr->setFlagTrue(kFlagGotMBuchelliPrint);
			scoreMgr->increaseScore(326);
		} else if (_whichPrint == 1) {
			flagMgr->setFlagTrue(kFlagGotMButhanePrint);
			scoreMgr->increaseScore(327);
		} else if (_whichPrint == 2) {
			flagMgr->setFlagTrue(kFlagGotMMoselyPrint);
			scoreMgr->increaseScore(328);
		}

		if (flagMgr->isFlagSet(kFlagGotMButhanePrint) && flagMgr->isFlagSet(kFlagGotMBuchelliPrint) && flagMgr->isFlagSet(kFlagGotMMoselyPrint))
			closeLayer = true;
	}

	// fall through - the original has no break here, the water bottle code runs as well
	case kNounWaterBottleOnMoped: {
		Actor *ego = g_engine->getCurrentScene()->getEgo();

		if (ego && Gk3Engine::nounToString(ego->getType()).equalsIgnoreCase("GRACE")) {
			Common::String name = Gk3Engine::nounToString(noun) + "_G";

			generics->egoTakeInvItem(name.c_str());
			flagMgr->setEgoItem(kit);
			flagMgr->setFlagTrue(kFlagGotWaterBottleEstellePrintGrace);
			playDialogue("1ep02593l1", &notify, 1);
			tookItem = true;
			closeLayer = true;
		} else {
			playDialogue("0A89N052H2", &notify, 1);
			flagMgr->setFlagTrue(kFlagGotWaterBottleEstellePrint);
		}

		scoreMgr->increaseScore(357);
		break;
	}
	case kNounPopBottle:
		flagMgr->setFlagTrue(kFlagGotPMoselyPrint);
		closeLayer = true;
		scoreMgr->increaseScore(191);
		break;
	case kNounSuitcase:
		flagMgr->setFlagTrue(kFlagGotSuitcaseBuchelliPrint);
		playDialogue("0A89N052H2", &notify, 1);
		scoreMgr->increaseScore(127);
		break;
	default:
		break;
	}

	if (noun && !tookItem) {
		Common::String name = Gk3Engine::nounToString(noun);

		generics->egoTakeInvItem(name.c_str());
		flagMgr->setEgoItem(kit);
	}

	if (closeLayer) {
		setState(0);
		_alreadyWarned = false;
		_noPrintCounter = 0;
		app->getLayerMgr()->popIfTopMode1(5);
	}
}

void FingerprintLayer::onNotifyTarget(int code) {
	App *app = g_engine->getApp();
	FlagMgr *flagMgr = app->getFlagMgr();
	Generics *generics = app->getGenerics();

	if (code >= 1000 && code < 1999) {
		int step = code - 1000;
		int itemNoun = kFingerprintItems[_printItem].itemNoun;
		Notify notify(static_cast<GNotifyTarget *>(this), 0xFFFF);
		int kit;

		if (itemNoun == kNounDirtyGlassBuchelli) {
			playDialogue("1EK0259292", &notify, 1);

			if (step != 0) {
				generics->egoTakeInvItem("BUCHELLIS_FINGERPRINT_LABELED_WILKES");
				kit = Gk3Engine::getInventoryItemByName("fingerprint_kit");
				flagMgr->setEgoItem(kit);
				flagMgr->setGlobalIntVar(42, 3);
				return;
			}

			Common::String name = Gk3Engine::nounToString(kFingerprintItems[_printItem].printNoun);

			generics->egoTakeInvItem(name.c_str());
			kit = Gk3Engine::getInventoryItemByName("fingerprint_kit");
			flagMgr->setEgoItem(kit);
			app->getScoreMgr()->increaseScore(181);
			flagMgr->setGlobalIntVar(42, 1);
		} else if (itemNoun == kNounDirtyGlassWilkes) {
			playDialogue("1EK0259292", &notify, 1);

			if (step == 0) {
				generics->egoTakeInvItem("WILKES_FINGERPRINT_LABELED_BUCHELLI");
				kit = Gk3Engine::getInventoryItemByName("fingerprint_kit");
				flagMgr->setEgoItem(kit);
				flagMgr->setGlobalIntVar(42, 4);
				return;
			}

			Common::String name = Gk3Engine::nounToString(kFingerprintItems[_printItem].printNoun);

			generics->egoTakeInvItem(name.c_str());
			kit = Gk3Engine::getInventoryItemByName("fingerprint_kit");
			flagMgr->setEgoItem(kit);
			app->getScoreMgr()->increaseScore(180);
			flagMgr->setGlobalIntVar(42, 2);
		}

		return;
	}

	if (code == 65533 || code == 65534) {
		Common::String nounName = code == 65533 ? "lbypaper" : "manilla_folder";
		ActionMgr *actionMgr = app->getActionMgr();
		NounObject *nounObject = actionMgr->getTopNounList()->findNounByName(nounName);

		if (!nounObject) {
			warning("FingerprintLayer::onNotifyTarget(): noun '%s' not found", nounName.c_str());
			return;
		}

		actionMgr->playAction(nounObject->getId(), 303, nounObject, false, false);
		return;
	}

	if (code == 0xFFFF) {
		setState(0);
		_alreadyWarned = false;
		_noPrintCounter = 0;
		app->getLayerMgr()->popIfTopMode1(5);
	}
}

int FingerprintLayer::onKeyDown(int key, int modifiers) {
	return forwardKeyEvent(key, modifiers, &EventHandler::onKeyDown);
}

} // End of namespace Gk3
