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
#include "gk3/config/config.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/game/action_data.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/noun.h"
#include "gk3/game/scene.h"
#include "gk3/game/stage.h"
#include "gk3/graphics/auto_resources.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/inventory_layer.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/load_save.h"
#include "gk3/interface/plates.h"
#include "gk3/interface/rc_bar.h"
#include "gk3/interface/scroll_controls.h"
#include "gk3/interface/specs.h"
#include "gk3/interface/text_controls.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

static const int32 kInventoryInspectOnlyNouns[13] = { 714, 723, 715, 726, 719, 716, 720, 727, 721, 725, 722, 724, 717 };
static const int32 kInventoryNoActionItems[27] = { 65, 66, 67, 68, 69, 76, 140, 84, 95, 97, 98, 99, 100, 101, 102, 103, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 96 };
static const int32 kInventoryNounAliases[3][2] = { { 244, 243 }, { 245, 243 }, { 246, 243 } };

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

GameLayer::GameLayer() : Layer(g_engine->getScreenRect()), _center(nullptr) {
	ClassInfo::registerObject("GameLayer", this);
	setVisible(true);
	addChildFirst(g_engine->getApp()->getLayerMgr()->getCaptionMgr(), false);
	addEventHandlerFirst(RCBarPopper::getInstance(), false);
}

GameLayer::GameLayer(int dynamicCtor) : Layer(dynamicCtor), _center(nullptr) {
	ClassInfo::registerObject("GameLayer", this);
}

GameLayer::~GameLayer() {
	ClassInfo::unregisterObject("GameLayer", this);
}

void *GameLayer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "GameLayer", kInstanceKindHeap);
}

void GameLayer::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *GameLayer::initClassInfo() {
	static const char *const parents[] = {"Layer"};

	return new ClassInfo("GameLayer", 1, 328, 200, reinterpret_cast<CreateInstanceFunction>(&GameLayer::createInstance), reinterpret_cast<PersistCallbackFunction>(&GameLayer::serializeFieldsCallback), nullptr, 1, parents);
}

GameLayer *GameLayer::createInstance() {
	return new GameLayer(0);
}

void GameLayer::serializeFieldsCallback(GameLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GameLayer::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mCenter", (void **)&_center, ClassInfo::findByName("Control"));
}

int GameLayer::onKeyDown(int key, int modifiers) {
	int result = forwardKeyEvent(key, modifiers, &EventHandler::onKeyDown);
	if (!result) {
		App *app = g_engine->getApp();
		if (key == app->getInterfaceMgr()->getUITranslator()->getKeyBinding(14)) {
			StdDeque<Actor *> &actors = g_engine->getCurrentScene()->getSceneData()->getActors();
			for (uint32 i = 0; i < actors.size(); i++)
				actors[i]->getWalkerMgr()->skipToViewIfWalking();

			return 1;
		}

		if (Gk3Engine::isDeveloperMode() && key == Common::KEYCODE_TAB && app->getLayerMgr()->isTop(15))
			app->getDevControl()->toggleConstructionMode();
	}

	return result;
}

void GameLayer::setCenter(Control *center) {
	if (_center)
		removeChild(_center);

	_center = center;

	if (center)
		addChildLast(center, true);
}

