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
#include "gk3/base/rect_list.h"
#include "gk3/dev/gizmo.h"
#include "gk3/dev/text_indicator.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/menu.h"
#include "gk3/interface/menu_spec.h"
#include "gk3/interface/tool_tip_spec.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

TextIndicator::TextIndicator(Gizmo *gizmo) : DevIndicator(Point(10, 10), 256, kDefaultMoveResizeOptions), _showMode(kShowNormal), _gizmo(gizmo) {
	_font = Gk3Engine::getIndicatorFont(1);
	_gizmo->addObserver(this);
	updateText();
	getToolTipSpec()->_font = g_engine->getFontMgr()->getFont("f_ctortooltip");
	setToolTipText((Common::String("Inspecting ") + _gizmo->getName()).c_str());
}

TextIndicator::TextIndicator(int dynamicCtor) : DevIndicator(dynamicCtor), _showMode(0), _gizmo(nullptr), _font(nullptr) {
}

TextIndicator::~TextIndicator() {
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

} // End of namespace Gk3
