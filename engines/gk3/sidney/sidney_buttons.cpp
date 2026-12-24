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
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_buttons.h"
#include "gk3/sidney/widgets.h"
#include "gk3/sound/sound.h"

namespace Gk3 {

SidneyButtonSpec::SidneyButtonSpec() : origin(0, 0), font("sid_pdn_10_ul"), fontOn("sid_pdn_10_l"), sideSprite("s_but_side"), middleSprite("s_but_stretch"), sideSpriteOn("s_but_side_l"), middleSpriteOn("s_but_stretch_l"), width(-1), shortcutKey(0), center(true), enabled(true), visible(true), commandId(0) {
}

bool SidneyButtonSpec::persist(Persist *persist, const char *name) {
	const int32 defaultZero = 0;
	const bool defaultFalse = false;

	persist->beginObject(name);

	bool result = Persist::persistPointWithDefault(persist, "mOrigin", &origin.x);

	if (!Persist::persistString(persist, "mText", &text))
		result = false;

	if (!Persist::persistString(persist, "mFont", &font))
		result = false;

	if (!Persist::persistString(persist, "mFontOn", &fontOn))
		result = false;

	if (!Persist::persistString(persist, "mSideSprite", &sideSprite))
		result = false;

	if (!Persist::persistString(persist, "mMiddleSprite", &middleSprite))
		result = false;

	if (!Persist::persistString(persist, "mSideSpriteOn", &sideSpriteOn))
		result = false;

	if (!Persist::persistString(persist, "mMiddleSpriteOn", &middleSpriteOn))
		result = false;

	if (!Persist::persistString(persist, "mClickSound", &clickSound))
		result = false;

	if (!Persist::persistString(persist, "mCursor", &cursor))
		result = false;

	if (!Persist::persistValue(persist, "mWidth", &width, &defaultZero))
		result = false;

	if (!Persist::persistValue(persist, "mShortcutKey", &shortcutKey, &defaultZero))
		result = false;

	if (!Persist::persistBool(persist, "mCenter", &center, &defaultFalse))
		result = false;

	if (!Persist::persistBool(persist, "mEnabled", &enabled, &defaultFalse))
		result = false;

	if (!Persist::persistBool(persist, "mVisible", &visible, &defaultFalse))
		result = false;

	if (!Persist::persistValue(persist, "mCommandID", &commandId, &defaultZero))
		result = false;

	persist->endObject();
	return result;
}

SidneyButton::SidneyButton() : Button(), _sideSprite(0), _middleSprite(0), _sideSpriteOn(0), _middleSpriteOn(0), _menu(nullptr), _width(0), _height(0), _textWidth(0), _center(false), _font(nullptr), _fontOn(nullptr) {
	ClassInfo::registerObject("SidneyButton", this);
}

SidneyButton::SidneyButton(int dynamicCtor) : Button(dynamicCtor), _sideSprite(0), _middleSprite(0), _sideSpriteOn(0), _middleSpriteOn(0), _menu(nullptr), _width(0), _height(0), _textWidth(0), _center(false), _font(nullptr), _fontOn(nullptr) {
	ClassInfo::registerObject("SidneyButton", this);
}

SidneyButton::~SidneyButton() {
	ClassInfo::unregisterObject("SidneyButton", this);
	_localSpriteDisabled.release();
	_localSpriteOff.release();
	_localSpriteOn.release();
}

ClassInfo *SidneyButton::initClassInfo() {
	static const char *const parents[] = {"Button"};

	return new ClassInfo("SidneyButton", 2, 228, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyButton::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyButton::serializeFieldsCallback), nullptr, 1, parents);
}

void *SidneyButton::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyButton", kInstanceKindHeap);
}

void SidneyButton::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyButton *SidneyButton::createInstance() {
	return new SidneyButton(0);
}

