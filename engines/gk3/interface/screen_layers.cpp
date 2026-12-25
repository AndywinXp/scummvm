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
#include "gk3/config/config.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/noun.h"
#include "gk3/game/scene.h"
#include "gk3/game/snd_track.h"
#include "gk3/game/stage.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/graphics/sprite.h"
#include "gk3/interface/app.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/close_up_layer.h"
#include "gk3/interface/config_controls_layer.h"
#include "gk3/interface/confirm_quit_layer.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/death_layer.h"
#include "gk3/interface/finished_layer.h"
#include "gk3/interface/game_help.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/inventory_layer.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/load_save.h"
#include "gk3/interface/plates.h"
#include "gk3/interface/rc_bar.h"
#include "gk3/interface/specs.h"
#include "gk3/interface/text_controls.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

static const int kCloseUpKeyCloseExemptItems[30] = {
	19, 20, 21, 65, 66, 67, 68, 69, 76, 140, 84, 95, 97, 98, 99, 100, 101, 102, 103, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 96
};

static const Point kConfirmQuitOrigin(0, 0);

static const Point kConfigControlsDefaultSize(320, 240);
static const Point kZeroPoint(0, 0);

CloseUpLayer::CloseUpLayer() : Layer(g_engine->getScreenRect()), _item(0), _closeUp(nullptr), _control(0, 1.0f) {
	ClassInfo::registerObject("CloseUpLayer", this);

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
	ClassInfo::registerObject("CloseUpLayer", this);

	for (int i = 0; i < 4; i++)
		_pages[i] = nullptr;
}

CloseUpLayer::~CloseUpLayer() {
	ClassInfo::unregisterObject("CloseUpLayer", this);
	delete _closeUp;
	_closeUp = nullptr;
}

void *CloseUpLayer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "CloseUpLayer", kInstanceKindHeap);
}

