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
#include "gk3/base/geometry_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/config/config.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/graphics/sprite.h"
#include "gk3/interface/app.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/game_help.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/load_save.h"
#include "gk3/interface/modal_message_layer.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sound/sound.h"

namespace Gk3 {

static const Point kPauseLayerOrigin(0, 0);

ModalMessageLayer::ModalMessageLayer() : Layer(g_engine->getScreenRect()), _showCursor(nullptr), _text(nullptr), _target(nullptr), _type(0) {
	ClassInfo::registerObject("ModalMessageLayer", this);

	if (Gk3Engine::isDeveloperMode())
		setLayerName("ModalMessageLayer");

	_appearance.setControl(this);
	setVisible(true);
}

ModalMessageLayer::ModalMessageLayer(int dynamicCtor) : Layer(dynamicCtor), GNotifyTarget(dynamicCtor), _showCursor(nullptr), _appearance(dynamicCtor), _text(nullptr), _target(nullptr), _type(0) {
	ClassInfo::registerObject("ModalMessageLayer", this);
}

ModalMessageLayer::~ModalMessageLayer() {
	ClassInfo::unregisterObject("ModalMessageLayer", this);

	for (uint32 i = 0; i < _buttons.size(); i++) {
		removeChild(_buttons[i]);
		delete _buttons[i];
	}

	_buttons.clear();

	if (_text) {
		removeChild(_text);
		delete _text;
		_text = nullptr;
	}

	delete _showCursor;
	_showCursor = nullptr;
}

void *ModalMessageLayer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ModalMessageLayer", kInstanceKindHeap);
}

void ModalMessageLayer::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *ModalMessageLayer::initClassInfo() {
	static const char *const parents[] = {"Layer", "GNotifyTarget"};

	return new ClassInfo("ModalMessageLayer", 1, 428, 500, reinterpret_cast<CreateInstanceFunction>(&ModalMessageLayer::createInstance), reinterpret_cast<PersistCallbackFunction>(&ModalMessageLayer::serializeFieldsCallback), nullptr, 2, parents);
}

ModalMessageLayer *ModalMessageLayer::createInstance() {
	return new ModalMessageLayer(0);
}

void ModalMessageLayer::serializeFieldsCallback(ModalMessageLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ModalMessageLayer::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mShowCursor", (void **)&_showCursor, ClassInfo::findByName("ForceShowCursor"));
	persist->persistInstanceReference("mpText", (void **)&_text, ClassInfo::findByName("Control"));
	persist->persistButtonVector("mpButtons", &_buttons, false);
	persist->comment("member: type=%s, owner type=%s", "AppearanceUtil", "ModalMessageLayer");
	persist->persistInstanceReference("mpTarget", (void **)&_target, ClassInfo::findByName("GNotifyTarget"));
	Persist::persistCurrentIndex(persist, "mType", &_type);
	Persist::persistString(persist, "mTextString", &_textString);
}

void ModalMessageLayer::setMessage(const Common::String &text) {
	_textString = text;
}

void ModalMessageLayer::onNotifyTarget(int message) {
	if (message == (int)MKTAG('M', 'S', 'N', 'O') || message == (int)MKTAG('M', 'S', 'O', 'K') || message == (int)MKTAG('M', 'S', 'Y', 'S')) {
		if (_target) {
			Notify notify(_target->getHandle(), message);

			g_engine->postNotify(&notify);
		}

		for (uint32 i = 0; i < _buttons.size(); i++) {
			removeChild(_buttons[i]);
			delete _buttons[i];
		}

		_buttons.clear();
		removeChild(_text);
		delete _text;
		_text = nullptr;
		_target = nullptr;
		popIfTopMode1();
	}
}

void ModalMessageLayer::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	_appearance.renderBox();
}

void ModalMessageLayer::draw(int surface, const RectList *clip) {
	if (_visible) {
		_appearance.draw(surface, clip);
		ParentControl::draw(surface, clip);
	}
}

void ModalMessageLayer::onEnable(int time) {
	ForceShowCursor *created = new ForceShowCursor();

	_isActive = true;
	delete _showCursor;
	_showCursor = created;
}

void ModalMessageLayer::onDisable(int time) {
	_isActive = false;
	delete _showCursor;
	_showCursor = nullptr;
}

