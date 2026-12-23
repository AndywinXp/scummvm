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
#include "gk3/game/sprite_node.h"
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

} // End of namespace Gk3
