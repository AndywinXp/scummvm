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

#ifndef GK3_INTERFACE_SPRITE_CONTROL_H
#define GK3_INTERFACE_SPRITE_CONTROL_H

#include "gk3/graphics/blit_fx.h"
#include "gk3/interface/control.h"

namespace Gk3 {

class SpriteControl : public Control {
public:
	SpriteControl();
	explicit SpriteControl(const Rect *rect);
	SpriteControl(const Point *position, int sprite);
	SpriteControl(const SpriteControl &other);
	explicit SpriteControl(int dynamicCtor);
	~SpriteControl() override;

	void acquireResources() override;
	void releaseResources() override;
	void draw(int surface, const RectList *clip) override;

	virtual void setSprite(const Point *position, int sprite);
	virtual int getSpriteHandle() const;
	virtual bool isPixelOpaque(const Point *point);

	void clearSprite();
	bool isSpritePixelOpaque(const Point *point, int sprite);
	void setBlitFx(const BlitFx &fx) { _blitFx = fx; _useBlitFx = true; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SpriteControl *object, Persist *persist, int version);
	static SpriteControl *createInstance();
	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();

private:
	friend class DebugMgr;

protected:
	int _sprite;
	BlitFx _blitFx;
	bool _useBlitFx;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_SPRITE_CONTROL_H