void ModalMessageLayer::buildLayout() {
	ConfigFile config("msgbox.txt", "msgbox");
	if (!config.load(true) && Gk3Engine::isDeveloperMode())
		warning("Unable to find/load/read modal message box layout file '%s'.", "msgbox");

	Common::String horizSprite = config.getString("horizSprite", "");
	Common::String vertSprite = config.getString("vertSprite", "");
	Common::String urCornerSprite = config.getString("urCornerSprite", "");
	Common::String llCornerSprite = config.getString("llCornerSprite", "");
	Common::String lrCornerSprite = config.getString("lrCornerSprite", "");
	Common::String ulCornerSprite = config.getString("ulCornerSprite", "");

	_appearance.setBorderSprites(ulCornerSprite.c_str(), lrCornerSprite.c_str(), llCornerSprite.c_str(), urCornerSprite.c_str(), vertSprite.c_str(), horizSprite.c_str());
	_appearance.setBackground(config.getColor("backgroundColor", (uint32)0), 1.0f);

	if (_type != 0 && _type != 4) {
		warning("ModalMessageLayer::buildLayout(): unsupported message type %d", _type);
		return;
	}

	Button *button = new Button();
	Common::String upSprite;
	Common::String downSprite;
	Common::String hoverSprite;

	if (_type == 4) {
		upSprite = config.getString("yesSpriteUp", "");
		downSprite = config.getString("yesSpriteDown", "");
		hoverSprite = config.getString("yesSpriteHov", "");

		ButtonSpec spec(0, 0, upSprite.c_str(), downSprite.c_str(), hoverSprite.c_str(), nullptr, nullptr, nullptr, 0, true, false, MKTAG('M', 'S', 'Y', 'S'));

		button->initFromSpecNames(&spec, this);
	} else {
		upSprite = config.getString("okSpriteUp", "");
		downSprite = config.getString("okSpriteDown", "");
		hoverSprite = config.getString("okSpriteHov", "");

		ButtonSpec spec(0, 0, upSprite.c_str(), downSprite.c_str(), hoverSprite.c_str(), nullptr, nullptr, nullptr, 0, true, false, MKTAG('M', 'S', 'O', 'K'));

		button->initFromSpecNames(&spec, this);
	}

	addChildLast(button, true);
	_buttons.push_back(button);

	Point zero(0, 0);
	Point minSize;
	Point textOffset;

	config.getSize(&minSize.x, "minSize", &zero.x);
	config.getSize(&textOffset.x, "textOffset", &zero.x);

	Common::String fontName = config.getString("Font", "");
	Font *font = g_engine->getFontMgr()->getFont(fontName.c_str());
	int32 textWidth = minSize.x - 2 * textOffset.x;

	_text = new GameHelpText();

	Point textPosition(0, 0);

	_text->init(_textString.c_str(), &textPosition, textWidth, font);

	int32 width = _text->getRect().right - _text->getRect().left;
	int32 height = _text->getRect().bottom - _text->getRect().top;
	if (2 * height > width) {
		do {
			if (width == 0) {
				warning("ModalMessageLayer::buildLayout(): the message text has no width");
				break;
			}

			int32 growth = (int32)(((double)(2 * height) / (double)width - 1.0) * (double)width);
			if (growth < 5)
				growth = 5;

			int32 grownWidth = textWidth + growth;
			if (grownWidth > 640)
				break;

			textPosition = Point(0, 0);
			textWidth = grownWidth;
			_text->init(_textString.c_str(), &textPosition, textWidth, font);
			width = _text->getRect().right - _text->getRect().left;
			height = _text->getRect().bottom - _text->getRect().top;
		} while (2 * height > width);
	}

	_text->setVisible(true);
	addChildBefore(button, _text, true);

	int32 buttonHeight = button->getRect().bottom - button->getRect().top;
	Point size(textWidth + 2 * textOffset.x, height + buttonHeight + 2 * textOffset.y + textOffset.y);

	setSize(&size);

	Point position((g_engine->getScreenWidth() - size.x) / 2, (g_engine->getScreenHeight() - size.y) / 2);

	setPosition(&position);

	Point textTarget(textOffset.x + position.x, textOffset.y + position.y);

	_text->setPosition(&textTarget);

	Rect layerRect = _rect;

	if (_type != 0) {
		int32 buttonWidth = button->getRect().right - button->getRect().left;
		int32 third = (layerRect.right - layerRect.left) / 3;

		position.x += third - buttonWidth / 2;
		position.y = layerRect.bottom - (button->getRect().bottom - button->getRect().top) - textOffset.y;
		button->setPosition(&position);
		button->setVisible(true);

		Button *noButton = new Button();

		upSprite = config.getString("noSpriteUp", "");
		downSprite = config.getString("noSpriteDown", "");
		hoverSprite = config.getString("noSpriteHov", "");

		ButtonSpec noSpec(0, 0, upSprite.c_str(), downSprite.c_str(), hoverSprite.c_str(), nullptr, nullptr, nullptr, 0, true, false, MKTAG('M', 'S', 'N', 'O'));

		noButton->initFromSpecNames(&noSpec, this);
		position.x += third;
		position.y = layerRect.bottom - (noButton->getRect().bottom - noButton->getRect().top) - textOffset.y;
		noButton->setPosition(&position);
		noButton->setVisible(true);
		addChildLast(noButton, true);
		_buttons.push_back(noButton);
	} else {
		position.x = (g_engine->getScreenWidth() - (button->getRect().right - button->getRect().left)) / 2;
		position.y = layerRect.bottom - (button->getRect().bottom - button->getRect().top) - textOffset.y;
		button->setPosition(&position);
		button->setVisible(true);
	}
}