void CloseUpLayer::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *CloseUpLayer::initClassInfo() {
	static const char *const parents[] = {"Layer", "GNotifyTarget"};

	return new ClassInfo("CloseUpLayer", 2, 564, 500, reinterpret_cast<CreateInstanceFunction>(&CloseUpLayer::createInstance), reinterpret_cast<PersistCallbackFunction>(&CloseUpLayer::serializeFieldsCallback), nullptr, 2, parents);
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

void CloseUpLayer::onGameProgressEvent(int value) {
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

ConfirmQuitLayer::ConfirmQuitLayer() : Layer(&kConfirmQuitOrigin, g_engine->getSprite("quitgame", 0, 0)), _showCursor(nullptr) {
	ClassInfo::registerObject("ConfirmQuitLayer", this);

	if (Gk3Engine::isDeveloperMode())
		setLayerName("ConfirmQuitLayer");

	ButtonSpec yesSpec(261, 133, "qg_yes_u", "qg_yes_d", "qg_yes_h", nullptr, "SidButn-1", nullptr, 'Y', true, true, 0);
	ButtonSpec noSpec(418, 133, "qg_no_u", "qg_no_d", "qg_no_h", nullptr, "SidButn-1", nullptr, 'N', true, true, 1);

	_buttonYes.initFromSpecNames(&yesSpec, this);
	_buttonYes.setDefault(true);
	addChildLast(&_buttonYes, true);

	_buttonNo.initFromSpecNames(&noSpec, this);
	_buttonNo.setCancel(true);
	addChildLast(&_buttonNo, true);

	centerIn(g_engine->getScreenRect());
	setVisible(true);
}

ConfirmQuitLayer::ConfirmQuitLayer(int dynamicCtor) : Layer(dynamicCtor), GNotifyTarget(dynamicCtor), _showCursor(nullptr), _buttonYes(dynamicCtor), _buttonNo(dynamicCtor), _buttonUnused(dynamicCtor) {
	ClassInfo::registerObject("ConfirmQuitLayer", this);
}

ConfirmQuitLayer::~ConfirmQuitLayer() {
	ClassInfo::unregisterObject("ConfirmQuitLayer", this);
	delete _showCursor;
	_showCursor = nullptr;
}

void *ConfirmQuitLayer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ConfirmQuitLayer", kInstanceKindHeap);
}

void ConfirmQuitLayer::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *ConfirmQuitLayer::initClassInfo() {
	static const char *const parents[] = {"Layer", "GNotifyTarget"};

	return new ClassInfo("ConfirmQuitLayer", 3, 804, 500, reinterpret_cast<CreateInstanceFunction>(&ConfirmQuitLayer::createInstance), reinterpret_cast<PersistCallbackFunction>(&ConfirmQuitLayer::serializeFieldsCallback), nullptr, 2, parents);
}

ConfirmQuitLayer *ConfirmQuitLayer::createInstance() {
	return new ConfirmQuitLayer(0);
}

void ConfirmQuitLayer::serializeFieldsCallback(ConfirmQuitLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ConfirmQuitLayer::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mShowCursor", (void **)&_showCursor, ClassInfo::findByName("ForceShowCursor"));
	persist->comment("member: type=%s, owner type=%s", "Button", "ConfirmQuitLayer");
	persist->comment("member: type=%s, owner type=%s", "Button", "ConfirmQuitLayer");
	persist->comment("member: type=%s, owner type=%s", "Button", "ConfirmQuitLayer");
}

void ConfirmQuitLayer::onNotifyTarget(int message) {
	if (message == 0) {
		g_engine->getApp()->requestClose(true, true);

		if (_showCursor)
			_showCursor->_oldShowCount = 0;
	} else if (message == 1) {
		if (InterfaceMgr::getTopOrPendingLayer() == static_cast<Layer *>(this))
			g_engine->getApp()->getLayerMgr()->popIfTopMode1(3);
	} else if (message == 2) {
		g_engine->getApp()->requestClose(true, false);
	}
}

void ConfirmQuitLayer::onEnable(int time) {
	ForceShowCursor *created = new ForceShowCursor();

	_isActive = true;
	delete _showCursor;
	_showCursor = created;
}

void ConfirmQuitLayer::onDisable(int time) {
	_isActive = false;
	delete _showCursor;
	_showCursor = nullptr;
}

DeathLayer::DeathLayer() : Layer(g_engine->getScreenRect()) {
	ClassInfo::registerObject("DeathLayer", this);

	if (Gk3Engine::isDeveloperMode())
		setLayerName("DeathLayer");

	ButtonSpec retrySpec(181, 430, "ds_rtry_n", "ds_rtry_d", "ds_rtry_h", "ds_rtry_x", nullptr, nullptr, 'R', true, true, 0);
	ButtonSpec restoreSpec(280, 430, "ds_rest_n", "ds_rest_d", "ds_rest_h", "ds_rest_x", nullptr, nullptr, 'L', false, true, 1);
	ButtonSpec quitSpec(379, 430, "ds_quit_n", "ds_quit_d", "ds_quit_h", "ds_quit_x", nullptr, nullptr, 'Q', true, true, 2);

	_buttonRetry.initFromSpecNames(&retrySpec, this);
	_buttonRetry.setDefault(true);
	_buttonRestore.initFromSpecNames(&restoreSpec, this);
	_buttonQuit.initFromSpecNames(&quitSpec, this);
	_buttonQuit.setCancel(true);
	addChildLast(&_buttonRetry, true);
	addChildLast(&_buttonRestore, true);
	addChildLast(&_buttonQuit, true);
	loadBackground();
	layoutButtons();
	setVisible(true);
}

DeathLayer::DeathLayer(int dynamicCtor) : Layer(dynamicCtor), GNotifyTarget(dynamicCtor), _buttonRetry(dynamicCtor), _buttonRestore(dynamicCtor), _buttonQuit(dynamicCtor) {
	ClassInfo::registerObject("DeathLayer", this);
}

DeathLayer::~DeathLayer() {
	ClassInfo::unregisterObject("DeathLayer", this);
}

void *DeathLayer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "DeathLayer", kInstanceKindHeap);
}

