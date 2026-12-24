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
#include "gk3/base/geometry_types.h"
#include "gk3/game/action_nodes.h"
#include "gk3/game/sub_sprite_sheet.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"

namespace Gk3 {

SpriteNode::SpriteNode(int type, int flags) : _type(type), _flags(flags), _spriteHandle(0), _colorKeyEnabled(false), _rect(0, 0, 0, 0), _sourceRect(0, 0, 0, 0), _dirty(true), _hideCount(0), _parent(nullptr) {
}

SpriteNode::~SpriteNode() {
}

void SpriteNode::addChild(SpriteNode *child) {
	_children.push_back(child);
	child->_parent = this;
}

void SpriteNode::setSpriteHandle(int handle) {
	if (_spriteHandle != handle) {
		_spriteHandle = handle;

		if (_hideCount == 0)
			_dirty = true;
	}
}

void SpriteNode::setColorKey(const BlitFx *colorKey) {
	if (!colorKey->function) {
		clearColorKey();
		return;
	}

	if (memcmp(&_colorKey, colorKey, sizeof(BlitFx)) != 0 || !_colorKeyEnabled) {
		_colorKey = *colorKey;
		_colorKeyEnabled = true;

		if (!_hideCount)
			_dirty = true;
	}
}

void SpriteNode::clearColorKey() {
	if (_colorKeyEnabled && _colorKey.function && !_hideCount)
		_dirty = true;

	_colorKey = BlitFx();
	_colorKeyEnabled = false;
}

bool SpriteNode::setRect(const Rect *rect) {
	int32 width = _rect.right - _rect.left;
	int32 height = _rect.bottom - _rect.top;

	_sourceRect.left = 0;
	_sourceRect.right = width;
	_sourceRect.top = 0;
	_sourceRect.bottom = height;

	bool changed = _rect != *rect;
	if (changed) {
		_rect = *rect;

		if (_hideCount == 0)
			_dirty = true;
	}

	return changed;
}

bool SpriteNode::setSourceRect(const Rect *rect) {
	bool changed = _sourceRect != *rect;
	if (changed) {
		_sourceRect = *rect;

		if (_hideCount == 0)
			_dirty = true;
	}

	return changed;
}

void SpriteNode::moveTo(const Point *position) {
	int32 deltaX = position->x - _rect.left;
	int32 deltaY = position->y - _rect.top;

	for (uint32 i = 0; i < _children.size(); i++)
		_children[i]->moveBy(deltaX, deltaY);

	if (_rect.left != position->x || _rect.top != position->y) {
		_rect.moveTo(position);

		if (!_hideCount)
			_dirty = true;
	}
}

void SpriteNode::moveBy(int32 deltaX, int32 deltaY) {
	Point position(_rect.left + deltaX, deltaY + _rect.top);

	moveTo(&position);
}

void SpriteNode::adjustHideCount(bool show) {
	bool wasVisible = _hideCount == 0;

	if (show)
		_hideCount--;
	else
		_hideCount++;

	if (wasVisible != (_hideCount == 0))
		markDirty();
}

void SpriteNode::markDirty() {
	_dirty = true;

	for (uint32 i = 0; i < _children.size(); i++)
		_children[i]->markDirty();
}

bool SpriteNode::needsRedraw() {
	if (_dirty && !_hideCount)
		return _spriteHandle != 0;

	return false;
}

bool SpriteNode::redraw(GSurface *surface, bool force) {
	bool redrawn = false;
	bool drawable;

	if (!_spriteHandle || _hideCount) {
		drawable = false;
	} else {
		drawable = true;

		if (_type == 1 && (force || needsRedraw() || ((_flags & 2) == 0 && anyDescendantNeedsRedraw()))) {
			GSprite *sprite = g_engine->getSpriteObject(_spriteHandle);
			if (surface == sprite->getSurface() || drawSelf(surface)) {
				redrawn = true;
				force = true;
			}

			_dirty = false;
		}
	}

	if (!_children.empty()) {
		bool childForce = force || ((anyDescendantNeedsRedraw() || needsRedraw()) && isDrawable());
		bool childRedrawn = false;

		for (uint32 i = 0; i < _children.size(); i++) {
			if (_children[i]->redraw(surface, childForce))
				childRedrawn = true;
		}

		if (childRedrawn) {
			redrawn = true;
			force = true;
		}
	}

	if (drawable && _type != 1 && (force || needsRedraw())) {
		if (drawSelf(surface))
			return true;
	}

	return redrawn;
}

bool SpriteNode::drawSelf(GSurface *surface) {
	GSprite *sprite = g_engine->getSpriteObject(_spriteHandle);
	GSurface *source = sprite->getSurface();
	bool drawn = false;
	const Rect *parentRect = getParentRect();
	if (!parentRect) {
		const BlitFx *fx = nullptr;

		if (_colorKeyEnabled && _colorKey.function)
			fx = &_colorKey;

		surface->blit(source, _rect.left, _rect.top, &_sourceRect, fx);
		drawn = true;
	} else {
		Rect clipped;
		if (clipped.intersect(&_rect, parentRect)) {
			int32 destLeft = clipped.left;
			int32 destTop = clipped.top;
			Point delta(_sourceRect.left - _rect.left, _sourceRect.top - _rect.top);
			const BlitFx *fx = nullptr;

			clipped.offset(&delta);

			if (_colorKeyEnabled && _colorKey.function)
				fx = &_colorKey;

			surface->blit(source, destLeft, destTop, &clipped, fx);
			drawn = true;
		}
	}

	_dirty = false;
	return drawn;
}

SpriteNode *SpriteNode::getEffectiveParent() {
	SpriteNode *parent = _parent;
	if (parent && (parent->_type == 2 || (parent->_flags & 1) != 0))
		return parent->getEffectiveParent();

	return parent;
}

const Rect *SpriteNode::getParentRect() {
	SpriteNode *parent = getEffectiveParent();
	if (parent)
		return &parent->_rect;

	return nullptr;
}

bool SpriteNode::anyDescendantNeedsRedraw() {
	for (uint32 i = 0; i < _children.size(); i++) {
		if (_children[i]->needsRedraw() || _children[i]->anyDescendantNeedsRedraw())
			return true;
	}

	return false;
}

bool SpriteNode::isDrawable() {
	if (!_hideCount && _spriteHandle) {
		GSprite *sprite = g_engine->getSpriteObject(_spriteHandle);
		if (sprite->isTransparent() || (_colorKeyEnabled && _colorKey.function))
			return true;
	}

	return false;
}

SubSpriteSheet::SubSpriteSheet() : _sourceSprite(0), _columns(0), _rows(0), _cellWidth(0), _cellHeight(0) {
}

SubSpriteSheet::SubSpriteSheet(int sourceSprite, const Point *grid, bool upsample, int flags) : _sourceSprite(sourceSprite), _columns(grid->x), _rows(grid->y), _cellWidth(0), _cellHeight(0) {
	_sheetSprite.assign(0);

	int32 columns = _columns;
	const Point *spriteSize = g_engine->getSpriteSize(_sourceSprite);
	int32 sourceWidth = spriteSize->x;
	int32 sourceHeight = spriteSize->y;

	if (columns == 1) {
		_cellWidth = sourceWidth - 1;
		_cellHeight = sourceHeight - 1;
		_sheetSprite.create("SubSprite", _cellWidth, _cellHeight, flags);

		Rect sourceRect(1, 1, _cellWidth + 1, _cellHeight + 1);
		Point origin(0, 0);

		g_engine->blitSprite(_sheetSprite.getHandle(), _sourceSprite, &origin, &sourceRect, nullptr);
		return;
	}

	GAutoSprite upsampled;
	int32 workWidth = sourceWidth;
	int32 workHeight = sourceHeight;
	int workSprite = _sourceSprite;

	upsampled.assign(0);
	_cellWidth = sourceWidth;
	_cellHeight = sourceHeight;

	if (upsample) {
		workWidth = sourceWidth * _columns;
		workHeight = sourceHeight * _rows;
		upsampled.create("SubSprite", workWidth, workHeight, flags);

		GSurface *source = g_engine->getSpriteObject(_sourceSprite)->getSurface();
		GSurface *destination = g_engine->getSpriteObject(upsampled.getHandle())->getSurface();
		Rect destinationRect(0, 0, workWidth, workHeight);
		Rect sourceRect(0, 0, sourceWidth, sourceHeight);

		destination->stretchBlit(source, &destinationRect, &sourceRect);
		workSprite = upsampled.getHandle();
	} else {
		_cellWidth /= _columns;
		_cellHeight /= _rows;
	}

	Point regionSize(workWidth - _columns, workHeight - _rows);

	_cellWidth--;
	_cellHeight--;
	_sheetSprite.create("SubSprite", regionSize.x, regionSize.y, flags);

	GSurface *workSurface = g_engine->getSpriteObject(workSprite)->getSurface();
	int32 workPitch = workSurface->getPitch();
	byte *workBits = static_cast<byte *>(workSurface->lock(0xFFFF));
	GSurface *sheetSurface = g_engine->getSpriteObject(_sheetSprite.getHandle())->getSurface();
	int32 sheetPitch = sheetSurface->getPitch();
	int32 sheetWordsPerRow = sheetPitch / 2;
	uint16 *sheetBits = static_cast<uint16 *>(sheetSurface->lock(0xFFFF));
	GAutoSprite halved;
	GSurface *halvedSurface = nullptr;
	int32 halvedPitch = 0;
	uint16 *halvedBits = nullptr;
	Point cellSize(_cellWidth, _cellHeight);
	Point doubleCellSize(2 * _cellWidth, 2 * _cellHeight);

	halved.assign(0);

	if (columns == 4) {
		halved.create("SubSprite", doubleCellSize.x, doubleCellSize.y, flags);
		halvedSurface = g_engine->getSpriteObject(halved.getHandle())->getSurface();
		halvedPitch = halvedSurface->getPitch();
		halvedBits = static_cast<uint16 *>(halvedSurface->lock(0xFFFF));
	}

	int32 rowOffset = workPitch / 2 * (_rows - 1);

	for (int32 row = 0; row < _rows; row++) {
		int32 columnOffset = _columns - 1;

		for (int32 column = 0; column < _columns; column++) {
			const uint16 *shifted = reinterpret_cast<const uint16 *>(workBits + 2 * (rowOffset + columnOffset));
			uint16 *destination = &sheetBits[column * _cellWidth + sheetWordsPerRow * row * _cellHeight];

			if (columns == 4) {
				Gk3Engine::halveImage16(halvedBits, &doubleCellSize, halvedPitch, shifted, &regionSize, workPitch, sheetSurface->getFormat());
				Gk3Engine::halveImage16(destination, &cellSize, sheetPitch, halvedBits, &doubleCellSize, halvedPitch, sheetSurface->getFormat());
			} else {
				Gk3Engine::halveImage16(destination, &cellSize, sheetPitch, shifted, &regionSize, workPitch, sheetSurface->getFormat());
			}

			columnOffset--;
		}

		rowOffset -= workPitch / 2;
	}

	workSurface->unlock();
	sheetSurface->unlock();

	if (halvedSurface)
		halvedSurface->unlock();

	halved.release();
	upsampled.release();
}

SubSpriteSheet::~SubSpriteSheet() {
	_sheetSprite.release();
}

} // End of namespace Gk3