MouseTrap::MouseTrap(GNotifyTarget *target, const Point *position, const Point *size, Control *ignore, int trapKeys) {
	ClassInfo::registerObject("MouseTrap", this);
	_rect = Rect(position, size);
	_ignore = ignore;
	_target = target;
	_trapKeys = trapKeys;
	setCursor(g_engine->getApp()->getCursorMgr()->getSpec(nullptr, 1));
}

MouseTrap::MouseTrap(int dynamicCtor) : Control(dynamicCtor), _ignore(nullptr), _target(nullptr), _trapKeys(0) {
	ClassInfo::registerObject("MouseTrap", this);
}

MouseTrap::~MouseTrap() {
	ClassInfo::unregisterObject("MouseTrap", this);
	Control::setVisible(false);
}

void *MouseTrap::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "MouseTrap", kInstanceKindHeap);
}

void MouseTrap::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *MouseTrap::initClassInfo() {
	static const char *const parents[] = {"Control"};

	return new ClassInfo("MouseTrap", 2, 56, 500, reinterpret_cast<CreateInstanceFunction>(&MouseTrap::createInstance), reinterpret_cast<PersistCallbackFunction>(&MouseTrap::serializeFieldsCallback), nullptr, 1, parents);
}

MouseTrap *MouseTrap::createInstance() {
	return new MouseTrap(0);
}

void MouseTrap::serializeFieldsCallback(MouseTrap *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void MouseTrap::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	persist->persistInstanceReference("mIgnore", (void **)&_ignore, ClassInfo::findByName("Control"));
	persist->persistInstanceReference("mTarget", (void **)&_target, ClassInfo::findByName("GNotifyTarget"));
	Persist::persistValue(persist, "mTrapKeys", &_trapKeys, &defaultZero);
}

void MouseTrap::invalidate() {
}

int MouseTrap::onLeftDown(const Point *point) {
	return 1;
}

int MouseTrap::onMiddleDown(const Point *point) {
	return 1;
}

int MouseTrap::onRightDown(const Point *point) {
	return 1;
}

int MouseTrap::onMouseMove(const Point *point) {
	return 1;
}

int MouseTrap::onLeftUp(const Point *point) {
	if (!isInIgnoredControl(point))
		sendTrapNotify();

	return 1;
}

int MouseTrap::onMiddleUp(const Point *point) {
	if (!isInIgnoredControl(point))
		sendTrapNotify();

	return 1;
}

int MouseTrap::onRightUp(const Point *point) {
	if (!isInIgnoredControl(point))
		sendTrapNotify();

	return 1;
}

int MouseTrap::pollKeys() {
	return _trapKeys;
}

int MouseTrap::onKeyDown(int key, int modifiers) {
	if (_trapKeys)
		sendTrapNotify();

	return _trapKeys;
}

int MouseTrap::onKeyUp(int key, int modifiers) {
	return _trapKeys;
}

int MouseTrap::onChar(int key, int modifiers) {
	return _trapKeys;
}

int MouseTrap::onLeftClick(const Point *point, int buttons) {
	return 1;
}

int MouseTrap::onRightClick(const Point *point, int buttons) {
	return 1;
}

int MouseTrap::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	return 1;
}

int MouseTrap::onDragBegin(const Point *point, const Point *delta, int buttons) {
	return 1;
}

int MouseTrap::onDrag(const Point *point, const Point *delta, int buttons) {
	return 1;
}

int MouseTrap::onDragEnd(const Point *point, int buttons) {
	return 1;
}

void MouseTrap::sendTrapNotify() {
	if (!_target) {
		warning("MouseTrap::sendTrapNotify(): no notify target");
		return;
	}

	Notify notify(_target->getHandle(), MKTAG('M', 'O', 'U', 'T'));

	g_engine->postNotify(&notify);
}

