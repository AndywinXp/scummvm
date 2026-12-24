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

#include "common/endian.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/math_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/base/string_tokenizer.h"
#include "gk3/base/timers.h"
#include "gk3/config/config.h"
#include "gk3/engine/render_options.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/camera.h"
#include "gk3/game/character_data.h"
#include "gk3/game/conversation.h"
#include "gk3/game/driving_layer.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/game_state.h"
#include "gk3/game/generics.h"
#include "gk3/game/model_object.h"
#include "gk3/game/scene.h"
#include "gk3/game/score_mgr.h"
#include "gk3/game/stage.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/graphics/hw_renderer/hw_types.h"
#include "gk3/host/mouse.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/close_up_layer.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/inventory_layer.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/list_controls.h"
#include "gk3/interface/load_save.h"
#include "gk3/interface/modal_message_layer.h"
#include "gk3/interface/options_bars.h"
#include "gk3/interface/plates.h"
#include "gk3/interface/rc_bar.h"
#include "gk3/interface/text_controls.h"
#include "gk3/interface/thumbnail.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/sidney/sidney_mgr.h"

namespace Gk3 {

static const float kLodSliderScale = 1.3862944f;

static const int kCameraBarThumbnailCount = 6;
static const int kCameraBarColumns = 3;
static const int32 kCameraBarMaxAngles = 5;
static const int kCameraBarLayerIndex = 15;

const char *const RCBarData::rcBarButtonNames[11] = {
	"closed", "open", "invExit", "hint", "radio", "camera", "cine", "cineoff", "help", "options", "exit"
};

const char *const RCBarData::optionsBarButtonNames[4] = { "optSave", "optRestore", "optAdvanced", "optQuit" };

const char *const RCBarData::advancedOptionsBarButtonNames[3] = { "advOptSound", "advOptGraphics", "advOptGame" };

const char *const RCBarData::soundOptionsBarButtonNames[4] = { "soundOptGlobal", "soundOptSfx", "soundOptDialogue", "soundOptMusic" };

const char *const RCBarData::graphicsOptionsBarButtonNames[4] = { "graphOptDriver", "graphOptResolution", "graphOptIncremental", "graphOptAdvanced" };

const char *const RCBarData::gameOptionsBarButtonNames[3] = { "gameOptGlide", "gameOptCaptions", "gameOptControls" };

const char *const RCBarData::advancedGraphicsOptionsBarButtonNames[5] = {
	"advGraphOptQual", "advGraphOptLighting", "advGraphOptMipMap", "advGraphOptInterpolation", "advGraphOptFiltering"
};

RCBarData::RCBarData() {
	ClassInfo::registerObject("RCBarData", this);
	initMembers();
	loadLayout();
}

RCBarData::RCBarData(int dynamicCtor) {
	ClassInfo::registerObject("RCBarData", this);
	initMembers();
}

RCBarData::~RCBarData() {
	ClassInfo::unregisterObject("RCBarData", this);
}

ClassInfo *RCBarData::initClassInfo() {
	return new ClassInfo("RCBarData", 2, 2008, 500, reinterpret_cast<CreateInstanceFunction>(&RCBarData::createInstance), reinterpret_cast<PersistCallbackFunction>(&RCBarData::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *RCBarData::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "RCBarData", kInstanceKindHeap);
}

void RCBarData::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

RCBarData *RCBarData::createInstance() {
	return new RCBarData(0);
}

void RCBarData::serializeFieldsCallback(RCBarData *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void RCBarData::serializeFields(Persist *persist, int version) {
	if (!persist->isSaving())
		loadLayout();
}

void RCBarData::initMembers() {
	rect = Rect(0, 0, 0, 0);
	backSprite = 0;
	camBackSprite = 0;
	camLinkSprite = 0;
	statusFont = nullptr;
	scoreRect = Rect(0, 0, 0, 0);
	dayRect = Rect(0, 0, 0, 0);
	timeRect = Rect(0, 0, 0, 0);
	camRect = Rect(0, 0, 0, 0);
	currInvPos = Point(0, 0);
	camLinkPos = Point(0, 0);
	dlgLinkPos = Point(0, 0);
	optLinkPos = Point(0, 0);
	advOptLinkPos = Point(0, 0);
	subOptLinkPos = Point(0, 0);
	camOffset = Point(0, 0);
	optBackSprite = 0;
	optSliderSprite = 0;
	optSliderMin = Point(0, 0);
	optSliderMax = Point(0, 0);
	soundGlobalSliderMin = Point(0, 0);
	soundSfxSliderMin = Point(0, 0);
	soundDialogueSliderMin = Point(0, 0);
	soundMusicSliderMin = Point(0, 0);
	soundNumSliderMin = Point(0, 0);
	soundGlobalSliderMax = Point(0, 0);
	soundSfxSliderMax = Point(0, 0);
	soundDialogueSliderMax = Point(0, 0);
	soundMusicSliderMax = Point(0, 0);
	soundNumSliderMax = Point(0, 0);
	gammaSliderMin = Point(0, 0);
	gammaSliderMax = Point(0, 0);
	mouseSliderMin = Point(0, 0);
	mouseSliderMax = Point(0, 0);
	detailSliderMin = Point(0, 0);
	detailSliderMax = Point(0, 0);
	advOptBackSprite = 0;
	soundOptBackSprite = 0;
	gameOptBackSprite = 0;
	graphicsOptBackSprite = 0;
	driverBoxPos = Point(0, 0);
	resolutionBoxPos = Point(0, 0);
	driverBoxSize = Point(0, 0);
	resolutionBoxSize = Point(0, 0);
	incrementalEnabled = 0;
	incrementalDisabled = 0;
	incrementalTextPos = Point(0, 0);
	gammaTextDisabled = 0;
	gammaTextPos = Point(0, 0);
	advGraphOptBackSprite = 0;
	advGraphOptQualBoxPos = Point(0, 0);
	advGraphOptLightingBoxPos = Point(0, 0);
	advGraphOptQualBoxSize = Point(0, 0);
	advGraphOptLightingBoxSize = Point(0, 0);
	advGraphOptMipMapEnabled = 0;
	advGraphOptMipMapDisabled = 0;
	advGraphOptMipMapTextPos = Point(0, 0);
	advGraphOptInterpolationEnabled = 0;
	advGraphOptInterpolationDisabled = 0;
	advGraphOptInterpolationTextPos = Point(0, 0);
	advGraphOptFilteringEnabled = 0;
	advGraphOptFilteringDisabled = 0;
	advGraphOptFilteringTextPos = Point(0, 0);
	advGraphOptLODEnabled = 0;
	advGraphOptLODDisabled = 0;
	advGraphOptLODTextPos = Point(0, 0);
}

int RCBarData::loadSpriteKey(ConfigFile *config, const char *key) {
	Common::String name = config->getString(key, "");
	return g_engine->getSprite(name.c_str(), 0, 0);
}

Point RCBarData::loadPointKey(ConfigFile *config, const char *key) {
	Point defaultPoint(0, 0);
	Point result;

	config->getPoint(&result.x, key, &defaultPoint.x);
	return result;
}

Point RCBarData::loadSizeKey(ConfigFile *config, const char *key) {
	Point defaultSize(0, 0);
	Point result;

	config->getSize(&result.x, key, &defaultSize.x);
	return result;
}

void RCBarData::loadLayout() {
	ConfigFile config("rc_layout.txt", "rc_layout");
	if (!config.load(true) && Gk3Engine::isDeveloperMode())
		warning("Unable to find/load/read right click bar layout file '%s'.", "rc_layout");

	const Rect *screen = g_engine->getScreenRect();

	rect = Rect(screen->left + 2, screen->top + 2, screen->right - 2, screen->bottom - 2);
	backSprite = loadSpriteKey(&config, "backSprite");
	camBackSprite = loadSpriteKey(&config, "camBackSprite");
	camLinkSprite = loadSpriteKey(&config, "camLinkSprite");

	Common::String fontName = config.getString("statusFont", "");

	statusFont = g_engine->getFontMgr()->getFont(fontName.c_str());

	Point size = loadSizeKey(&config, "scoreSize");
	Point position = loadPointKey(&config, "scorePos");

	scoreRect = Rect(&position, &size);
	size = loadSizeKey(&config, "daySize");
	position = loadPointKey(&config, "dayPos");
	dayRect = Rect(&position, &size);
	size = loadSizeKey(&config, "timeSize");
	position = loadPointKey(&config, "timePos");
	timeRect = Rect(&position, &size);
	size = loadSizeKey(&config, "camSize");
	position = loadPointKey(&config, "camFirstPos");
	camRect = Rect(&position, &size);
	currInvPos = loadPointKey(&config, "currInvPos");
	camLinkPos = loadPointKey(&config, "camLinkPos");
	dlgLinkPos = loadPointKey(&config, "dlgLinkPos");
	camOffset = loadSizeKey(&config, "camOffset");
	loadButtonSpecs(&config, rcButtons, rcButtons + 11, rcBarButtonNames);
	optLinkPos = loadPointKey(&config, "optLinkPos");
	optBackSprite = loadSpriteKey(&config, "optBackSprite");
	optSliderSprite = loadSpriteKey(&config, "optSliderSprite");
	optSliderMin = loadPointKey(&config, "optSliderMin");
	optSliderMax = loadPointKey(&config, "optSliderMax");
	loadButtonSpecs(&config, optionsButtons, optionsButtons + 4, optionsBarButtonNames);
	advOptLinkPos = loadPointKey(&config, "advOptLinkPos");
	subOptLinkPos = loadPointKey(&config, "subOptLinkPos");
	advOptBackSprite = loadSpriteKey(&config, "advOptBackSprite");
	loadButtonSpecs(&config, advancedOptButtons, advancedOptButtons + 3, advancedOptionsBarButtonNames);
	loadButtonSpecs(&config, soundOptButtons, soundOptButtons + 4, soundOptionsBarButtonNames);
	soundOptBackSprite = loadSpriteKey(&config, "soundOptBackSprite");
	soundGlobalSliderMin = loadPointKey(&config, "optSoundGlobalSliderMin");
	soundGlobalSliderMax = loadPointKey(&config, "optSoundGlobalSliderMax");
	soundSfxSliderMin = loadPointKey(&config, "optSoundSfxSliderMin");
	soundSfxSliderMax = loadPointKey(&config, "optSoundSfxSliderMax");
	soundDialogueSliderMin = loadPointKey(&config, "optSoundDialogueSliderMin");
	soundDialogueSliderMax = loadPointKey(&config, "optSoundDialogueSliderMax");
	soundMusicSliderMin = loadPointKey(&config, "optSoundMusicSliderMin");
	soundMusicSliderMax = loadPointKey(&config, "optSoundMusicSliderMax");
	soundNumSliderMin = loadPointKey(&config, "optSoundNumSliderMin");
	soundNumSliderMax = loadPointKey(&config, "optSoundNumSliderMax");
	graphicsOptBackSprite = loadSpriteKey(&config, "graphicsOptBackSprite");
	gammaSliderMin = loadPointKey(&config, "optGammaSliderMin");
	gammaSliderMax = loadPointKey(&config, "optGammaSliderMax");
	loadButtonSpecs(&config, graphicsOptButtons, graphicsOptButtons + 4, graphicsOptionsBarButtonNames);
	driverBoxPos = loadPointKey(&config, "graphOptDriverBoxPos");
	driverBoxSize = loadPointKey(&config, "graphOptDriverBoxSize");
	resolutionBoxPos = loadPointKey(&config, "graphOptResolutionBoxPos");
	resolutionBoxSize = loadPointKey(&config, "graphOptResolutionBoxSize");
	incrementalEnabled = loadSpriteKey(&config, "graphOptIncrementalEnabled");
	incrementalDisabled = loadSpriteKey(&config, "graphOptIncrementalDisabled");
	incrementalTextPos = loadPointKey(&config, "graphOptIncrementalTextPos");
	gammaTextDisabled = loadSpriteKey(&config, "graphOptGammaTextDisabled");
	gammaTextPos = loadPointKey(&config, "graphOptGammaTextPos");
	gameOptBackSprite = loadSpriteKey(&config, "gameOptBackSprite");
	mouseSliderMin = loadPointKey(&config, "optMouseSliderMin");
	mouseSliderMax = loadPointKey(&config, "optMouseSliderMax");
	loadButtonSpecs(&config, gameOptButtons, gameOptButtons + 3, gameOptionsBarButtonNames);
	advGraphOptBackSprite = loadSpriteKey(&config, "advGraphOptBackSprite");
	detailSliderMin = loadPointKey(&config, "optDetailSliderMin");
	detailSliderMax = loadPointKey(&config, "optDetailSliderMax");
	loadButtonSpecs(&config, advGraphOptButtons, advGraphOptButtons + 5, advancedGraphicsOptionsBarButtonNames);
	advGraphOptQualBoxPos = loadPointKey(&config, "advGraphOptQualBoxPos");
	advGraphOptQualBoxSize = loadSizeKey(&config, "advGraphOptQualBoxSize");
	advGraphOptLightingBoxPos = loadPointKey(&config, "advGraphOptLightingBoxPos");
	advGraphOptLightingBoxSize = loadPointKey(&config, "advGraphOptLightingBoxSize");
	advGraphOptMipMapEnabled = loadSpriteKey(&config, "advGraphOptMipMapEnabled");
	advGraphOptMipMapDisabled = loadSpriteKey(&config, "advGraphOptMipMapDisabled");
	advGraphOptMipMapTextPos = loadPointKey(&config, "advGraphOptMipMapTextPos");
	advGraphOptInterpolationEnabled = loadSpriteKey(&config, "advGraphOptInterpolationEnabled");
	advGraphOptInterpolationDisabled = loadSpriteKey(&config, "advGraphOptInterpolationDisabled");
	advGraphOptInterpolationTextPos = loadPointKey(&config, "advGraphOptInterpolationTextPos");
	advGraphOptFilteringEnabled = loadSpriteKey(&config, "advGraphOptFilteringEnabled");
	advGraphOptFilteringDisabled = loadSpriteKey(&config, "advGraphOptFilteringDisabled");
	advGraphOptFilteringTextPos = loadPointKey(&config, "advGraphOptFilteringTextPos");
	advGraphOptLODEnabled = loadSpriteKey(&config, "advGraphOptLODEnabled");
	advGraphOptLODDisabled = loadSpriteKey(&config, "advGraphOptLODDisabled");
	advGraphOptLODTextPos = loadPointKey(&config, "advGraphOptLODTextPos");
	cinematicEnable = g_engine->getMappedString("", "CinematicEnable", false);
	cinematicDisable = g_engine->getMappedString("", "CinematicDisable", false);
}

void RCBarData::loadButtonSpecs(ConfigFile *config, ButtonSpec *begin, ButtonSpec *end, const char *const *names) {
	for (ButtonSpec *spec = begin; spec != end; spec++) {
		int index = spec - begin;
		Common::String name = names[index];

		*spec = ButtonSpec(0, g_engine->getScreenHeight(), 0, 0, 0, 0, nullptr, nullptr, 0, true, true, 0);
		spec->upSprite = g_engine->getSprite(config->getString((name + "SpriteUp").c_str(), "").c_str(), 0, 0);
		spec->downSprite = g_engine->getSprite(config->getString((name + "SpriteDown").c_str(), "").c_str(), 0, 0);

		Common::String disabledName = config->getString((name + "SpriteDis").c_str(), "");

		spec->disabledSprite = disabledName.empty() ? 0 : g_engine->getSprite(disabledName.c_str(), 0, 0);

		Common::String hoverName = config->getString((name + "SpriteHov").c_str(), "");

		spec->hoverSprite = hoverName.empty() ? 0 : g_engine->getSprite(hoverName.c_str(), 0, 0);
		spec->position = loadPointKey(config, (name + "Pos").c_str());
		spec->notifyCode = index;
	}
}

ButtonPtrArray::ButtonPtrArray() : PtrArray(20) {
}

ButtonPtrArray::~ButtonPtrArray() {
	if (getOwnsItems())
		deleteAll();
}

void ButtonPtrArray::deleteItem(void *item) {
	delete static_cast<Button *>(item);
}

RCBar::RCBar(RefPtr<RCBarData> spec, const Point *point) : _options(spec), _spec(spec), _cameraBar(spec), _moveResize(0xFFFF, 0xFFFF) {
	ClassInfo::registerObject("RCBar", this);

	Point barPosition(0, g_engine->getScreenHeight());

	setSprite(&barPosition, _spec->backSprite);
	_cameraBarBack.setSprite(&barPosition, _spec->camLinkSprite);
	_trap = nullptr;
	_buttons.setOwnsItems(true);
	_optionsButton = nullptr;
	_hintButton = nullptr;
	_radioButton = nullptr;
	_inventoryButton = nullptr;
	_gameHelpButton = nullptr;
	_cinematicButton = nullptr;
	_cameraButton = nullptr;
	_cameraBarDirty = false;
	setCursor(g_engine->getApp()->getCursorMgr()->getSpec(nullptr, 1));
	_owningLayer = InterfaceMgr::getTopOrPendingLayer();
	_topLayer = g_engine->getApp()->getLayerMgr()->getTopLayerIndex();

	int32 spriteHeight = g_engine->getSpriteSize(getSpriteHandle())->y;
	Point cameraBarPosition(_rect.left, _rect.top + spriteHeight);

	initStatusTexts();
	createButtons();
	createCurrentItemButton();
	addChildLast(&_cameraBarBack, true);
	_cameraBar.moveTo(&cameraBarPosition);
	addChildLast(&_cameraBar, true);
	_cameraBarDirty = true;
	_options.moveTo(&cameraBarPosition);
	addChildLast(&_options, true);
	_moveResize.setModes(256);
	_moveResize.setOptions(0);
	_moveResize.setControl(this);
	_moveResize.setConstrainRect(&_spec->rect);

	Point zero(0, 0);

	_trap = new MouseTrap(this, &zero, g_engine->getScreenSize(), this, 1);
	_owningLayer->addChildFirst(_trap, true);
	_trap->setVisible(true);
	_owningLayer->addChildFirst(this, true);

	Point position(point->x - (_rect.right - _rect.left) / 2, point->y - (_rect.bottom - _rect.top) / 2);

	setPosition(&position);
	setVisible(true);
}

RCBar::RCBar(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _options(dynamicCtor), _owningLayer(nullptr), _topLayer(0), _scoreText(dynamicCtor), _dayText(dynamicCtor), _timeText(dynamicCtor), _cameraButton(nullptr), _cinematicButton(nullptr), _gameHelpButton(nullptr), _inventoryButton(nullptr), _radioButton(nullptr), _hintButton(nullptr), _optionsButton(nullptr), _cameraBarBack(dynamicCtor), _cameraBar(dynamicCtor), _cameraBarDirty(false), _trap(nullptr), _moveResize(dynamicCtor) {
	ClassInfo::registerObject("RCBar", this);
}

RCBar::~RCBar() {
	ClassInfo::unregisterObject("RCBar", this);

	if (_visible)
		hide();

	Point size;

	_rect.getSize(&size);

	Rect rect(0, g_engine->getScreenHeight(), size.x, g_engine->getScreenHeight() + size.y);

	setRectMovingChildren(&rect);
	_owningLayer->removeChild(this);

	if (_trap)
		_owningLayer->removeChild(_trap);

	delete _trap;
	_trap = nullptr;
}

ClassInfo *RCBar::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("RCBar", 5, 3388, 500, reinterpret_cast<CreateInstanceFunction>(&RCBar::createInstance), reinterpret_cast<PersistCallbackFunction>(&RCBar::serializeFieldsCallback), nullptr, 2, parents);
}

void *RCBar::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "RCBar", kInstanceKindHeap);
}

void RCBar::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

RCBar *RCBar::createInstance() {
	return new RCBar(0);
}

void RCBar::serializeFieldsCallback(RCBar *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void RCBar::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;
	const int defaultLayerType = -1;

	SRepRttiBase *specBlock = _spec.getBlock();
	persist->persistInstanceReference("mSpec", (void **)&specBlock, ClassInfo::findByName("SRepRttiBase"));
	_spec.setBlock(specBlock);
	persist->persistInstanceReference("mOwningLayer", (void **)&_owningLayer, ClassInfo::findByName("Layer"));
	persist->persistLayerTypeText("mTopLayer", &_topLayer, &defaultLayerType);
	persist->comment("member: type=%s, owner type=%s", "TextControl", "RCBar");
	persist->comment("member: type=%s, owner type=%s", "TextControl", "RCBar");
	persist->logMember(this, ClassInfo::findByName("RCBar"), &_timeText, ClassInfo::findByName("TextControl"));
	persist->persistButtonPtrArray("mButtons", &_buttons, false);
	persist->persistInstanceReference("mCamBtn", (void **)&_cameraButton, ClassInfo::findByName("Button"));
	persist->persistInstanceReference("mCinematicBtn", (void **)&_cinematicButton, ClassInfo::findByName("Button"));
	persist->persistInstanceReference("mGameHelpBtn", (void **)&_gameHelpButton, ClassInfo::findByName("Button"));
	persist->persistInstanceReference("mInventoryBtn", (void **)&_inventoryButton, ClassInfo::findByName("Button"));
	persist->persistInstanceReference("mRadioBtn", (void **)&_radioButton, ClassInfo::findByName("Button"));
	persist->persistInstanceReference("mHintBtn", (void **)&_hintButton, ClassInfo::findByName("Button"));
	persist->persistInstanceReference("mOptionsBtn", (void **)&_optionsButton, ClassInfo::findByName("Button"));
	persist->comment("member: type=%s, owner type=%s", "Button", "RCBar");
	persist->logMember(this, ClassInfo::findByName("RCBar"), &_cameraBarBack, ClassInfo::findByName("SpriteControl"));
	persist->logMember(this, ClassInfo::findByName("RCBar"), &_cameraBar, ClassInfo::findByName("CameraBar"));
	Persist::persistBool(persist, "mCameraBarDirty", &_cameraBarDirty, &defaultFalse);
	persist->comment("member: type=%s, owner type=%s", "OptionsBar", "RCBar");
	persist->persistInstanceReference("mTrap", (void **)&_trap, ClassInfo::findByName("MouseTrap"));
	persist->logMember(this, ClassInfo::findByName("RCBar"), &_moveResize, ClassInfo::findByName("MoveResizeUtil"));
}

void RCBar::postPopperClose() {
	Notify notify(RCBarPopper::getInstance()->getHandle(), -111);

	g_engine->postNotify(&notify);
}

void RCBar::hideMouseTrap() {
	if (_trap) {
		if (_trap->isVisible())
			_trap->hide();
	}
}

void RCBar::showMouseTrap() {
	if (_trap) {
		if (!_trap->isVisible())
			_trap->setVisible(true);
	}
}

void RCBar::onEnable(int time) {
	_isActive = true;
}

void RCBar::onDisable(int time) {
	_isActive = false;
	_moveResize.onCaptureLost(time);
	hide();

	Notify notify(getHandle(), (int)MKTAG('M', 'O', 'U', 'T'));

	g_engine->postNotify(&notify);
}

void RCBar::bringToFront() {
	if (_trap) {
		_owningLayer->removeChild(_trap);
		_owningLayer->addChildFirst(_trap, true);
	}

	_owningLayer->removeChild(this);
	_owningLayer->addChildFirst(this, true);
}

void RCBar::onGameProgressEvent(int value) {
	App *app = g_engine->getApp();

	if (g_engine->isChineseBuild()) {
		bool inventoryLayer = _topLayer == 1 || _topLayer == 8 || _topLayer == 10;
		bool idleAndFree = app->getGameState()->isIdleState() && !app->getDialogueMgr()->isSequencePlaying();

		switch (value) {
		case 2:
		case 4:
			postPopperClose();
			return;
		case 5:
		case 7:
		case 9:
			bringToFront();

			if (_topLayer == 15) {
				if (value != 5) {
					Camera *camera = app->getCamera();
					bool disable = !app->getGameState()->isIdleState() || camera->getForceCameraCuts();

					_cameraButton->setActive(!disable);

					if (disable && _cameraBar.isVisible())
						toggleCameraBar();
				}

				_gameHelpButton->setActive(false);
				_inventoryButton->setActive(false);
				_optionsButton->setActive(false);

				if (_radioButton)
					_radioButton->setActive(false);
			} else if (inventoryLayer || (value != 5 && _topLayer == 16)) {
				_inventoryButton->setActive(false);
			} else {
				return;
			}

			if (_hintButton)
				_hintButton->setActive(false);

			return;
		case 6:
			if (!inventoryLayer && _topLayer != 15)
				return;

			if (!idleAndFree)
				return;

			if (_topLayer == 15) {
				_gameHelpButton->setActive(true);
				_inventoryButton->setActive(true);
				_optionsButton->setActive(true);

				if (_radioButton)
					_radioButton->setActive(true);
			} else {
				_inventoryButton->setActive(true);
			}

			if (app->getStageMgr()->getEgo() == 529 && _hintButton && app->getFlagMgr()->egoHasItem(72) && app->getStageMgr()->getCurrentTime() <= 14)
				_hintButton->setActive(true);

			return;
		case 8:
		case 10:
			if (_topLayer == 15) {
				_cameraButton->setActive(!app->getCamera()->getForceCameraCuts());
			} else if (!inventoryLayer && _topLayer != 16) {
				return;
			}

			if (!app->getGameState()->isIdleState() || app->getStageMgr()->getStage()->getConversationMgr()->getCurrentConversation() || app->getDialogueMgr()->isSequencePlaying())
				return;

			if (_topLayer == 15) {
				_gameHelpButton->setActive(true);
				_inventoryButton->setActive(true);
				_optionsButton->setActive(true);

				if (_radioButton)
					_radioButton->setActive(true);
			} else {
				_inventoryButton->setActive(true);
			}

			if (app->getStageMgr()->getEgo() == 529 && _hintButton && app->getFlagMgr()->egoHasItem(72) && app->getStageMgr()->getCurrentTime() <= 14)
				_hintButton->setActive(true);

			return;
		case 12:
			if (_topLayer != 15)
				return;

			_cameraButton->setActive(false);
			_gameHelpButton->setActive(false);

			if (_cameraBar.isVisible())
				toggleCameraBar();

			_cinematicButton->setActive(false);
			return;
		case 13:
			if (_topLayer != 15)
				return;

			_cameraButton->setActive(app->getGameState()->isIdleState());
			_gameHelpButton->setActive(app->getGameState()->isIdleState());
			_cinematicButton->setActive(true);
			return;
		default:
			return;
		}
	}

	switch (value) {
	case 2:
	case 4:
		postPopperClose();
		return;
	case 5:
	case 7:
	case 9:
		bringToFront();

		if (_topLayer == 15) {
			if (value != 5) {
				Camera *camera = app->getCamera();
				bool disable = camera->getForceCameraCuts() || (camera->isCinematicsEnabled() && !app->getGameState()->isIdleState());

				_cameraButton->setActive(!disable);

				if (disable && _cameraBar.isVisible())
					toggleCameraBar();
			}

			_gameHelpButton->setActive(false);
			_inventoryButton->setActive(false);
			_optionsButton->setActive(false);
			collapse();

			if (_radioButton)
				_radioButton->setActive(false);
		} else {
			_inventoryButton->setActive(false);
		}

		if (_hintButton)
			_hintButton->setActive(false);

		return;
	case 6:
		if (!app->getGameState()->isIdleState())
			return;

		if (app->getDialogueMgr()->isSequencePlaying())
			return;

		if (_topLayer == 15) {
			_gameHelpButton->setActive(true);
			_inventoryButton->setActive(true);

			if (app->getStageMgr()->getCurrentLocation() != 69)
				_optionsButton->setActive(true);

			if (_radioButton)
				_radioButton->setActive(true);
		} else {
			_inventoryButton->setActive(true);
		}

		if (app->getStageMgr()->getEgo() == 529 && _hintButton && app->getFlagMgr()->egoHasItem(72) && app->getStageMgr()->getCurrentTime() <= 14)
			_hintButton->setActive(true);

		return;
	case 8:
	case 10:
		if (_topLayer == 4 && !g_engine->isDemo()) {
			if (app->getGameState()->isIdleState() && !app->getDialogueMgr()->isSequencePlaying()) {
				_inventoryButton->setActive(true);
				_hintButton->setActive(true);
			}
		} else {
			if (_topLayer == 15) {
				_cameraButton->setActive(!app->getCamera()->getForceCameraCuts() && !app->getDialogueMgr()->isSequencePlaying());

				if (!app->getGameState()->isIdleState())
					return;

				if (app->getStageMgr()->getStage()->getConversationMgr()->getCurrentConversation())
					return;

				if (app->getDialogueMgr()->isSequencePlaying())
					return;

				_gameHelpButton->setActive(true);
				_inventoryButton->setActive(true);

				if (app->getStageMgr()->getCurrentLocation() != 69)
					_optionsButton->setActive(true);

				if (_radioButton)
					_radioButton->setActive(true);
			} else {
				if (!app->getGameState()->isIdleState())
					return;

				if (app->getStageMgr()->getStage()->getConversationMgr()->getCurrentConversation())
					return;

				if (app->getDialogueMgr()->isSequencePlaying())
					return;

				_inventoryButton->setActive(true);
			}

			if (app->getStageMgr()->getEgo() == 529 && _hintButton && app->getFlagMgr()->egoHasItem(72) && app->getStageMgr()->getCurrentTime() <= 14)
				_hintButton->setActive(true);
		}

		return;
	case 12:
		if (_topLayer != 15)
			return;

		_cameraButton->setActive(false);
		_gameHelpButton->setActive(false);

		if (_cameraBar.isVisible())
			toggleCameraBar();

		_cinematicButton->setActive(false);
		return;
	case 13:
		if (_topLayer != 15)
			return;

		_cameraButton->setActive(app->getGameState()->isIdleState());
		_gameHelpButton->setActive(app->getGameState()->isIdleState());
		_cinematicButton->setActive(true);
		return;
	default:
		return;
	}
}

void RCBar::initStatusTexts() {
	addChildLast(&_scoreText, true);
	addChildLast(&_dayText, true);
	addChildLast(&_timeText, true);
	updateStatusTexts();
	_scoreText.setVisible(true);
	_dayText.setVisible(true);
	_timeText.setVisible(true);
}

void RCBar::updateStatusTexts() {
	App *app = g_engine->getApp();
	Common::String scoreText = Common::String::format("%03d/%03d", app->getScoreMgr()->getGameScore(), app->getScoreMgr()->getMaxGameScore());

	_scoreText.setFont(_spec->statusFont);
	_scoreText.setText(scoreText.c_str());

	Rect rect = _spec->scoreRect;

	rect.offset(_rect.left, _rect.top);
	_scoreText.setRect(&rect);
	_scoreText.setCentered(true, 2);

	Common::String dayKey = Common::String("day") + Gk3Engine::timeblockToCode(app->getStageMgr()->getCurrentTime());
	Common::String dayString = g_engine->getMappedString("", dayKey.c_str(), true);
	Common::String dayPart;
	Common::String timePart;
	StringTokenizer tokenizer(",", dayString.c_str(), false);

	tokenizer.getToken(&dayPart, true);
	tokenizer.getToken(&timePart, true);

	_dayText.setFont(_spec->statusFont);
	_dayText.setText(dayPart.c_str());
	rect = _spec->dayRect;
	rect.offset(_rect.left, _rect.top);
	_dayText.setRect(&rect);
	_dayText.setCentered(true, 2);
	_timeText.setFont(_spec->statusFont);
	_timeText.setText(timePart.c_str());
	rect = _spec->timeRect;
	rect.offset(_rect.left, _rect.top);
	_timeText.setRect(&rect);
	_timeText.setCentered(true, 2);
}

bool RCBar::isBusy() {
	App *app = g_engine->getApp();
	return !app->getGameState()->isIdleState() || (g_engine->hasCurrentConversation() && app->getStageMgr()->getStage()->getConversationMgr()->getCurrentConversation()) || (hasDialogueMgr() && app->getDialogueMgr()->isSequencePlaying());
}

bool RCBar::hasDialogueMgr() {
	return Gk3Engine::hasApp() && g_engine->getApp()->getDialogueMgr();
}

void RCBar::createButtons() {
	App *app = g_engine->getApp();
	bool enabledByState = true;
	bool optionsEnabled = false;

	if (app->getStageMgr()->getStage())
		enabledByState = !isBusy();

	switch (g_engine->isDemo() && _topLayer == 4 ? 0 : _topLayer) {
	case 4: {
		if (g_engine->isChineseBuild()) {
			addButton(2, enabledByState);
			addButton(3, true);
		} else {
			DrivingLayer *driving = static_cast<DrivingLayer *>(*app->getLayerMgr()->getLayerSlot(4, true));
			int followMode = driving->getFollowMode();

			addButton(2, enabledByState && !followMode);
			addButton(3, followMode == 0);
		}

		addButton(5, false);

		if (app->getCamera()->isCinematicsEnabled())
			addButton(6, false);
		else
			addButton(7, false);

		addButton(8, false);
		addButton(9, false);
		break;
	}
	case 8:
	case 15:
	default:
		if (_topLayer == 16 && !g_engine->isDemo()) {
			addButton(0, enabledByState);

			if (app->getStageMgr()->getEgo() == 507)
				addButton(3, false);
			else
				addButton(3, enabledByState && app->getFlagMgr()->egoHasItem(72) && app->getStageMgr()->getCurrentTime() <= 14);

			addButton(5, false);

			if (app->getCamera()->isCinematicsEnabled())
				addButton(6, false);
			else
				addButton(7, false);

			addButton(8, false);
			addButton(9, enabledByState);
		} else if (_topLayer == 15) {
			addButton(0, enabledByState);

			int location = app->getStageMgr()->getCurrentLocation();
			if (location < 66 || location > 72) {
				if (app->getStageMgr()->getEgo() == 507)
					addButton(3, false);
				else
					addButton(3, enabledByState && app->getFlagMgr()->egoHasItem(72) && app->getStageMgr()->getCurrentTime() <= 14);
			} else {
				bool radioEnabled = true;

				if (location == 70)
					radioEnabled = app->getFlagMgr()->getNVMapCount(1193, 186) <= 2;

				addButton(4, enabledByState && radioEnabled);
			}

			Camera *camera = app->getCamera();
			bool cameraDisabled;

			if (g_engine->isChineseBuild())
				cameraDisabled = !app->getGameState()->isIdleState() || camera->getForceCameraCuts();
			else
				cameraDisabled = camera->getForceCameraCuts() || (camera->isCinematicsEnabled() && (app->getDialogueMgr()->isSequencePlaying() || !app->getGameState()->isIdleState()));

			if (cameraDisabled)
				addButton(5, false);
			else
				addButton(5, true);

			bool cutsAllowed = !camera->getForceCameraCuts();

			if (camera->isCinematicsEnabled())
				addButton(6, cutsAllowed);
			else
				addButton(7, cutsAllowed);

			addButton(8, enabledByState);

			if (enabledByState && (g_engine->isChineseBuild() || app->getStageMgr()->getCurrentLocation() != 69))
				optionsEnabled = true;

			addButton(9, optionsEnabled);
		} else {
			if (_topLayer == 8)
				addButton(1, enabledByState);
			else
				addButton(2, enabledByState);

			int location = app->getStageMgr()->getCurrentLocation();
			if (location >= 66 && location <= 72) {
				addButton(4, false);
			} else if (app->getStageMgr()->getEgo() == 507) {
				addButton(3, false);
			} else {
				addButton(3, enabledByState && app->getFlagMgr()->egoHasItem(72) && app->getStageMgr()->getCurrentTime() <= 14);
			}

			addButton(5, false);

			if (app->getCamera()->isCinematicsEnabled())
				addButton(6, false);
			else
				addButton(7, false);

			addButton(8, false);
			addButton(9, false);
		}

		break;
	}

	addButton(10, true);
}

void RCBar::createCurrentItemButton() {
	int egoItem = g_engine->getApp()->getFlagMgr()->getEgoItem();
	if (egoItem) {
		if ((_topLayer != 4 || g_engine->isDemo()) && _topLayer != 5) {
			addChildLast(&_currentItemButton, true);

			int sprite = g_engine->getSprite(g_engine->getInventoryLayer()->getItemSpriteName3(egoItem).c_str(), 0, 0);
			Notify notify(getHandle(), 12);

			_currentItemButton.init(&_spec->currInvPos, sprite, sprite, 0, 0, nullptr, nullptr, &notify);
			_currentItemButton.moveBy(_rect.left, _rect.top);
			_currentItemButton.setToolTipFromConfig("tb_currInv");
			_currentItemButton.getToolTipSpec()->_extraText = "currInv";
			_currentItemButton.invalidateToolTip();
			_currentItemButton.setVisible(true);
			_currentItemButton.setActive(true);
		}
	}
}

void RCBar::addButton(int index, bool enabled) {
	Button *button = new Button();
	ButtonSpec spec = _spec->rcButtons[index];

	spec.position.x += _rect.left;
	spec.position.y += _rect.top;
	button->initFromSpecHandles(&spec, this);
	button->setActive(enabled);
	button->setToolTipFromConfig((Common::String("tb_") + RCBarData::rcBarButtonNames[index]).c_str());
	button->getToolTipSpec()->_extraText = RCBarData::rcBarButtonNames[index];
	button->invalidateToolTip();
	_buttons.add(button);
	addChildLast(button, true);

	switch (index) {
	case 0:
	case 1:
	case 2:
		_inventoryButton = button;
		break;
	case 3:
		_hintButton = button;
		break;
	case 4:
		_radioButton = button;
		break;
	case 5:
		_cameraButton = button;
		break;
	case 6:
	case 7:
		_cinematicButton = button;
		break;
	case 8:
		_gameHelpButton = button;
		break;
	case 9:
		_optionsButton = button;
		break;
	default:
		break;
	}
}

int RCBar::onLeftDown(const Point *point) {
	int result = forwardPointEvent(point, &EventHandler::onLeftDown);
	if (!result)
		return _moveResize.startResize(point);

	return result;
}

int RCBar::onDragBegin(const Point *point, const Point *delta, int buttons) {
	int started = forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDragBegin);
	if (!started) {
		hideMouseTrap();
		started = _moveResize.startMove(point, delta, buttons);
		if (!started)
			showMouseTrap();
	}

