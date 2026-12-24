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
#include "gk3/graphics/font.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/scroll_controls.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_db.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/resources/file_mgrs.h"
#include "gk3/sidney/content.h"
#include "gk3/sidney/search_windows.h"
#include "gk3/sidney/yy_parser.h"

namespace Gk3 {

static const char *const kContentBreakChars = " \t-";
static const char *const kContentNewlineChars = "\n\r";
static const int32 kContentBulletGap = 5;
static const int32 kContentScrollBarWidth = 9;
static const int32 kContentScrollBarArrowStep = 15;

SidneyContentNode::SidneyContentNode() : Control(), _x(0), _y(0) {
	ClassInfo::registerObject("SidneyContentNode", this);
}

SidneyContentNode::SidneyContentNode(int dynamicCtor) : Control(dynamicCtor), _x(0), _y(0) {
	ClassInfo::registerObject("SidneyContentNode", this);
}

SidneyContentNode::~SidneyContentNode() {
	ClassInfo::unregisterObject("SidneyContentNode", this);
}

ClassInfo *SidneyContentNode::initClassInfo() {
	static const char *const parents[] = {"Control"};

	return new ClassInfo("SidneyContentNode", 1, 52, 500, nullptr, reinterpret_cast<PersistCallbackFunction>(&SidneyContentNode::serializeFieldsCallback), nullptr, 1, parents);
}

void SidneyContentNode::serializeFieldsCallback(SidneyContentNode *object, Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "mX", &object->_x, &defaultZero);
	Persist::persistValue(persist, "mY", &object->_y, &defaultZero);
}

void SidneyContentNode::setXY(int32 x, int32 y) {
	_x = x;
	_y = y;
}

void SidneyContentNode::getXY(int32 *x, int32 *y) {
	*y = _y;
	*x = _x;
}

SidneyContentNodeImage::SidneyContentNodeImage() : SidneyContentNode(), _dirty(false), _width(0), _sprite(0) {
	ClassInfo::registerObject("SidneyContentNodeImage", this);
}

SidneyContentNodeImage::SidneyContentNodeImage(int dynamicCtor) : SidneyContentNode(dynamicCtor), _dirty(false), _width(0), _sprite(0) {
	ClassInfo::registerObject("SidneyContentNodeImage", this);
}

SidneyContentNodeImage::~SidneyContentNodeImage() {
	ClassInfo::unregisterObject("SidneyContentNodeImage", this);
}

ClassInfo *SidneyContentNodeImage::initClassInfo() {
	static const char *const parents[] = {"SidneyContentNode"};

	return new ClassInfo("SidneyContentNodeImage", 1, 64, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyContentNodeImage::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyContentNodeImage::serializeFieldsCallback), nullptr, 1, parents);
}

void *SidneyContentNodeImage::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyContentNodeImage", kInstanceKindHeap);
}

void SidneyContentNodeImage::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyContentNodeImage *SidneyContentNodeImage::createInstance() {
	return new SidneyContentNodeImage(0);
}

void SidneyContentNodeImage::serializeFieldsCallback(SidneyContentNodeImage *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyContentNodeImage::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const bool defaultFalse = false;
	const int defaultSpriteHandle = 0;

	Persist::persistBool(persist, "mDirty", &_dirty, &defaultFalse);
	Persist::persistValue(persist, "mWidth", &_width, &defaultZero);
	persist->persistSpriteHandle("mSprite", &_sprite, &defaultSpriteHandle);
}

void SidneyContentNodeImage::setWidth(int32 width) {
	_width = width;
}

int SidneyContentNodeImage::getNodeType() {
	return 1;
}

bool SidneyContentNodeImage::isInline() {
	return true;
}

bool SidneyContentNodeImage::getLinkAt(int32 x, int32 y, Common::String &link) {
	return false;
}

int32 SidneyContentNodeImage::getWidth() {
	return g_engine->getSpriteSize(_sprite)->x;
}