void DeathLayer::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *DeathLayer::initClassInfo() {
	static const char *const parents[] = {"Layer", "GNotifyTarget"};

	return new ClassInfo("DeathLayer", 1, 800, 500, reinterpret_cast<CreateInstanceFunction>(&DeathLayer::createInstance), reinterpret_cast<PersistCallbackFunction>(&DeathLayer::serializeFieldsCallback), nullptr, 2, parents);
}

DeathLayer *DeathLayer::createInstance() {
	return new DeathLayer(0);
}

void DeathLayer::serializeFieldsCallback(DeathLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void DeathLayer::serializeFields(Persist *persist, int version) {
	persist->comment("member: type=%s, owner type=%s", "Button", "DeathLayer");
	persist->comment("member: type=%s, owner type=%s", "Button", "DeathLayer");
	persist->comment("member: type=%s, owner type=%s", "Button", "DeathLayer");

	if (!persist->isSaving()) {
		loadBackground();
		layoutButtons();
	}
}

void DeathLayer::onEvent(int id) {
	if (g_engine->isChineseBuild())
		return;

	if (id == 1126 || id == 1128) {
		updateRestoreButton();
	} else if (id == 1127) {
		if (getSpriteHandle()) {
			g_engine->releaseSpriteRef(getSpriteHandle());
			clearSprite();
		}
	}
}

void DeathLayer::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	loadBackground();
	layoutButtons();
}

void DeathLayer::onLayerActivated(Layer *layer, Layer *other) {
	Layer::onLayerActivated(layer, other);
	updateRestoreButton();
	loadBackground();
	g_engine->addSpriteRef(g_engine->getSprite("deathscreen", 0, 0));
	g_engine->getApp()->getSoundTrackMgr()->playTrack("TempleDeathTag.STK", true);

	App *app = g_engine->getApp();
	if (g_engine->isDemo() || app->getLayerMgr()->indexOf(layer) != 9) {
		int location = app->getStageMgr()->getCurrentLocation();

		if (app->getActionMgr()->canPlayAction())
			app->getActionMgr()->playSheepFunction(Gk3Engine::locationToCode(location), "Restart$", false, nullptr);

		if (g_engine->getCurrentScene())
			g_engine->getCurrentScene()->callSceneFunction(nullptr, "restart");
		else
			warning("DeathLayer::onLayerActivated(): there is no current scene");
	}
}

void DeathLayer::onLayerDeactivated(Layer *layer, Layer *other) {
	g_engine->releaseSpriteRef(g_engine->getSprite("deathscreen", 0, 0));
}

void DeathLayer::onNotifyTarget(int message) {
	App *app = g_engine->getApp();

	if (message == 0) {
		app->getLayerMgr()->popIfTopMode1(19);
		app->getActionMgr()->playSheepFunction(Gk3Engine::locationToCode(app->getStageMgr()->getCurrentLocation()), "PostDeath$", false, nullptr);
	} else if (message == 1 && !g_engine->isDemo()) {
		app->getLayerMgr()->push(9, 1);
	} else if (message == 2) {
		app->getLayerMgr()->push(3, 0);
	}
}

void DeathLayer::loadBackground() {
	int handle = g_engine->getSprite("deathscreen", 0, 0);
	GSprite *sprite = g_engine->getSpriteObject(handle);
	bool force = false;

	if (sprite->isLoaded()) {
		sprite->touch();

		const Point *size = g_engine->getSpriteSize(handle);
		if (size->x != g_engine->getScreenSize()->x || size->y != g_engine->getScreenSize()->y) {
			sprite->touch();

			if (size->x != Gk3Engine::kDesignScreenWidth || size->y != Gk3Engine::kDesignScreenHeight)
				force = true;
		}
	}

	sprite->resize(g_engine->getScreenSize(), force);

	Point position(_rect.left, _rect.top);

	setSprite(&position, handle);
}

