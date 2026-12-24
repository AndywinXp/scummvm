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

#include "common/system.h"

#include "gk3/gk3.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/interface/app.h"
#include "gk3/interface/button.h"
#include "gk3/interface/button_array.h"
#include "gk3/interface/button_spec.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

const char *const Button::defaultClickSound = nullptr;

Button::Button() : SpriteControl(), GNotifyTarget(), _upSprite(0), _downSprite(0), _hoverSprite(0), _disabledSprite(0), _shortcutKey(0), _notify(), _default(false), _cancel(false), _waitForSound(false), _waitMode(0), _mode(0) {
	ClassInfo::registerObject("Button", this);

	memset(_clickSound, 0, sizeof(_clickSound));
}

Button::Button(int dynamicCtor) : SpriteControl(dynamicCtor), GNotifyTarget(dynamicCtor), _upSprite(0), _downSprite(0), _hoverSprite(0), _disabledSprite(0), _shortcutKey(0), _notify(), _default(false), _cancel(false), _waitForSound(false), _waitMode(0), _mode(0) {
	ClassInfo::registerObject("Button", this);

	memset(_clickSound, 0, sizeof(_clickSound));
}

Button::~Button() {
	ClassInfo::unregisterObject("Button", this);
}

ClassInfo *Button::initClassInfo() {
	static const char *const parents[] = {"SpriteControl", "GNotifyTarget"};

	return new ClassInfo("Button", 3, 156, 500, reinterpret_cast<CreateInstanceFunction>(&Button::createInstance), reinterpret_cast<PersistCallbackFunction>(&Button::serializeFieldsCallback), nullptr, 2, parents);
}

void *Button::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Button", kInstanceKindHeap);
}

Button *Button::createInstance() {
	return new Button(0);
}