int32 SidneyContentNodeImage::getHeightForWidth(int32 width) {
	return g_engine->getSpriteSize(_sprite)->y;
}

void SidneyContentNodeImage::setSprite(const Common::String &name) {
	int sprite = g_engine->getSprite(name.c_str(), 0, 0);

	if (_sprite != sprite) {
		_sprite = sprite;
		_dirty = true;
	}
}

void SidneyContentNodeImage::setXY(int32 x, int32 y) {
	_y = y;
	_x = x;

	Point position(x, y);

	moveTo(&position);
}

void SidneyContentNodeImage::draw(int surface, const RectList *clip) {
	if (_dirty) {
		const Point *size = g_engine->getSpriteSize(_sprite);
		int32 width = size->x;
		int32 height = size->y;

		_dirty = false;

		if (width > _width)
			width = _width;

		Rect oldRect = _rect;
		Rect newRect(_x, _y, _x + width, _y + height);

		setRect(&newRect);

		if (oldRect.left == newRect.left && oldRect.top == newRect.top && oldRect.right == newRect.right && oldRect.bottom == newRect.bottom)
			invalidate();

		if (!_visible)
			setVisible(true);
	}

	if (!_visible)
		return;

	if (_sprite) {
		RectList clipped;
		Rect bounds = _rect;

		if (clip->clip(&bounds, &clipped)) {
			Point position(_rect.left, _rect.top);

			g_engine->blitSpriteClipped(surface, _sprite, &position, nullptr, &clipped, nullptr);
		}
	}
}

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
	ClassInfo::registerObject("SidneyContentNodeText", this);
	_textSprite.create("sidneycontentnodetext", 1, 1, 0);
}

SidneyContentNodeText::SidneyContentNodeText(int dynamicCtor) : SidneyContentNode(dynamicCtor), _width(0), _height(0), _firstLineIndent(0), _dirty(false), _numLines(0) {
	ClassInfo::registerObject("SidneyContentNodeText", this);
}

SidneyContentNodeText::~SidneyContentNodeText() {
	ClassInfo::unregisterObject("SidneyContentNodeText", this);
	_textSprite.release();
}

ClassInfo *SidneyContentNodeText::initClassInfo() {
	static const char *const parents[] = {"SidneyContentNode"};

	return new ClassInfo("SidneyContentNodeText", 3, 224, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyContentNodeText::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyContentNodeText::serializeFieldsCallback), nullptr, 1, parents);
}

void *SidneyContentNodeText::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyContentNodeText", kInstanceKindHeap);
}

void SidneyContentNodeText::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

			if (!font->acceptsChar((byte)character)) {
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
				x += font->getLayoutCharWidth(character);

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
				x -= font->getLayoutCharWidth(_data[pos]);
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

		lineEnds.push_back(pos - ((g_engine->isChineseBuild() && (_numLines % 2)) ? 1 : 0));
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

SidneyContentNodeList::SidneyContentNodeList() : SidneyContentNodeText(), _sprite(0) {
	ClassInfo::registerObject("SidneyContentNodeList", this);
	_sprite = g_engine->getSprite("sidneybullet", 0, 0);
	_firstLineIndent = g_engine->getSpriteSize(_sprite)->x + kContentBulletGap;
}

SidneyContentNodeList::SidneyContentNodeList(int dynamicCtor) : SidneyContentNodeText(dynamicCtor), _sprite(0) {
	ClassInfo::registerObject("SidneyContentNodeList", this);
}

SidneyContentNodeList::~SidneyContentNodeList() {
	ClassInfo::unregisterObject("SidneyContentNodeList", this);
}

ClassInfo *SidneyContentNodeList::initClassInfo() {
	static const char *const parents[] = {"SidneyContentNodeText"};

	return new ClassInfo("SidneyContentNodeList", 1, 232, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyContentNodeList::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyContentNodeList::serializeFieldsCallback), nullptr, 1, parents);
}

