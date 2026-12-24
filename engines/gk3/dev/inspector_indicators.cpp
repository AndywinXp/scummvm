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
#include "common/ustr.h"

#include "gk3/gk3.h"
#include "gk3/base/geometry_types.h"
#include "gk3/dev/gizmos.h"
#include "gk3/dev/indicators.h"
#include "gk3/game/camera.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/menu.h"
#include "gk3/interface/plates.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const Rect kInitialViewportRect(0, 0, 1, 1);

static const uint32 kBorderColors[9] = {
	0x000000, 0x0000B4, 0x00B400, 0xB40000, 0xB4B400, 0xB400B4, 0x00B4B4, 0xB4B4B4, 0x6C6C694B
};

TextIndicator::TextIndicator(Gizmo *gizmo) : DevIndicator(Point(10, 10), 256, kDefaultMoveResizeOptions), _showMode(kShowNormal), _gizmo(gizmo) {
	ClassInfo::registerObject("TextIndicator", this);

	_font = Gk3Engine::getIndicatorFont(1);
	_gizmo->addObserver(this);
	updateText();
	getToolTipSpec()->_font = g_engine->getFontMgr()->getFont("f_ctortooltip");
	setToolTipText((Common::String("Inspecting ") + _gizmo->getName()).c_str());
}

TextIndicator::TextIndicator(int dynamicCtor) : DevIndicator(dynamicCtor), _showMode(0), _gizmo(nullptr), _font(nullptr) {
	ClassInfo::registerObject("TextIndicator", this);
}

TextIndicator::~TextIndicator() {
	ClassInfo::unregisterObject("TextIndicator", this);
}

ClassInfo *TextIndicator::initClassInfo() {
	static const char *const parents[] = {"DevIndicator"};

	return new ClassInfo("TextIndicator", 2, 384, 500, reinterpret_cast<CreateInstanceFunction>(&TextIndicator::createInstance), reinterpret_cast<PersistCallbackFunction>(&TextIndicator::serializeFieldsCallback), nullptr, 1, parents);
}

void *TextIndicator::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "TextIndicator", kInstanceKindHeap);
}

void TextIndicator::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

TextIndicator *TextIndicator::createInstance() {
	return new TextIndicator(0);
}

void TextIndicator::serializeFieldsCallback(TextIndicator *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void TextIndicator::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "mShowMode", &_showMode, &defaultZero);
	persist->persistInstanceReference("mGizmo", (void **)&_gizmo, ClassInfo::findByName("Gizmo"));
	Gk3Engine::persistFont(persist, "mFont", &_font);
	Persist::persistString(persist, "mText", &_text);
}

void TextIndicator::onGizmoChanged(Subject *gizmo) {
	updateText();
}

void TextIndicator::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	Rect rect = _rect;
	RectList clipped;
	if (clip->clip(&rect, &clipped)) {
		Point position(rect.left + 2, rect.top + 2);

		for (uint32 i = 0; i < clipped.getCount(); i++) {
			Rect clipRect = clipped.getRect(i);

			g_engine->fillRects(0x2D001E, &clipRect, 1);
			_font->drawString(surface, &position, 4, _text.c_str(), _text.size(), &clipRect, nullptr);
		}
	}

	ParentControl::draw(surface, clip);
	_moveResizeUtil.drawStats(surface, clip);
}

void TextIndicator::setFont(Font *font) {
	if (_font != font) {
		_font = font;
		updateText();
	}
}

void TextIndicator::onNotifyTarget(int code) {
	DevIndicator::onNotifyTarget(code);

	if (code == 3) {
		g_system->setTextInClipboard(Common::U32String(_text.c_str(), Common::kWindows1252));
	} else if (code > 3) {
		if (code <= 6) {
			if (_showMode != code) {
				_showMode = code;
				updateText();
			}
		} else if (code == 7) {
			setFont(Gk3Engine::getIndicatorFont(0));
		} else if (code == 8) {
			setFont(Gk3Engine::getIndicatorFont(1));
		} else if (code == 9) {
			setFont(Gk3Engine::getIndicatorFont(2));
		}
	}
}

