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

#ifndef GK3_GAME_COLLISION_H
#define GK3_GAME_COLLISION_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/stablemap.h"

#include "gk3/base/geometry_types.h"
#include "gk3/base/math_types.h"
#include "gk3/base/notify_targets.h"

namespace Gk3 {

class Actor;
class ClassInfo;
class Notify;
class Persist;

class Collision : public Subject {
public:
	static const uint8 kCellBlocked = 0xFF;
	static const uint8 kCellWalkerSpecial = 23;
	static const uint8 kCellExpensive = 7;

	Collision();
	explicit Collision(int dynamicCtor);
	~Collision() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Collision *object, Persist *persist, int version);
	static Collision *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

	bool loadBoundMap(const char *name, const float *worldSize, const float *offset);
	static uint8 *readBoundMapBmp(int file, const char *name, Point *size, uint32 *palette, int32 *numColors);
	bool setBoundMap(uint8 *map, const Point *size, const float *worldSize, const float *offset);
	void worldToMap(float x, float z, int32 *outX, int32 *outY) const;
	Vec2 *mapToWorld(const Point *cell, Vec2 *out) const;
	Point *worldToMapClamped(Point *out, const float *pos) const;
	void setLocalBoundCell(int32 x, int32 y, int value, bool notify);
	void raiseLocalBoundCell(int32 x, int32 y, int value, bool notify);
	void addModelBlock(int model);
	void removeModelBlock(int model);
	int32 *findBlockedRegion(int region);
	int32 *findExpensiveRegion(int region);
	void blockRegion(int region, int assocRegion);
	void unblockRegion(int region, int assocRegion);
	bool isPointInRegion(const float *pos, int region);
	void initLocalBoundMap(bool notify);
	int32 getWalkerRadiusCells(Actor *actor) const;
	void rebuildLocalBoundMap(bool notify);
	void markWalkerPosition(Actor *actor, int32 radius, bool notify);
	void openSpecialPoint(const float *pos);
	void closeSpecialPoint(const float *pos);
	bool isAreaBlocked(const float *pos);
	bool isSameCell(const float *posA, const float *posB);
	void blockRect(const Rect *rect);
	void markWalkerRings(const Point *cell, int32 radius, bool notify);
	void markRing(const Point *cell, int32 radius, int value, bool notify);
	uint8 getBoundCellAt(const float *pos);
	uint8 getLocalCellAt(const float *pos);
	bool hasRegionValue(int value) const;
	int findPath(float startAngle, const float *startPos, float goalAngle, const float *goalPos, float walkerRadius, Common::Array<Vec2> *outPath, bool trim);
	void getWorldExtents(float *outMin, float *outMax);
	void moveActorFromRegion(Actor *actor, int region, float heading, const Notify *notify);
	bool isInsideMap(const float *pos) const;
	bool isWalkable(const float *pos);
	void dumpMap(const float *marker);

	const Vec2 *getWorldSize() const { return &_worldSize; }

private:
	friend class WalkerBoundaryGizmo;

	Point _mapSize;
	Vec2 _worldSize;
	Vec2 _boundWorldOffset;
	Vec2 _sizeOfHalfSquare;
	uint8 *_boundMap;
	uint8 *_localBoundMap;
	Vec2 _worldToMapScale;
	Common::Array<int32> _blockedRegions;
	Common::Array<int32> _expensiveRegions;
	Common::StableMap<int32, int32> _regionAssoc;
	Common::StableMap<int32, Rect> _modelBlock;
	uint32 _palette[256];
	int32 _numPaletteEntries;
};

} // End of namespace Gk3

#endif // GK3_GAME_COLLISION_H
