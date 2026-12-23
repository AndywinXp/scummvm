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

#ifndef GK3_GAME_SPRITE_NODE_H
#define GK3_GAME_SPRITE_NODE_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/base/point.h"
#include "gk3/base/rect.h"
#include "gk3/graphics/blit_fx.h"

namespace Gk3 {

class GSurface;

class SpriteNode {
public:
	SpriteNode(int type, int flags);
	virtual ~SpriteNode();

	virtual bool setRect(const Rect *rect);
	virtual bool setSourceRect(const Rect *rect);
	virtual void moveTo(const Point *position);
	virtual void adjustHideCount(bool show);

	void addChild(SpriteNode *child);
	void setSpriteHandle(int handle);
	void setColorKey(const BlitFx *colorKey);
	void clearColorKey();
	void moveBy(int32 deltaX, int32 deltaY);
	void markDirty();
	bool needsRedraw();
	bool redraw(GSurface *surface, bool force);
	bool drawSelf(GSurface *surface);
	SpriteNode *getEffectiveParent();
	const Rect *getParentRect();
	bool anyDescendantNeedsRedraw();
	bool isDrawable();

	int getSpriteHandle() const { return _spriteHandle; }
	const Rect *getRect() const { return &_rect; }
	const Rect *getSourceRect() const { return &_sourceRect; }
	int getHideCount() const { return _hideCount; }

protected:
	int _type;
	uint32 _flags;
	int _spriteHandle;
	BlitFx _colorKey;
	bool _colorKeyEnabled;
	Rect _rect;
	Rect _sourceRect;
	bool _dirty;
	int _hideCount;
	SpriteNode *_parent;
	Common::Array<SpriteNode *> _children;
};

} // End of namespace Gk3

#endif // GK3_GAME_SPRITE_NODE_H