void *SidneyContentNodeList::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyContentNodeList", kInstanceKindHeap);
}

void SidneyContentNodeList::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

SidneyContentNodeP::SidneyContentNodeP() : SidneyContentNode(), _height(0), _width(0) {
	ClassInfo::registerObject("SidneyContentNodeP", this);
}

SidneyContentNodeP::SidneyContentNodeP(int dynamicCtor) : SidneyContentNode(dynamicCtor), _height(0), _width(0) {
	ClassInfo::registerObject("SidneyContentNodeP", this);
}

SidneyContentNodeP::~SidneyContentNodeP() {
	ClassInfo::unregisterObject("SidneyContentNodeP", this);
}

ClassInfo *SidneyContentNodeP::initClassInfo() {
	static const char *const parents[] = {"SidneyContentNode"};

	return new ClassInfo("SidneyContentNodeP", 1, 64, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyContentNodeP::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyContentNodeP::serializeFieldsCallback), nullptr, 1, parents);
}

void *SidneyContentNodeP::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyContentNodeP", kInstanceKindHeap);
}

void SidneyContentNodeP::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyContentNodeP *SidneyContentNodeP::createInstance() {
	return new SidneyContentNodeP(0);
}

void SidneyContentNodeP::serializeFieldsCallback(SidneyContentNodeP *object, Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "mHeight", &object->_height, &defaultZero);
	Persist::persistValue(persist, "mWidth", &object->_width, &defaultZero);
}

void SidneyContentNodeP::draw(int surface, const RectList *clip) {
}

void SidneyContentNodeP::setXY(int32 x, int32 y) {
}

void SidneyContentNodeP::setWidth(int32 width) {
	_width = width;
}

int32 SidneyContentNodeP::getWidth() {
	return _width;
}

int32 SidneyContentNodeP::getHeightForWidth(int32 width) {
	return _height;
}

int SidneyContentNodeP::getNodeType() {
	return 3;
}

bool SidneyContentNodeP::isInline() {
	return true;
}

bool SidneyContentNodeP::getLinkAt(int32 x, int32 y, Common::String &link) {
	return false;
}

SidneyContentWindow::SidneyContentWindow() : ParentControl(), ScrollTarget(), _parser(nullptr), _scrollBar(nullptr), _pos(0), _drawWidth(0), _parent(nullptr), _textControl(), _backdrop(0, 1.0f) {
	ClassInfo::registerObject("SidneyContentWindow", this);
	createParser();
}

SidneyContentWindow::SidneyContentWindow(int dynamicCtor) : ParentControl(dynamicCtor), ScrollTarget(dynamicCtor), _parser(nullptr), _scrollBar(nullptr), _pos(0), _drawWidth(0), _parent(nullptr), _textControl(dynamicCtor), _backdrop(dynamicCtor) {
	ClassInfo::registerObject("SidneyContentWindow", this);
}

SidneyContentWindow::~SidneyContentWindow() {
	ClassInfo::unregisterObject("SidneyContentWindow", this);
	delete _scrollBar;
	delete _parser;
	g_engine->setSidneyContentParser(nullptr);

	while (!_nodes.empty()) {
		delete _nodes.back();
		_nodes.pop_back();
	}

	removeChild(&_backdrop);
}

ClassInfo *SidneyContentWindow::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "ScrollTarget"};

	return new ClassInfo("SidneyContentWindow", 3, 416, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyContentWindow::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyContentWindow::serializeFieldsCallback), nullptr, 2, parents);
}

void *SidneyContentWindow::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyContentWindow", kInstanceKindHeap);
}

void SidneyContentWindow::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyContentWindow *SidneyContentWindow::createInstance() {
	return new SidneyContentWindow(0);
}