InventoryLayer::InventoryLayer() : Layer(g_engine->getScreenRect()), _currentPlate(nullptr), _screenShotColor(0), _screenShotOpacity(0.3f), _scrollBar(nullptr), _highlight(nullptr), _sprites(nullptr), _currentRow(0) {
	ClassInfo::registerObject("InventoryLayer", this);

	if (Gk3Engine::isDeveloperMode())
		setLayerName("InventoryLayer");

	Point exitPosition;

	getExitButtonPos(&exitPosition);

	ButtonSpec exitSpec(5, 445, "exitn", "exitd", "exithov", "exitdis", nullptr, nullptr, 27, true, true, 0);

	_exitButton.initFromSpecNames(&exitSpec, this);
	_exitButton.setPosition(&exitPosition);
	addChildLast(&_exitButton, true);
	_exitButton.setToolTipFromConfig("inventoryexit");

	ScrollBar *scrollBar = createScrollBar();

	delete _scrollBar;
	_scrollBar = scrollBar;
	addChildLast(_scrollBar, true);

	int highlightHandle = g_engine->getSprite("inv_Highlight", 0, 0);

	g_engine->setSpriteTransparent(highlightHandle, 1);

	SpriteControl *highlight = new SpriteControl();

	delete _highlight;
	_highlight = highlight;

	Point origin(0, 0);

	_highlight->setSprite(&origin, highlightHandle);
	addChildFirst(_highlight, true);

	StaticConfig *staticConfig = g_engine->getApp()->getStaticConfig();

	staticConfig->setSection("InventoryLayer");
	_screenShotColor = staticConfig->getColor("Screenshot Fade Color", (uint32)0);
	_screenShotOpacity = staticConfig->ConfigFile::getFloat("Screenshot Fade Opacity", 0.3f);
	_screenShotSprite.setRect(g_engine->getScreenRect());
	_screenShotSprite.setVisible(true);
	addChildLast(&_screenShotSprite, false);

	delete _sprites;
	_sprites = new ConfigFile("InventorySprites.txt", "InventorySprites");
	if (!_sprites->load(true) && Gk3Engine::isDeveloperMode())
		warning("Unable to find/load/read inventory sprite file '%s'.", "InventorySprites");

	addEventHandlerFirst(RCBarPopper::getInstance(), false);
	addChildFirst(g_engine->getApp()->getLayerMgr()->getCaptionMgr(), false);
	setVisible(true);
}

InventoryLayer::InventoryLayer(int dynamicCtor) : Layer(dynamicCtor), ScrollTarget(dynamicCtor), GNotifyTarget(), _currentPlate(nullptr), _screenShotSprite(dynamicCtor), _screenShotColor(0), _screenShotOpacity(0.0f), _scrollBar(nullptr), _highlight(nullptr), _sprites(nullptr), _exitButton(dynamicCtor), _currentRow(0) {
	ClassInfo::registerObject("InventoryLayer", this);
}

InventoryLayer::~InventoryLayer() {
	ClassInfo::unregisterObject("InventoryLayer", this);
	clearPlates();
	delete _sprites;
	delete _highlight;
	delete _scrollBar;
	_screenShot.release();
}

void *InventoryLayer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "InventoryLayer", kInstanceKindHeap);
}

void InventoryLayer::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *InventoryLayer::initClassInfo() {
	static const char *const parents[] = {"Layer", "ScrollTarget", "GNotifyTarget"};

	return new ClassInfo("InventoryLayer", 7, 648, 200, reinterpret_cast<CreateInstanceFunction>(&InventoryLayer::createInstance), reinterpret_cast<PersistCallbackFunction>(&InventoryLayer::serializeFieldsCallback), nullptr, 3, parents);
}

InventoryLayer *InventoryLayer::createInstance() {
	return new InventoryLayer(0);
}