bool MouseTrap::isInIgnoredControl(const Point *point) {
	return _ignore && _ignore->containsPoint(point);
}

PauseLayer::PauseLayer() : Layer(&kPauseLayerOrigin, g_engine->getSprite("paused", 0, 0)), _hideCursor(nullptr) {
	ClassInfo::registerObject("PauseLayer", this);

	if (Gk3Engine::isDeveloperMode())
		setLayerName("PauseLayer");

	centerIn(g_engine->getScreenRect());
	setVisible(true);
}

PauseLayer::PauseLayer(int dynamicCtor) : Layer(dynamicCtor), _hideCursor(nullptr) {
	ClassInfo::registerObject("PauseLayer", this);
}

PauseLayer::~PauseLayer() {
	ClassInfo::unregisterObject("PauseLayer", this);
	delete _hideCursor;
	_hideCursor = nullptr;
}

void *PauseLayer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "PauseLayer", kInstanceKindHeap);
}

void PauseLayer::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *PauseLayer::initClassInfo() {
	static const char *const parents[] = {"Layer"};

	return new ClassInfo("PauseLayer", 1, 328, 500, reinterpret_cast<CreateInstanceFunction>(&PauseLayer::createInstance), reinterpret_cast<PersistCallbackFunction>(&PauseLayer::serializeFieldsCallback), nullptr, 1, parents);
}

PauseLayer *PauseLayer::createInstance() {
	return new PauseLayer(0);
}

void PauseLayer::serializeFieldsCallback(PauseLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void PauseLayer::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mHideCursor", (void **)&_hideCursor, ClassInfo::findByName("HideCursor"));
}

int PauseLayer::onKeyDown(int key, int modifiers) {
	return forwardKeyEvent(key, modifiers, &EventHandler::onKeyDown);
}

void PauseLayer::onEnable(int time) {
	_isActive = true;
	_hideCursor = new HideCursor(true);
}

void PauseLayer::onDisable(int time) {
	_isActive = false;
	delete _hideCursor;
	_hideCursor = nullptr;
}

PauseCookie::PauseCookie() : GPauseCookie(false) {
	ClassInfo::registerObject("PauseCookie", this);
}

PauseCookie::PauseCookie(int dynamicCtor) : GPauseCookie(dynamicCtor) {
	ClassInfo::registerObject("PauseCookie", this);
}

PauseCookie::~PauseCookie() {
	ClassInfo::unregisterObject("PauseCookie", this);
}

void *PauseCookie::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "PauseCookie", kInstanceKindHeap);
}

void PauseCookie::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *PauseCookie::initClassInfo() {
	static const char *const parents[] = {"GPauseCookie"};

	return new ClassInfo("PauseCookie", 1, 44, 500, reinterpret_cast<CreateInstanceFunction>(&PauseCookie::createInstance), nullptr, nullptr, 1, parents);
}

PauseCookie *PauseCookie::createInstance() {
	return new PauseCookie(0);
}

bool PauseCookie::shouldPause(int soundHandle) {
	GSoundMgr *soundMgr = g_engine->getSoundMgr();
	if (!soundMgr) {
		warning("PauseCookie::shouldPause(): there is no sound manager");
		return false;
	}

	int channel = soundMgr->getSoundChannel(soundHandle);
	if (channel == 1) {
		LayerMgr *layerMgr = g_engine->getApp() ? g_engine->getApp()->getLayerMgr() : nullptr;
		if (!layerMgr) {
			warning("PauseCookie::shouldPause(): there is no layer manager");
			return false;
		}

		if (layerMgr->getTopLayerIndex() != 15)
			return false;
	} else if (channel == 4 || channel == 2) {
		return false;
	}

	return !soundMgr->isSoundActive(soundHandle);
}

PrivateBottomLayer::PrivateBottomLayer() : Layer(g_engine->getScreenRect()) {
	ClassInfo::registerObject("PrivateBottomLayer", this);

	if (Gk3Engine::isDeveloperMode())
		setLayerName("PrivateBottomLayer");

	enable();
	setVisible(true);
}

PrivateBottomLayer::PrivateBottomLayer(int dynamicCtor) : Layer(dynamicCtor) {
	ClassInfo::registerObject("PrivateBottomLayer", this);
}

PrivateBottomLayer::~PrivateBottomLayer() {
	ClassInfo::unregisterObject("PrivateBottomLayer", this);
}

