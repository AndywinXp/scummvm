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
#include "gk3/interface/background_control.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

BackgroundControl::BackgroundControl(const Rect *rect) : Control(rect), _image(0), _offset(0, 0), _borderColor(0), _tileX(0), _tileY(0), _extraRight(0), _extraBottom(0), _calcImage(0), _calcOffset(0, 0), _calcTileX(0), _calcTileY(0), _tiledRect(0, 0, 0, 0), _tileSize(0, 0), _leftBorder(0, 0, 0, 0), _topBorder(0, 0, 0, 0), _rightBorder(0, 0, 0, 0), _bottomBorder(0, 0, 0, 0) {
	recalcTiling();
}

BackgroundControl::BackgroundControl(const BackgroundControl &other) : Control(other), _image(other._image), _offset(other._offset), _borderColor(other._borderColor), _tileX(other._tileX), _tileY(other._tileY), _extraRight(other._extraRight), _extraBottom(other._extraBottom), _calcImage(other._calcImage), _calcOffset(other._calcOffset), _calcTileX(other._calcTileX), _calcTileY(other._calcTileY), _tiledRect(other._tiledRect), _tileSize(other._tileSize), _leftBorder(other._leftBorder), _topBorder(other._topBorder), _rightBorder(other._rightBorder), _bottomBorder(other._bottomBorder) {
}

BackgroundControl::BackgroundControl(int dynamicCtor) : Control(dynamicCtor), _image(0), _offset(0, 0), _borderColor(0), _tileX(0), _tileY(0), _extraRight(0), _extraBottom(0), _calcImage(0), _calcOffset(0, 0), _calcTileX(0), _calcTileY(0), _tiledRect(0, 0, 0, 0), _tileSize(0, 0), _leftBorder(0, 0, 0, 0), _topBorder(0, 0, 0, 0), _rightBorder(0, 0, 0, 0), _bottomBorder(0, 0, 0, 0) {
}

BackgroundControl::~BackgroundControl() {
}

BackgroundControl *BackgroundControl::createInstance() {
	return new BackgroundControl(0);
}

void BackgroundControl::serializeFieldsCallback(BackgroundControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void BackgroundControl::serializeFields(Persist *persist, int version) {
	const int defaultSpriteHandle = 0;
	const int32 defaultZeroInt = 0;
	const int32 defaultPoint[2] = { 0, 0 };

	persist->persistSpriteHandle("mImage", &_image, &defaultSpriteHandle);
	Persist::persistPointWithDefault(persist, "mOffset", &_offset.x);
	Persist::persistValue(persist, "mBorderColor", &_borderColor);
	Persist::persistValue(persist, "mTileX", &_tileX);
	Persist::persistValue(persist, "mTileY", &_tileY);
	Persist::persistValue(persist, "mExtraRight", &_extraRight);
	Persist::persistValue(persist, "mExtraBottom", &_extraBottom);
	persist->persistSpriteHandle("mCalcImage", &_calcImage, &defaultSpriteHandle);
	Persist::persistPointWithDefault(persist, "mCalcOffset", &_calcOffset.x);
	Persist::persistValue(persist, "mCalcTileX", &_calcTileX, &defaultZeroInt);
	Persist::persistValue(persist, "mCalcTileY", &_calcTileY, &defaultZeroInt);
	Persist::serializeRect(persist, "mTiledRect", &_tiledRect.left, &Rect::zero.left);
	Persist::persistPointOrBytes(persist, "mTileSize", &_tileSize.x, defaultPoint);
	Persist::serializeRect(persist, "mLeftBorder", &_leftBorder.left, &Rect::zero.left);
	Persist::serializeRect(persist, "mTopBorder", &_topBorder.left, &Rect::zero.left);
	Persist::serializeRect(persist, "mRightBorder", &_rightBorder.left, &Rect::zero.left);
	Persist::serializeRect(persist, "mBottomBorder", &_bottomBorder.left, &Rect::zero.left);
}

void BackgroundControl::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	recalcTiling();
}

void BackgroundControl::releaseResources() {
	if (_image)
		g_engine->unloadSpriteIfUnused(_image);
}

void BackgroundControl::setBackground(int image, const Point *offset, uint32 borderColor, int32 tileX, int32 tileY) {
	_image = image;
	_offset = *offset;
	_borderColor = borderColor;
	_tileX = tileX;
	_tileY = tileY;
	recalcTiling();
}

void BackgroundControl::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	int32 left = _rect.left;
	int32 top = _rect.top;
	Rect bounds = _rect;
	RectList clipped;
	if (clip->clip(&bounds, &clipped)) {
		for (uint32 i = 0; i < clipped.getCount(); i++) {
			const Rect &current = clipped.getRect(i);
			Rect border = _leftBorder;
			Rect part;

			border.offset(left, top);

			if (part.intersect(&current, &border))
				g_engine->fillRects(_borderColor, &part, 1);

			border = _topBorder;
			border.offset(left, top);

			if (part.intersect(&current, &border))
				g_engine->fillRects(_borderColor, &part, 1);

			border = _rightBorder;
			border.offset(left, top);

			if (part.intersect(&current, &border))
				g_engine->fillRects(_borderColor, &part, 1);

			border = _bottomBorder;
			border.offset(left, top);

			if (part.intersect(&current, &border))
				g_engine->fillRects(_borderColor, &part, 1);

			if (_calcImage) {
				Rect tiled = _tiledRect;

				tiled.offset(left, top);

				if (part.intersect(&current, &tiled)) {
					int32 shiftX = left + _calcOffset.x;
					int32 shiftY = top + _calcOffset.y;
					Rect area = part;

					area.offset(-shiftX, -shiftY);
					drawTiledArea(surface, left, top, &area);
				}
			}
		}
	}

	clipped.clear();
}

