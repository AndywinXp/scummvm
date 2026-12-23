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
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_menu.h"
#include "gk3/sidney/sidney_menu_name.h"

namespace Gk3 {

SidneyMenuName::SidneyMenuName() : SpriteControl(), _mode(1), _menu(nullptr) {
}

SidneyMenuName::SidneyMenuName(int dynamicCtor) : SpriteControl(dynamicCtor), _mode(0), _menu(nullptr) {
}

SidneyMenuName::~SidneyMenuName() {
	_disabledSprite.release();
	_enabledSprite.release();
}

SidneyMenuName *SidneyMenuName::createInstance() {
	return new SidneyMenuName(0);
}

void SidneyMenuName::serializeFieldsCallback(SidneyMenuName *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyMenuName::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "mMode", &_mode, &defaultZero);
	persist->persistInstanceReference("mMenu", (void **)&_menu, ClassInfo::findByName("SidneyMenu"));
	Persist::persistString(persist, "mText", &_text);
	_enabledSprite.persist(persist, "mEnabledSprite");
	_disabledSprite.persist(persist, "mDisabledSprite");

	if (!persist->isSaving()) {
		if (!_text.empty())
			renderSprites();
	}
}

void SidneyMenuName::setText(const char *text) {
	_text = text;
	createSprites();
	renderSprites();

	if (_mode == 1)
		showEnabled();
	else
		showDisabled();
}

void SidneyMenuName::showDisabled() {
	_mode = 0;

	Point position(_rect.left, _rect.top);

	setSprite(&position, _disabledSprite.getHandle());
}

void SidneyMenuName::showEnabled() {
	Point position(_rect.left, _rect.top);

	_mode = 1;
	setSprite(&position, _enabledSprite.getHandle());
}

void SidneyMenuName::setMenu(SidneyMenu *menu) {
	_menu = menu;
}

void SidneyMenuName::createSprites() {
	int barHandle = g_engine->getSprite("s_bar_stretch", 0, 0);
	const Point *barSize = g_engine->getSpriteSize(barHandle);
	int32 barHeight = barSize->y;
	Point textSize;
	Font *font = g_engine->getFontMgr()->getFont("sid_emb_10");

	font->measureString(&textSize, _text.c_str(), -1);

	int arrowHandle = g_engine->getSprite("s_dwnarw", 0, 0);
	const Point *arrowSize = g_engine->getSpriteSize(arrowHandle);
	int32 width = arrowSize->x + textSize.x + 18;

	_enabledSprite.create("EnabledSprite", width, barHeight, 0);
	_disabledSprite.create("DisabledSprite", width, barHeight, 0);

	Rect rect(0, 0, width, barHeight);

	setRect(&rect);
}

void SidneyMenuName::renderSprites() {
	int barHandle = g_engine->getSprite("s_bar_stretch", 0, 0);
	const Point *barSize = g_engine->getSpriteSize(barHandle);
	int32 barHeight = barSize->y;
	Font *enabledFont = g_engine->getFontMgr()->getFont("sid_emb_10");
	Font *disabledFont = g_engine->getFontMgr()->getFont("sid_no_emb_10");
	Point textSize;

	enabledFont->measureString(&textSize, _text.c_str(), -1);

	int arrowHandle = g_engine->getSprite("s_dwnarw", 0, 0);
	int arrowDisabledHandle = g_engine->getSprite("s_dwnarw_noemb", 0, 0);
	const Point *arrowSize = g_engine->getSpriteSize(arrowHandle);
	int32 width = arrowSize->x + textSize.x + 18;

	for (int32 x = 0; x < width; x++) {
		Point position(x, 0);

		g_engine->blitSprite(_enabledSprite.getHandle(), barHandle, &position, nullptr, nullptr);
		g_engine->blitSprite(_disabledSprite.getHandle(), barHandle, &position, nullptr, nullptr);
	}

	Rect clip(0, 1, width, barHeight - 2);
	Point textPosition(8, 0);

	enabledFont->drawString(_enabledSprite.getHandle(), &textPosition, 4, _text.c_str(), -1, &clip, nullptr);
	disabledFont->drawString(_disabledSprite.getHandle(), &textPosition, 4, _text.c_str(), -1, &clip, nullptr);

	Point arrowPosition(textSize.x + 11, 3);

	g_engine->blitSprite(_enabledSprite.getHandle(), arrowHandle, &arrowPosition, nullptr, nullptr);
	g_engine->blitSprite(_disabledSprite.getHandle(), arrowDisabledHandle, &arrowPosition, nullptr, nullptr);
}

int SidneyMenuName::onMouseMove(const Point *point) {
	if (_mode != 1)
		return 0;

	InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();

	if (!containsPoint(point)) {
		if (_menu->containsPoint(point)) {
			interfaceMgr->releaseMouseCaptureIf(this);
			interfaceMgr->setMouseCapture(_menu);
		} else {
			if (_menu->isVisible())
				_menu->hide();

			interfaceMgr->releaseMouseCaptureIf(this);
		}

		return 1;
	}

	Control *captured = interfaceMgr->_mouseCaptured;

	if (!captured) {
		interfaceMgr->setMouseCapture(this);

		if (!_menu->isVisible())
			_menu->setVisible(true);
	} else if (captured != this) {
		interfaceMgr->releaseMouseCaptureIf(captured);
		interfaceMgr->setMouseCapture(this);

		if (!_menu->isVisible())
			_menu->setVisible(true);
	}

	return 1;
}

} // End of namespace Gk3