void *PrivateBottomLayer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "PrivateBottomLayer", kInstanceKindHeap);
}

void PrivateBottomLayer::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *PrivateBottomLayer::initClassInfo() {
	static const char *const parents[] = {"Layer"};

	return new ClassInfo("PrivateBottomLayer", 1, 324, 500, reinterpret_cast<CreateInstanceFunction>(&PrivateBottomLayer::createInstance), nullptr, nullptr, 1, parents);
}

PrivateBottomLayer *PrivateBottomLayer::createInstance() {
	return new PrivateBottomLayer(0);
}

void PrivateBottomLayer::draw(int surface, const RectList *clip) {
	for (uint32 i = 0; i < clip->getCount(); i++) {
		Rect rect = clip->getRect(i);

		g_engine->fillSpriteRectFactor(surface, 0, &rect, 1.0f);
	}
}

void PrivateBottomLayer::drawBorders(int surface, const RectList *clip) {
	draw(surface, clip);
}

void PrivateBottomLayer::onSlot61(int value) {
}

ProgressScreen::ProgressScreen() : _lastFillWidth(-1), _sliderSprite(0), _sliderSourceRect(0, 0, 100, 10), _sliderDestRect(0, 0, 0, 0), _stretchSlider(true) {
}

ProgressScreen::~ProgressScreen() {
	if (_sliderSprite)
		g_engine->releaseSpriteRef(_sliderSprite);
}

void ProgressScreen::setProgress(float progress) {
	if (!_sliderSprite)
		return;

	if (!_composedSprite.getHandle()) {
		warning("ProgressScreen::setProgress(): the screen is not shown");
		return;
	}

	double scaled = (double)(_sliderDestRect.right - _sliderDestRect.left) * progress + 0.5;
	if (!(scaled > -9.2e18 && scaled < 9.2e18)) {
		warning("ProgressScreen::setProgress(): progress %f out of range", progress);
		return;
	}

	Rect destRect = _sliderDestRect;

	destRect.right = (int32)(destRect.left + (int64)scaled);

	int32 fillWidth = destRect.right - destRect.left;
	if (_lastFillWidth != fillWidth) {
		_lastFillWidth = fillWidth;

		GSprite *slider = g_engine->getSpriteObject(_sliderSprite);
		GSprite *composed = g_engine->getSpriteObject(_composedSprite.getHandle());

		if (_stretchSlider) {
			composed->stretchBlit(slider, &destRect, &_sliderSourceRect);
		} else {
			Point destPosition(destRect.left, destRect.top);

			_sliderSourceRect.right = destRect.right + _sliderSourceRect.left - destRect.left;
			composed->blit(slider, &destPosition, &_sliderSourceRect, nullptr);
		}

		Rect shifted;

		_boxRect.offsetBy(&shifted, g_engine->getWindowOrigin());

		Point secondaryPosition(shifted.left, shifted.top);
		Point primaryPosition(_boxRect.left, _boxRect.top);

		g_engine->blitSprite(g_engine->getSecondarySprite(), _composedSprite.getHandle(), &secondaryPosition, nullptr, nullptr);
		g_engine->blitSprite(g_engine->getPrimarySprite(), _composedSprite.getHandle(), &primaryPosition, nullptr, nullptr);
		g_engine->presentUiNow();
	}
}

void ProgressScreen::setSlider(int handle, const Rect *rect) {
	if (_sliderSprite)
		g_engine->releaseSpriteRef(_sliderSprite);

	_lastFillWidth = -1;
	_sliderSprite = handle;
	g_engine->addSpriteRef(handle);
	_sliderDestRect = *rect;

	const Point *size = g_engine->getSpriteSize(_sliderSprite);
	int32 spriteWidth = size->x;
	int32 destWidth = _sliderDestRect.right - _sliderDestRect.left;
	int32 spriteHeight = size->y;
	int32 destHeight = _sliderDestRect.bottom - _sliderDestRect.top;

	if (spriteWidth < destWidth || spriteHeight < destHeight) {
		_stretchSlider = true;
		_sliderSourceRect = Rect(0, 0, spriteWidth, spriteHeight);
	} else {
		int32 left = (int32)((double)g_engine->getRandomValue() * 0.000030518509 * (double)(spriteWidth - destWidth + 1));
		int32 top = (int32)((double)g_engine->getRandomValue() * 0.000030518509 * (double)(spriteHeight - destHeight + 1));

		_stretchSlider = false;
		_sliderSourceRect = Rect(left, top, left + destWidth, top + destHeight);
	}
}

} // End of namespace Gk3