	return started;
}

int RCBar::onDrag(const Point *point, const Point *delta, int buttons) {
	int result = forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDrag);
	if (!result)
		return _moveResize.updateDrag(point, delta, buttons);

	return result;
}

int RCBar::onDragEnd(const Point *point, int buttons) {
	int result = forwardPointButtonsEvent(point, buttons, &EventHandler::onDragEnd);
	if (!result) {
		result = _moveResize.onMouseUp(point, buttons);
		showMouseTrap();
	}

	return result;
}

void RCBar::setRect(const Rect *rect) {
	Rect constrained;

	_moveResize.getConstrainedRect(&constrained, rect);
	setRectMovingChildren(&constrained);
}

void RCBar::setRectMovingChildren(const Rect *rect) {
	moveChildrenBy(rect->left - _rect.left, rect->top - _rect.top);
	Control::setRect(rect);
}

void RCBar::onNotifyTarget(int code) {
	if (code == (int)MKTAG('M', 'O', 'U', 'T')) {
		postPopperClose();
		return;
	}

	if (code > (int)MKTAG('M', 'O', 'U', 'T')) {
		warning("Unknown notify code %d in RCBar", code);
		postPopperClose();
		return;
	}

	App *app = g_engine->getApp();

	switch (code) {
	case 0:
		openInventory();
		break;
	case 1:
		closeInventory();
		break;
	case 2:
		exitLayer();
		break;
	case 3:
		showHint();
		break;
	case 4:
		playRadioButton();
		break;
	case 5:
		toggleCameraBar();
		break;
	case 6:
	case 7:
		toggleCinematics();
		break;
	case 8:
		openGameHelp();
		break;
	case 9:
		toggleOptions();
		break;
	case 10:
		postPopperClose();
		break;
	case 12:
		if (!app->getStageMgr()->getStage()->getConversationMgr()->getCurrentConversation() && app->getGameState()->isIdleState() && !app->getDialogueMgr()->isSequencePlaying())
			useCurrentItem();

		break;
	default:
		warning("Unknown notify code %d in RCBar", code);
		postPopperClose();
		break;
	}
}