void DeathLayer::layoutButtons() {
	Point position(181, 430);

	_buttonRetry.releaseResources();
	_buttonRetry.setPosition(&position);

	position = Point(280, 430);
	_buttonRestore.releaseResources();
	_buttonRestore.setPosition(&position);

	position = Point(379, 430);
	_buttonQuit.releaseResources();
	_buttonQuit.setPosition(&position);

	Gk3Engine::scaleControlToDisplay(&_buttonRetry);
	Gk3Engine::scaleControlToDisplay(&_buttonRestore);
	Gk3Engine::scaleControlToDisplay(&_buttonQuit);
}

void DeathLayer::updateRestoreButton() {
	if (g_engine->isDemo())
		return;

	g_engine->getLoadGameLayer();
	_buttonRestore.setActive(LoadSaveLayer::anySaveGameExists());
}

FinishedLayer::FinishedLayer() : Layer(g_engine->getScreenRect()) {
	ClassInfo::registerObject("FinishedLayer", this);

	if (Gk3Engine::isDeveloperMode())
		setLayerName("FinishedLayer");

	loadBackground();
	setVisible(true);
}

FinishedLayer::FinishedLayer(int dynamicCtor) : Layer(dynamicCtor) {
	ClassInfo::registerObject("FinishedLayer", this);
}

FinishedLayer::~FinishedLayer() {
	ClassInfo::unregisterObject("FinishedLayer", this);
}

void *FinishedLayer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "FinishedLayer", kInstanceKindHeap);
}

void FinishedLayer::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *FinishedLayer::initClassInfo() {
	static const char *const parents[] = {"Layer"};

	return new ClassInfo("FinishedLayer", 1, 324, 500, reinterpret_cast<CreateInstanceFunction>(&FinishedLayer::createInstance), reinterpret_cast<PersistCallbackFunction>(&FinishedLayer::serializeFieldsCallback), nullptr, 1, parents);
}

FinishedLayer *FinishedLayer::createInstance() {
	return new FinishedLayer(0);
}

void FinishedLayer::serializeFieldsCallback(FinishedLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void FinishedLayer::serializeFields(Persist *persist, int version) {
	if (!persist->isSaving())
		loadBackground();
}

int FinishedLayer::onKeyDown(int key, int modifiers) {
	g_engine->getApp()->requestClose(true, true);
	return 1;
}

int FinishedLayer::onLeftClick(const Point *point, int buttons) {
	g_engine->getApp()->requestClose(true, true);
	return 1;
}

void FinishedLayer::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	loadBackground();
}

void FinishedLayer::loadBackground() {
	int handle = g_engine->getSprite("Finished", 0, 0);
	GSprite *sprite = g_engine->getSpriteObject(handle);
	bool force = false;

	if (sprite->isLoaded()) {
		sprite->touch();

		const Point *size = g_engine->getSpriteSize(handle);
		if (size->x != g_engine->getScreenSize()->x || size->y != g_engine->getScreenSize()->y) {
			sprite->touch();

			if (size->x != Gk3Engine::kDesignScreenWidth || size->y != Gk3Engine::kDesignScreenHeight)
				force = true;
		}
	}

	sprite->resize(g_engine->getScreenSize(), force);

	Point position(_rect.left, _rect.top);

	setSprite(&position, handle);
}

CountedProgressScreen::CountedProgressScreen() : _count(0), _lastDrawnCount(0), _total(0) {
	setBackground(g_engine->getSprite("progress_generic", 0, 0));

	Rect sliderRect(40, 99, 553, 149);

	setSlider(g_engine->getSprite("progress_slider", 0, 0), &sliderRect);
	GScreenBox::show();
}