void InventoryLayer::serializeFieldsCallback(InventoryLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void InventoryLayer::serializeFields(Persist *persist, int version) {
	const uint32 defaultZeroUnsigned = 0;
	const float defaultZeroFloat = 0.0f;
	const int32 defaultZeroInt = 0;

	persist->persistInstanceReference("mCurrentPlate", (void **)&_currentPlate, ClassInfo::findByName("Plate"));
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "InventoryLayer");
	_screenShot.persist(persist, "mScreenShot");
	Persist::persistHexValue(persist, "mScreenShotColor", &_screenShotColor, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mScreenShotOpacity", &_screenShotOpacity, &defaultZeroFloat);
	persist->persistInstanceReference("mScrollBar", (void **)&_scrollBar, ClassInfo::findByName("ScrollBar"));
	persist->persistInstanceReference("mHighlight", (void **)&_highlight, ClassInfo::findByName("SpriteControl"));
	persist->persistInstanceReference("mSprites", (void **)&_sprites, ClassInfo::findByName("ConfigFile"));
	persist->persistPointerDeque("mPlates", &_plates, false, "Plate");
	persist->comment("member: type=%s, owner type=%s", "Button", "InventoryLayer");
	Persist::persistValue(persist, "mCurrentRow", &_currentRow, &defaultZeroInt);
}

void InventoryLayer::addInventoryActions(int timeblock, NounList *nounList, ActionData *actionData) {
	for (int item = 0; item <= 141; item++) {
		int noun;

		Gk3Engine::getInvItemNoun(item, &noun);

		if (noun) {
			nounList->addNoun(noun, Gk3Engine::getInvItemName(item).c_str());

			bool noActions = false;

			for (int i = 0; i < 27; i++) {
				if (item == kInventoryNoActionItems[i]) {
					noActions = true;
					break;
				}
			}

			if (!noActions)
				addItemActions(noun, actionData, false);
		}
	}

	for (int i = 0; i < 13; i++) {
		int noun = kInventoryInspectOnlyNouns[i];

		nounList->addNoun(noun, Gk3Engine::nounToString(noun).c_str());
		addItemActions(noun, actionData, true);
	}

	StdDeque<Common::String> files;

	files.push_back("inv_all.nvc");

	if (Gk3Engine::isDay1Timeblock(timeblock))
		files.push_back("inv_1all.nvc");

	if (Gk3Engine::isDay2Timeblock(timeblock))
		files.push_back("inv_23all.nvc");

	if (Gk3Engine::isDay3Timeblock(timeblock)) {
		files.push_back("inv_23all.nvc");
		files.push_back("inv_3all.nvc");
	}

	files.push_back(Common::String("inv") + Gk3Engine::timeblockToCode(timeblock) + ".nvc");
	actionData->readNvcFiles(&files);
}

void InventoryLayer::selectActiveItemPlate() {
	int noun;

	Gk3Engine::getInvItemNoun(g_engine->getApp()->getFlagMgr()->getEgoItem(), &noun);

	for (uint32 i = 0; i < _plates.size(); i++) {
		if (_plates[i]->getNoun() == noun) {
			_currentPlate = _plates[i];
			break;
		}
	}

	layoutPlates();
}

Common::String InventoryLayer::getItemSpriteName3(int item) {
	return _sprites->getString(Gk3Engine::getInvItemName(item).c_str(), "undefined") + "3";
}

Common::String InventoryLayer::getItemSpriteName9(int item) {
	return _sprites->getString(Gk3Engine::getInvItemName(item).c_str(), "undefined") + "9";
}

Common::String InventoryLayer::getItemSpriteName9Op(int item) {
	return _sprites->getString(Gk3Engine::getInvItemName(item).c_str(), "undefined") + "9_op";
}

Common::String InventoryLayer::getItemSpriteName6Alpha(int item) {
	return _sprites->getString(Gk3Engine::getInvItemName(item).c_str(), "undefined") + "6_alpha";
}

void InventoryLayer::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	Layer::onScreenSizeChanged(size, designRect, screenRect);
	_screenShotSprite.setRect(g_engine->getScreenRect());

	ScrollBar *created = createScrollBar();

	addChildBefore(_scrollBar, created, true);
	removeChild(_scrollBar);

	if (_scrollBar != created) {
		delete _scrollBar;
		_scrollBar = created;
	}

	Point exitPosition;

	getExitButtonPos(&exitPosition);
	_exitButton.setPosition(&exitPosition);

	if (!g_engine->isChineseBuild()) {
		_currentRow = 0;
		_scrollBar->setThumbPosition(0, true);
	}

	if (isTop()) {
		popIfTopMode1();
		push(1);
	} else if (g_engine->isChineseBuild() || _plates.size()) {
		rebuildPlates();
	}
}

void InventoryLayer::onNotifyTarget(int code) {
	if (!code)
		g_engine->getApp()->getLayerMgr()->popIfTopMode1(8);
}

void InventoryLayer::onEvent(int id) {
	if (id == 1037) {
		g_engine->doFrame(0, 0, 0);
		_screenShot.create("InventoryLayer", g_engine->getScreenSize()->x, g_engine->getScreenSize()->y, 0);

		Point origin(0, 0);
		GAutoSprite capture;

		_screenShot.blitFrom(g_engine->acquireScreenCapture(&capture, false), &origin, nullptr);
		capture.release();
		g_engine->fillSpriteRectFactor(_screenShot.getHandle(), _screenShotColor, nullptr, _screenShotOpacity);

		Point position(_screenShotSprite.getRect().left, _screenShotSprite.getRect().top);

		_screenShotSprite.setSprite(&position, _screenShot.getHandle());
	} else if (id == 1038) {
		_screenShotSprite.clearSprite();
		_screenShot.assign(0);
	}
}

int InventoryLayer::onLeftClick(const Point *point, int buttons) {
	if (buttons & 0x10) {
		for (uint32 i = 0; i < _plates.size(); i++) {
			if (_plates[i]->containsPoint(point)) {
				ActionMgr *actionMgr = g_engine->getApp()->getActionMgr();
				int noun = _plates[i]->getNoun();
				NounObject *nounObject = actionMgr->getTopNounList()->findNounById(noun);
				if (nounObject->hasAction(108)) {
					actionMgr->playAction(_plates[i]->getNoun(), 108, nounObject, true, false);
					return 1;
				}
			}
		}
	}

	return forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick);
}