void RCBar::toggleCameraBar() {
	Point barPosition(_rect.left + _spec->camLinkPos.x, _rect.top + _spec->camLinkPos.y);

	_cameraBarBack.moveTo(&barPosition);

	if (_options.isVisible())
		_options.hide();

	Point size = *g_engine->getSpriteSize(getSpriteHandle());

	if (!_cameraBar.isVisible()) {
		size.y += _cameraBar.getRect().bottom - _cameraBar.getRect().top;

		if (_cameraBarDirty) {
			_cameraBar.refreshThumbnails();
			_cameraBarDirty = false;
		}

		_cameraBar.setVisible(true);
		_cameraBarBack.setVisible(true);
	} else {
		_cameraBarBack.hide();
		_cameraBar.hide();
	}

	setSize(&size);
}

void RCBar::openInventory() {
	if (_topLayer == 8) {
		if (Gk3Engine::isDeveloperMode())
			warning("Inventory screen is already shown.");
	} else {
		g_engine->getApp()->getLayerMgr()->push(8, 1);
	}

	postPopperClose();
}

void RCBar::closeInventory() {
	if (_topLayer == 8) {
		g_engine->getApp()->getLayerMgr()->popIfTopMode1(8);
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Inventory screen is already hidden.");
	}

	postPopperClose();
}

