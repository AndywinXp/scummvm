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
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/dev/report_graph.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

ReportGraph::ReportGraph(const Rect *rect, uint32 backgroundColor, uint32 foregroundColor, uint32 peakColor) : SpriteControl(rect), _moveResizeUtil(0xFFFF, 0xFFFF) {
	_moveResizeUtil.setControl(this);
	_moveResizeUtil.setConstrainRect(g_engine->getScreenRect());
	_background = backgroundColor;
	_foreground = foregroundColor;
	_peak = peakColor;
	_scale = 1.0f;
	_backInvalid = true;
	resizeBackBuffer(rect);
}

ReportGraph::ReportGraph(int dynamicCtor) : SpriteControl(dynamicCtor), _moveResizeUtil(dynamicCtor), _backInvalid(false), _background(0), _foreground(0), _peak(0), _scale(0.0f) {
}

ReportGraph::~ReportGraph() {
	_backBuffer.release();
}

ReportGraph *ReportGraph::createInstance() {
	return new ReportGraph(0);
}

void ReportGraph::serializeFieldsCallback(ReportGraph *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ReportGraph::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;
	const uint32 defaultZeroUnsigned = 0;
	const float defaultZeroFloat = 0.0f;

	persist->comment("member: type=%s, owner type=%s", "MoveResizeUtil", "ReportGraph");
	_backBuffer.persist(persist, "mBackBuffer");
	Persist::persistBool(persist, "mBackInvalid", &_backInvalid, &defaultFalse);
	Persist::persistHexValue(persist, "mBackground", &_background, &defaultZeroUnsigned);
	Persist::persistHexValue(persist, "mForeground", &_foreground, &defaultZeroUnsigned);
	Persist::persistHexValue(persist, "mPeak", &_peak, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mScale", &_scale, &defaultZeroFloat);
	persist->persistIntDeque("mHistory", &_history, kScopeMember);

	if (!persist->isSaving()) {
		_backInvalid = true;
		invalidate();
	}
}

void ReportGraph::onDisable(int value) {
	_isActive = false;
	_moveResizeUtil.onCaptureLost(value);
}

int ReportGraph::onLeftDown(const Point *point) {
	return _moveResizeUtil.startResize(point) != 0;
}

int ReportGraph::onDragBegin(const Point *point, const Point *delta, int buttons) {
	return _moveResizeUtil.startMove(point, delta, buttons) != 0;
}

int ReportGraph::onDrag(const Point *point, const Point *delta, int buttons) {
	return _moveResizeUtil.updateDrag(point, delta, buttons) != 0;
}

int ReportGraph::onDragEnd(const Point *point, int buttons) {
	return _moveResizeUtil.onMouseUp(point, buttons) != 0;
}

void ReportGraph::setRect(const Rect *rect) {
	Rect constrained;

	_moveResizeUtil.getConstrainedRect(&constrained, rect);
	Control::setRect(&constrained);
}

CursorSpec *ReportGraph::getCursorAt(const Point *point) {
	return _moveResizeUtil.getCursorAt(point);
}

void ReportGraph::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	resizeBackBuffer(newRect);
}

void ReportGraph::clearHistory() {
	for (uint32 i = 0; i < _history.size(); i++)
		_history[i] = -1;

	_backInvalid = true;
	invalidate();
}

void ReportGraph::addSample(int32 value) {
	_history.insert_at(0, value);
	_history.pop_back();
	_backInvalid = true;
	invalidate();
}

void ReportGraph::setScale(float scale) {
	if (ABS((double)_scale - (double)scale) >= 0.0000009999999974752427) {
		_scale = scale;
		_backInvalid = true;
		invalidate();
	}
}

void ReportGraph::draw(int surface, const RectList *clip) {
	if (_visible) {
		if (_backInvalid) {
			renderBackBuffer();
			_backInvalid = false;
		}

		SpriteControl::draw(surface, clip);
		_moveResizeUtil.drawStats(surface, clip);
	}
}

void ReportGraph::resizeBackBuffer(const Rect *rect) {
	int32 width = rect->right - rect->left;
	Point position(_rect.left, _rect.top);

	_backBuffer.create("ReportGraph", width, rect->bottom - rect->top, 0);
	setSprite(&position, _backBuffer.getHandle());

	while (_history.size() > (uint32)width)
		_history.pop_back();

	while (_history.size() < (uint32)width)
		_history.push_back(-1);

	_backInvalid = true;
	invalidate();
}

void ReportGraph::renderBackBuffer() {
	int handle = _backBuffer.getHandle();

	g_engine->fillSpriteRectFactor(handle, _background, nullptr, 1.0f);

	GSprite *sprite = g_engine->getSpriteObject(handle);

	sprite->touch();

	int32 pitch = (uint32)sprite->getSurface()->getPitch() >> 1;

	sprite->touch();

	int32 width = sprite->getSurface()->getWidth();
	int32 height = sprite->getSurface()->getHeight();
	uint16 *column = (uint16 *)sprite->lockBits();
	uint16 peakPixel = (uint16)Gk3Engine::packRgbPixel(_peak & 0xFF, (_peak >> 8) & 0xFF, (_peak >> 16) & 0xFF);
	uint16 foregroundPixel = (uint16)Gk3Engine::packRgbPixel(_foreground & 0xFF, (_foreground >> 8) & 0xFF, (_foreground >> 16) & 0xFF);
	int32 x = 0;

	for (int32 index = _history.size(); index > 0; index--) {
		int32 sample = _history[index - 1];

		if (x >= width) {
			warning("ReportGraph::renderBackBuffer(): the history is wider than the graph");
			break;
		}

		if (sample != -1) {
			int64 top = (int64)((double)sample * _scale);
			if ((int32)top >= height - 1) {
				*column = peakPixel;
				top = height - 2;
			}

			if ((int32)top >= 0) {
				uint16 *pixel = &column[pitch * (height - (int32)top - 1)];
				int32 count = (int32)top + 1;

				do {
					*pixel = foregroundPixel;
					pixel += pitch;
					count--;
				} while (count);
			}
		}

		column++;
		x++;
	}

	sprite->unlockBits();
}

} // End of namespace Gk3