void Button::serializeFieldsCallback(Button *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Button::serializeFields(Persist *persist, int version) {
	const int defaultSpriteHandle = 0;
	const uint32 defaultZero = 0;
	const bool defaultFalse = false;

	persist->persistSpriteHandle("mUpSprite", &_upSprite, &defaultSpriteHandle);
	persist->persistSpriteHandle("mDownSprite", &_downSprite, &defaultSpriteHandle);
	persist->persistSpriteHandle("mHoverSprite", &_hoverSprite, &defaultSpriteHandle);
	persist->persistSpriteHandle("mDisabledSprite", &_disabledSprite, &defaultSpriteHandle);
	persist->persistCharBuffer("mClickSound", _clickSound, 32, false);
	Persist::persistValue(persist, "mShortcutKey", &_shortcutKey, &defaultZero);
	_notify.persistWithoutAutoSend(persist, "mNotify");
	Persist::persistBool(persist, "mDefault", &_default, &defaultFalse);
	Persist::persistBool(persist, "mCancel", &_cancel, &defaultFalse);
	Persist::persistBool(persist, "mWaitForSound", &_waitForSound, &defaultFalse);
	Persist::persistValue(persist, "mWaitMode", &_waitMode, &defaultZero);
	Persist::persistValue(persist, "mMode", &_mode, &defaultZero);
}

void Button::init(const Point *position, int upSprite, int downSprite, int hoverSprite, int disabledSprite, const char *clickSound, CursorSpec *cursor, const Notify *notify) {
	const char *sound = clickSound;
	if (!sound)
		sound = defaultClickSound;

	SpriteControl::setSprite(position, upSprite);
	_upSprite = upSprite;
	_downSprite = downSprite;
	_hoverSprite = hoverSprite;
	_disabledSprite = disabledSprite;

	if (!sound)
		sound = "";

	uint8 soundLength;

	GResource::copyResourceName(_clickSound, &soundLength, sound);
	_clickSound[31] = soundLength;

	CursorSpec *spec = cursor;
	if (!spec)
		spec = g_engine->getApp()->getCursorMgr()->getSpec("c_zoom", 0);

	setCursor(spec);

	if (notify) {
		_notify.setTarget(notify->getTarget());
		_notify.setCode(notify->getCode());
	}
}

void Button::initFromSpecNames(const ButtonSpec *spec, GNotifyTarget *target) {
	Notify notify;
	const Notify *notifyPointer = nullptr;

	if (target) {
		notify = Notify(target, spec->notifyCode);
		notifyPointer = &notify;
	}

	const char *sound = spec->clickSound;
	if (!sound)
		sound = defaultClickSound;

	CursorSpec *cursorSpec = nullptr;

	if (spec->cursorName)
		cursorSpec = g_engine->getApp()->getCursorMgr()->getSpec(spec->cursorName, 0);

	int disabledSprite = 0;

	if (spec->disabledName)
		disabledSprite = g_engine->getSprite(spec->disabledName, 0, 0);

	int hoverSprite = 0;

	if (spec->hoverName)
		hoverSprite = g_engine->getSprite(spec->hoverName, 0, 0);

	int downSprite = 0;

	if (spec->downName)
		downSprite = g_engine->getSprite(spec->downName, 0, 0);

	int upSprite = 0;

	if (spec->upName)
		upSprite = g_engine->getSprite(spec->upName, 0, 0);

	init(&spec->position, upSprite, downSprite, hoverSprite, disabledSprite, sound, cursorSpec, notifyPointer);

	if (spec->visible != _visible)
		setVisible(spec->visible);

	setActive(spec->active);
	_shortcutKey = spec->userData;
}

void Button::initFromSpecHandles(const ButtonSpec *spec, GNotifyTarget *target) {
	Notify notify;
	const Notify *notifyPointer = nullptr;

	if (target) {
		notify = Notify(target, spec->notifyCode);
		notifyPointer = &notify;
	}

	const char *sound = spec->clickSound;
	if (!sound)
		sound = defaultClickSound;

	init(&spec->position, spec->upSprite, spec->downSprite, spec->hoverSprite, spec->disabledSprite, sound, spec->cursor, notifyPointer);

	if (spec->visible != _visible)
		setVisible(spec->visible);

	setActive(spec->active);
	_shortcutKey = spec->userData;
}

void Button::setActive(bool active) {
	if ((_mode != 4) != active) {
		if (active) {
			_mode = 0;
			refreshHoverState();
		} else {
			_mode = 4;
			g_engine->getInterfaceMgr()->releaseMouseCaptureIf(this);
			updateSprite();
		}
	}
}

void Button::click(bool pressed) {
	bool post = true;

	if (pressed) {
		_mode = 2;
		updateSprite();
		g_engine->doFrame(0, 0, 1);

		if (_clickSound[0]) {
			const Notify *notify = nullptr;

			if (_waitForSound && _notify.getTarget()) {
				notify = &_notify;
				post = false;
			}

			g_engine->getSoundMgr()->playSound2D(1, _clickSound, 100.0f, false, 10, notify);
		}

		g_system->delayMillis(70);
		refreshHoverState();
		g_engine->doFrame(0, 0, 1);
		g_system->delayMillis(50);
	}

	if (post)
		g_engine->postNotify(&_notify);

	refreshHoverState();
}

void Button::setVisible(bool visible) {
	Control::setVisible(visible);

	if (visible)
		refreshHoverState();
}

void Button::acquireResources() {
	SpriteControl::acquireResources();

	if (_upSprite) {
		g_engine->addSpriteRef(_upSprite);
		g_engine->releaseSpriteRef(_upSprite);
	}

	if (_downSprite) {
		g_engine->addSpriteRef(_downSprite);
		g_engine->releaseSpriteRef(_downSprite);
	}

	if (_hoverSprite) {
		g_engine->addSpriteRef(_hoverSprite);
		g_engine->releaseSpriteRef(_hoverSprite);
	}

	if (_disabledSprite) {
		g_engine->addSpriteRef(_disabledSprite);
		g_engine->releaseSpriteRef(_disabledSprite);
	}
}

void Button::releaseResources() {
	if (_sprite)
		g_engine->unloadSpriteIfUnused(_sprite);

	if (_upSprite)
		g_engine->unloadSpriteIfUnused(_upSprite);

	if (_downSprite)
		g_engine->unloadSpriteIfUnused(_downSprite);

	if (_hoverSprite)
		g_engine->unloadSpriteIfUnused(_hoverSprite);

	if (_disabledSprite)
		g_engine->unloadSpriteIfUnused(_disabledSprite);
}

bool Button::isPixelOpaque(const Point *point) {
	return _mode != 4 && isSpritePixelOpaque(point, _upSprite);
}

CursorSpec *Button::getCursorAt(const Point *point) {
	if (_mode == 4 || !containsPoint(point))
		return nullptr;

	return _cursor;
}

void Button::onEnable(int value) {
	_isActive = true;
	refreshHoverState();
}

void Button::onDisable(int value) {
	_isActive = false;

	if (_mode != 4)
		_mode = 0;

	updateSprite();
}

int Button::onKeyDown(int key, int modifiers) {
	int virtualKey = UITranslator::keyCodeToVirtualKey(key);
	if (_visible && _mode != 4 && ((_default && virtualKey == 13) || (_cancel && virtualKey == 27) || (_shortcutKey != 0 && virtualKey == (int)_shortcutKey))) {
		click(true);
		return 1;
	}

	return 0;
}

int Button::onLeftDown(const Point *point) {
	int result = 0;
	bool hit = false;

	if (_visible) {
		if (g_engine->isChineseBuild())
			hit = _mode != 4 && isPixelOpaque(point);
		else
			hit = isSpritePixelOpaque(point, _upSprite);
	}

	if (hit) {
		result = 1;

		if (_mode != 4) {
			g_engine->getInterfaceMgr()->setMouseCapture(this);
			_mode = 2;
			updateSprite();

			if (_clickSound[0]) {
				Notify notify(static_cast<GNotifyTarget *>(this), 1);
				const Notify *notifyPointer = nullptr;

				if (_waitForSound) {
					_waitMode = 1;
					notifyPointer = &notify;
				}

				g_engine->getSoundMgr()->playSound2D(1, _clickSound, 100.0f, false, 10, notifyPointer);
			}
		}
	}

	return result;
}

int Button::onMouseMove(const Point *point) {
	if (!_visible && _mode == 4)
		return 0;

	InterfaceMgr *interfaceMgr = g_engine->getInterfaceMgr();

	if (_mode == 0) {
		if (!containsPoint(point))
			return 1;

		if (interfaceMgr->_mouseCaptured)
			return 1;

		interfaceMgr->setMouseCapture(this);
		_mode = 1;
		updateSprite();
		return 1;
	}

	if (_mode == 1) {
		if (!containsPoint(point)) {
			interfaceMgr->releaseMouseCaptureIf(this);
			_mode = 0;
			updateSprite();
		} else if (interfaceMgr->_mouseCaptured != this) {
			interfaceMgr->setMouseCapture(this);
			updateSprite();
		}

		return 1;
	}

	if (_mode == 2) {
		if (!isPixelOpaque(point)) {
			_mode = 3;
			updateSprite();
		}

		return 1;
	}

	if (_mode == 3 && isPixelOpaque(point)) {
		_mode = 2;
		updateSprite();
	}

	return 1;
}

int Button::onLeftUp(const Point *point) {
	int result = 0;

	if (!g_engine->isChineseBuild() && _mode == 4 && _visible && isSpritePixelOpaque(point, _upSprite))
		return 1;

	if (_mode == 2 || _mode == 3) {
		InterfaceMgr *interfaceMgr = g_engine->getInterfaceMgr();
		if (interfaceMgr->_mouseCaptured == this) {
			result = 1;

			if (isPixelOpaque(point)) {
				_mode = 1;

				if (_waitMode == 1) {
					_waitMode = 3;
				} else if (_waitMode != 3) {
					_mode = 0;
					g_engine->postNotify(&_notify);
					_waitMode = 0;
				}
			} else {
				_mode = 0;
			}

			interfaceMgr->releaseMouseCapture();
		} else {
			_mode = 0;
		}

		updateSprite();
	}

	return result;
}

int Button::onDragBegin(const Point *point, const Point *delta, int buttons) {
	return !isPixelOpaque(delta) || _mode != 4;
}

int Button::onDrag(const Point *point, const Point *delta, int buttons) {
	return 1;
}

int Button::onDragEnd(const Point *point, int buttons) {
	return 1;
}

void Button::onNotifyTarget(int code) {
	if (code == 1) {
		if (_waitMode == 1) {
			_waitMode = 2;
		} else if (_waitMode == 3) {
			g_engine->postNotify(&_notify);
			_waitMode = 0;
		}
	}
}

void Button::onEvent(int id) {
	if (!g_engine->isChineseBuild() && id == 1026 && _mode != 4) {
		_mode = 0;
		updateSprite();
	}
}

void Button::updateSprite() {
	int sprite = _upSprite;

	if (_mode == 1 || _mode == 3) {
		sprite = _hoverSprite;
	} else if (_mode == 2) {
		sprite = _downSprite;
	} else if (_mode == 4) {
		sprite = _disabledSprite;
		if (!sprite && _visible)
			hide();
	}

	if (!sprite)
		sprite = _upSprite;

	Point position(_rect.left, _rect.top);

	setSprite(&position, sprite);
}

void Button::refreshHoverState() {
	if (_mode != 4)
		_mode = 0;

	g_engine->getInterfaceMgr()->releaseMouseCaptureIf(this);

	Point position;

	g_engine->getMousePosition(&position);

	if (containsPoint(&position))
		onMouseMove(&position);
	else
		updateSprite();
}

ButtonArray::ButtonArray() : PtrArray(20) {
}

ButtonArray::~ButtonArray() {
	if (getOwnsItems())
		deleteAll();
}

void ButtonArray::deleteItem(void *item) {
	delete static_cast<Button *>(item);
}

ButtonSpec::ButtonSpec() : position(0, 0), upName(nullptr), downName(nullptr), hoverName(nullptr), disabledName(nullptr), upSprite(0), downSprite(0), hoverSprite(0), disabledSprite(0), clickSound(nullptr), cursorName(nullptr), cursor(nullptr), userData(0), active(false), visible(false), notifyCode(0) {
}

ButtonSpec::ButtonSpec(int32 x, int32 y, int upHandle, int downHandle, int hoverHandle, int disabledHandle, const char *sound, CursorSpec *cursorSpec, uint32 data, bool isActive, bool isVisible, int code)
	: position(x, y), upName(nullptr), downName(nullptr), hoverName(nullptr), disabledName(nullptr), upSprite(upHandle), downSprite(downHandle), hoverSprite(hoverHandle), disabledSprite(disabledHandle), clickSound(sound), cursorName(nullptr), cursor(cursorSpec), userData(data), active(isActive), visible(isVisible), notifyCode(code) {
}

ButtonSpec::ButtonSpec(int32 x, int32 y, const char *upSpriteName, const char *downSpriteName, const char *hoverSpriteName, const char *disabledSpriteName, const char *sound, const char *cursorSpecName, uint32 data, bool isActive, bool isVisible, int code)
	: position(x, y), upName(upSpriteName), downName(downSpriteName), hoverName(hoverSpriteName), disabledName(disabledSpriteName), upSprite(0), downSprite(0), hoverSprite(0), disabledSprite(0), clickSound(sound), cursorName(cursorSpecName), cursor(nullptr), userData(data), active(isActive), visible(isVisible), notifyCode(code) {
}

} // End of namespace Gk3