void BackgroundControl::drawTiledArea(int surface, int32 left, int32 top, const Rect *area) {
	int32 tileWidth = _tileSize.x;
	int32 tileHeight = _tileSize.y;
	if (!tileWidth || !tileHeight) {
		warning("BackgroundControl::drawTiledArea(): the tile size is zero");
		return;
	}

	int32 firstTileX = area->left / tileWidth;
	int32 lastTileX = (area->right - 1) / tileWidth;
	int32 firstTileY = area->top / tileHeight;
	int32 lastTileY = (area->bottom - 1) / tileHeight;

	if (_calcTileX < lastTileX)
		lastTileX = _calcTileX;

	if (_calcTileY < lastTileY)
		lastTileY = _calcTileY;

	int32 offsetX = _calcOffset.x + left;
	int32 offsetY = _calcOffset.y + top;

	for (int32 tileY = firstTileY; tileY <= lastTileY; tileY++) {
		Rect tile(tileWidth * firstTileX, tileHeight * tileY, tileWidth + tileWidth * firstTileX, tileHeight + tileHeight * tileY);

		for (int32 tileX = firstTileX; tileX <= lastTileX; tileX++) {
			Point position;

			if (tileY == firstTileY || tileY == lastTileY || tileX == firstTileX || tileX == lastTileX) {
				Rect visible;

				visible.intersect(&tile, area);
				position = Point(visible.left + offsetX, visible.top + offsetY);

				Rect source(visible.left - tile.left, visible.top - tile.top, visible.right - tile.left, visible.bottom - tile.top);

				g_engine->blitSprite(surface, _calcImage, &position, &source, nullptr);
			} else {
				position = Point(tile.left + offsetX, tile.top + offsetY);
				g_engine->blitSprite(surface, _calcImage, &position, nullptr, nullptr);
			}

			tileWidth = _tileSize.x;
			tileHeight = _tileSize.y;
			tile.right += tileHeight;
			tile.left += tileWidth;
		}
	}
}

void BackgroundControl::recalcTiling() {
	int32 width = _rect.right - _rect.left;
	int32 height = _rect.bottom - _rect.top;

	_calcImage = _image;
	if (_calcImage) {
		const Point *size = g_engine->getSpriteSize(_image);

		_tileSize.x = size->x;
		_calcOffset.x = _offset.x;
		_tileSize.y = size->y;
		_calcTileX = _tileX;
		_calcOffset.y = _offset.y;
		_calcTileY = _tileY;

		if (calcAxisTiling(_tileSize.x, width, &_calcTileX, &_calcOffset.x, &_tiledRect.left, &_tiledRect.right)) {
			if (calcAxisTiling(_tileSize.y, height, &_calcTileY, &_calcOffset.y, &_tiledRect.top, &_tiledRect.bottom)) {
				if (_tiledRect.right - _tiledRect.left <= _extraRight || _tiledRect.bottom - _tiledRect.top <= _extraBottom) {
					_calcImage = 0;
				} else {
					Rect outer(0, 0, width, height);

					_tiledRect.bottom -= _extraBottom;
					_tiledRect.right -= _extraRight;
					outer.getBorderRects(&_tiledRect, &_leftBorder, &_topBorder, &_rightBorder, &_bottomBorder);
				}
			}
		}
	}

	if (!_calcImage) {
		_calcOffset = Point(0, 0);
		_calcTileX = 0;
		_calcTileY = 0;
		_tiledRect = Rect(0, 0, 0, 0);
		_tileSize = Point(0, 0);
		_leftBorder = Rect(0, 0, 0, 0);
		_topBorder = Rect(0, 0, 0, 0);
		_rightBorder = Rect(0, 0, 0, 0);
		_bottomBorder = Rect(0, 0, 0, 0);
		_leftBorder.right = width;
		_leftBorder.bottom = height;
	}
}

bool BackgroundControl::calcAxisTiling(int32 tileSize, int32 span, int32 *tileCount, int32 *offset, int32 *start, int32 *end) {
	if (!tileSize) {
		warning("BackgroundControl::calcAxisTiling(): the tile size is zero");
		_calcImage = 0;
		return false;
	}

	bool valid = true;

	if (*tileCount > 0) {
		while (*offset <= -tileSize) {
			*offset += tileSize;
			(*tileCount)--;
		}

		if (*offset < span && *tileCount >= 1) {
			int32 distance = span - *offset;
			int32 quotient = distance / tileSize;
			int32 needed = quotient;

			if (distance % tileSize)
				needed += quotient < 0 ? -1 : 1;

			if (*tileCount > needed)
				*tileCount = needed;
		} else {
			valid = false;
		}
	} else {
		while (*offset - tileSize >= span) {
			*offset -= tileSize;
			(*tileCount)++;
		}

		if (*offset > 0 && *tileCount <= -1) {
			int32 quotient = *offset / tileSize;
			int32 needed = quotient;

			if (*offset % tileSize)
				needed += quotient < 0 ? -1 : 1;

			if (-*tileCount <= needed)
				needed = -*tileCount;

			*tileCount = needed;
			*offset -= tileSize * needed;
		} else {
			valid = false;
		}
	}

	if (!valid)
		_calcImage = 0;

	if (!_calcImage)
		return false;

	int32 first = *offset;
	if (first < 0)
		first = 0;

	*start = first;

	int32 last = *tileCount * tileSize + *offset;
	if (last > span)
		last = span;

	*end = last;
	return true;
}

} // End of namespace Gk3