void RCBar::exitLayer() {
	App *app = g_engine->getApp();

	if (_topLayer == 7) {
		app->getStageMgr()->getStage()->hideInset();
	} else if (_topLayer == 4 && !g_engine->isDemo()) {
		DrivingLayer *driving = static_cast<DrivingLayer *>(*app->getLayerMgr()->getLayerSlot(4, true));
		if (!driving->getFollowMode())
			app->getStageMgr()->setLocation(app->getStageMgr()->getLastLocation(), app->getStageMgr()->getCurrentTime(), false, nullptr);
	} else {
		app->getLayerMgr()->popIfTopMode1(_topLayer);
	}

	postPopperClose();
}

void RCBar::openGameHelp() {
	Notify notify(RCBarPopper::getInstance()->getHandle(), -111);

	g_engine->postNotify(&notify);
	g_engine->getApp()->getLayerMgr()->push(6, 1);
}

void RCBar::toggleCinematics() {
	Camera *camera = g_engine->getApp()->getCamera();

	camera->setCinematicsEnabled(!camera->isCinematicsEnabled(), true);

	Notify closeNotify(RCBarPopper::getInstance()->getHandle(), -111);

	g_engine->postNotify(&closeNotify);

	int toggleCount = g_engine->getRCBarCinematicToggleCount();

	g_engine->setRCBarCinematicToggleCount(toggleCount + 1);

	if (toggleCount < 2) {
		Notify messageNotify(RCBarPopper::getInstance()->getHandle(), -115);

		g_engine->postNotify(&messageNotify);
	}
}

void RCBar::showHint() {
	App *app = g_engine->getApp();

	if (!g_engine->isDemo()) {
		if (app->getStageMgr()->getEgo() == 507 || app->getLayerMgr()->getTopLayerIndex() == 4) {
			DrivingLayer *driving = static_cast<DrivingLayer *>(*app->getLayerMgr()->getLayerSlot(4, true));

			driving->showHints();
		} else {
			SidneyMgr *sidney = static_cast<SidneyMgr *>(*app->getLayerMgr()->getLayerSlot(16, true));

			sidney->showHint();
		}
	}

	Notify notify(RCBarPopper::getInstance()->getHandle(), -111);

	g_engine->postNotify(&notify);
}

void RCBar::playRadioButton() {
	App *app = g_engine->getApp();

	app->getActionMgr()->playSheepFunction(Gk3Engine::locationToCode(app->getStageMgr()->getCurrentLocation()), "RadioButton$", false, nullptr);

	Notify notify(RCBarPopper::getInstance()->getHandle(), -111);

	g_engine->postNotify(&notify);
}

void RCBar::toggleOptions() {
	Point size = *g_engine->getSpriteSize(getSpriteHandle());

	if (_cameraBar.isVisible()) {
		_cameraBarBack.hide();
		_cameraBar.hide();
	}

	if (_options.isVisible()) {
		_options.hide();
	} else {
		size.y += _options.getRect().bottom - _options.getRect().top;
		_options.refreshState();
		_options.setVisible(true);

		Point mouse;

		g_engine->getMousePosition(&mouse);

		for (int32 i = 0; i < _buttons.getCount(); i++)
			static_cast<Button *>(*_buttons.elementAt(i))->onMouseMove(&mouse);
	}

	setSize(&size);
}

void RCBar::collapse() {
	Point size = *g_engine->getSpriteSize(getSpriteHandle());

	if (_cameraBar.isVisible()) {
		_cameraBarBack.hide();
		_cameraBar.hide();
	}

	if (_options.isVisible())
		_options.hide();

	setSize(&size);
}

void RCBar::useCurrentItem() {
	App *app = g_engine->getApp();

	if (_topLayer == 1) {
		app->getLayerMgr()->popIfTopMode1(1);
	} else if (_topLayer == 10) {
		app->getLayerMgr()->popIfTopMode1(10);
	} else {
		int egoItem = app->getFlagMgr()->getEgoItem();
		if (egoItem == 72) {
			app->getLayerMgr()->push(10, 1);
		} else {
			static_cast<CloseUpLayer *>(*app->getLayerMgr()->getLayerSlot(1, true))->setItem(egoItem);
			app->getLayerMgr()->push(1, 1);
		}
	}

	postPopperClose();
}

OptionsBar::OptionsBar(RefPtr<RCBarData> spec) : ParentControl(), GNotifyTarget(), _advanced(spec), _spec(spec), _restore(nullptr) {
	ClassInfo::registerObject("OptionsBar", this);

	Point origin(0, g_engine->getScreenHeight());

	setSprite(&origin, _spec->optBackSprite);
	_sparseRects = true;
	_buttons.setOwnsItems(true);

	Point position(_rect.left, _rect.top);

	addChildLast(&_volumeSlider, true);
	_volumeSlider.setCursor(g_engine->getApp()->getCursorMgr()->getSpec("c_zoom", 0));
	_volumeSlider.setSprite(&origin, _spec->optSliderSprite);

	Point sliderPosition(position.x + _spec->optSliderMin.x, position.y + _spec->optSliderMin.y);

	_volumeSlider.moveTo(&sliderPosition);
	_volumeSlider.setVisible(true);
	OptionsBar::moveTo(&position);
	addChildLast(&_advanced, true);
	_sliderDrag.setControl(this);
	_sliderDrag.setUseMouseSmoothing(false);

	for (int i = 0; i < 4; i++) {
		ButtonSpec buttonSpec = _spec->optionsButtons[i];
		Button *button = new Button();

		buttonSpec.position.x += position.x;
		buttonSpec.position.y += position.y;
		button->initFromSpecHandles(&buttonSpec, this);

		if (buttonSpec.notifyCode == 1)
			_restore = button;

		if (g_engine->isDemo() && (buttonSpec.notifyCode == 0 || buttonSpec.notifyCode == 1))
			button->setActive(false);

		button->setToolTipFromConfig((Common::String("tb_") + RCBarData::optionsBarButtonNames[i]).c_str());

		if (Gk3Engine::isDeveloperMode()) {
			button->setToolTipExtraText(RCBarData::optionsBarButtonNames[i]);
			button->invalidateToolTip();
		}

		_buttons.add(button);
		addChildLast(button, true);
	}
}

