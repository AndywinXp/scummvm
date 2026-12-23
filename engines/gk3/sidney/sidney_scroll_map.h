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

#ifndef GK3_SIDNEY_SIDNEY_SCROLL_MAP_H
#define GK3_SIDNEY_SIDNEY_SCROLL_MAP_H

#include "gk3/base/g_notify_target.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/interface/sprite_control.h"

namespace Gk3 {

class ClassInfo;
class Persist;
class SidneyMainMap;
class SidneyMapScreen;
class SidneyMgr;

class SidneyScrollMap : public SpriteControl, public GNotifyTarget {
public:
	SidneyScrollMap();
	explicit SidneyScrollMap(int dynamicCtor);
	~SidneyScrollMap() override;

	void releaseResources() override;
	void draw(int surface, const RectList *clip) override;
	int onLeftUp(const Point *point) override;
	int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) override;
	void onNotifyTarget(int code) override;

	void createSprites();
	void setMainMap(SidneyMainMap *mainMap);
	void setMapScreen(SidneyMapScreen *mapScreen);
	void scrollTo(int32 x, int32 y);
	void clearCollisionSprite();

	int32 getScrollX() const { return _scrollX; }
	int32 getScrollY() const { return _scrollY; }
	int32 getScrollWidth() const { return _width; }
	int32 getScrollHeight() const { return _height; }
	const GAutoSprite *getScrollSprite() const { return &_scrollSprite; }
	const GAutoSprite *getCollisionSprite() const { return &_collisionSprite; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyScrollMap *object, Persist *persist, int version);
	static SidneyScrollMap *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	SidneyMainMap *_mainMap;
	SidneyMapScreen *_mapScreen;
	GAutoSprite _scrollSprite;
	GAutoSprite _collisionSprite;
	SidneyMgr *_sidneyMgr;
	int32 _scrollX;
	int32 _scrollY;
	int32 _width;
	int32 _height;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_SCROLL_MAP_H
