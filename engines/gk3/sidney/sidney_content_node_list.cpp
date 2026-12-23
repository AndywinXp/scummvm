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
#include "gk3/base/rect_list.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_content_node_list.h"

namespace Gk3 {

static const int32 kContentBulletGap = 5;

SidneyContentNodeList::SidneyContentNodeList() : SidneyContentNodeText(), _sprite(0) {
	_sprite = g_engine->getSprite("sidneybullet", 0, 0);
	_firstLineIndent = g_engine->getSpriteSize(_sprite)->x + kContentBulletGap;
}

SidneyContentNodeList::SidneyContentNodeList(int dynamicCtor) : SidneyContentNodeText(dynamicCtor), _sprite(0) {
}

SidneyContentNodeList::~SidneyContentNodeList() {
}

SidneyContentNodeList *SidneyContentNodeList::createInstance() {
	return new SidneyContentNodeList(0);
}

void SidneyContentNodeList::serializeFieldsCallback(SidneyContentNodeList *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyContentNodeList::serializeFields(Persist *persist, int version) {
	const int defaultSpriteHandle = 0;

	persist->persistSpriteHandle("mSprite", &_sprite, &defaultSpriteHandle);
}

int SidneyContentNodeList::getNodeType() {
	return 2;
}

bool SidneyContentNodeList::isInline() {
	return true;
}

void SidneyContentNodeList::draw(int surface, const RectList *clip) {
	RectList clipped;

	SidneyContentNodeText::draw(surface, clip);

	Rect bounds = _rect;

	if (clip->clip(&bounds, &clipped)) {
		const Point *size = g_engine->getSpriteSize(_sprite);
		int32 spriteHeight = size->y;
		int32 offset;

		if (_heights.empty()) {
			warning("SidneyContentNodeList::draw(): the text has no lines");
			return;
		}

		if (_heights[0] <= spriteHeight) {
			_heights[0] = spriteHeight;
			offset = 0;
		} else {
			offset = (_heights[0] - spriteHeight) >> 1;
		}

		Point position(_rect.left, offset + _rect.top);

		g_engine->blitSpriteClipped(surface, _sprite, &position, nullptr, &clipped, nullptr);
	}
}

} // End of namespace Gk3