void SidneyButton::serializeFieldsCallback(SidneyButton *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyButton::serializeFields(Persist *persist, int version) {
	const int defaultSpriteHandle = 0;
	const int32 defaultZero = 0;
	const bool defaultFalse = false;

	persist->persistSpriteHandle("mSideSprite", &_sideSprite, &defaultSpriteHandle);
	persist->persistSpriteHandle("mMiddleSprite", &_middleSprite, &defaultSpriteHandle);
	persist->persistSpriteHandle("mSideSpriteOn", &_sideSpriteOn, &defaultSpriteHandle);
	persist->persistSpriteHandle("mMiddleSpriteOn", &_middleSpriteOn, &defaultSpriteHandle);
	_localSpriteOn.persist(persist, "mLocalSpriteOn");
	_localSpriteOff.persist(persist, "mLocalSpriteOff");
	_localSpriteDisabled.persist(persist, "mLocalSpriteDisabled");
	persist->persistInstanceReference("mMenu", (void **)&_menu, ClassInfo::findByName("SidneyMenu"));
	Persist::persistValue(persist, "mWidth", &_width);
	Persist::persistValue(persist, "mHeight", &_height);
	Persist::persistValue(persist, "mTextWidth", &_textWidth, &defaultZero);
	Persist::persistBool(persist, "mCenter", &_center, &defaultFalse);
	Persist::persistString(persist, "mText", &_text);
	Gk3Engine::persistFont(persist, "mFont", &_font);
	Gk3Engine::persistFont(persist, "mFontOn", &_fontOn);

	if (!persist->isSaving() && _localSpriteOff.getHandle()) {
		renderSprite(&_localSpriteOff, 0);
		renderSprite(&_localSpriteOn, 1);
		renderSprite(&_localSpriteDisabled, 2);
	}
}

void SidneyButton::createSprites(bool applyToButton) {
	Point size;
	Point *measured = measure(&size);
	int32 width = measured->x;
	int32 height = measured->y;

	_localSpriteOff.create("SpriteButtonOff", width, height, 0);
	_localSpriteOn.create("SpriteButtonOn", width, height, 0);
	_localSpriteDisabled.create("SpriteButtonDisabled", width, height, 0);
	renderSprite(&_localSpriteOff, 0);
	renderSprite(&_localSpriteOn, 1);
	renderSprite(&_localSpriteDisabled, 2);

	if (applyToButton) {
		_downSprite = _localSpriteOn.getHandle();
		_hoverSprite = _localSpriteOn.getHandle();
		_disabledSprite = _localSpriteDisabled.getHandle();
		_upSprite = _localSpriteOff.getHandle();
		updateSprite();
	}
}

void SidneyButton::releaseResources() {
	Button::releaseResources();

	if (_localSpriteOff.getHandle()) {
		_localSpriteOff.assign(0);
		_localSpriteOn.assign(0);
		_localSpriteDisabled.assign(0);
		_upSprite = 0;
		_downSprite = 0;
		_hoverSprite = 0;
		_disabledSprite = 0;
	}
}

void SidneyButton::init(const SidneyButtonSpec *spec, GNotifyTarget *target) {
	Notify notify;
	const Notify *notifyPointer = nullptr;

	if (target) {
		notify = Notify(target, spec->commandId);
		notifyPointer = &notify;
	}

	_text = spec->text;
	_font = g_engine->getFontMgr()->getFont(spec->font.c_str());
	_fontOn = g_engine->getFontMgr()->getFont(spec->fontOn.c_str());
	_sideSprite = g_engine->getSprite(spec->sideSprite.c_str(), 0, 0);
	_middleSprite = g_engine->getSprite(spec->middleSprite.c_str(), 0, 0);
	_sideSpriteOn = g_engine->getSprite(spec->sideSpriteOn.c_str(), 0, 0);
	_middleSpriteOn = g_engine->getSprite(spec->middleSpriteOn.c_str(), 0, 0);

	if (spec->width > 0)
		_width = spec->width;
	else
		_width = -1;

	_height = -1;
	_center = spec->center;
	createSprites(false);

	Common::String builtSound;
	const char *sound = nullptr;

	if (!Gk3Engine::stringsEqualIgnoreCase(spec->clickSound.c_str(), "-1")) {
		if (!spec->clickSound.empty()) {
			sound = spec->clickSound.c_str();
		} else {
			int32 digit = 1 - (int32)((double)g_engine->getRandomValue() * 0.000030518509 * -5.0);

			builtSound = "SidButton" + Common::String::format("%d", digit);
			sound = builtSound.c_str();
		}
	}

	CursorSpec *cursorSpec = g_engine->getApp()->getCursorMgr()->getSpec(spec->cursor.c_str(), 0);

	Button::init(&spec->origin, _localSpriteOff.getHandle(), _localSpriteOn.getHandle(), _localSpriteOn.getHandle(), _localSpriteDisabled.getHandle(), sound, cursorSpec, notifyPointer);

	if (spec->visible != _visible)
		setVisible(spec->visible);

	setActive(spec->enabled);
	_shortcutKey = spec->shortcutKey;
}

void SidneyButton::renderSprite(GAutoSprite *sprite, int state) {
	int sideHandle;
	int middleHandle;
	Font *font;

	if (state == 1) {
		sideHandle = _sideSpriteOn;
		middleHandle = _middleSpriteOn;
		font = _fontOn;
	} else {
		sideHandle = _sideSprite;
		middleHandle = _middleSprite;

		if (state == 2)
			font = _font;
		else
			font = _fontOn;
	}

	Point size;
	Point *measured = measure(&size);
	int32 width = measured->x;
	int32 height = measured->y;
	Point position(0, 0);

	g_engine->blitSprite(sprite->getHandle(), sideHandle, &position, nullptr, nullptr);
	position.x = width - 1;
	position.y = 0;
	g_engine->blitSprite(sprite->getHandle(), sideHandle, &position, nullptr, nullptr);

	for (int32 x = 1; x < width - 1; x++) {
		position.x = x;
		position.y = 0;
		g_engine->blitSprite(sprite->getHandle(), middleHandle, &position, nullptr, nullptr);
	}

	if (_center)
		position.x = (width - _textWidth) / 2;
	else
		position.x = 6;

	position.y = g_engine->isChineseBuild() ? 0 : 1;

	Rect clip(1, 1, width - 2, height - 2);

	if (g_engine->isChineseBuild())
		clip = Rect(1, -1, width - 2, height);

	if (!font) {
		warning("SidneyButton::renderSprite(): the button has no font");
		return;
	}

	font->drawString(sprite->getHandle(), &position, 4, _text.c_str(), -1, &clip, nullptr);
}

Point *SidneyButton::measure(Point *size) {
	Point textSize(0, 0);

	if (_fontOn)
		_fontOn->measureString(&textSize, _text.c_str(), -1);
	else
		warning("SidneyButton::measure(): the button has no font");

	_textWidth = textSize.x;

	if (_width <= 0) {
		int32 width = textSize.x + 12;

		if (width <= 80)
			width = 80;

		_width = width;
	}

	_height = g_engine->getSpriteSize(_sideSprite)->y;

	if (g_engine->isChineseBuild())
		_height += 2;

	size->x = _width;
	size->y = _height;
	return size;
}

void SidneyButton::setMenu(SidneyMenu *menu) {
	_menu = menu;
}

int SidneyButton::onMouseMove(const Point *point) {
	if (!_visible && _mode == 4)
		return 0;

	InterfaceMgr *interfaceMgr = g_engine->getInterfaceMgr();
	bool update = false;

	if (_mode == 0) {
		if (_menu) {
			interfaceMgr->releaseMouseCaptureIf(_menu);
			interfaceMgr->setMouseCapture(this);
			_mode = 1;
			update = true;
		} else if (!interfaceMgr->_mouseCaptured) {
			interfaceMgr->setMouseCapture(this);
			_mode = 1;
			update = true;
		}
	} else if (_mode == 1) {
		if (containsPoint(point)) {
			if (interfaceMgr->_mouseCaptured != this) {
				interfaceMgr->setMouseCapture(this);
				update = true;
			}
		} else {
			interfaceMgr->releaseMouseCaptureIf(this);
			_mode = 0;
			update = true;
		}
	} else if (_mode == 2) {
		if (!isPixelOpaque(point)) {
			_mode = 3;
			update = true;
		}
	} else if (_mode == 3) {
		if (isPixelOpaque(point)) {
			_mode = 2;
			update = true;
		}
	}

	if (update)
		updateSprite();

	if (_menu && !_menu->containsPoint(point)) {
		interfaceMgr->releaseMouseCaptureIf(this);
		_mode = 0;
		updateSprite();

		if (_menu->isVisible())
			_menu->hide();
	}

	return 1;
}

int SidneyButton::onLeftUp(const Point *point) {
	int result = 0;

	if (_mode == 2 || _mode == 3) {
		InterfaceMgr *interfaceMgr = g_engine->getInterfaceMgr();

		if (interfaceMgr->_mouseCaptured == this) {
			result = 1;

			if (isPixelOpaque(point)) {
				_mode = 0;
				updateSprite();
				g_engine->doFrame(0, 0, 1);
				g_system->delayMillis(60);
				_mode = 1;
				updateSprite();
				g_engine->doFrame(0, 0, 1);
				g_system->delayMillis(60);
				_mode = 0;
				updateSprite();
				g_engine->doFrame(0, 0, 1);
				g_system->delayMillis(60);
				_mode = 1;
				updateSprite();
				g_engine->doFrame(0, 0, 1);
				_mode = 0;
				g_engine->postNotify(&_notify);

				if (_menu && _menu->isVisible())
					_menu->hide();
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

void SidneyButton::click(bool animate) {
	if (animate) {
		_mode = 2;
		updateSprite();
		g_engine->doFrame(0, 0, 1);

		if (_clickSound[0])
			g_engine->getSoundMgr()->playSound2D(1, _clickSound, 100.0f, false, 1, nullptr);

		g_system->delayMillis(70);
		_mode = 0;
		updateSprite();
		g_engine->doFrame(0, 0, 1);
		g_system->delayMillis(60);
		_mode = 2;
		updateSprite();
		g_engine->doFrame(0, 0, 1);
		g_system->delayMillis(60);
		_mode = 0;
		updateSprite();
		g_engine->doFrame(0, 0, 1);
		g_system->delayMillis(60);
		_mode = 2;
		updateSprite();
		g_engine->doFrame(0, 0, 1);
		g_system->delayMillis(60);
		_mode = 0;
		updateSprite();
		g_engine->doFrame(0, 0, 1);
	}

	g_engine->postNotify(&_notify);
}

void SidneyButton::updateSprite() {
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

void SidneyButton::draw(int surface, const RectList *clip) {
	if (!_localSpriteOff.getHandle())
		createSprites(true);

	SpriteControl::draw(surface, clip);
}

} // End of namespace Gk3
