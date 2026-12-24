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
#include "gk3/base/notify_targets.h"
#include "gk3/events/events.h"
#include "gk3/interface/app.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/plates.h"
#include "gk3/interface/thumbnail.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

static const int32 kTitleBarTextOffsetY = 1;
static const int32 kTitleBarCloseButtonOffsetX = 2;

SpriteControl::SpriteControl() : Control(), _sprite(0), _useBlitFx(false) {
	ClassInfo::registerObject("SpriteControl", this);
}

SpriteControl::SpriteControl(const Rect *rect) : Control(rect), _sprite(0), _useBlitFx(false) {
	ClassInfo::registerObject("SpriteControl", this);
}

SpriteControl::SpriteControl(const Point *position, int sprite) : Control(), _sprite(0), _useBlitFx(false) {
	ClassInfo::registerObject("SpriteControl", this);
	setSprite(position, sprite);
}

SpriteControl::SpriteControl(const SpriteControl &other) : Control(other), _sprite(other._sprite), _blitFx(other._blitFx), _useBlitFx(other._useBlitFx) {
	ClassInfo::registerObject("SpriteControl", this);
}

SpriteControl::SpriteControl(int dynamicCtor) : Control(dynamicCtor), _sprite(0), _useBlitFx(false) {
	ClassInfo::registerObject("SpriteControl", this);
}

SpriteControl::~SpriteControl() {
	ClassInfo::unregisterObject("SpriteControl", this);
}

void *SpriteControl::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SpriteControl", kInstanceKindHeap);
}

void SpriteControl::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *SpriteControl::initClassInfo() {
	static const char *const parents[] = {"Control"};

	return new ClassInfo("SpriteControl", 1, 72, 500, reinterpret_cast<CreateInstanceFunction>(&SpriteControl::createInstance), reinterpret_cast<PersistCallbackFunction>(&SpriteControl::serializeFieldsCallback), nullptr, 1, parents);
}

SpriteControl *SpriteControl::createInstance() {
	return new SpriteControl(0);
}

void SpriteControl::serializeFieldsCallback(SpriteControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SpriteControl::serializeFields(Persist *persist, int version) {
	const int defaultSpriteHandle = 0;
	const BlitFx defaultBlitFx;
	const bool defaultFalse = false;

	persist->persistSpriteHandle("mSprite", &_sprite, &defaultSpriteHandle);
	Persist::persistBlitFx(persist, "mBlitFx", &_blitFx, &defaultBlitFx);
	Persist::persistBool(persist, "mUseBlitFx", &_useBlitFx, &defaultFalse);
}

void SpriteControl::acquireResources() {
	if (_sprite) {
		g_engine->addSpriteRef(_sprite);
		g_engine->releaseSpriteRef(_sprite);
	}
}

void SpriteControl::releaseResources() {
	if (_sprite)
		g_engine->unloadSpriteIfUnused(_sprite);
}

void SpriteControl::draw(int surface, const RectList *clip) {
	if (_visible && _sprite) {
		Point position(_rect.left, _rect.top);

		g_engine->blitSpriteClipped(surface, _sprite, &position, nullptr, clip, _useBlitFx ? &_blitFx : nullptr);
	}
}

void SpriteControl::setSprite(const Point *position, int sprite) {
	if (_sprite == sprite) {
		moveTo(position);
		return;
	}

	_sprite = sprite;

	const Point *size = g_engine->getSpriteSize(sprite);
	Rect oldRect = _rect;
	Rect rect(position->x, position->y, position->x + size->x, position->y + size->y);

	setRect(&rect);

	if (oldRect.left == rect.left && oldRect.top == rect.top && oldRect.right == rect.right && oldRect.bottom == rect.bottom)
		refresh();
}

int SpriteControl::getSpriteHandle() const {
	return _sprite;
}

bool SpriteControl::isPixelOpaque(const Point *point) {
	return isSpritePixelOpaque(point, _sprite);
}

void SpriteControl::clearSprite() {
	if (_sprite) {
		_sprite = 0;
		refresh();
	}
}

bool SpriteControl::isSpritePixelOpaque(const Point *point, int sprite) {
	if (!_visible)
		return false;

	Point local(point->x - _rect.left, point->y - _rect.top);
	return g_engine->isSpritePixelOpaque(sprite, &local);
}

Thumbnail::Thumbnail(const Rect *rect, const Notify *notify) : SpriteViewport(rect) {
	ClassInfo::registerObject("Thumbnail", this);
	_notify.setTarget(0);
	_notify.setCode(0);

	if (notify) {
		_notify.setTarget(notify->getTarget());
		_notify.setCode(notify->getCode());
	}
}

Thumbnail::Thumbnail(int dynamicCtor) : SpriteViewport(dynamicCtor) {
	ClassInfo::registerObject("Thumbnail", this);
	_notify.setTarget(0);
	_notify.setCode(0);
}

Thumbnail::~Thumbnail() {
	ClassInfo::unregisterObject("Thumbnail", this);
}

void *Thumbnail::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Thumbnail", kInstanceKindHeap);
}

