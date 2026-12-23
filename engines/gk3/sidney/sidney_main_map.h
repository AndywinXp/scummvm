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

#ifndef GK3_SIDNEY_SIDNEY_MAIN_MAP_H
#define GK3_SIDNEY_SIDNEY_MAIN_MAP_H

#include "gk3/base/g_notify_target.h"
#include "gk3/game/std_deque.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/interface/sprite_control.h"

namespace Gk3 {

class ClassInfo;
class Persist;
class SidneyMapScreen;
class SidneyMgr;
class SidneyPrimitive;
class SidneyScrollMap;

class SidneyMainMap : public SpriteControl, public GNotifyTarget {
public:
	SidneyMainMap();
	explicit SidneyMainMap(int dynamicCtor);
	~SidneyMainMap() override;

	void releaseResources() override;
	void onNotifyTarget(int code) override;
	void update(uint32 now) override;
	int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onLeftDown(const Point *point) override;
	int onRightDown(const Point *point) override;
	int onLeftClick(const Point *point, int buttons) override;
	void draw(int surface, const RectList *clip) override;

	StdDeque<SidneyPrimitive *> getPrimitives();
	void createSprites();
	uint32 allocateCollisionColor();
	uint32 getNextCollisionColor(uint32 previousColor);
	void setMapScreen(SidneyMapScreen *mapScreen);
	void setScrollMap(SidneyScrollMap *scrollMap);
	void addPrimitive(SidneyPrimitive *primitive);
	void removePrimitive(SidneyPrimitive *primitive);
	SidneyPrimitive *getSelectedPrimitive();
	void setSelectedPrimitive(SidneyPrimitive *primitive);
	void assignCollisionColors();
	SidneyPrimitive *getPrimitiveAt(const Point *point);
	SidneyPrimitive *findPrimitiveByType(int type);
	SidneyPrimitive *findPrimitive(int type, int locked);
	SidneyPrimitive *findPointNear(int type, int locked, const Point *point);
	SidneyPrimitive *findAnyPointNear(int type, const Point *point);
	int32 findPointsNear(int type, int locked, int32 count, const Point *points, SidneyPrimitive **found, bool snap);
	void clearCollisionSprite();
	void addLockedPoint(const Point *point);
	void addLockedLine(const Point *start, const Point *end);
	void restorePrimitives(int progress);

	int getPrimitiveCount() const { return _primitives.size(); }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyMainMap *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static SidneyMainMap *createInstance();
	static ClassInfo *initClassInfo();

	static const Point kSerpentPoint;
	static const Point kFirstLockedPoint;
	static const Point kSecondLockedPoint;
	static const Point kSerpentBodyPoints[5];

private:
	static uint32 getSpritePixel(const GAutoSprite *sprite, int32 x, int32 y);

	StdDeque<SidneyPrimitive *> _primitives;
	SidneyPrimitive *_selectedPrimitive;
	int32 _primitiveIdStart;
	GAutoSprite _spritePrimitives;
	GAutoSprite _spriteCollision;
	GAutoSprite _spriteColorTest;
	SidneyMgr *_sidneyMgr;
	SidneyScrollMap *_scrollMap;
	SidneyMapScreen *_mapScreen;
	int _mouseState;
	Point _moveOffset;
	bool _collisionColorsDirty;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_MAIN_MAP_H