void InventoryLayer::onLayerActivated(Layer *layer, Layer *other) {
	Layer::onLayerActivated(layer, other);
	rebuildPlates();
}

void InventoryLayer::onLayerClosed(Layer *layer, Layer *other) {
	clearPlates();
}

void InventoryLayer::onScroll(int position) {
	if (position != _currentRow) {
		_currentRow = position;
		layoutPlates();
	}
}

ScrollBar *InventoryLayer::createScrollBar() {
	Point position;
	Point size;

	getScrollBarPosAndSize(&position, &size);

	ScrollBarSkin skin;

	skin.position = position;
	skin.size = size;
	skin.buttonSize = Point(22, 20);
	skin.upButtonSprites[0] = "inv_ScrollUp_std";
	skin.upButtonSprites[1] = "inv_ScrollUp_dwn";
	skin.upButtonSprites[2] = "inv_ScrollUp_hov";
	skin.upButtonSprites[3] = "inv_ScrollUp_dis";
	skin.downButtonSprites[0] = "inv_ScrollDn_std";
	skin.downButtonSprites[1] = "inv_ScrollDn_dwn";
	skin.downButtonSprites[2] = "inv_ScrollDn_hov";
	skin.downButtonSprites[3] = "inv_ScrollDn_dis";
	skin.thumbColor = 0xF4C7F;
	skin.backgroundSprite = "inv_ScrollBack";
	skin.maxPosition = 0;
	skin.viewArea = 0;

	ScrollBar *scrollBar = new ScrollBar(&skin, this);

	scrollBar->setHoldDelays(600, 100);
	scrollBar->setVisible(true);
	scrollBar->setViewArea(getVisibleRows());
	return scrollBar;
}

void InventoryLayer::rebuildPlates() {
	clearPlates();

	int egoItem = g_engine->getApp()->getFlagMgr()->getEgoItem();
	PlateSpec spec;

	spec.hidden = true;

	for (int item = 1; item <= 141; item++) {
		if (g_engine->getApp()->getFlagMgr()->egoHasItem(item)) {
			Gk3Engine::getInvItemNoun(item, &spec.noun);
			spec.name = getItemSpriteName9(item);
			spec.alpha = getItemSpriteName9Op(item);

			Plate *plate = new Plate(spec);

			_plates.push_back(plate);
			addChildAfter(_highlight, plate, true);

			if (egoItem == item)
				_currentPlate = plate;
		}
	}

	layoutPlates();

	int32 maximum = getRowCount() - getVisibleRows();
	if (maximum < 0)
		maximum = 0;

	int32 thumbPosition = _scrollBar->getThumbPosition();
	if (thumbPosition > maximum)
		thumbPosition = maximum;

	_scrollBar->setMaxPosition(maximum);
	_scrollBar->setThumbPosition(thumbPosition, true);

	if (maximum) {
		if (!_scrollBar->isVisible())
			_scrollBar->setVisible(true);
	} else if (_scrollBar->isVisible()) {
		_scrollBar->hide();
	}
}

void InventoryLayer::clearPlates() {
	for (uint32 i = 0; i < _plates.size(); i++) {
		removeChild(_plates[i]);
		delete _plates[i];
	}

	_plates.clear();
	_currentPlate = nullptr;
}

void InventoryLayer::layoutPlates() {
	int32 firstRow = _currentRow;
	int32 visibleRows = getVisibleRows();
	int32 endRow = visibleRows + firstRow;
	int32 rows = getRowCount();
	int32 columns = getColumns();
	int32 startX = (g_engine->getScreenSize()->x - 100 * columns) / 2;
	int32 startY = (g_engine->getScreenSize()->y - 100 * visibleRows) / 2;
	uint32 index = 0;

	for (int32 row = 0; row < rows; row++) {
		int32 x = startX;

		for (int32 column = 0; column < columns; column++) {
			if (index == _plates.size())
				break;

			Plate *plate = _plates[index];

			if (row < firstRow || row >= endRow) {
				if (plate->isVisible())
					plate->hide();
			} else {
				Point position(x, startY + 100 * (row - firstRow));

				plate->moveTo(&position);

				if (!plate->isVisible())
					plate->setVisible(true);
			}

			x += 100;
			index++;
		}
	}

	if (_currentPlate && _currentPlate->isVisible()) {
		Point position(_currentPlate->getRect().left - 3, _currentPlate->getRect().top - 2);

		_highlight->moveTo(&position);

		if (!_highlight->isVisible())
			_highlight->setVisible(true);
	} else if (_highlight->isVisible()) {
		_highlight->hide();
	}
}

