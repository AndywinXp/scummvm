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

#include "gk3/gk3.h"
#include "gk3/base/rect_list.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/game_help_text.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

GameHelpText::GameHelpText() : _font(nullptr), _pos(0, 0), _numLines(0), _width(0) {
}

GameHelpText::GameHelpText(int dynamicCtor) : Control(dynamicCtor), _font(nullptr), _pos(0, 0), _numLines(0), _width(0) {
}

GameHelpText::~GameHelpText() {
}

GameHelpText *GameHelpText::createInstance() {
	return new GameHelpText(0);
}

void GameHelpText::serializeFieldsCallback(GameHelpText *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GameHelpText::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Gk3Engine::persistFont(persist, "mpFont", &_font);
	Persist::persistPointWithDefault(persist, "mPos", &_pos.x);
	Persist::persistString(persist, "mText", &_text);
	Persist::persistValue(persist, "mNumLines", &_numLines, &defaultZero);
	Persist::persistValue(persist, "mWidth", &_width, &defaultZero);
	persist->persistIntDeque("mpBreakOffsets", &_breakOffsets, 1);
}

void GameHelpText::init(const char *text, const Point *position, int32 width, Font *font) {
	_text = text;
	_pos = *position;
	_width = width;

	if (!font)
		font = g_engine->getFontMgr()->getFont("f_caption_default");

	_font = font;
	layoutText();
}

void GameHelpText::layoutText() {
	int32 length = _text.size();
	if (length) {
		int32 maxLines = length / 2;
		if (maxLines <= 1)
			maxLines = 1;

		_breakOffsets.resize(maxLines, 0);
		_numLines = _font->wordWrap(_breakOffsets.begin(), nullptr, maxLines, nullptr, _width, _text.c_str(), length);

		int32 height = _numLines * (_font->getLineHeight() + 2 * _font->getLineExtra());
		Rect rect(_pos.x, _pos.y, _width + _pos.x, height + _pos.y);

		setRect(&rect);
	}
}

void GameHelpText::draw(int surface, const RectList *clip) {
	if (!_visible || !_text.size())
		return;

	Rect rect = _rect;
	RectList clipped;
	if (clip->clip(&rect, &clipped)) {
		int32 step = _font->getLineHeight() + _font->getLineExtra();

		for (uint32 clipIndex = 0; clipIndex < clipped.getCount(); clipIndex++) {
			Rect clipRect = clipped.getRect(clipIndex);
			int32 y = rect.top;

			for (int32 line = 0; line < _numLines; line++) {
				int32 start = line ? _breakOffsets[line - 1] : 0;
				int32 length = _breakOffsets[line] - start;
				Point position(rect.left, y);

				_font->drawString(surface, &position, 4, _text.c_str() + start, length, &clipRect, nullptr);
				y += step;
			}
		}
	}
}

} // End of namespace Gk3