CountedProgressScreen::~CountedProgressScreen() {
	GScreenBox::hide();
}

void CountedProgressScreen::setTotal(int32 total) {
	_total = total;
}

void CountedProgressScreen::advance(int32 steps) {
	_count += steps;

	if (_total == 0) {
		warning("CountedProgressScreen::advance(): the total is zero");
		return;
	}

	int32 percent = 100 * (_count - _lastDrawnCount) / _total;
	if (percent > 2 || !_count || _count == _total) {
		setProgress((float)((double)_count / (double)_total));
		_lastDrawnCount = _count;
	}
}

ConfigControlsLayer::ConfigControlsLayer() : Layer(), _appearance(nullptr), _keyFont(nullptr), _descFont(nullptr), _selected(0), _keyTextConfig(nullptr), _hideCursor(nullptr), _controlsConfig(nullptr), _showCursor(nullptr) {
	ClassInfo::registerObject("ConfigControlsLayer", this);

	_controlsConfig = new ConfigFile("ConfigScreen.txt", "ConfigScreen");
	if (!_controlsConfig->load(true)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Unable to find/load/read Keyboard Configuration layout file '%s'.", "ConfigScreen");

		return;
	}

	_keyTextConfig = new ConfigFile("Keyboard.txt", "Keyboard");
	if (!_keyTextConfig->load(true)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Unable to find/load/read Keyboard Text layout file '%s'.", "Keyboard");

		return;
	}

	_appearance = new AppearanceUtil();
	_appearance->setControl(this);

	Common::String top = _controlsConfig->getString("TopSprite", "help_box_top");
	Common::String side = _controlsConfig->getString("SideSprite", "help_box_side");
	Common::String topRight = _controlsConfig->getString("TRCornerSprite", "help_box_corner_tr");
	Common::String bottomLeft = _controlsConfig->getString("BLCornerSprite", "help_box_corner_bl");
	Common::String bottomRight = _controlsConfig->getString("BRCornerSprite", "help_box_corner_br");
	Common::String topLeft = _controlsConfig->getString("TLCornerSprite", "help_box_corner_tl");

	_appearance->setBorderSprites(topLeft.c_str(), bottomRight.c_str(), bottomLeft.c_str(), topRight.c_str(), side.c_str(), top.c_str());

	float alpha = _controlsConfig->getFloat("Alpha", 0.5f);
	uint32 color = _controlsConfig->getColor("BackColor", (uint32)0);

	_appearance->setBackground(color, alpha);

	Point size;

	_controlsConfig->getSize(&size.x, "Size", &kConfigControlsDefaultSize.x);
	setSize(&size);

	Point position((g_engine->getScreenWidth() - size.x) / 2, (g_engine->getScreenHeight() - size.y) / 2);

	setPosition(&position);
	_keyFont = g_engine->getFontMgr()->getFont(_controlsConfig->getString("KeyFont", "f_arial_t12").c_str());
	_descFont = g_engine->getFontMgr()->getFont(_controlsConfig->getString("DescFont", "f_arial_t12").c_str());
	addChildLast(&_title, true);
	_title.setFont(_descFont);
	_title.setText(_controlsConfig->getString("Title", "ConfigScreen").c_str());

	int32 titleTop = _rect.top + 5;
	Rect titleRect(_rect.left + 5, titleTop, _rect.right - 5, titleTop + _descFont->getLineHeight() + _descFont->getLineExtra());

	_title.setRect(&titleRect);
	_title.setCentered(true, 1);
	_title.setVisible(true);
	_selected = -1;
	_hideCursor = nullptr;
	setVisible(true);
}

ConfigControlsLayer::ConfigControlsLayer(int dynamicCtor) : Layer(dynamicCtor), _appearance(nullptr), _title(dynamicCtor), _keyFont(nullptr), _descFont(nullptr), _selected(0), _keyTextConfig(nullptr), _hideCursor(nullptr), _controlsConfig(nullptr), _showCursor(nullptr) {
	ClassInfo::registerObject("ConfigControlsLayer", this);
}