OptionsBar::OptionsBar(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _advanced(dynamicCtor), _spec(), _volumeSlider(dynamicCtor), _sliderDrag(dynamicCtor), _restore(nullptr) {
	ClassInfo::registerObject("OptionsBar", this);
}

OptionsBar::~OptionsBar() {
	ClassInfo::unregisterObject("OptionsBar", this);
}

ClassInfo *OptionsBar::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("OptionsBar", 2, 2224, 500, reinterpret_cast<CreateInstanceFunction>(&OptionsBar::createInstance), reinterpret_cast<PersistCallbackFunction>(&OptionsBar::serializeFieldsCallback), nullptr, 2, parents);
}

void *OptionsBar::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "OptionsBar", kInstanceKindHeap);
}

void OptionsBar::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

OptionsBar *OptionsBar::createInstance() {
	return new OptionsBar(0);
}

void OptionsBar::serializeFieldsCallback(OptionsBar *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void OptionsBar::serializeFields(Persist *persist, int version) {
	SRepRttiBase *specBlock = _spec.getBlock();
	persist->persistInstanceReference("mSpec", (void **)&specBlock, ClassInfo::findByName("SRepRttiBase"));
	_spec.setBlock(specBlock);
	persist->persistButtonPtrArray("mButtons", &_buttons, false);
	persist->persistInstanceReference("mpRestore", (void **)&_restore, ClassInfo::findByName("Button"));

	if (Gk3Engine::isDeveloperMode()) {
		persist->comment("member: type=%s, owner type=%s", "SpriteControl", "OptionsBar");
		persist->comment("member: type=%s, owner type=%s", "LockedDragUtil", "OptionsBar");
		persist->comment("member: type=%s, owner type=%s", "AdvancedOptionsBar", "OptionsBar");
	}
}

void OptionsBar::moveTo(const Point *position) {
	ParentControl::moveTo(position);

	Point advancedPosition(_rect.left, _rect.top + g_engine->getSpriteSize(getSpriteHandle())->y);

	_advanced.moveTo(&advancedPosition);
}

void OptionsBar::hide() {
	setVisible(false);

	if (_advanced.isVisible())
		_advanced.hide();
}

void OptionsBar::refreshState() {
	if (!g_engine->isDemo()) {
		g_engine->getLoadGameLayer();
		_restore->setActive(LoadSaveLayer::anySaveGameExists());
	}

	setSliderPercent(g_engine->getChannelVolume(16));
}

void OptionsBar::refreshSoundControls() {
	_advanced._sound.refreshControls();

	if (Gk3Engine::hasCaptionMgr())
		_advanced._game.refreshCaptionsButton();
}

int OptionsBar::dragVolumeSlider(int deltaX) {
	int percent = setSliderPosition(deltaX + _volumeSlider.getRect().left);

	g_engine->setChannelVolume(0x10, percent);
	g_engine->getRegistry()->setVolume(percent);
	_advanced._sound.updateSliders();
	return percent;
}

int OptionsBar::setSliderPosition(int x) {
	int left = _rect.left + _spec->optSliderMin.x;
	int right = _rect.left + _spec->optSliderMax.x;
	Point position(x, _volumeSlider.getRect().top);

	if (x >= left) {
		if (x > right)
			position.x = right;
	} else {
		position.x = left;
	}

	_volumeSlider.moveTo(&position);

	if (right == left) {
		warning("OptionsBar::setSliderPosition(): the slider has no range");
		return 0;
	}

	return 100 * (position.x - left) / (right - left);
}

int OptionsBar::setSliderPercent(int percent) {
	return setSliderPosition(percent * (_spec->optSliderMax.x - _spec->optSliderMin.x) / 100 + _spec->optSliderMin.x + _rect.left);
}

int OptionsBar::onLeftClick(const Point *point, int buttons) {
	int result = forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick);
	if (!result && _volumeSlider.containsPoint(point))
		return 1;

	return result;
}

void OptionsBar::onEvent(int id) {
	_sliderDrag.onCaptureLost(id);
}

int OptionsBar::onDragBegin(const Point *point, const Point *delta, int buttons) {
	int result = forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDragBegin);
	if (!result && _volumeSlider.containsPoint(delta)) {
		RCBarPopper::getInstance()->getRCBar()->hideMouseTrap();
		_sliderDrag.start();
		return 1;
	}

	return result;
}

int OptionsBar::onDrag(const Point *point, const Point *delta, int buttons) {
	if (!_sliderDrag.hasCapture())
		return forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDrag);

	dragVolumeSlider(delta->x);
	return 1;
}

int OptionsBar::onDragEnd(const Point *point, int buttons) {
	if (!_sliderDrag.hasCapture())
		return forwardPointButtonsEvent(point, buttons, &EventHandler::onDragEnd);

	_sliderDrag.stop(false);
	RCBarPopper::getInstance()->getRCBar()->showMouseTrap();
	GMouse::instance();

	const Rect &sliderRect = _volumeSlider.getRect();
	Point mouse((sliderRect.left + sliderRect.right) / 2, (sliderRect.top + sliderRect.bottom) / 2);

	g_engine->setMousePosition(&mouse);
	return 1;
}

void OptionsBar::onDisable(int time) {
	_isActive = false;
	_sliderDrag.stop(false);
}

void OptionsBar::update(uint32 now) {
	_sliderDrag.recenterMouse(now);
}

void OptionsBar::onNotifyTarget(int code) {
	switch (code) {
	case 0:
		if (!g_engine->isDemo())
			openSaveGameLayer();

		break;
	case 1:
		if (!g_engine->isDemo())
			openLoadGameLayer();

		break;
	case 2:
		toggleAdvancedPanel();
		break;
	case 3:
		requestQuit();
		break;
	default:
		break;
	}
}

void OptionsBar::openSaveGameLayer() {
	g_engine->getApp()->getLayerMgr()->push(14, 1);

	Notify notify(static_cast<GNotifyTarget *>(RCBarPopper::getInstance()), -111);

	g_engine->postNotify(&notify);
}

void OptionsBar::openLoadGameLayer() {
	g_engine->getApp()->getLayerMgr()->push(9, 1);

	Notify notify(static_cast<GNotifyTarget *>(RCBarPopper::getInstance()), -111);

	g_engine->postNotify(&notify);
}

void OptionsBar::toggleAdvancedPanel() {
	if (!_advanced.isVisible()) {
		_advanced.show();
		GMouse::instance();

		Point mouse;

		g_engine->getMousePosition(&mouse);

		for (int32 i = 0; i < _buttons.getCount(); i++)
			static_cast<Button *>(*_buttons.elementAt(i))->onMouseMove(&mouse);
	} else {
		_advanced.hide();
	}
}

bool OptionsBar::requestQuit() {
	g_engine->getApp()->requestClose(false, false);
	return true;
}

RCBarPopper::RCBarPopper() : _statusState(0), _rcBar(nullptr), _status(nullptr), _timer(nullptr), _statusLayer(nullptr) {
	ClassInfo::registerObject("RCBarPopper", this);
	g_engine->setRCBarPopper(this);
	_timer = new Timer();
	_timer->getNotify()->setTarget(getHandle());
	_timer->getNotify()->setCode(-113);
	_timer->setPeriod(3500);
}

RCBarPopper::RCBarPopper(int dynamicCtor) : EventHandler(dynamicCtor), GNotifyTarget(dynamicCtor), _statusState(0), _rcBar(nullptr), _status(nullptr), _timer(nullptr), _statusLayer(nullptr) {
	ClassInfo::registerObject("RCBarPopper", this);
}

RCBarPopper::~RCBarPopper() {
	ClassInfo::unregisterObject("RCBarPopper", this);
	g_engine->setRCBarPopper(nullptr);

	Timer *timer = _timer;

	_timer = nullptr;

	if (timer)
		timer->destroy();

	delete _status;
	delete _rcBar;
}

ClassInfo *RCBarPopper::initClassInfo() {
	static const char *const parents[] = {"EventHandler", "GNotifyTarget"};

	return new ClassInfo("RCBarPopper", 2, 48, 200, reinterpret_cast<CreateInstanceFunction>(&RCBarPopper::createInstance), reinterpret_cast<PersistCallbackFunction>(&RCBarPopper::serializeFieldsCallback), reinterpret_cast<PersistStaticsFunction>(&RCBarPopper::serializeStatics), 2, parents);
}

void *RCBarPopper::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "RCBarPopper", kInstanceKindHeap);
}

void RCBarPopper::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

RCBarPopper *RCBarPopper::createInstance() {
	return new RCBarPopper(0);
}

void RCBarPopper::serializeFieldsCallback(RCBarPopper *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void RCBarPopper::serializeFields(Persist *persist, int version) {
	const uint32 defaultZero = 0;

	SRepRttiBase *specBlock = _spec.getBlock();
	persist->persistInstanceReference("mSpec", (void **)&specBlock, ClassInfo::findByName("SRepRttiBase"));
	_spec.setBlock(specBlock);
	Persist::persistValue(persist, "mStatusState", &_statusState, &defaultZero);
	persist->persistInstanceReference("mpRCBar", (void **)&_rcBar, ClassInfo::findByName("RCBar"));
	persist->persistInstanceReference("mpStatus", (void **)&_status, ClassInfo::findByName("FadingTextControl"));
	persist->persistInstanceReference("mpTimer", (void **)&_timer, ClassInfo::findByName("Timer"));
	persist->persistInstanceReference("mStatusLayer", (void **)&_statusLayer, ClassInfo::findByName("Layer"));
}

void RCBarPopper::serializeStatics(Persist *persist) {
	RCBarPopper *popper = g_engine->getRCBarPopper();

	persist->persistInstanceReference("mpCurrentRCBarPopper", (void **)&popper, ClassInfo::findByName("RCBarPopper"));
	g_engine->setRCBarPopper(popper);
}

RCBar *RCBarPopper::getRCBar() {
	return _rcBar;
}

void RCBarPopper::createRCBar(const Point *point) {
	if (!_spec.get())
		_spec.reset(new RCBarData());

	RCBar *created = new RCBar(_spec, point);

	delete _rcBar;
	_rcBar = created;
}

void RCBarPopper::destroyRCBar() {
	if (_rcBar) {
		delete _rcBar;
		_rcBar = nullptr;
	}
}

void RCBarPopper::showStatusText() {
	App *app = g_engine->getApp();
	int topLayer = app->getLayerMgr()->getTopLayerIndex();
	bool show;

	if (g_engine->isChineseBuild())
		show = (topLayer == 15 || topLayer == 16) && !_status;
	else
		show = (topLayer != 4 || g_engine->isDemo()) && topLayer != 12;

	if (show) {
		if (_status)
			removeStatusText();

		int score = app->getScoreMgr()->getGameScore();
		int maxScore = app->getScoreMgr()->getMaxGameScore();
		Common::String scoreText = Common::String::format(g_engine->getMappedString("", "ScoreText", true).c_str(), score, maxScore);
		Common::String dayKey = Common::String("day") + Gk3Engine::timeblockToCode(app->getStageMgr()->getCurrentTime());
		Common::String locationKey = Common::String("loc_") + Gk3Engine::locationToCode(app->getStageMgr()->getCurrentLocation());
		Common::String text = g_engine->getMappedString("", locationKey.c_str(), true) + ", " + g_engine->getMappedString("", dayKey.c_str(), true) + ", " + scoreText;
		FadingTextControl *created = new FadingTextControl();

		delete _status;
		_status = created;
		_status->setFontByName("f_status_fade");
		_status->setText(text.c_str());

		Point position(5, 5);

		_status->setPosition(&position);
		_statusLayer = InterfaceMgr::getTopOrPendingLayer();
		_statusLayer->addChildFirst(_status, true);
		_status->setVisible(true);
		_statusState = 1;

		RCBar *rcBar = getInstance()->getRCBar();
		if (rcBar)
			rcBar->updateStatusTexts();
	}
}

void RCBarPopper::removeStatusText() {
	if (_status) {
		_statusLayer->removeChild(_status);
		_status->hide();
		delete _status;
		_status = nullptr;
		_statusState = 0;
	}
}

void RCBarPopper::onEnable(int time) {
	_isActive = true;

	Notify notify(getHandle(), -114);

	g_engine->postNotify(&notify);
}

void RCBarPopper::onDisable(int time) {
	_isActive = false;
	destroyRCBar();
	removeStatusText();
	_timer->stop();
}

int RCBarPopper::onRightClick(const Point *point, int buttons) {
	createRCBar(point);
	return 1;
}

int RCBarPopper::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	if (point->y > 16) {
		if (_statusState == 1) {
			_timer->setParentToDefaultTimeSource();
			_timer->start();
			_statusState = 2;
		}
	} else {
		if (_statusState == 0) {
			showStatusText();
			return 0;
		}

		if (_statusState == 2) {
			_timer->stop();
			_statusState = 1;
		} else if (_statusState == 3) {
			if (_status)
				_status->stopFade();

			removeStatusText();
			showStatusText();
			_statusState = 1;
		}
	}

	return 0;
}