void SidneyContentWindow::serializeFieldsCallback(SidneyContentWindow *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyContentWindow::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	persist->persistInstanceReference("mpScrollBar", (void **)&_scrollBar, ClassInfo::findByName("ScrollBar"));
	Persist::persistValue(persist, "mPos", &_pos, &defaultZero);
	Persist::persistValue(persist, "mDrawWidth", &_drawWidth, &defaultZero);
	persist->persistPointerDeque("mNodes", &_nodes, false, "SidneyContentNode");
	persist->persistInstanceReference("mpParent", (void **)&_parent, ClassInfo::findByName("SearchWindow"));
	persist->comment("member: type=%s, owner type=%s", "TextControl", "SidneyContentWindow");
	persist->comment("member: type=%s, owner type=%s", "ColorControl", "SidneyContentWindow");

	if (!persist->isSaving())
		createParser();
}

void SidneyContentWindow::createParser() {
	_parser = new Cow();
	g_engine->setSidneyContentParser(_parser);
}

void SidneyContentWindow::setup(const Rect *rect, SearchWindow *parent) {
	setRect(rect);
	_parent = parent;

	ScrollBarSkin skin;

	skin.position = Point(rect->right - kContentScrollBarWidth, rect->top);
	skin.size = Point(kContentScrollBarWidth, rect->bottom - rect->top);
	skin.buttonSize = Point(kContentScrollBarWidth, kContentScrollBarWidth);

	for (int i = 0; i < 4; i++) {
		skin.upButtonSprites[i] = "s_slider_uparrow";
		skin.downButtonSprites[i] = "s_slider_dwnarrow";
	}

	skin.thumbColor = 0x808080;
	skin.backgroundSprite = nullptr;
	skin.maxPosition = 1;
	skin.viewArea = rect->bottom - rect->top;
	_scrollBar = new ScrollBar(&skin, static_cast<ScrollTarget *>(this));
	_scrollBar->setVisible(true);
	_scrollBar->setArrowScrollByValue(kContentScrollBarArrowStep);
	addChildFirst(_scrollBar, true);
	_drawWidth = rect->right - rect->left - kContentScrollBarWidth - 1;

	if (_backdrop._darkness != 0.5f) {
		_backdrop._darkness = 0.5f;
		_backdrop.refresh();
	}

	if (_backdrop._color != 0) {
		_backdrop._color = 0;
		_backdrop.refresh();
	}

	addChildLast(&_backdrop, true);
	updateBackdrop("sidneysearchdefaultback");
}

void SidneyContentWindow::updateBackdrop(const char *spriteName) {
	Rect rect = _rect;

	_backdrop.setRect(&rect);

	if (!_backdrop.isVisible())
		_backdrop.setVisible(true);
}

void SidneyContentWindow::onScroll(int position) {
	_pos = position;
	layoutNodes();
}

int SidneyContentWindow::onLeftClick(const Point *point, int buttons) {
	Common::String link;
	int32 x = point->x;
	int32 y = point->y;

	if (forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick))
		return 1;

	bool found = false;

	for (uint32 i = 0; i < _nodes.size() && !found; i++) {
		SidneyContentNode *node = _nodes[i];
		int32 nodeX;
		int32 nodeY;

		node->getXY(&nodeX, &nodeY);

		int32 right = nodeX + node->getWidth();
		int32 bottom = nodeY + node->getHeightForWidth(0);

		if (x >= nodeX && x <= right && y >= nodeY && y <= bottom && node->getLinkAt(x, y, link)) {
			if (_parent)
				_parent->navigateTo(link);

			found = true;
		}
	}

	return found;
}

