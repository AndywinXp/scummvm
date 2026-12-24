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
#include "gk3/base/geometry_types.h"
#include "gk3/config/config.h"
#include "gk3/events/events.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/graphics/mouse_painter.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/plates.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const int kDebugFlagShowDebugToolTips = 17;
static const int32 kScreenMargin = 5;
static const Rect kInitialRect(0, 0, 10, 10);

ToolTipSpec::ToolTipSpec() : _font(nullptr), _debugFont(nullptr) {
	ClassInfo::registerObject("ToolTipSpec", this);
}

ToolTipSpec::ToolTipSpec(const ToolTipSpec &other) : _font(other._font), _text(other._text), _debugFont(other._debugFont), _extraText(other._extraText) {
	ClassInfo::registerObject("ToolTipSpec", this);
}

ToolTipSpec::ToolTipSpec(int dynamicCtor) : _font(nullptr), _debugFont(nullptr) {
	ClassInfo::registerObject("ToolTipSpec", this);
}

ToolTipSpec::~ToolTipSpec() {
	ClassInfo::unregisterObject("ToolTipSpec", this);
}

ClassInfo *ToolTipSpec::initClassInfo() {
	return new ClassInfo("ToolTipSpec", 2, 40, 500, reinterpret_cast<CreateInstanceFunction>(&ToolTipSpec::createInstance), reinterpret_cast<PersistCallbackFunction>(&ToolTipSpec::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *ToolTipSpec::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ToolTipSpec", kInstanceKindHeap);
}

void ToolTipSpec::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ToolTipSpec &ToolTipSpec::operator=(const ToolTipSpec &other) {
	_font = other._font;
	_text = other._text;
	_debugFont = other._debugFont;
	_extraText = other._extraText;
	return *this;
}

ToolTipSpec *ToolTipSpec::createInstance() {
	return new ToolTipSpec(0);
}

void ToolTipSpec::serializeFieldsCallback(ToolTipSpec *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ToolTipSpec::serializeFields(Persist *persist, int version) {
	Gk3Engine::persistFont(persist, "mFont", &_font);
	Persist::persistString(persist, "mText", &_text);

	if (Gk3Engine::isDeveloperMode()) {
		Gk3Engine::persistFont(persist, "mDebugFont", &_debugFont);
		Persist::persistString(persist, "mDebugText", &_extraText);
	}
}

void ToolTipSpec::clear() {
	_font = nullptr;
	_text.clear();
	_debugFont = nullptr;
	_extraText.clear();
}

bool ToolTipSpec::hasSameFontAndText(const ToolTipSpec *other) const {
	if (_font != other->_font)
		return false;

	return Gk3Engine::stringsEqual(_text.c_str(), other->_text.c_str(), Gk3Engine::kNoStringLimit);
}

bool ToolTipSpec::hasText() const {
	if (_text.empty())
		return !_extraText.empty();

	return true;
}

ToolTip::ToolTip() : BackgroundControl(&kInitialRect), GNotifyTarget(), _font(nullptr), _borderColor(0), _textBorder(0, 0, 0, 0), _enabled(true), _lastMouse(0, 0), _appliedSpec(nullptr), _quick(false), _debugFont(nullptr) {
	ClassInfo::registerObject("ToolTip", this);

	initTimerNotifies();
	loadDefaultSpec(false);
}

ToolTip::ToolTip(int dynamicCtor) : BackgroundControl(dynamicCtor), GNotifyTarget(dynamicCtor), _quickShowTimer(dynamicCtor), _showTimer(dynamicCtor), _hideTimer(dynamicCtor), _font(nullptr), _borderColor(0), _textBorder(0, 0, 0, 0), _enabled(false), _spec(dynamicCtor), _lastMouse(0, 0), _appliedSpec(nullptr), _quick(false), _debugFont(nullptr) {
	ClassInfo::registerObject("ToolTip", this);
}

ToolTip::~ToolTip() {
	ClassInfo::unregisterObject("ToolTip", this);
}

ClassInfo *ToolTip::initClassInfo() {
	static const char *const parents[] = {"BackgroundControl", "GNotifyTarget"};

	return new ClassInfo("ToolTip", 4, 456, 501, reinterpret_cast<CreateInstanceFunction>(&ToolTip::createInstance), reinterpret_cast<PersistCallbackFunction>(&ToolTip::serializeFieldsCallback), nullptr, 2, parents);
}

void *ToolTip::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ToolTip", kInstanceKindHeap);
}

void ToolTip::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ToolTip *ToolTip::createInstance() {
	return new ToolTip(0);
}

void ToolTip::serializeFieldsCallback(ToolTip *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ToolTip::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;
	const int32 defaultOrigin[2] = { 0, 0 };

	persist->comment("member: type=%s, owner type=%s", "Timer", "ToolTip");
	persist->comment("member: type=%s, owner type=%s", "Timer", "ToolTip");
	persist->comment("member: type=%s, owner type=%s", "Timer", "ToolTip");
	Gk3Engine::persistFont(persist, "mFont", &_font);
	Persist::persistString(persist, "mName", &_name);
	Persist::persistValue(persist, "mBorderColor", &_borderColor);
	Persist::persistRectWithDefault(persist, "mTextBorder", &_textBorder.left);
	Persist::persistBool(persist, "mEnabled", &_enabled);
	persist->comment("member: type=%s, owner type=%s", "ToolTipSpec", "ToolTip");
	Persist::persistPointOrBytes(persist, "mLastMouse", &_lastMouse.x, defaultOrigin);
	Persist::persistBool(persist, "mQuick", &_quick, &defaultFalse);

	if (Gk3Engine::isDeveloperMode())
		Gk3Engine::persistFont(persist, "mDebugFont", &_debugFont);

	if (!persist->isSaving()) {
		_appliedSpec = nullptr;
		initTimerNotifies();
	}
}

void ToolTip::loadDefaultSpec(bool force) {
	loadSpec("default", force);
}

void ToolTip::loadSpec(const char *name, bool force) {
	if (!force && Gk3Engine::stringsEqualIgnoreCase(_name.c_str(), name))
		return;

	_name = name;

	if (_visible)
		hide();

	Common::String fontName;
	Common::String debugFontName;
	Common::String backgroundBitmap;
	int32 quickShowDelay = 400;
	int32 showDelay = 1000;
	int32 hideDelay = 5000;
	uint32 backgroundColor = 0xFFFFFF;
	uint32 borderColor = 0;
	Rect textBorder(3, 3, 3, 3);
	ConfigFile config((_name + ".tip").c_str(), _name.c_str());
	if (config.load(true)) {
		fontName = config.getString("Font Name", "");

		if (Gk3Engine::isDeveloperMode())
			debugFontName = config.getString("Debug Font Name", "");

		quickShowDelay = config.getInt("Quick Show Delay", 0);
		showDelay = config.getInt("Show Delay", 0);
		hideDelay = config.getInt("Hide Delay", 0);

		if (Gk3Engine::isDeveloperMode()) {
			if (quickShowDelay < 0) {
				warning("ToolTip::loadSpec(): quick show Delay of %d for ToolTip spec '%s' must be > 0", quickShowDelay, _name.c_str());
				quickShowDelay = 0;
			}

			if (showDelay < 0) {
				warning("ToolTip::loadSpec(): show Delay of %d for ToolTip spec '%s' must be > 0", showDelay, _name.c_str());
				showDelay = 0;
			}

			if (hideDelay < 0) {
				warning("ToolTip::loadSpec(): hide Delay of %d for ToolTip spec '%s' must be > 0", hideDelay, _name.c_str());
				hideDelay = 0;
			}
		}

		backgroundBitmap = config.getString("Background Bitmap", "");

		uint32 color;
		if (config.getColor("Background Color", &color)) {
			backgroundColor = color;

			if (!backgroundBitmap.empty() && Gk3Engine::isDeveloperMode())
				warning("ToolTip::loadSpec(): cannot use both background bitmap and background color at the same time in ToolTip spec '%s'", _name.c_str());
		}

		if (config.getColor("Border Color", &color))
			borderColor = color;

		Rect rect;

		textBorder = *config.getRect(&rect, "Text Border", &textBorder);
	}

	int image = 0;

	if (!backgroundBitmap.empty())
		image = g_engine->getSprite(backgroundBitmap.c_str(), 0, 0);

	Point zeroPoint(0, 0);

	setBackground(image, &zeroPoint, backgroundColor, 0x7FFFFFFF, 0x7FFFFFFF);
	_quickShowTimer.setPeriod(quickShowDelay);
	_showTimer.setPeriod(showDelay);

	if (!hideDelay)
		hideDelay = 3600000;

	_hideTimer.setPeriod(hideDelay);
	_font = g_engine->getFontMgr()->getFont(fontName.c_str());
	_spec._font = _font;
	_spec._text.clear();
	_textBorder = textBorder;
	_borderColor = borderColor;

	if (Gk3Engine::isDeveloperMode()) {
		_debugFont = g_engine->getFontMgr()->getFont(debugFontName.c_str());
		_spec._debugFont = _debugFont;
	}

	_spec._extraText.clear();
}

void ToolTip::setSpec(const ToolTipSpec *spec) {
	if (_appliedSpec != spec && _visible)
		hide();

	if (_spec.hasSameFontAndText(spec))
		return;

	_appliedSpec = spec;
	_spec = *spec;
	if (!_spec._font)
		_spec._font = _font;

	if (!_spec._debugFont)
		_spec._debugFont = _debugFont;

	Point textSize(0, 0);
	Point extraSize(0, 0);

	if (!_spec._text.empty()) {
		if (_spec._font)
			_spec._font->measureString(&textSize, _spec._text.c_str(), _spec._text.size());
		else
			warning("ToolTip::setSpec(): the tooltip has no font");
	}

	if (!g_engine->getDebugManagerFlag(kDebugFlagShowDebugToolTips))
		_spec._extraText.clear();

	if (!_spec._extraText.empty()) {
		if (_spec._debugFont)
			_spec._debugFont->measureString(&extraSize, _spec._extraText.c_str(), _spec._extraText.size());
		else
			warning("ToolTip::setSpec(): the tooltip has no debug font");
	}

	int32 width = textSize.x;

	if (textSize.x < extraSize.x) {
		width = extraSize.x;
		textSize.x = extraSize.x;
	}

	int32 height = textSize.y + extraSize.y;
	Rect rect(_rect.left, _rect.top, _textBorder.left + _textBorder.right + width + _rect.left, _textBorder.top + _textBorder.bottom + _rect.top + height);

	setRect(&rect);
	invalidate();
}

void ToolTip::resetSpec() {
	_quick = false;
	_spec.clear();

	if (_visible)
		hide();
}

void ToolTip::dispatchEvent(const RefPtr<InterfaceEvent> &event) {
	BroadcastTarget::dispatchEvent(event);

	RefPtr<InterfaceEvent> adjusted = event;
	if (adjusted.get()->getCategory() == 2) {
		int32 time = static_cast<CursorTimeEvent *>(adjusted.get())->getTime();
		Layer *layer = InterfaceMgr::getTopOrPendingLayer();
		if (layer) {
			if (!layer->_isActive)
				time = layer->_savedTime;

			adjusted = CursorTimeEvent::create(adjusted.get()->getId(), time - layer->_timeDelay);
		} else {
			warning("ToolTip::dispatchEvent(): no top layer");
		}
	}

	_quickShowTimer.dispatchEvent(adjusted);
	_showTimer.dispatchEvent(adjusted);
	_hideTimer.dispatchEvent(adjusted);
}

int ToolTip::onMouseMove(const Point *point) {
	if ((g_engine->getButtonAndModifierState(0) & 7) == 0 && _spec.hasText() && _enabled) {
		if (_visible) {
			_hideTimer.restart();
		} else {
			Timer *other;

			_lastMouse = *point;

			if (!_quick) {
				_showTimer.restart();
				other = &_quickShowTimer;
			} else {
				_quickShowTimer.restart();
				other = &_showTimer;
			}

			other->stop();
		}
	} else if (_visible) {
		hide();
	}

	return 0;
}

void ToolTip::setVisible(bool visible) {
	bool wasVisible = _visible;

	Control::setVisible(visible);

	if (wasVisible && !visible) {
		_quickShowTimer.stop();
		_showTimer.stop();
		_hideTimer.stop();
	}
}

void ToolTip::onEnable(int value) {
	_isActive = true;
}

void ToolTip::onDisable(int value) {
	_isActive = false;

	if (_visible)
		hide();
}

void ToolTip::draw(int surface, const RectList *clip) {
	if (!_visible || !_spec.hasText() || !_enabled)
		return;

	BackgroundControl::draw(surface, clip);

	Rect rect = _rect;
	Rect inner(rect.left + 1, rect.top + 1, rect.right - 1, rect.bottom - 1);
	Rect leftBorder;
	Rect topBorder;
	Rect rightBorder;
	Rect bottomBorder;
	Point textPosition(rect.left + _textBorder.left, _textBorder.top + rect.top);
	Point extraPosition = textPosition;

	rect.getBorderRects(&inner, &leftBorder, &topBorder, &rightBorder, &bottomBorder);

	if (!_spec._text.empty()) {
		Point size(0, 0);

		if (_spec._font)
			_spec._font->measureString(&size, _spec._text.c_str(), _spec._text.size());
		else
			warning("ToolTip::draw(): the tooltip has no font");

		extraPosition.y += size.y;
	}

	RectList clipped;
	if (clip->clip(&rect, &clipped)) {
		for (uint32 i = 0; i < clipped.getCount(); i++) {
			const Rect &current = clipped.getRect(i);

			if (!_spec._text.empty() && _spec._font)
				_spec._font->drawString(surface, &textPosition, 4, _spec._text.c_str(), _spec._text.size(), &current, nullptr);

			if (!_spec._extraText.empty() && _spec._debugFont)
				_spec._debugFont->drawString(surface, &extraPosition, 4, _spec._extraText.c_str(), _spec._extraText.size(), &current, nullptr);

			g_engine->fillSpriteRectFactor(surface, _borderColor, &leftBorder, 1.0f);
			g_engine->fillSpriteRectFactor(surface, _borderColor, &topBorder, 1.0f);
			g_engine->fillSpriteRectFactor(surface, _borderColor, &rightBorder, 1.0f);
			g_engine->fillSpriteRectFactor(surface, _borderColor, &bottomBorder, 1.0f);
		}
	}

	clipped.clear();
}

void ToolTip::onNotifyTarget(int code) {
	if (code == kQuickShowTimerCode || code == kShowTimerCode) {
		if (_spec.hasText()) {
			positionNearCursor();
			setVisible(true);
			_hideTimer.restart();
		}

		_quick = true;
	} else if (code == kHideTimerCode) {
		resetSpec();
	}
}

void ToolTip::initTimerNotifies() {
	_quickShowTimer.getNotify()->setTarget(getHandle());
	_quickShowTimer.getNotify()->setCode(kQuickShowTimerCode);
	_showTimer.getNotify()->setTarget(getHandle());
	_showTimer.getNotify()->setCode(kShowTimerCode);
	_hideTimer.getNotify()->setTarget(getHandle());
	_hideTimer.getNotify()->setCode(kHideTimerCode);
}

void ToolTip::positionNearCursor() {
	Rect rect = _rect;
	Rect bounds = g_engine->getInterfaceMgr()->getCursor()->getCurrentBounds();
	int32 hotSpotX = GMousePainter::getPainter()->getHotSpot()->x;
	Point position(bounds.left + hotSpotX, bounds.bottom + kScreenMargin);
	const Rect *screen = g_engine->getScreenRect();
	int32 shift;

	rect.moveTo(&position);

	if (rect.left >= kScreenMargin) {
		if (rect.right > screen->right - kScreenMargin) {
			shift = screen->right - rect.right - kScreenMargin;
			rect.left += shift;
			rect.right += shift;
		}
	} else {
		shift = kScreenMargin - rect.left;
		rect.left += shift;
		rect.right += shift;
	}

	if (rect.top < kScreenMargin) {
		shift = kScreenMargin - rect.top;
		rect.top += shift;
		rect.bottom += shift;
	} else if (rect.bottom > screen->bottom - kScreenMargin) {
		shift = bounds.top - rect.bottom - bounds.bottom + rect.top - 2 * kScreenMargin;
		rect.top += shift;
		rect.bottom += shift;
	}

	Point target(rect.left, rect.top);

	moveTo(&target);
}

} // End of namespace Gk3