void InventoryLayer::addItemActions(int noun, ActionData *actionData, bool inspectOnly) {
	ActionParams params;

	if (!inspectOnly) {
		int target = noun;

		for (int i = 0; i < 3; i++) {
			if (noun == kInventoryNounAliases[i][0]) {
				target = kInventoryNounAliases[i][1];
				break;
			}
		}

		params.action = Common::String("SetEgoActiveInvItem(\"") + Gk3Engine::nounToString(target) + "\");";
		params.isDefault = true;
		actionData->addAction(noun, 170, 687, &params, false);
	}

	params.action = Common::String("InventoryInspect(\"") + Gk3Engine::nounToString(noun) + "\");";
	actionData->addAction(noun, 108, 991, &params, false);

	if (g_engine->getApp()->getStageMgr()->getCurrentTime() >= 6) {
		params.action = "wait CallSheep(\"inv_all\",\"Scanner_Gabe$\");";
		actionData->addAction(noun, 197, 520, &params, false);
		params.action = "wait CallSheep(\"inv_all\",\"Scanner_Grace$\");";
		actionData->addAction(noun, 197, 617, &params, false);
	}

	params.action = "InventoryUnInspect();";
	actionData->addAction(noun, 109, 227, &params, false);
}

int InventoryLayer::getRowCount() {
	int32 columns = getColumns();
	if (columns == 0) {
		warning("InventoryLayer::getRowCount(): the screen is too narrow for any column");
		return 0;
	}

	return ((int32)_plates.size() + columns - 1) / columns;
}

int InventoryLayer::getVisibleRows() {
	return g_engine->getScreenSize()->y / 100 - 1;
}

int InventoryLayer::getColumns() {
	return g_engine->getScreenSize()->x / 100 - 1;
}

void InventoryLayer::getScrollBarPosAndSize(Point *position, Point *size) {
	position->x = g_engine->getScreenWidth() - 22;
	position->y = 0;
	size->x = 22;
	size->y = g_engine->getScreenHeight();
}

void InventoryLayer::getExitButtonPos(Point *position) {
	position->x = 5;
	position->y = 445;
	position->y += g_engine->getScreenSize()->y - 480;
}

HotSpotSpec::HotSpotSpec() : SpecBase(), disabled(false), rect(0, 0, 0, 0) {
}

bool HotSpotSpec::operator==(const HotSpotSpec &other) const {
	return nameEquals(&other);
}

Common::String HotSpotSpec::toString() const {
	return SpecBase::toString("HotSpotSpec");
}

bool HotSpotSpec::persist(Persist *persist, const char *label) {
	persist->beginObject(label);

	bool result = SpecBase::persistFields(persist);

	if (!persistFields(persist))
		result = false;

	persist->endObject();
	return result;
}

bool HotSpotSpec::persistFields(Persist *persist) {
	const bool defaultFalse = false;

	bool result = Persist::persistBool(persist, "disabled", &disabled, &defaultFalse);

	if (!Persist::persistRectWithDefault(persist, "rect", &rect.left))
		return false;

	return result;
}

LSRLayer::LSRLayer() : Layer(g_engine->getScreenRect()), _origin(0, 0), _background(0, 1.0f), _currentPage(0) {
	ClassInfo::registerObject("LSRLayer", this);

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
	ClassInfo::registerObject("LSRLayer", this);
}

LSRLayer::~LSRLayer() {
	ClassInfo::unregisterObject("LSRLayer", this);

	for (uint32 i = 0; i < _lsr.size(); i++)
		delete _lsr[i];

	_lsr.clear();
}

void *LSRLayer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "LSRLayer", kInstanceKindHeap);
}

void LSRLayer::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *LSRLayer::initClassInfo() {
	static const char *const parents[] = {"Layer", "GNotifyTarget"};

	return new ClassInfo("LSRLayer", 2, 672, 500, reinterpret_cast<CreateInstanceFunction>(&LSRLayer::createInstance), reinterpret_cast<PersistCallbackFunction>(&LSRLayer::serializeFieldsCallback), nullptr, 2, parents);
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