int SidneyContentWindow::onMouseMove(const Point *point) {
	Common::String link;
	int32 x = point->x;
	int32 y = point->y;

	if (!forwardPointEvent(point, &EventHandler::onMouseMove)) {
		CursorSpec *cursor = nullptr;
		bool found = false;

		for (uint32 i = 0; i < _nodes.size() && !found; i++) {
			SidneyContentNode *node = _nodes[i];
			int32 nodeX;
			int32 nodeY;

			node->getXY(&nodeX, &nodeY);

			int32 right = nodeX + node->getWidth();
			int32 bottom = nodeY + node->getHeightForWidth(0);

			if (x >= nodeX && x <= right && y >= nodeY && y <= bottom && node->getLinkAt(x, y, link)) {
				cursor = g_engine->getApp()->getCursorMgr()->getSpec("c_zoom", 0);
				found = true;
			}
		}

		if (!found) {
			cursor = g_engine->getApp()->getCursorMgr()->getSpec("c_point", 0);
			link = "";
		}

		setCursor(cursor);

		if (Gk3Engine::isDeveloperMode()) {
			if (_parent)
				_parent->setStatusText(link);
			else
				warning("SidneyContentWindow::onMouseMove(): the window has no parent");
		}
	}

	return 1;
}

void SidneyContentWindow::setNodes(StdDeque<SidneyContentNode *> *nodes) {
	while (!_nodes.empty()) {
		delete _nodes.back();
		_nodes.pop_back();
	}

	_nodes = *nodes;

	for (uint32 i = 0; i < _nodes.size(); i++)
		_nodes[i]->setWidth(_drawWidth);

	_scrollBar->setThumbPosition(1, true);
	layoutNodes();
}

void SidneyContentWindow::layoutNodes() {
	Rect rect = _rect;
	int32 width = rect.right - rect.left;
	int32 currentX = 0;
	int32 rowTop = 0;
	int32 bottom = 0;

	for (uint32 i = 0; i < _nodes.size(); i++) {
		SidneyContentNode *node = _nodes[i];

		if (node->isInline()) {
			if (node->getWidth() > width - currentX) {
				int32 top = rect.top - _pos;

				currentX = 0;
				rowTop = bottom;
				node->setXY(rect.left, bottom + top);
			} else {
				node->setXY(currentX + rect.left, rowTop + rect.top - _pos);
			}

			currentX += node->getWidth() + 1;

			int32 nodeBottom = rowTop + node->getHeightForWidth(0);

			if (bottom < nodeBottom)
				bottom = nodeBottom;
		}
	}

	int32 maxPosition = rect.top - rect.bottom + bottom + 1;

	if (maxPosition < 0)
		maxPosition = 0;

	if (_scrollBar)
		_scrollBar->setMaxPosition(maxPosition);

	invalidate();
}

void SidneyContentWindow::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	ParentControl::draw(surface, clip);

	Rect bounds = _rect;
	RectList clipped;

	if (clip->clip(&bounds, &clipped)) {
		for (uint32 i = 0; i < _nodes.size(); i++)
			_nodes[i]->draw(surface, &clipped);
	}
}

void SidneyContentWindow::clear() {
	while (!_nodes.empty()) {
		delete _nodes.back();
		_nodes.pop_back();
	}

	layoutNodes();

	if (_visible)
		hide();

	_scrollBar->setThumbPosition(0, true);
}

bool SidneyContentWindow::loadHtml(const Common::String &name) {
	int fileHandle = 0;
	bool result = false;

	g_engine->getFileMgr()->open(&fileHandle, name.c_str(), 1);
	_parser->yyReset();
	_parser->setInputHandle(fileHandle);

	if (!fileHandle) {
		warning("SidneyContentWindow::loadHtml(): unable to open '%s'", name.c_str());
		return false;
	}

	YyParse parse(g_engine->getFileMgr()->getFileSize(fileHandle));

	if (!parse.yyParse(_parser)) {
		setNodes(_parser->finishNodes());

		if (!_visible)
			setVisible(true);

		_parser->reset();
		_parser->yyReset();
		result = true;
	}

	g_engine->getFileMgr()->close(fileHandle);
	return result;
}

} // End of namespace Gk3
