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

#ifndef GK3_GRAPHICS_G_MOUSE_PAINTER_H
#define GK3_GRAPHICS_G_MOUSE_PAINTER_H

#include "common/scummsys.h"

#include "gk3/base/point.h"
#include "gk3/base/rect.h"
#include "gk3/graphics/blit_fx.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class GMousePainter {
public:
	GMousePainter();
	explicit GMousePainter(int dynamicCtor);
	virtual ~GMousePainter();

	virtual void invalidateInterface(int visible);
	virtual Rect getRect(const Point *position);
	virtual void draw(int surface, const Point *position);
	virtual void paintHook4();
	virtual void paintHook5();

	void setSprite(int spriteHandle);
	void setBlitFx(const BlitFx *blitFx);
	void setHotSpot(const Point *hotSpot);
	const Point *getHotSpot() const { return &_hotSpot; }

	void serializeFields(Persist *persist, int version);

	static GMousePainter *getPainter();
	static GMousePainter *createDefaultPainter();
	static void destroyDefaultPainter();
	static void serializeStatics(Persist *persist);

	static void serializeFieldsCallback(GMousePainter *object, Persist *persist, int version);
	static GMousePainter *createInstance();
	static ClassInfo *initClassInfo();

protected:
	int _sprite;
	Point _size;
	BlitFx _blitFx;
	Point _hotSpot;
	GMousePainter *_oldPainter;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_G_MOUSE_PAINTER_H