Menu *TextIndicator::buildMenu(MenuSpec *spec) {
	const Point origin(0, 0);
	Menu *menu = new Menu(&origin, spec, nullptr, true);

	menu->addNotifyItem("Copy to Clipboard", GNotifyTarget::getHandle(), 3, -1);

	int detailIndex = menu->addSubMenu("Detail", -1);
	Menu *detailMenu = menu->getSubMenu(detailIndex);

	detailMenu->addNotifyItem("Minimum", GNotifyTarget::getHandle(), 4, -1);
	detailMenu->addNotifyItem("Normal", GNotifyTarget::getHandle(), 5, -1);
	detailMenu->addNotifyItem("Full", GNotifyTarget::getHandle(), 6, -1);

	int fontIndex = menu->addSubMenu("Font Size", -1);
	Menu *fontMenu = menu->getSubMenu(fontIndex);

	fontMenu->addNotifyItem("Small", GNotifyTarget::getHandle(), 7, -1);
	fontMenu->addNotifyItem("Medium", GNotifyTarget::getHandle(), 8, -1);
	fontMenu->addNotifyItem("Large", GNotifyTarget::getHandle(), 9, -1);

	Menu *gizmoMenu = _gizmo->createMenu(spec, 0);

	menu->addSubMenuItem("Gizmo", gizmoMenu, -1);
	return menu;
}

void TextIndicator::updateText() {
	switch (_showMode) {
	case kShowMinimum:
		_text = _gizmo->getMinimumText();
		break;
	case kShowNormal:
		_text = _gizmo->getNormalText();
		break;
	case kShowFull:
		_text = _gizmo->getFullText();
		break;
	default:
		warning("TextIndicator::updateText(): invalid show mode %d", _showMode);
		return;
	}

	if (_text.empty())
		_text = "<no data>";

	Point size;

	_font->measureString(&size, _text.c_str(), _text.size());
	size.x += 4;
	size.y += 4;
	setSize(&size);
	invalidate();
}

ViewportIndicator::ViewportIndicator(CameraAngleGizmo *gizmo) : DevIndicator(Point(150, (int32)(g_engine->getScreenInvAspect() * 150.0f)), 0xFFFF, kDefaultMoveResizeOptions), _spriteViewport(&kInitialViewportRect), _gizmo(gizmo), _reverseAngle(false), _updateRate(20), _lastFrame(0), _lastTime(0), _borderColor(0) {
	ClassInfo::registerObject("ViewportIndicator", this);

	_spriteViewport.setMode(1);
	_spriteViewport.setUserOptions(2);
	_gizmo->addObserver(this);
	onGizmoChanged(_gizmo);
	nextBorderColor();
	updateViewportRect();
	getToolTipSpec()->_font = g_engine->getFontMgr()->getFont("f_ctortooltip");
	setToolTipText((Common::String("Inspecting ") + _gizmo->getName()).c_str());
}

ViewportIndicator::ViewportIndicator(int dynamicCtor) : DevIndicator(dynamicCtor), _spriteViewport(dynamicCtor), _gizmo(nullptr), _reverseAngle(false), _updateRate(0), _lastFrame(0), _lastTime(0), _borderColor(0) {
	ClassInfo::registerObject("ViewportIndicator", this);
}

ViewportIndicator::~ViewportIndicator() {
	ClassInfo::unregisterObject("ViewportIndicator", this);
}

ClassInfo *ViewportIndicator::initClassInfo() {
	static const char *const parents[] = {"DevIndicator"};

	return new ClassInfo("ViewportIndicator", 1, 512, 500, reinterpret_cast<CreateInstanceFunction>(&ViewportIndicator::createInstance), reinterpret_cast<PersistCallbackFunction>(&ViewportIndicator::serializeFieldsCallback), nullptr, 1, parents);
}

void *ViewportIndicator::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ViewportIndicator", kInstanceKindHeap);
}

void ViewportIndicator::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ViewportIndicator *ViewportIndicator::createInstance() {
	return new ViewportIndicator(0);
}

void ViewportIndicator::serializeFieldsCallback(ViewportIndicator *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ViewportIndicator::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;
	const int32 defaultZero = 0;
	const uint32 defaultZeroUnsigned = 0;

	persist->comment("member: type=%s, owner type=%s", "SpriteViewport", "ViewportIndicator");
	persist->persistInstanceReference("mGizmo", (void **)&_gizmo, ClassInfo::findByName("CameraAngleGizmo"));
	Persist::persistBool(persist, "mReverseAngle", &_reverseAngle, &defaultFalse);
	Persist::persistValue(persist, "mUpdateRate", &_updateRate, &defaultZero);
	Persist::persistValue(persist, "mLastFrame", &_lastFrame, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mLastTime", &_lastTime, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mBorderColor", &_borderColor, &defaultZero);
}