void Thumbnail::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *Thumbnail::initClassInfo() {
	static const char *const parents[] = {"SpriteViewport"};

	return new ClassInfo("Thumbnail", 1, 140, 500, reinterpret_cast<CreateInstanceFunction>(&Thumbnail::createInstance), reinterpret_cast<PersistCallbackFunction>(&Thumbnail::serializeFieldsCallback), nullptr, 1, parents);
}

Thumbnail *Thumbnail::createInstance() {
	return new Thumbnail(0);
}

void Thumbnail::serializeFieldsCallback(Thumbnail *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Thumbnail::serializeFields(Persist *persist, int version) {
	_notify.persistWithoutAutoSend(persist, "mNotify");
}

void Thumbnail::setVisible(bool visible) {
	Control::setVisible(visible);
	markDirty();
}

void Thumbnail::onEnable(int time) {
	_isActive = true;
	markDirty();
}

int Thumbnail::onLeftClick(const Point *point, int buttons) {
	g_engine->postNotify(&_notify);
	return 1;
}

ToggleButton::ToggleButton(bool startToggled) : Button(), _down(true) {
	ClassInfo::registerObject("ToggleButton", this);

	if (startToggled)
		toggle();
}

ToggleButton::ToggleButton(int dynamicCtor) : Button(dynamicCtor), _down(false) {
	ClassInfo::registerObject("ToggleButton", this);
}

ToggleButton::~ToggleButton() {
	ClassInfo::unregisterObject("ToggleButton", this);
}

void *ToggleButton::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ToggleButton", kInstanceKindHeap);
}

void ToggleButton::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *ToggleButton::initClassInfo() {
	static const char *const parents[] = {"Button"};

	return new ClassInfo("ToggleButton", 1, 160, 500, reinterpret_cast<CreateInstanceFunction>(&ToggleButton::createInstance), reinterpret_cast<PersistCallbackFunction>(&ToggleButton::serializeFieldsCallback), nullptr, 1, parents);
}

ToggleButton *ToggleButton::createInstance() {
	return new ToggleButton(0);
}

void ToggleButton::serializeFieldsCallback(ToggleButton *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ToggleButton::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	Persist::persistBool(persist, "mDown", &_down, &defaultFalse);
}

int ToggleButton::onLeftUp(const Point *point) {
	if (_mode == 2 || _mode == 3)
		toggle();

	return Button::onLeftUp(point);
}

void ToggleButton::toggle() {
	int downSprite = _downSprite;
	bool wasUp = !_down;

	_downSprite = _upSprite;
	_upSprite = downSprite;
	_down = wasUp;
}

StackedHookControl::StackedHookControl(const Rect *rect) : HookControl(rect) {
	ClassInfo::registerObject("StackedHookControl", this);
}

StackedHookControl::StackedHookControl(int dynamicCtor) : HookControl(dynamicCtor) {
	ClassInfo::registerObject("StackedHookControl", this);
}

StackedHookControl::~StackedHookControl() {
	ClassInfo::unregisterObject("StackedHookControl", this);
}

void *StackedHookControl::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "StackedHookControl", kInstanceKindHeap);
}

void StackedHookControl::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *StackedHookControl::initClassInfo() {
	static const char *const parents[] = {"HookControl"};

	return new ClassInfo("StackedHookControl", 1, 128, 500, reinterpret_cast<CreateInstanceFunction>(&StackedHookControl::createInstance), reinterpret_cast<PersistCallbackFunction>(&StackedHookControl::serializeFieldsCallback), nullptr, 1, parents);
}

StackedHookControl *StackedHookControl::createInstance() {
	return new StackedHookControl(0);
}