ConfigControlsLayer::~ConfigControlsLayer() {
	ClassInfo::unregisterObject("ConfigControlsLayer", this);
	delete _appearance;

	for (uint32 i = 0; i < _textControls.size(); i++) {
		removeChild(_textControls[i]);
		delete _textControls[i];
	}

	_textControls.clear();

	for (uint32 i = 0; i < _buttonText.size(); i++) {
		removeChild(_buttonText[i]);
		delete _buttonText[i];
	}

	_buttonText.clear();

	for (uint32 i = 0; i < _buttons.size(); i++) {
		removeChild(_buttons[i]);
		delete _buttons[i];
	}

	_buttons.clear();
	delete _keyTextConfig;
	delete _showCursor;
	delete _controlsConfig;
}

void *ConfigControlsLayer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ConfigControlsLayer", kInstanceKindHeap);
}

void ConfigControlsLayer::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *ConfigControlsLayer::initClassInfo() {
	static const char *const parents[] = {"Layer", "GNotifyTarget"};

	return new ClassInfo("ConfigControlsLayer", 6, 616, 500, reinterpret_cast<CreateInstanceFunction>(&ConfigControlsLayer::createInstance), reinterpret_cast<PersistCallbackFunction>(&ConfigControlsLayer::serializeFieldsCallback), nullptr, 2, parents);
}

ConfigControlsLayer *ConfigControlsLayer::createInstance() {
	return new ConfigControlsLayer(0);
}

void ConfigControlsLayer::serializeFieldsCallback(ConfigControlsLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ConfigControlsLayer::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	persist->persistInstanceReference("mpAppearance", (void **)&_appearance, ClassInfo::findByName("AppearanceUtil"));
	persist->persistPointerDeque("mTextControls", &_textControls, false, "GameHelpText");
	persist->persistPointerDeque("mButtons", &_buttons, false, "Button");
	persist->persistPointerDeque("mButtonText", &_buttonText, false, "TextControl");
	Gk3Engine::persistFont(persist, "mpKeyFont", &_keyFont);
	Gk3Engine::persistFont(persist, "mpDescFont", &_descFont);

	if (Gk3Engine::isDeveloperMode())
		persist->comment("member: type=%s, owner type=%s", "TextControl", "ConfigControlsLayer");

	Persist::persistValue(persist, "mSelected", &_selected, &defaultZero);
	persist->persistUIKeyTypeVector("mUIKeyMap", &_uiKeyMap, 1);
	persist->persistInstanceReference("mKeyTextConfig", (void **)&_keyTextConfig, ClassInfo::findByName("ConfigFile"));
	persist->persistInstanceReference("mHideCursor", (void **)&_hideCursor, ClassInfo::findByName("HideCursor"));
	persist->persistInstanceReference("mControlsConfig", (void **)&_controlsConfig, ClassInfo::findByName("ConfigFile"));
	persist->persistInstanceReference("mShowCursor", (void **)&_showCursor, ClassInfo::findByName("ForceShowCursor"));
}

void ConfigControlsLayer::onNotifyTarget(int code) {
}

void ConfigControlsLayer::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	_appearance->renderBox();
}

void ConfigControlsLayer::draw(int surface, const RectList *clip) {
	if (_visible) {
		_appearance->draw(surface, clip);
		ParentControl::draw(surface, clip);
	}
}

int ConfigControlsLayer::onLeftDown(const Point *point) {
	if (_selected == -1)
		return forwardPointEvent(point, &EventHandler::onLeftDown);

	return 1;
}