void ViewportIndicator::dispatchEvent(const RefPtr<InterfaceEvent> &event) {
	BroadcastTarget::dispatchEvent(event);
	forwardToAll(event, &BroadcastTarget::dispatchEvent);
	_spriteViewport.dispatchEvent(event);
}

void ViewportIndicator::setVisible(bool visible) {
	Control::setVisible(visible);
	_spriteViewport.setVisible(visible);
}

void ViewportIndicator::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	Rect inner = _rect;
	Rect leftRect;
	Rect topRect;
	Rect rightRect;
	Rect bottomRect;
	uint32 color = 0;

	inner.deflate(2, 2);
	_rect.getBorderRects(&inner, &leftRect, &topRect, &rightRect, &bottomRect);

	if ((uint32)_borderColor < 9)
		color = kBorderColors[_borderColor];
	else
		warning("ViewportIndicator::draw(): border color index %d is out of range", _borderColor);

	for (uint32 i = 0; i < clip->getCount(); i++) {
		const Rect &clipRect = clip->getRect(i);
		Rect rect;
		if (rect.intersect(&clipRect, &leftRect))
			g_engine->fillSpriteRectFactor(surface, color, &rect, 1.0f);

		if (rect.intersect(&clipRect, &topRect))
			g_engine->fillSpriteRectFactor(surface, color, &rect, 1.0f);

		if (rect.intersect(&clipRect, &rightRect))
			g_engine->fillSpriteRectFactor(surface, color, &rect, 1.0f);

		if (rect.intersect(&clipRect, &bottomRect))
			g_engine->fillSpriteRectFactor(surface, color, &rect, 1.0f);
	}

	_spriteViewport.draw(surface, clip);
	ParentControl::draw(surface, clip);
	_moveResizeUtil.drawStats(surface, clip);
}

int ViewportIndicator::onDragEnd(const Point *point, int buttons) {
	_spriteViewport.markDirty();
	return DevIndicator::onDragEnd(point, buttons);
}

int ViewportIndicator::onLeftClick(const Point *point, int buttons) {
	bool cycled = false;

	if (buttons & 0x10) {
		nextBorderColor();
		cycled = true;
	}

	_spriteViewport.markDirty();

	int result = forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick);
	if (result || cycled)
		return 1;

	return result;
}

void ViewportIndicator::update(uint32 now) {
	bool refresh;

	if (_updateRate == 17)
		refresh = true;
	else if (_updateRate == 18)
		refresh = !(g_engine->getFrameCounter() < _lastFrame + 5);
	else if (_updateRate == 19)
		refresh = !(now < _lastTime + 1000);
	else if (_updateRate == 20)
		refresh = !(now < _lastTime + 5000);
	else
		return;

	if (refresh) {
		_lastFrame = g_engine->getFrameCounter();
		_lastTime = now;
		_spriteViewport.markDirty();
	}
}

void ViewportIndicator::onNotifyTarget(int code) {
	DevIndicator::onNotifyTarget(code);

	switch (code) {
	case 3:
		_reverseAngle = !_reverseAngle;
		onGizmoChanged(_gizmo);
		break;
	case 4:
		toggleViewportFlag(1);
		break;
	case 5:
		toggleViewportFlag(2);
		break;
	case 6:
		_spriteViewport.setRenderOptions(0);
		_spriteViewport.markDirty();
		break;
	case 7:
		toggleRenderMask(1);
		break;
	case 8:
		toggleRenderMask(2);
		break;
	case 9:
		toggleRenderMask(4);
		break;
	case 10:
		_spriteViewport.setRenderOptions(0xFFFF);
		_spriteViewport.markDirty();
		break;
	case 11:
		_spriteViewport.setMode(0);
		break;
	case 12:
		_spriteViewport.setMode(1);
		break;
	case 13:
		_spriteViewport.setMode(2);
		break;
	case 14:
		_spriteViewport.setMode(3);

		if (_spriteViewport.getAntialiasScale().x == 1 && _spriteViewport.getAntialiasScale().y == 1)
			_spriteViewport.setAntialiasScale(2, 2);

		break;
	case 15:
		_spriteViewport.setMode(3);
		_spriteViewport.setAntialiasScale(2, 2);
		break;
	case 16:
		_spriteViewport.setMode(3);
		_spriteViewport.setAntialiasScale(4, 4);
		break;
	case 17:
	case 18:
	case 19:
	case 20:
	case 21:
		_updateRate = code;
		_spriteViewport.markDirty();
		break;
	default:
		break;
	}
}

