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
#include "gk3/graphics/font.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"
#include "gk3/sidney/sidney_content_node_text.h"

namespace Gk3 {

static const char *const kContentBreakChars = " \t-";
static const char *const kContentNewlineChars = "\n\r";

SidneyContentNodeText::TextRun::TextRun() : font(nullptr), num(0), x(0), y(0), bold(false), italic(false) {
}

bool SidneyContentNodeText::TextRun::persist(Persist *persist, const char *name) {
	const int32 defaultZero = 0;
	const bool defaultFalse = false;

	persist->beginObject(name);

	bool result = Gk3Engine::persistFont(persist, "font", &font);

	if (!Persist::persistValue(persist, "num", &num, &defaultZero))
		result = false;

	if (!Persist::persistValue(persist, "x", &x, &defaultZero))
		result = false;

	if (!Persist::persistValue(persist, "y", &y, &defaultZero))
		result = false;

	if (!Persist::persistBool(persist, "bold", &bold, &defaultFalse))
		result = false;

	if (!Persist::persistBool(persist, "italic", &italic, &defaultFalse))
		result = false;

	if (!Persist::persistString(persist, "link", &link))
		result = false;

	persist->endObject();
	return result;
}

SidneyContentNodeText::LinkArea::LinkArea() : area(0, 0, 0, 0) {
}

bool SidneyContentNodeText::LinkArea::persist(Persist *persist, const char *name) {
	persist->beginObject(name);

	bool result = Persist::serializeRect(persist, "area", &area.left, &Rect::zero.left);

	if (!Persist::persistString(persist, "link", &link))
		result = false;

	persist->endObject();
	return result;
}

SidneyContentNodeText::SidneyContentNodeText() : SidneyContentNode(), _width(480), _height(0), _firstLineIndent(0), _dirty(true), _numLines(0) {
	_textSprite.create("sidneycontentnodetext", 1, 1, 0);
}

SidneyContentNodeText::SidneyContentNodeText(int dynamicCtor) : SidneyContentNode(dynamicCtor), _width(0), _height(0), _firstLineIndent(0), _dirty(false), _numLines(0) {
}

SidneyContentNodeText::~SidneyContentNodeText() {
	_textSprite.release();
}

SidneyContentNodeText *SidneyContentNodeText::createInstance() {
	return new SidneyContentNodeText(0);
}

void SidneyContentNodeText::serializeFieldsCallback(SidneyContentNodeText *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyContentNodeText::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const bool defaultFalse = false;

	Persist::persistValue(persist, "mWidth", &_width, &defaultZero);
	Persist::persistValue(persist, "mHeight", &_height, &defaultZero);
	Persist::persistValue(persist, "mFirstLineIndent", &_firstLineIndent, &defaultZero);
	Persist::persistStringFlagged(persist, "mData", &_data);
	persistRuns(persist, "mFormat", &_format, 1);
	persistLinks(persist, "mLinks", &_links, 1);
	Persist::persistBool(persist, "mDirty", &_dirty, &defaultFalse);
	Persist::persistValue(persist, "mNumLines", &_numLines, &defaultZero);
	persist->persistIntDeque("mBreakOffsets", &_breakOffsets, 1);
	persist->persistIntDeque("mHeights", &_heights, 1);

	if (!persist->isSaving())
		_dirty = true;
}

bool SidneyContentNodeText::persistRuns(Persist *persist, const char *name, Common::Array<TextRun> *runs, int32 kind) {
	PersistScope scope(persist, name, kind);
	int32 count = (int32)runs->size();
	Common::String countKey = scope.getName() + "-count";
	bool result = Persist::persistInt(persist, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("SidneyContentNodeText::persistRuns(): negative count %d", count);
		count = 0;
	}

	runs->resize(count);

	for (int32 index = 0; index < count; index++) {
		Common::String key = scope.getName() + Gk3Engine::toString(index);

		if (!(*runs)[index].persist(persist, key.c_str()))
			result = false;
	}

	return result;
}

bool SidneyContentNodeText::persistLinks(Persist *persist, const char *name, Common::Array<LinkArea> *links, int32 kind) {
	PersistScope scope(persist, name, kind);
	int32 count = (int32)links->size();
	Common::String countKey = scope.getName() + "-count";
	bool result = Persist::persistInt(persist, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("SidneyContentNodeText::persistLinks(): negative count %d", count);
		count = 0;
	}

	links->resize(count);

	for (int32 index = 0; index < count; index++) {
		Common::String key = scope.getName() + Gk3Engine::toString(index);

		if (!(*links)[index].persist(persist, key.c_str()))
			result = false;
	}

	return result;
}

int SidneyContentNodeText::getNodeType() {
	return 0;
}

bool SidneyContentNodeText::isInline() {
	return true;
}

bool SidneyContentNodeText::isNewlineChar(char character) {
	int32 length = (int32)strlen(kContentNewlineChars);

	for (int32 i = 0; i < length; i++) {
		if (character == kContentNewlineChars[i])
			return true;
	}

	return false;
}

bool SidneyContentNodeText::isBreakChar(char character) {
	int32 length = (int32)strlen(kContentBreakChars);

	for (int32 i = 0; i < length; i++) {
		if (character == kContentBreakChars[i])
			return true;
	}

	return false;
}

void SidneyContentNodeText::setWidth(int32 width) {
	_dirty = true;
	_width = width;
}

int32 SidneyContentNodeText::getWidth() {
	return _width;
}

int32 SidneyContentNodeText::getHeightForWidth(int32 width) {
	if (_width != width && width)
		setWidth(width);

	if (_dirty)
		layout();

	return _height;
}

void SidneyContentNodeText::setXY(int32 x, int32 y) {
	_y = y;
	_x = x;

	Point position(x, y);

	setPosition(&position);
}

bool SidneyContentNodeText::getLinkAt(int32 x, int32 y, Common::String &link) {
	if (_links.empty())
		return false;

	int32 offsetX = x - _x;
	int32 offsetY = y - _y;

	if (offsetX < 0)
		offsetX = 0;

	if (offsetY < 0)
		offsetY = 0;

	for (uint32 i = 0; i < _links.size(); i++) {
		const Rect &area = _links[i].area;

		if (area.left <= offsetX && area.top <= offsetY && offsetX <= area.right && offsetY <= area.bottom) {
			link = _links[i].link;
			return true;
		}
	}

	return false;
}

void SidneyContentNodeText::addText(const Common::String &text, Font *font, const Common::String &link, bool bold, bool italic) {
	TextRun run;

	run.font = font;
	run.num = (int32)text.size();
	run.bold = bold;
	run.italic = italic;
	run.link = link;
	_data += text;

	if (!_format.empty() && run.font == _format.back().font && run.link == _format.back().link && run.bold == _format.back().bold && run.italic == _format.back().italic)
		_format.back().num += run.num;
	else
		_format.push_back(run);

	_dirty = true;
}

void SidneyContentNodeText::layout() {
	Common::Array<int32> lineEnds;
	Common::Array<int32> lineHeights;

	while (!_links.empty())
		_links.pop_back();

	_dirty = false;

	int32 length = (int32)_data.size();
	int32 x = _firstLineIndent;

	if (length == 0)
		return;

	if (_format.empty()) {
		warning("SidneyContentNodeText::layout(): the text has no format runs");
		return;
	}

	int32 runIndex = 0;
	Font *font = _format[0].font;
	int32 runEnd = _format[0].num;
	int32 totalHeight = 0;
	int32 openLinks = 0;
	int32 breakX = 0;
	int32 breakPos = 0;
	int32 breakIndex = 0;
	int32 breakRunEnd = 0;
	int32 pos = 0;

	if (!_format[0].link.empty()) {
		LinkArea area;

		area.area = Rect(x, totalHeight, 0, 0);
		area.link = _format[0].link;
		_links.push_back(area);
		openLinks = 1;
	}

	_numLines = 0;

	while (pos < length) {
		bool sawBreak = false;
		bool sawNewline = false;
		int32 lineHeight = 0;
		int32 lineStart = pos;

		while (true) {
			if (x > _width)
				break;

			if (sawNewline)
				break;

			if (pos == runEnd) {
				if (!_format[runIndex].link.empty())
					_links.back().area.right = x;

				if (runIndex + 1 >= (int32)_format.size()) {
					warning("SidneyContentNodeText::layout(): the text runs end before the text");
					runEnd = length + 1;
				} else {
					runIndex++;
					runEnd = _format[runIndex].num + pos;
					font = _format[runIndex].font;

					if (!_format[runIndex].link.empty()) {
						LinkArea area;

						area.area = Rect(x, totalHeight, 0, 0);
						area.link = _format[runIndex].link;
						_links.push_back(area);
						openLinks++;
					}
				}
			}

			if (sawBreak) {
				sawBreak = false;
				breakPos = pos;
				breakIndex = runIndex;
				breakX = x;
				breakRunEnd = runEnd;
			}

			char character = _data[pos];

			if (!font->hasGlyph((byte)character)) {
				if (Gk3Engine::isDeveloperMode())
					warning("Processed a bogus character (%d)", character);

				_data.setChar(' ', pos);
			}

			character = _data[pos];

			if (isBreakChar(character))
				sawBreak = true;

			if (isNewlineChar(character))
				sawNewline = true;
			else
				x += font->getCharWidth(character);

			int32 height = font->getLineHeight() + font->getLineExtra();

			if (lineHeight < height)
				lineHeight = height;

			pos++;

			if (pos >= length)
				break;
		}

		if (!sawNewline && pos < length) {
			if (breakX != 0) {
				x = breakX;
				pos = breakPos;
				runIndex = breakIndex;
				runEnd = breakRunEnd;
				font = _format[runIndex].font;
			} else {
				x -= font->getCharWidth(_data[pos]);
				pos--;
			}
		}

		breakX = 0;

		if (openLinks > 0) {
			int32 bottom = lineHeight + totalHeight;

			while (openLinks > 0) {
				int32 index = (int32)_links.size() - openLinks;

				openLinks--;
				_links[index].area.bottom = bottom;
			}
		}

		if (!_format[runIndex].link.empty()) {
			_links.back().area.right = x;

			LinkArea area;

			area.area = Rect(0, lineHeight + totalHeight, 0, 0);
			area.link = _links.back().link;
			_links.push_back(area);
			openLinks++;
		}

		if (pos == lineStart) {
			warning("SidneyContentNodeText::layout(): the line makes no progress");
			pos++;
		}

		lineEnds.push_back(pos);
		x = 0;
		totalHeight += lineHeight;
		lineHeights.push_back(lineHeight);
		_numLines++;
	}

	_breakOffsets.clear();
	_heights.clear();

	for (int32 i = 0; i < _numLines; i++) {
		_breakOffsets.push_back(lineEnds[i]);
		_heights.push_back(lineHeights[i]);
	}

	_height = totalHeight;

	uint32 linkIndex = 0;

	while (linkIndex < _links.size()) {
		if (_links[linkIndex].area.right - _links[linkIndex].area.left > 0)
			linkIndex++;
		else
			_links.remove_at(linkIndex);
	}

	Rect rect(_x, _y, _x + _width, _y + _height);

	setRect(&rect);
	_textSprite.create("sidneycontentnodetext", _rect.right - _rect.left, _rect.bottom - _rect.top, 0);
	g_engine->fillSpriteRectFactor(_textSprite.getHandle(), 0, nullptr, 1.0f);
	renderText(_textSprite.getHandle());
}

void SidneyContentNodeText::renderText(int sprite) {
	Point size;

	_rect.getSize(&size);

	Rect clip(0, 0, size.x, size.y);

	if (_heights.empty()) {
		warning("SidneyContentNodeText::renderText(): the text has no lines");
		return;
	}

	int32 y = _heights[0];
	int32 nextHeight = 0;
	int32 runBase = 0;
	int32 runIndex = 0;
	int32 runEnd = 0;

	for (int32 line = 0; line < _numLines; line++) {
		int32 x = 0;
		int32 offset;

		if (line == 0)
			x = _firstLineIndent;

		if (line + 1 < _numLines)
			nextHeight = _heights[line + 1];

		if (line != 0) {
			offset = _breakOffsets[line - 1];
		} else {
			runBase = 0;
			runIndex = 0;
			offset = 0;
			runEnd = _format[0].num;
		}

		int32 lineEnd = _breakOffsets[line];

		if (offset < lineEnd) {
			do {
				if (offset >= runEnd) {
					if (runIndex + 1 >= (int32)_format.size()) {
						warning("SidneyContentNodeText::renderText(): the text runs end before the text");
						return;
					}

					runBase += _format[runIndex].num;
					runIndex++;
					runEnd = _format[runIndex].num + runBase;
				}

				int32 segmentEnd = runEnd;

				if (segmentEnd >= lineEnd)
					segmentEnd = lineEnd;

				int32 length = segmentEnd - offset;
				Point position(x, y);
				Font *font = _format[runIndex].font;
				Point textSize;

				font->drawString(sprite, &position, 3, _data.c_str() + offset, length, &clip, nullptr);
				font->measureString(&textSize, _data.c_str() + offset, length);
				offset += length;
				x += textSize.x;
			} while (offset < lineEnd);
		}

		if (offset >= runEnd && runIndex + 1 < (int32)_format.size()) {
			runBase += _format[runIndex].num;
			runIndex++;
			runEnd = _format[runIndex].num + runBase;
		}

		y += nextHeight;
	}
}

void SidneyContentNodeText::draw(int surface, const RectList *clip) {
	if (_dirty)
		layout();

	if (_textSprite.getHandle()) {
		Point position(_rect.left, _rect.top);

		g_engine->blitSpriteClipped(surface, _textSprite.getHandle(), &position, nullptr, clip, nullptr);
	}
}

} // End of namespace Gk3