int ConfigControlsLayer::onLeftClick(const Point *point, int buttons) {
	if (_selected == -1 && _buttons.size() > 0) {
		for (uint32 row = 0; row < _buttons.size(); row++) {
			if (_buttons[row]->containsPoint(point)) {
				beginRebind(row);
				return 1;
			}
		}
	}

	if (!_hideCursor && !containsPoint(point))
		g_engine->getApp()->getLayerMgr()->popIfTopMode1(2);

	return 1;
}

int ConfigControlsLayer::onKeyDown(int key, int modifiers) {
	if (_selected == -1) {
		if (key == 27) {
			g_engine->getApp()->getLayerMgr()->popIfTopMode1(2);
			return 1;
		}

		return forwardKeyEvent(key, modifiers, &EventHandler::onKeyDown);
	}

	if (isKeyBindable(key)) {
		int virtualKey = UITranslator::keyCodeToVirtualKey(key);
		Common::String label;
		Common::String keyName;
		ButtonSpec spec;

		if ((virtualKey >= 'A' && virtualKey <= 'Z') || (virtualKey >= '0' && virtualKey <= '9')) {
			label = Common::String::format("%c", virtualKey);
			spec = ButtonSpec(0, 0, "smbuttonup", "smbuttondwn", "smbuttonup", nullptr, nullptr, nullptr, 0, true, true, 0);
		} else {
			keyName = Gk3Engine::keyCodeToName(virtualKey);
			label = _keyTextConfig->getString(keyName.c_str(), "");
			spec = ButtonSpec(0, 0, "lgbuttonup", "lgbuttondwn", "lgbuttonup", nullptr, nullptr, nullptr, 0, true, true, 0);
		}

		Button *button = _buttons[_selected];

		spec.position.x = button->getRect().left;
		spec.position.y = button->getRect().top;
		button->initFromSpecNames(&spec, this);

		TextControl *text = _buttonText[_selected];

		text->setText(label.c_str());
		text->setRect(&button->getRect());
		text->setCentered(true, 2);
		text->setBlink(false, 500);

		if (!text->isVisible())
			text->setVisible(true);

		g_engine->getInterfaceMgr()->getUITranslator()->setKeyBinding(_uiKeyMap[_selected], key);
		delete _hideCursor;
		_hideCursor = nullptr;
		g_engine->getInterfaceMgr()->releaseMouseCaptureIf(this);

		ForceShowCursor *showCursor = new ForceShowCursor();
		if (_showCursor != showCursor) {
			delete _showCursor;
			_showCursor = showCursor;
		}

		_selected = -1;
	}

	return 1;
}

void ConfigControlsLayer::beginRebind(int row) {
	_selected = row;
	_buttonText[row]->setBlink(true, 500);
	delete _showCursor;
	_showCursor = nullptr;
	_hideCursor = new HideCursor(true);
	g_engine->getInterfaceMgr()->setMouseCapture(this);
}