void StackedHookControl::serializeFieldsCallback(StackedHookControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void StackedHookControl::serializeFields(Persist *persist, int version) {
	persist->persistPointerDeque("mHookStack", &_hookStack, false, "Control");
}

void StackedHookControl::pushHook(Control *hook) {
	if (_hookStack.size())
		disableTop();

	setHook(hook, true);
	_hookStack.push_back(hook);
	enableTop();
}

void StackedHookControl::popHook() {
	if (_hookStack.empty()) {
		warning("StackedHookControl::popHook(): the hook stack is empty");
		return;
	}

	disableTop();
	_hookStack.pop_back();

	if (!_hookStack.size()) {
		clearHook();
		return;
	}

	setHook(_hookStack.back(), true);
	enableTop();
}

void StackedHookControl::dispatchEvent(const RefPtr<InterfaceEvent> &event) {
	InterfaceEvent *action = event.get();
	if (action && action->getId() > 1124) {
		for (uint32 i = 0; i + 1 < _hookStack.size(); i++)
			_hookStack[i]->dispatchEvent(event);
	}

	HookControl::dispatchEvent(event);
}

void StackedHookControl::enableTop() {
	if (_isActive) {
		if (_hookStack.empty()) {
			warning("StackedHookControl::enableTop(): the hook stack is empty");
			return;
		}

		_hookStack.back()->enable();
	}
}

void StackedHookControl::disableTop() {
	if (_hookStack.empty()) {
		warning("StackedHookControl::disableTop(): the hook stack is empty");
		return;
	}

	_hookStack.back()->disable();
}

TitleBar::TitleBar() : ParentControl(), GNotifyTarget(), _parentControl(nullptr), _target(nullptr), _background(0, 1.0f) {
	ClassInfo::registerObject("TitleBar", this);
}

TitleBar::TitleBar(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _parentControl(nullptr), _target(nullptr), _background(dynamicCtor), _closeButton(dynamicCtor), _caption(dynamicCtor) {
	ClassInfo::registerObject("TitleBar", this);
}

TitleBar::~TitleBar() {
	ClassInfo::unregisterObject("TitleBar", this);
}

void *TitleBar::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "TitleBar", kInstanceKindHeap);
}

void TitleBar::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *TitleBar::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("TitleBar", 1, 596, 500, reinterpret_cast<CreateInstanceFunction>(&TitleBar::createInstance), reinterpret_cast<PersistCallbackFunction>(&TitleBar::serializeFieldsCallback), nullptr, 2, parents);
}

TitleBar *TitleBar::createInstance() {
	return new TitleBar(0);
}

void TitleBar::serializeFieldsCallback(TitleBar *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void TitleBar::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("parentControl", (void **)&_parentControl, ClassInfo::findByName("Control"));
	persist->persistInstanceReference("mpTarget", (void **)&_target, ClassInfo::findByName("GNotifyTarget"));

	if (Gk3Engine::isDeveloperMode()) {
		persist->comment("member: type=%s, owner type=%s", "ColorControl", "TitleBar");
		persist->comment("member: type=%s, owner type=%s", "Button", "TitleBar");
		persist->comment("member: type=%s, owner type=%s", "TextBox", "TitleBar");
	}
}

void TitleBar::init(const char *text, const Rect *rect, Font *font, Control *owner, int closeMessage, GNotifyTarget *target) {
	_parentControl = owner;
	_target = target;
	setRect(rect);
	_caption.setup(text, rect, font);

	Point captionPosition(rect->left, rect->top + kTitleBarTextOffsetY);

	_caption.moveTo(&captionPosition);
	addChildFirst(&_caption, true);
	_caption.setVisible(true);

	ButtonSpec spec(rect->left, rect->top, "closewin_up", "closewin_down", "closewin_hover", nullptr, nullptr, nullptr, 0, true, true, closeMessage);

	_closeButton.initFromSpecNames(&spec, this);
	addChildLast(&_closeButton, true);

	int32 difference = _rect.bottom - _rect.top - (_closeButton.getRect().bottom - _closeButton.getRect().top);
	Point closePosition(kTitleBarCloseButtonOffsetX + _rect.left, _rect.top + difference / 2);

	_closeButton.moveTo(&closePosition);

	if (!_closeButton.isVisible())
		_closeButton.setVisible(true);

	setVisible(true);
}

void TitleBar::onNotifyTarget(int code) {
	if (code) {
		if (!_target) {
			warning("TitleBar::onNotifyTarget(): no notify target");
			return;
		}

		Notify notify(_target, code);

		g_engine->postNotify(&notify);
	} else if (_parentControl) {
		_parentControl->hide();
	}
}

void TitleBar::setText(const char *text) {
	_caption.setText(text);
	_caption.invalidate();
}

WaitCursor::WaitCursor() {
	g_engine->pauseTime();

	if (Gk3Engine::hasInterfaceMgr())
		g_engine->getApp()->getInterfaceMgr()->_cursor->pushWait();
}

WaitCursor::~WaitCursor() {
	if (Gk3Engine::hasInterfaceMgr())
		g_engine->getApp()->getInterfaceMgr()->_cursor->popWait();

	g_engine->resumeTime();
}

} // End of namespace Gk3