void RCBarPopper::onNotifyTarget(int id) {
	switch (id) {
	case -115: {
		if (!_spec.get()) {
			warning("RCBarPopper::onNotifyTarget(): no right click bar data");
			break;
		}

		const Common::String &text = g_engine->getApp()->getCamera()->isCinematicsEnabled() ? _spec->cinematicEnable : _spec->cinematicDisable;
		ModalMessageLayer *modal = g_engine->getModalMessageLayer();

		modal->setMessage(text);
		modal->setType(0);
		modal->buildLayout();
		g_engine->getApp()->getLayerMgr()->push(11, 0);
		break;
	}
	case -114:
		showStatusText();

		if (_statusState == 1) {
			_timer->setParentToDefaultTimeSource();
			_timer->start();
			_statusState = 2;
		}

		break;
	case -113:
		if (_status) {
			Notify notify(getHandle(), -112);

			_status->startFade(1000, &notify);
			_statusState = 3;
		} else {
			_statusState = 0;
		}

		break;
	case -112:
		removeStatusText();
		break;
	case -111:
		destroyRCBar();
		break;
	default:
		break;
	}
}

RCBarPopper *RCBarPopper::getInstance() {
	if (!g_engine->getRCBarPopper())
		new RCBarPopper();

	return g_engine->getRCBarPopper();
}

bool RCBarPopper::hasInstance() {
	return g_engine->getRCBarPopper() != nullptr;
}

void RCBarPopper::destroyInstance() {
	RCBarPopper *popper = g_engine->getRCBarPopper();
	if (popper)
		delete popper;

	g_engine->setRCBarPopper(nullptr);
}

ModalMessageLayer *Gk3Engine::getModalMessageLayer() const {
	return static_cast<ModalMessageLayer *>(*_app->getLayerMgr()->getLayerSlot(11, true));
}

AdvancedOptionsBar::AdvancedOptionsBar(RefPtr<RCBarData> spec) : ParentControl(), GNotifyTarget(), _sound(spec), _graphics(spec), _game(spec), _spec(spec) {
	ClassInfo::registerObject("AdvancedOptionsBar", this);

	Point origin(0, g_engine->getScreenHeight());

	setSprite(&origin, _spec->advOptBackSprite);
	_sparseRects = true;
	_buttons.setOwnsItems(true);

	Point position(_rect.left, _rect.top);

	moveTo(&position);
	addChildLast(&_sound, true);
	addChildLast(&_graphics, true);
	addChildLast(&_game, true);

	for (int i = 0; i < 3; i++) {
		ButtonSpec buttonSpec = _spec->advancedOptButtons[i];
		Button *button = new Button();

		buttonSpec.position.x += position.x;
		buttonSpec.position.y += position.y;
		button->initFromSpecHandles(&buttonSpec, this);
		button->setToolTipFromConfig((Common::String("tb_") + RCBarData::advancedOptionsBarButtonNames[i]).c_str());

		if (Gk3Engine::isDeveloperMode()) {
			button->setToolTipExtraText(RCBarData::advancedOptionsBarButtonNames[i]);
			button->invalidateToolTip();
		}

		_buttons.add(button);
		addChildLast(button, true);
	}
}

AdvancedOptionsBar::AdvancedOptionsBar(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _sound(dynamicCtor), _graphics(dynamicCtor), _game(dynamicCtor), _spec() {
	ClassInfo::registerObject("AdvancedOptionsBar", this);
}

AdvancedOptionsBar::~AdvancedOptionsBar() {
	ClassInfo::unregisterObject("AdvancedOptionsBar", this);
}

ClassInfo *AdvancedOptionsBar::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("AdvancedOptionsBar", 1, 1892, 500, reinterpret_cast<CreateInstanceFunction>(&AdvancedOptionsBar::createInstance), reinterpret_cast<PersistCallbackFunction>(&AdvancedOptionsBar::serializeFieldsCallback), nullptr, 2, parents);
}

void *AdvancedOptionsBar::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "AdvancedOptionsBar", kInstanceKindHeap);
}

void AdvancedOptionsBar::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

AdvancedOptionsBar *AdvancedOptionsBar::createInstance() {
	return new AdvancedOptionsBar(0);
}

