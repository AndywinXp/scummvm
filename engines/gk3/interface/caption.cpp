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
#include "gk3/base/timer.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/caption.h"
#include "gk3/interface/caption_mgr.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const char *const kBreakChars = " \t-/";
static const char *const kDefaultFontName = "f_cherryred";

Caption::Caption(const Point *lowerLeft, int width, const char *text, Font *font) : Control(), GNotifyTarget(), _handle(0), _font(font), _numLines(0), _yOffset(0), _width(width), _lowerLeft(*lowerLeft), _timer(nullptr) {
	memset(_breakOffsets, 0, sizeof(_breakOffsets));
	memset(_xOffsets, 0, sizeof(_xOffsets));
	_handle = g_engine->getCaptionNextHandle()++;
	_text = text;

	if (!_font)
		_font = g_engine->getFontMgr()->getFont(kDefaultFontName);

	layoutText();
}

Caption::Caption(int dynamicCtor) : Control(dynamicCtor), GNotifyTarget(dynamicCtor), _handle(0), _font(nullptr), _numLines(0), _yOffset(0), _width(0), _lowerLeft(0, 0), _timer(nullptr) {
	memset(_breakOffsets, 0, sizeof(_breakOffsets));
	memset(_xOffsets, 0, sizeof(_xOffsets));
}

Caption::~Caption() {
	if (_timer)
		_timer->destroy();
}

Caption *Caption::createInstance() {
	return new Caption(0);
}

void Caption::serializeFieldsCallback(Caption *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Caption::serializeStatics(Persist *persist) {
	const uint32 defaultZeroUnsigned = 0;

	Persist::persistValue(persist, "mNextHandle", &g_engine->getCaptionNextHandle(), &defaultZeroUnsigned);
}

void Caption::serializeFields(Persist *persist, int version) {
	const uint32 defaultZeroUnsigned = 0;
	const int32 defaultZeroInt = 0;
	const int32 defaultOrigin[2] = { 0, 0 };

	Persist::persistValue(persist, "mHandle", &_handle, &defaultZeroUnsigned);
	Persist::persistString(persist, "mText", &_text);
	Gk3Engine::persistFont(persist, "mFont", &_font);
	Persist::persistValue(persist, "mNumLines", &_numLines, &defaultZeroInt);
	persist->serializeIntVectorRange("mBreakOffsets", _breakOffsets, _xOffsets, 1);
	persist->serializeIntVectorRange("mXOffsets", _xOffsets, &_xOffsets[kMaxLines], 1);
	Persist::persistValue(persist, "mYOffset", &_yOffset, &defaultZeroInt);
	Persist::persistValue(persist, "mWidth", &_width, &defaultZeroInt);
	Persist::persistPointOrBytes(persist, "mLowerLeft", &_lowerLeft.x, defaultOrigin);
	persist->persistInstanceReference("mpTimer", (void **)&_timer, ClassInfo::findByName("Timer"));
}

void Caption::layoutText() {
	int32 widths[kMaxLines];

	memset(widths, 0, sizeof(widths));

	if (!_text.empty()) {
		int32 length = _text.size();

		_numLines = _font->wordWrap(_breakOffsets, widths, kMaxLines, kBreakChars, _width, _text.c_str(), length);
		if (_numLines > kMaxLines) {
			warning("Caption::layoutText(): the text needs %d lines, only %d are kept", _numLines, (int)kMaxLines);
			_numLines = kMaxLines;
		}

		if (_numLines > 1) {
			int32 firstLineCount = _numLines;
			int32 sum = 0;

			for (int32 i = 0; i < _numLines; i++)
				sum += widths[i];

			int32 maxWidth = sum / firstLineCount;
			while (maxWidth < _width) {
				_numLines = _font->wordWrap(_breakOffsets, widths, kMaxLines, kBreakChars, maxWidth, _text.c_str(), length);
				if (_numLines > kMaxLines) {
					warning("Caption::layoutText(): the text needs %d lines, only %d are kept", _numLines, (int)kMaxLines);
					_numLines = kMaxLines;
				}

				if (firstLineCount >= _numLines)
					break;

				int32 widened = maxWidth + _font->getMaxGlyphWidth() + _font->getCharExtra();

				maxWidth = widened < _width ? widened : _width;
			}
		}

		_yOffset = _font->getLineExtra() + _numLines * (_font->getLineHeight() + _font->getLineExtra());

		for (int32 i = 0; i < _numLines; i++)
			_xOffsets[i] = _width / 2 - widths[i] / 2;
	}

	Point position(_lowerLeft.x, _lowerLeft.y - _yOffset);

	setPosition(&position);

	Point size(_width, _yOffset);

	setSize(&size);
}

void Caption::draw(int surface, const RectList *clip) {
	if (!_visible || _text.empty())
		return;

	Rect rect = _rect;
	RectList clipped;
	if (clip->clip(&rect, &clipped)) {
		int32 lineStep = _font->getLineHeight() + _font->getLineExtra();

		for (uint32 i = 0; i < clipped.getCount(); i++) {
			int32 y = rect.top;

			for (int32 line = 0; line < _numLines; line++) {
				int32 start = line ? _breakOffsets[line - 1] : 0;
				int32 length = _breakOffsets[line] - start;
				Point position(_xOffsets[line], y);

				_font->drawString(surface, &position, 4, _text.c_str() + start, length, &clipped.getRect(i), nullptr);
				y += lineStep;
			}
		}
	}

	clipped.clear();
}

void Caption::setLowerLeft(const Point *lowerLeft) {
	_lowerLeft = *lowerLeft;

	Point position(_lowerLeft.x, _lowerLeft.y - _yOffset);

	setPosition(&position);
}

void Caption::startTimer(int duration, int useTime) {
	_timer = new Timer();
	_timer->setUseTime(useTime);
	_timer->setParent(g_engine->getApp()->getLayerMgr()->getCaptionMgr());
	_timer->setPeriod(duration);
	_timer->getNotify()->setTarget(getHandle());
	_timer->getNotify()->setCode(-1);
	_timer->start();
}

void Caption::onNotifyTarget(int code) {
	g_engine->getApp()->getLayerMgr()->getCaptionMgr()->removeCaption(_handle);
}

} // End of namespace Gk3