void ViewportIndicator::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	updateViewportRect();
}

void ViewportIndicator::onGizmoChanged(Subject *gizmo) {
	if (_reverseAngle) {
		CameraAngle angle;

		angle.copySpecFrom(_gizmo->getCameraAngle());
		angle.spec.horizAngle = angle.spec.horizAngle + 3.1415927f;
		angle.notifyObservers();
		angle.spec.vertAngle = -angle.spec.vertAngle;
		angle.notifyObservers();
		_spriteViewport.getCameraAngle()->copySpecFrom(&angle);
		_spriteViewport.markDirty();
	} else {
		_spriteViewport.getCameraAngle()->copySpecFrom(_gizmo->getCameraAngle());
		_spriteViewport.markDirty();
	}

	_spriteViewport.markDirty();
}

Menu *ViewportIndicator::buildMenu(MenuSpec *spec) {
	const Point origin(0, 0);
	Menu *menu = new Menu(&origin, spec, nullptr, true);

	menu->addNotifyItem(_reverseAngle ? "Forward Angle" : "Reverse Angle", GNotifyTarget::getHandle(), 3, -1);

	int antialiasIndex = menu->addSubMenu("Antialiasing", -1);
	Menu *antialiasMenu = menu->getSubMenu(antialiasIndex);

	antialiasMenu->addNotifyItem("Disable", GNotifyTarget::getHandle(), 12, -1);
	antialiasMenu->addNotifyItem("2x2", GNotifyTarget::getHandle(), 15, -1);
	antialiasMenu->addNotifyItem("4x4", GNotifyTarget::getHandle(), 16, -1);

	int refreshIndex = menu->addSubMenu("Refresh Rate", -1);
	Menu *refreshMenu = menu->getSubMenu(refreshIndex);

	refreshMenu->addNotifyItem("Every frame", GNotifyTarget::getHandle(), 17, -1);
	refreshMenu->addNotifyItem("Every five frames", GNotifyTarget::getHandle(), 18, -1);
	refreshMenu->addNotifyItem("Every second", GNotifyTarget::getHandle(), 19, -1);
	refreshMenu->addNotifyItem("Every five seconds", GNotifyTarget::getHandle(), 20, -1);
	refreshMenu->addNotifyItem("Only when click", GNotifyTarget::getHandle(), 21, -1);

	int renderIndex = menu->addSubMenu("Render", -1);
	Menu *renderMenu = menu->getSubMenu(renderIndex);

	renderMenu->addNotifyItem("None", GNotifyTarget::getHandle(), 6, -1);
	renderMenu->addNotifyItem("Toggle Scene", GNotifyTarget::getHandle(), 7, -1);
	renderMenu->addNotifyItem("Toggle Props", GNotifyTarget::getHandle(), 8, -1);
	renderMenu->addNotifyItem("Toggle Actors", GNotifyTarget::getHandle(), 9, -1);
	renderMenu->addNotifyItem("Full", GNotifyTarget::getHandle(), 10, -1);

	Menu *angleMenu = _gizmo->createMenu(spec, 0);

	menu->addSubMenuItem("Camera Angle", angleMenu, -1);
	return menu;
}

void ViewportIndicator::updateViewportRect() {
	Rect rect = _rect;

	rect.deflate(2, 2);
	_spriteViewport.setRect(&rect);

	if (_spriteViewport.getRect() != rect) {
		rect = _spriteViewport.getRect();
		rect.left -= 2;
		rect.top -= 2;
		rect.right += 2;
		rect.bottom += 2;
		Control::setRect(&rect);
	}
}

void ViewportIndicator::nextBorderColor() {
	uint32 &counter = g_engine->getViewportBorderColorCounter();
	uint32 current = counter;

	_borderColor = current;
	counter = current + 1;

	if (current >= 8)
		counter = 0;

	invalidate();
}

void ViewportIndicator::toggleViewportFlag(int flag) {
	uint32 options = _spriteViewport.getUserOptions();
	if (options & flag)
		_spriteViewport.setUserOptions(options & ~flag);
	else
		_spriteViewport.setUserOptions(flag | options);
}

void ViewportIndicator::toggleRenderMask(int mask) {
	uint32 options = _spriteViewport.getRenderOptions();
	if (options & mask)
		_spriteViewport.setRenderOptions(options & ~mask);
	else
		_spriteViewport.setRenderOptions(mask | options);

	_spriteViewport.markDirty();
}

} // End of namespace Gk3