void AdvancedOptionsBar::serializeFieldsCallback(AdvancedOptionsBar *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void AdvancedOptionsBar::serializeFields(Persist *persist, int version) {
	SRepRttiBase *specBlock = _spec.getBlock();
	persist->persistInstanceReference("mSpec", (void **)&specBlock, ClassInfo::findByName("SRepRttiBase"));
	_spec.setBlock(specBlock);
	persist->persistButtonPtrArray("mButtons", &_buttons, false);

	if (Gk3Engine::isDeveloperMode()) {
		persist->comment("member: type=%s, owner type=%s", "SoundOptionsBar", "AdvancedOptionsBar");
		persist->comment("member: type=%s, owner type=%s", "GraphicsOptionsBar", "AdvancedOptionsBar");
		persist->comment("member: type=%s, owner type=%s", "GameOptionsBar", "AdvancedOptionsBar");
	}
}

void AdvancedOptionsBar::moveTo(const Point *position) {
	ParentControl::moveTo(position);

	Point panelPosition(_rect.left, _rect.top + g_engine->getSpriteSize(getSpriteHandle())->y);

	_sound.moveTo(&panelPosition);
	_graphics.moveTo(&panelPosition);
	_game.moveTo(&panelPosition);
}

void AdvancedOptionsBar::show() {
	setVisible(true);

	Control *bar = RCBarPopper::getInstance()->getRCBar();
	Point size(bar->getRect().right - bar->getRect().left, _rect.bottom - _rect.top + (bar->getRect().bottom - bar->getRect().top));

	bar->setSize(&size);
}

void AdvancedOptionsBar::hide() {
	setVisible(false);

	Control *bar = RCBarPopper::getInstance()->getRCBar();
	Point size(bar->getRect().right - bar->getRect().left, bar->getRect().bottom - bar->getRect().top - (_rect.bottom - _rect.top));

	bar->setSize(&size);

	if (_sound.isVisible())
		_sound.hide();

	if (_graphics.isVisible())
		_graphics.hide();

	if (_game.isVisible())
		_game.hide();
}

void AdvancedOptionsBar::onNotifyTarget(int code) {
	if (code == 0)
		toggleSoundPanel();
	else if (code == 1)
		toggleGraphicsPanel();
	else if (code == 2)
		toggleGamePanel();
}

void AdvancedOptionsBar::moveButtonsToMouse() {
	Point mouse;

	GMouse::instance();
	g_engine->getMousePosition(&mouse);

	for (int32 i = 0; i < _buttons.getCount(); i++)
		static_cast<Button *>(*_buttons.elementAt(i))->onMouseMove(&mouse);
}

void AdvancedOptionsBar::toggleSoundPanel() {
	if (_graphics.isVisible())
		_graphics.hide();

	if (_game.isVisible())
		_game.hide();

	if (_sound.isVisible()) {
		_sound.hide();
	} else {
		_sound.updateSliders();
		_sound.show();
		moveButtonsToMouse();
	}
}

void AdvancedOptionsBar::toggleGraphicsPanel() {
	if (_sound.isVisible())
		_sound.hide();

	if (_game.isVisible())
		_game.hide();

	if (_graphics.isVisible()) {
		_graphics.hide();
	} else {
		_graphics.show();
		moveButtonsToMouse();
	}
}

void AdvancedOptionsBar::toggleGamePanel() {
	if (_sound.isVisible())
		_sound.hide();

	if (_graphics.isVisible())
		_graphics.hide();

	if (_game.isVisible()) {
		_game.hide();
	} else {
		_game.show();
		moveButtonsToMouse();
	}
}

AdvancedGraphicsOptionsBar::AdvancedGraphicsOptionsBar(RefPtr<RCBarData> spec) : ParentControl(), GNotifyTarget(), _spec(spec), _mipMap(nullptr), _interpolation(nullptr), _triLinear(nullptr), _selectionBox(nullptr) {
	ClassInfo::registerObject("AdvancedGraphicsOptionsBar", this);

	Point origin(0, g_engine->getScreenHeight());

	setSprite(&origin, _spec->advGraphOptBackSprite);
	_buttons.setOwnsItems(true);

	Point barPosition(_rect.left, _rect.top);

	addChildLast(&_lodSliderKnob, true);
	_lodSliderKnob.setCursor(g_engine->getApp()->getCursorMgr()->getSpec("c_zoom", 0));
	_lodSliderKnob.setSprite(&origin, _spec->optSliderSprite);

	Point knobPosition(barPosition.x + _spec->detailSliderMin.x, barPosition.y + _spec->detailSliderMin.y);

	_lodSliderKnob.moveTo(&knobPosition);
	_lodSliderKnob.setVisible(true);
	_lockedDragUtil.setControl(this);
	_lockedDragUtil.setUseMouseSmoothing(false);

	for (int i = 0; i < 5; i++) {
		ButtonSpec buttonSpec = _spec->advGraphOptButtons[i];
		Button *button = nullptr;

		if (buttonSpec.notifyCode >= 0 && buttonSpec.notifyCode <= 1) {
			button = new Button();
		} else if (buttonSpec.notifyCode == 2) {
			_mipMap = new ToggleButton(false);
			button = _mipMap;
		} else if (buttonSpec.notifyCode == 3) {
			_interpolation = new ToggleButton(false);
			button = _interpolation;
		} else if (buttonSpec.notifyCode == 4) {
			_triLinear = new ToggleButton(false);
			button = _triLinear;
		}

		buttonSpec.position.x += barPosition.x;
		buttonSpec.position.y += barPosition.y;
		button->initFromSpecHandles(&buttonSpec, this);
		button->setToolTipFromConfig((Common::String("tb_") + RCBarData::advancedGraphicsOptionsBarButtonNames[i]).c_str());

		if (Gk3Engine::isDeveloperMode()) {
			button->setToolTipExtraText(RCBarData::advancedGraphicsOptionsBarButtonNames[i]);
			button->invalidateToolTip();
		}

		_buttons.add(button);
		addChildLast(button, true);
	}

	HwDeviceInfo *deviceInfo = g_engine->getHwDeviceInfo();
	Point mipPosition(barPosition.x + _spec->advGraphOptMipMapTextPos.x, barPosition.y + _spec->advGraphOptMipMapTextPos.y);
	SpriteControl *mipText;

	if (deviceInfo && deviceInfo->caps.mipMappingSupported) {
		mipText = new SpriteControl(&mipPosition, _spec->advGraphOptMipMapEnabled);

		if (g_engine->getRegistry()->getMipMapping())
			_mipMap->toggle();
	} else {
		mipText = new SpriteControl(&mipPosition, _spec->advGraphOptMipMapDisabled);
		_mipMap->setActive(false);
	}

	_textSprites.push_back(mipText);
	mipText->setVisible(true);
	addChildLast(mipText, true);

	Point filteringPosition(barPosition.x + _spec->advGraphOptFilteringTextPos.x, barPosition.y + _spec->advGraphOptFilteringTextPos.y);
	SpriteControl *filteringText;

	if (deviceInfo && deviceInfo->caps.trilinearFilteringSupported) {
		filteringText = new SpriteControl(&filteringPosition, _spec->advGraphOptFilteringEnabled);

		if (g_engine->getRegistry()->getTrilinearFiltering())
			_triLinear->toggle();
	} else {
		filteringText = new SpriteControl(&filteringPosition, _spec->advGraphOptFilteringDisabled);
		_triLinear->setActive(false);
	}

	_textSprites.push_back(filteringText);
	filteringText->setVisible(true);
	addChildLast(filteringText, true);

	Point interpolationPosition(barPosition.x + _spec->advGraphOptInterpolationTextPos.x, barPosition.y + _spec->advGraphOptInterpolationTextPos.y);
	SpriteControl *interpolationText = new SpriteControl(&interpolationPosition, _spec->advGraphOptInterpolationEnabled);

	_textSprites.push_back(interpolationText);
	interpolationText->setVisible(true);
	addChildLast(interpolationText, true);

	Point lodPosition(barPosition.x + _spec->advGraphOptLODTextPos.x, barPosition.y + _spec->advGraphOptLODTextPos.y);
	SpriteControl *lodText = new SpriteControl(&lodPosition, _spec->advGraphOptLODEnabled);

	_textSprites.push_back(lodText);
	lodText->setVisible(true);
	addChildLast(lodText, true);
	addChildLast(&_qualityText, true);
	_qualityText.setFont(g_engine->getFontMgr()->getFont("f_arial_t8"));

	Registry *registry = g_engine->getRegistry();
	Button *qualityButton = static_cast<Button *>(*_buttons.elementAt(0));
	Rect qualityRect(barPosition.x + _spec->advGraphOptQualBoxPos.x, qualityButton->getRect().top, qualityButton->getRect().left, barPosition.y + _spec->advGraphOptQualBoxPos.y);
	int quality = registry->getSurfaceQuality();
	if (quality == 0)
		_qualityText.setText(Gk3Engine::getExeString(0x5A3E).c_str());
	else if (quality == 1)
		_qualityText.setText(Gk3Engine::getExeString(0x5A3F).c_str());
	else if (quality == 2)
		_qualityText.setText(Gk3Engine::getExeString(0x5A40).c_str());

	_qualityText.setRect(&qualityRect);
	_qualityText.setCentered(true, 1);
	_qualityText.setVisible(true);

	if (registry->getInterpolation())
		_interpolation->toggle();

	addChildLast(&_lightingText, true);
	_lightingText.setFont(g_engine->getFontMgr()->getFont("f_arial_t8"));

	Button *lightingButton = static_cast<Button *>(*_buttons.elementAt(1));
	Rect lightingRect(barPosition.x + _spec->advGraphOptLightingBoxPos.x, lightingButton->getRect().top, lightingButton->getRect().left, barPosition.y + _spec->advGraphOptLightingBoxPos.y);

	if (registry->getModelShadeMode() == 5)
		_lightingText.setText(Gk3Engine::getExeString(0x5A43).c_str());
	else if (registry->getSceneShadeMode() == 4)
		_lightingText.setText(Gk3Engine::getExeString(0x5A42).c_str());
	else
		_lightingText.setText(Gk3Engine::getExeString(0x5A41).c_str());

	_lightingText.setRect(&lightingRect);
	_lightingText.setCentered(true, 1);
	_lightingText.setVisible(true);
	updateLodSlider();
}

AdvancedGraphicsOptionsBar::AdvancedGraphicsOptionsBar(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _spec(), _lodSliderKnob(dynamicCtor), _lockedDragUtil(dynamicCtor), _qualityText(dynamicCtor), _lightingText(dynamicCtor), _mipMap(nullptr), _interpolation(nullptr), _triLinear(nullptr), _selectionBox(nullptr) {
	ClassInfo::registerObject("AdvancedGraphicsOptionsBar", this);
}

AdvancedGraphicsOptionsBar::~AdvancedGraphicsOptionsBar() {
	ClassInfo::unregisterObject("AdvancedGraphicsOptionsBar", this);
	removeChild(&_qualityText);
	removeChild(&_lodSliderKnob);
	removeChild(&_lightingText);

	if (_selectionBox) {
		InterfaceMgr::getTopOrPendingLayer()->removeChild(_selectionBox);
		delete _selectionBox;
	}

	for (uint32 i = 0; i < _textSprites.size(); i++)
		delete _textSprites[i];

	_textSprites.clear();
}

ClassInfo *AdvancedGraphicsOptionsBar::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("AdvancedGraphicsOptionsBar", 3, 568, 500, reinterpret_cast<CreateInstanceFunction>(&AdvancedGraphicsOptionsBar::createInstance), reinterpret_cast<PersistCallbackFunction>(&AdvancedGraphicsOptionsBar::serializeFieldsCallback), nullptr, 2, parents);
}

void *AdvancedGraphicsOptionsBar::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "AdvancedGraphicsOptionsBar", kInstanceKindHeap);
}

void AdvancedGraphicsOptionsBar::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

AdvancedGraphicsOptionsBar *AdvancedGraphicsOptionsBar::createInstance() {
	return new AdvancedGraphicsOptionsBar(0);
}

void AdvancedGraphicsOptionsBar::serializeFieldsCallback(AdvancedGraphicsOptionsBar *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void AdvancedGraphicsOptionsBar::serializeFields(Persist *persist, int version) {
	SRepRttiBase *specBlock = _spec.getBlock();
	persist->persistInstanceReference("mSpec", (void **)&specBlock, ClassInfo::findByName("SRepRttiBase"));
	_spec.setBlock(specBlock);
	persist->persistButtonPtrArray("mButtons", &_buttons, false);
	persist->persistInstanceReference("mpMipMap", (void **)&_mipMap, ClassInfo::findByName("ToggleButton"));
	persist->persistInstanceReference("mpInterpolation", (void **)&_interpolation, ClassInfo::findByName("ToggleButton"));
	persist->persistInstanceReference("mpTriLinear", (void **)&_triLinear, ClassInfo::findByName("ToggleButton"));
	persist->persistPointerDeque("mTextSprites", &_textSprites, false, "SpriteControl");

	if (Gk3Engine::isDeveloperMode()) {
		persist->comment("member: type=%s, owner type=%s", "SpriteControl", "AdvancedGraphicsOptionsBar");
		persist->comment("member: type=%s, owner type=%s", "LockedDragUtil", "AdvancedGraphicsOptionsBar");
	}

	persist->persistInstanceReference("mpSelectionBox", (void **)&_selectionBox, ClassInfo::findByName("SelectionDisplayBox"));

	if (Gk3Engine::isDeveloperMode()) {
		persist->comment("member: type=%s, owner type=%s", "TextControl", "AdvancedGraphicsOptionsBar");
		persist->comment("member: type=%s, owner type=%s", "TextControl", "AdvancedGraphicsOptionsBar");
	}
}

void AdvancedGraphicsOptionsBar::closeSelectionBox() {
	InterfaceMgr::getTopOrPendingLayer()->removeChild(_selectionBox);
	delete _selectionBox;
	_selectionBox = nullptr;
}

void AdvancedGraphicsOptionsBar::show() {
	setVisible(true);

	Control *bar = RCBarPopper::getInstance()->getRCBar();
	Point size(bar->getRect().right - bar->getRect().left, _rect.bottom - _rect.top + (bar->getRect().bottom - bar->getRect().top));

	bar->setSize(&size);
}

void AdvancedGraphicsOptionsBar::hide() {
	setVisible(false);

	Control *bar = RCBarPopper::getInstance()->getRCBar();
	Point size(bar->getRect().right - bar->getRect().left, bar->getRect().bottom - bar->getRect().top - (_rect.bottom - _rect.top));

	bar->setSize(&size);
}

int32 AdvancedGraphicsOptionsBar::valueToLogPercent(float value) {
	return (int32)((log((double)value) - log(1.0)) / kLodSliderScale * 100.0);
}

void AdvancedGraphicsOptionsBar::updateLodSlider() {
	setSliderPercent(valueToLogPercent(g_engine->getRenderOptions()->getLodScale()));
}

int AdvancedGraphicsOptionsBar::dragLodSlider(int deltaX) {
	int percent = setSliderPosition(deltaX + _lodSliderKnob.getRect().left);

	g_engine->getRenderOptions()->setLodScale((float)Gk3Engine::logPercentToValue(percent));
	g_engine->getRegistry()->setLod(percent);
	return percent;
}

int AdvancedGraphicsOptionsBar::setSliderPosition(int x) {
	int left = _rect.left + _spec->detailSliderMin.x;
	int right = _rect.left + _spec->detailSliderMax.x;
	Point position(x, _lodSliderKnob.getRect().top);

	if (x >= left) {
		if (x > right)
			position.x = right;
	} else {
		position.x = left;
	}

	_lodSliderKnob.moveTo(&position);

	if (right == left) {
		warning("AdvancedGraphicsOptionsBar::setSliderPosition(): the slider has no range");
		return 0;
	}

	return 100 * (position.x - left) / (right - left);
}

int AdvancedGraphicsOptionsBar::setSliderPercent(int percent) {
	return setSliderPosition(percent * (_spec->detailSliderMax.x - _spec->detailSliderMin.x) / 100 + _spec->detailSliderMin.x + _rect.left);
}

int AdvancedGraphicsOptionsBar::onLeftClick(const Point *point, int buttons) {
	int result = forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick);
	if (!result)
		return _lodSliderKnob.containsPoint(point);

	return result;
}

void AdvancedGraphicsOptionsBar::onEvent(int id) {
	_lockedDragUtil.onCaptureLost(id);
}

int AdvancedGraphicsOptionsBar::onDragBegin(const Point *point, const Point *delta, int buttons) {
	int result = forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDragBegin);
	if (!result && _lodSliderKnob.containsPoint(delta)) {
		RCBarPopper::getInstance()->getRCBar()->hideMouseTrap();
		_lockedDragUtil.start();
		return 1;
	}

	return result;
}

int AdvancedGraphicsOptionsBar::onDrag(const Point *point, const Point *delta, int buttons) {
	if (!_lockedDragUtil.hasCapture())
		return forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDrag);

	dragLodSlider(delta->x);
	return 1;
}

int AdvancedGraphicsOptionsBar::onDragEnd(const Point *point, int buttons) {
	if (!_lockedDragUtil.hasCapture())
		return forwardPointButtonsEvent(point, buttons, &EventHandler::onDragEnd);

	_lockedDragUtil.stop(false);
	RCBarPopper::getInstance()->getRCBar()->showMouseTrap();
	GMouse::instance();

	const Rect &knob = _lodSliderKnob.getRect();
	Point mouse((knob.left + knob.right) / 2, (knob.top + knob.bottom) / 2);

	g_engine->setMousePosition(&mouse);
	return 1;
}