bool ConfigControlsLayer::isKeyBindable(int keyCode) {
	UITranslator *translator = g_engine->getInterfaceMgr()->getUITranslator();
	int action = _uiKeyMap[_selected];

	for (int i = 0; i < 32; i++) {
		if (action != i && translator->getKeyBinding(i) == keyCode)
			return false;
	}

	int key = UITranslator::keyCodeToVirtualKey(keyCode);
	if (!((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9'))) {
		if (key > 0x1B) {
			if (key != 32 && (key <= 0x6F || (key > 0x79 && key != 123)))
				return false;
		} else if (key != 27 && (key < 8 || (key > 9 && key != 13 && (key <= 0xF || key > 0x12)))) {
			return false;
		}
	}

	return true;
}

void ConfigControlsLayer::onEnable(int time) {
	if (!_hideCursor) {
		delete _showCursor;
		_showCursor = new ForceShowCursor();
	}

	createKeyRows();

	if (_selected != -1)
		_buttonText[_selected]->setBlink(true, 500);

	_isActive = true;
}

void ConfigControlsLayer::onDisable(int time) {
	delete _showCursor;
	_showCursor = nullptr;

	for (uint32 i = 0; i < _textControls.size(); i++) {
		removeChild(_textControls[i]);
		delete _textControls[i];
	}

	_textControls.clear();

	for (uint32 i = 0; i < _buttonText.size(); i++) {
		removeChild(_buttonText[i]);
		delete _buttonText[i];
	}

	_buttonText.clear();

	for (uint32 i = 0; i < _buttons.size(); i++) {
		removeChild(_buttons[i]);
		delete _buttons[i];
	}

	_buttons.clear();
	_isActive = false;
}

void ConfigControlsLayer::createKeyRows() {
	_controlsConfig->setSection("");

	Point origin(_rect.left + 5, _rect.top);
	int32 right = _rect.right - 5;
	GameHelpText *instructions = new GameHelpText();
	Point instructionsPosition(origin.x, _rect.top + 5 + 2 * (_descFont->getLineExtra() + _descFont->getLineHeight()));

	instructions->init(_controlsConfig->getString("Instructions", "").c_str(), &instructionsPosition, right - origin.x, _descFont);
	_textControls.push_back(instructions);
	instructions->setVisible(true);
	addChildLast(instructions, true);

	Common::Array<Common::String> sections;

	_controlsConfig->getSectionNames(&sections);

	for (uint32 i = 0; i < sections.size(); i++) {
		if (sections[i].empty())
			continue;

		_controlsConfig->setSection(sections[i].c_str());

		GameHelpText *description = new GameHelpText();
		Point descriptionOffset;

		_controlsConfig->getPoint(&descriptionOffset.x, "DescPos", &kZeroPoint.x);

		Point descriptionPosition(descriptionOffset.x + _rect.left, _rect.top + descriptionOffset.y);

		description->init(_controlsConfig->getString("DescText", "").c_str(), &descriptionPosition, _controlsConfig->getInt("DescWidth", 0), _descFont);
		_textControls.push_back(description);
		description->setVisible(true);
		addChildLast(description, true);

		Common::String keyCodeName = _controlsConfig->getString("KeyCode", "");
		int action = 0;

		Gk3Engine::stringToUIKeyType(keyCodeName.c_str(), &action);

		int keyCode = g_engine->getInterfaceMgr()->getUITranslator()->getKeyBinding(action);
		int virtualKey = UITranslator::keyCodeToVirtualKey(keyCode);

		_uiKeyMap.push_back(action);

		Common::String label;
		ButtonSpec spec;

		if ((virtualKey >= 'A' && virtualKey <= 'Z') || (virtualKey >= '0' && virtualKey <= '9')) {
			label = Common::String::format("%c", virtualKey);
			spec = ButtonSpec(0, 0, "smbuttonup", "smbuttondwn", "smbuttonup", nullptr, nullptr, nullptr, 0, true, true, 0);
		} else {
			keyCodeName = Gk3Engine::keyCodeToName(virtualKey);
			label = _keyTextConfig->getString(keyCodeName.c_str(), "");
			spec = ButtonSpec(0, 0, "lgbuttonup", "lgbuttondwn", "lgbuttonup", nullptr, nullptr, nullptr, 0, true, true, 0);
		}

		Point keyOffset;

		_controlsConfig->getPoint(&keyOffset.x, "KeyPos", &kZeroPoint.x);
		spec.position.x = _rect.left + keyOffset.x;
		spec.position.y = _rect.top + keyOffset.y;

		Button *button = new Button();

		button->initFromSpecNames(&spec, this);
		_buttons.push_back(button);

		TextControl *text = new TextControl();

		text->setFont(_keyFont);
		text->setText(label.c_str());
		text->setRect(&button->getRect());
		text->setCentered(true, 2);
		text->setVisible(true);
		_buttonText.push_back(text);
		addChildLast(text, true);
		addChildLast(button, true);
	}
}

} // End of namespace Gk3