void AdvancedGraphicsOptionsBar::onDisable(int time) {
	_isActive = false;
	_lockedDragUtil.stop(false);
}

void AdvancedGraphicsOptionsBar::update(uint32 now) {
	_lockedDragUtil.recenterMouse(now);
}

void AdvancedGraphicsOptionsBar::onNotifyTarget(int code) {
	Registry *registry = g_engine->getRegistry();
	GRenderOptions *renderOptions = g_engine->getRenderOptions();
	Generics *generics = g_engine->getApp()->getGenerics();

	switch (code) {
	case 0:
		toggleQualityPopup();
		return;
	case 1:
		toggleLightingPopup();
		return;
	case 2:
		onMipMappingToggled();
		return;
	case 3:
		onInterpolationToggled();
		return;
	case 4:
		onFilteringToggled();
		return;
	case 100:
	case 101:
	case 102: {
		int quality = code - 100;
		if (registry->getSurfaceQuality() != quality) {
			Rect textRect = _qualityText.getRect();

			generics->setSurfaceQuality(quality);
			_qualityText.setText(Gk3Engine::getExeString(0x5A3E + quality).c_str());
			_qualityText.setRect(&textRect);
			_qualityText.setCentered(true, 1);
		}

		break;
	}
	case 103:
		if (registry->getSceneShadeMode() != 3) {
			Rect textRect = _lightingText.getRect();

			_lightingText.setText(Gk3Engine::getExeString(0x5A41).c_str());
			_lightingText.setRect(&textRect);
			_lightingText.setCentered(true, 1);
			renderOptions->setModelShadeMode(3);
			registry->setModelShadeMode(3);
			renderOptions->setSceneShadeMode(3);
			registry->setSceneShadeMode(3);
		}

		break;
	case 104:
		if (registry->getSceneShadeMode() != 4 || registry->getModelShadeMode() != 3) {
			Rect textRect = _lightingText.getRect();

			_lightingText.setText(Gk3Engine::getExeString(0x5A42).c_str());
			_lightingText.setRect(&textRect);
			_lightingText.setCentered(true, 1);
			renderOptions->setModelShadeMode(3);
			registry->setModelShadeMode(3);
			renderOptions->setSceneShadeMode(4);
			registry->setSceneShadeMode(4);
		}

		break;
	case 105:
		if (registry->getModelShadeMode() != 5) {
			Rect textRect = _lightingText.getRect();

			_lightingText.setText(Gk3Engine::getExeString(0x5A43).c_str());
			_lightingText.setRect(&textRect);
			_lightingText.setCentered(true, 1);
			renderOptions->setModelShadeMode(5);
			registry->setModelShadeMode(5);
			renderOptions->setSceneShadeMode(4);
			registry->setSceneShadeMode(4);
		}

		break;
	case 106:
		break;
	default:
		return;
	}

	closeSelectionBox();
}

void AdvancedGraphicsOptionsBar::toggleQualityPopup() {
	if (_selectionBox) {
		closeSelectionBox();
		return;
	}

	Notify abortNotify(static_cast<GNotifyTarget *>(this), 106);

	_selectionBox = new SelectionDisplayBox(_rect.left + _spec->advGraphOptQualBoxPos.x, _rect.top + _spec->advGraphOptQualBoxPos.y, _spec->advGraphOptQualBoxSize.x, _spec->advGraphOptQualBoxSize.y, &abortNotify);

	for (int i = 0; i < 3; i++) {
		TextNotifyEntry entry;

		entry.text = Gk3Engine::getExeString(0x5A3E + i);
		entry.notify = Notify(static_cast<GNotifyTarget *>(this), 100 + i);
		_selectionBox->addItem(entry);
	}

	InterfaceMgr::getTopOrPendingLayer()->addChildFirst(_selectionBox, true);
	_selectionBox->setVisible(true);
}

void AdvancedGraphicsOptionsBar::toggleLightingPopup() {
	if (_selectionBox) {
		closeSelectionBox();
		return;
	}

	Notify abortNotify(static_cast<GNotifyTarget *>(this), 106);

	_selectionBox = new SelectionDisplayBox(_rect.left + _spec->advGraphOptLightingBoxPos.x, _rect.top + _spec->advGraphOptLightingBoxPos.y, _spec->advGraphOptLightingBoxSize.x, _spec->advGraphOptLightingBoxSize.y, &abortNotify);

	for (int i = 0; i < 3; i++) {
		TextNotifyEntry entry;

		entry.text = Gk3Engine::getExeString(0x5A41 + i);
		entry.notify = Notify(static_cast<GNotifyTarget *>(this), 103 + i);
		_selectionBox->addItem(entry);
	}

	InterfaceMgr::getTopOrPendingLayer()->addChildFirst(_selectionBox, true);
	_selectionBox->setVisible(true);
}

void AdvancedGraphicsOptionsBar::onMipMappingToggled() {
	bool value = !_mipMap->isDown();

	g_engine->getRegistry()->setMipMapping(value);

	if (value)
		g_engine->setEngineFlags(g_engine->getEngineFlags() & ~0x10000u);
	else
		g_engine->setEngineFlags(g_engine->getEngineFlags() | 0x10000u);

	if (g_engine->getCurrentScene())
		g_engine->getCurrentScene()->invalidateViewport();
	else
		warning("AdvancedGraphicsOptionsBar::onMipMappingToggled(): no current scene");
}

void AdvancedGraphicsOptionsBar::onInterpolationToggled() {
	bool value = !_interpolation->isDown();

	g_engine->getApp()->getGenerics()->setInterpolationEnabled(value);
	g_engine->getRegistry()->setInterpolation(value);
}

void AdvancedGraphicsOptionsBar::onFilteringToggled() {
	bool value = !_triLinear->isDown();
	GRenderOptions *renderOptions = g_engine->getRenderOptions();

	g_engine->getRegistry()->setTrilinearFiltering(value);

	if (value)
		renderOptions->setFlags(renderOptions->getFlags() | 1);
	else
		renderOptions->setFlags(renderOptions->getFlags() & ~1u);

	if (g_engine->getCurrentScene())
		g_engine->getCurrentScene()->invalidateViewport();
	else
		warning("AdvancedGraphicsOptionsBar::onFilteringToggled(): no current scene");
}

CameraBar::CameraBar(RefPtr<RCBarData> spec) : ParentControl(), GNotifyTarget(), _spec(spec), _numCameras(0) {
	ClassInfo::registerObject("CameraBar", this);

	Point origin(0, g_engine->getScreenHeight());

	setSprite(&origin, _spec->camBackSprite);

	for (int i = 0; i < kCameraBarThumbnailCount; i++) {
		int32 offsetY = i / kCameraBarColumns * _spec->camOffset.y + _rect.top;
		int32 offsetX = i % kCameraBarColumns * _spec->camOffset.x + _rect.left;
		Rect rect(_spec->camRect.left + offsetX, _spec->camRect.top + offsetY, _spec->camRect.right + offsetX, _spec->camRect.bottom + offsetY);
		Notify notify(static_cast<GNotifyTarget *>(this), i);

		_thumbs[i] = new Thumbnail(&rect, &notify);
		addChildLast(_thumbs[i], true);
		_thumbs[i]->setMode(3);
		_thumbs[i]->setAntialiasScale(2, 2);
		_thumbs[i]->setRenderOptions(0xFFFF);
		_thumbs[i]->markDirty();
	}

	_numCameras = getAvailableAngleCount();
}

CameraBar::CameraBar(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _spec(), _numCameras(0) {
	ClassInfo::registerObject("CameraBar", this);

	for (int i = 0; i < kCameraBarThumbnailCount; i++)
		_thumbs[i] = nullptr;
}

CameraBar::~CameraBar() {
	ClassInfo::unregisterObject("CameraBar", this);

	for (int i = 0; i < kCameraBarThumbnailCount; i++)
		delete _thumbs[i];
}

ClassInfo *CameraBar::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("CameraBar", 2, 288, 500, reinterpret_cast<CreateInstanceFunction>(&CameraBar::createInstance), reinterpret_cast<PersistCallbackFunction>(&CameraBar::serializeFieldsCallback), nullptr, 2, parents);
}

void *CameraBar::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "CameraBar", kInstanceKindHeap);
}

void CameraBar::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

CameraBar *CameraBar::createInstance() {
	return new CameraBar(0);
}

void CameraBar::serializeFieldsCallback(CameraBar *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void CameraBar::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	SRepRttiBase *specBlock = _spec.getBlock();
	persist->persistInstanceReference("mSpec", (void **)&specBlock, ClassInfo::findByName("SRepRttiBase"));
	_spec.setBlock(specBlock);
	persist->persistPtrArray("mThumbs", _thumbs, _thumbs + kCameraBarThumbnailCount, 0);
	persist->serializeStringVector("mCameraAngles", &_cameraAngles, 1);
	Persist::persistValue(persist, "mNumCameras", &_numCameras, &defaultZero);
}

void CameraBar::draw(int surface, const RectList *clip) {
	WaitCursor *waitCursor = nullptr;

	if (_thumbs[0]->getNeedsRender() && _numCameras > 0)
		waitCursor = new WaitCursor();

	ParentControl::draw(surface, clip);
	delete waitCursor;
}

int32 CameraBar::getAvailableAngleCount() {
	if (g_engine->getApp()->getLayerMgr()->getTopLayerIndex() != kCameraBarLayerIndex)
		return 0;

	int32 count = g_engine->getApp()->getCameraAngleMgr()->getAngleNamesByType(&_cameraAngles, 1, false);
	if (count >= kCameraBarMaxAngles)
		return kCameraBarMaxAngles;

	return count;
}

void CameraBar::refreshThumbnails() {
	CameraAngle angle;

	for (int i = 0; i < kCameraBarThumbnailCount; i++) {
		Thumbnail *thumbnail = _thumbs[i];

		if (i >= _numCameras + 1) {
			if (thumbnail->isVisible())
				thumbnail->hide();
		} else {
			if (i == 0) {
				Scene *scene = g_engine->getCurrentScene();
				if (!scene || !scene->getEgo()) {
					warning("CameraBar::refreshThumbnails(): no scene or ego");
				} else {
					const char *name = scene->getEgo()->getWalkerMgr()->getCharacterData()->modelName.c_str();
					ModelObject *model = scene->getSceneData()->getModelFromName(name);

					model->fillInspectCameraAngle(&angle);
					thumbnail->getCameraAngle()->copySpecFrom(&angle);
					thumbnail->markDirty();
				}
			} else {
				CameraAngle *source = g_engine->getApp()->getCameraAngleMgr()->getAngle(_cameraAngles[i - 1].c_str());

				thumbnail->getCameraAngle()->copySpecFrom(source);
				thumbnail->markDirty();
			}

			if (!thumbnail->isVisible())
				thumbnail->setVisible(true);
		}
	}
}

void CameraBar::onNotifyTarget(int code) {
	if (code) {
		g_engine->getApp()->getCameraAngleMgr()->cutTo(_cameraAngles[code - 1].c_str(), false, false);
	} else {
		Scene *scene = g_engine->getCurrentScene();
		if (!scene || !scene->getEgo()) {
			warning("CameraBar::onNotifyTarget(): no scene or ego");
			return;
		}

		CameraAngle angle;
		const char *name = scene->getEgo()->getWalkerMgr()->getCharacterData()->modelName.c_str();
		ModelObject *model = scene->getSceneData()->getModelFromName(name);
		Vec3 position;

		model->fillInspectCameraAngle(&angle);
		angle.spec.getPosition(&position.x);

		if (g_engine->isChineseBuild() || g_engine->getApp()->getCamera()->isPathInBounds(&position.x))
			g_engine->getApp()->getCamera()->cutTo(&angle, false, false);
	}
}

} // End of namespace Gk3
