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

#include "common/debug.h"
#include "common/endian.h"
#include "common/file.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/notify_targets.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/collision.h"
#include "gk3/game/path_finding.h"
#include "gk3/game/scene.h"
#include "gk3/graphics/geometry_support.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/resources/file_mgrs.h"

namespace Gk3 {

static const float kWalkerBoundLimitMin = -10000000.0f;
static const float kWalkerBoundLimitMax = 10000000.0f;
static const float kRegionStepScale = 2.0f;

Collision::Collision() : Subject(), _boundMap(nullptr), _localBoundMap(nullptr), _numPaletteEntries(0) {
	ClassInfo::registerObject("Collision", this);
	_mapSize.x = 0;
	_mapSize.y = 0;
	_worldSize.x = 0.0f;
	_worldSize.y = 0.0f;
	_boundWorldOffset.x = 0.0f;
	_boundWorldOffset.y = 0.0f;
	_sizeOfHalfSquare.x = 0.0f;
	_sizeOfHalfSquare.y = 0.0f;
	_worldToMapScale.x = 0.0f;
	_worldToMapScale.y = 0.0f;

	for (int32 i = 0; i < 256; i++)
		_palette[i] = 0;
}

Collision::Collision(int dynamicCtor) : Subject(dynamicCtor), _boundMap(nullptr), _localBoundMap(nullptr), _numPaletteEntries(0) {
	ClassInfo::registerObject("Collision", this);
	_mapSize.x = 0;
	_mapSize.y = 0;
	_worldSize.x = 0.0f;
	_worldSize.y = 0.0f;
	_boundWorldOffset.x = 0.0f;
	_boundWorldOffset.y = 0.0f;
	_sizeOfHalfSquare.x = 0.0f;
	_sizeOfHalfSquare.y = 0.0f;
	_worldToMapScale.x = 0.0f;
	_worldToMapScale.y = 0.0f;

	for (int32 i = 0; i < 256; i++)
		_palette[i] = 0;
}

Collision::~Collision() {
	ClassInfo::unregisterObject("Collision", this);
	delete[] _localBoundMap;
	delete[] _boundMap;
}

ClassInfo *Collision::initClassInfo() {
	const char *const parents[] = {Subject::getRegisteredName()};

	return new ClassInfo("Collision", 4, 1164, 500, reinterpret_cast<CreateInstanceFunction>(&Collision::createInstance), reinterpret_cast<PersistCallbackFunction>(&Collision::serializeFieldsCallback), nullptr, 1, parents);
}

void *Collision::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Collision", kInstanceKindHeap);
}

void Collision::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

Collision *Collision::createInstance() {
	return new Collision(0);
}

void Collision::serializeFieldsCallback(Collision *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Collision::serializeFields(Persist *persist, int version) {
	const int32 defaultPoint[2] = { 0, 0 };
	const int32 defaultZeroInt = 0;

	Persist::persistPointOrBytes(persist, "mMapSize", &_mapSize.x, defaultPoint);
	Persist::persistVec2(persist, "mWorldSize", &_worldSize, &Vec2::zero);
	Persist::persistVec2(persist, "mBoundWorldOffset", &_boundWorldOffset, &Vec2::zero);
	Persist::persistVec2(persist, "mSizeOfHalfSquare", &_sizeOfHalfSquare, &Vec2::zero);
	Persist::persistVec2(persist, "mWorldToMapScale", &_worldToMapScale, &Vec2::zero);
	persist->persistIntVector("mBlockedRegions", &_blockedRegions, 1);
	persist->persistIntVector("mExpensiveRegions", &_expensiveRegions, 1);
	persist->persistIntIntMap("mRegionAssoc", &_regionAssoc, 1);
	persist->persistIntRectMap("modelBlock", &_modelBlock, 1);

	int32 cells = _mapSize.x * _mapSize.y;
	if (cells < 0) {
		warning("Collision::serializeFields(): invalid map size %d x %d", _mapSize.x, _mapSize.y);
		cells = 0;
	}

	if (!persist->isSaving()) {
		_boundMap = new uint8[cells];
		_localBoundMap = new uint8[cells];
	}

	persist->persistBinary("mpBoundMap", _boundMap, cells);
	persist->persistBinary("mpLocalBoundMap", _localBoundMap, cells);

	if (Gk3Engine::isDeveloperMode()) {
		persist->persistBinary("mPalette", _palette, 1024);
		Persist::persistValue(persist, "mNumPaletteEntries", &_numPaletteEntries, &defaultZeroInt);
	}
}

bool Collision::loadBoundMap(const char *name, const float *worldSize, const float *offset) {
	if (Gk3Engine::isDeveloperMode()) {
		bool sizeValid = worldSize[0] > kWalkerBoundLimitMin && worldSize[0] < kWalkerBoundLimitMax && worldSize[1] > kWalkerBoundLimitMin && worldSize[1] < kWalkerBoundLimitMax;
		bool offsetValid = offset[0] > kWalkerBoundLimitMin && offset[0] < kWalkerBoundLimitMax && offset[1] > kWalkerBoundLimitMin && offset[1] < kWalkerBoundLimitMax;

		if (!sizeValid)
			warning("Collision::loadBoundMap(): Walker boundary size is bogus");

		if (!offsetValid)
			warning("Collision::loadBoundMap(): Walker boundary offset is bogus");
	}

	char fileName[300];

	Common::strlcpy(fileName, name, sizeof(fileName));
	Common::strlcat(fileName, ".bmp", sizeof(fileName));

	FileMgr *fileMgr = g_engine->getFileMgr();
	int handleStorage = 0;
	int file = *fileMgr->open(&handleStorage, fileName, 1);
	uint8 *map;
	Point size;

	if (file) {
		map = readBoundMapBmp(file, fileName, &size, _palette, &_numPaletteEntries);

		for (int32 i = 0; i < 16; i++)
			_palette[16 + i] = _palette[i];

		fileMgr->close(file);
	} else {
		if (Gk3Engine::isDeveloperMode())
			warning("Collision::loadBoundMap(): Cannot load walker boundary map %s", fileName);

		size.x = 128;
		size.y = 128;
		map = new uint8[0x4000];
		memset(map, 0, 0x4000);
	}

	if (!map) {
		warning("Collision::loadBoundMap(): no map data for %s", fileName);
		map = new uint8[size.x * size.y];
		memset(map, 0, size.x * size.y);
	}

	return setBoundMap(map, &size, worldSize, offset);
}

uint8 *Collision::readBoundMapBmp(int file, const char *name, Point *size, uint32 *palette, int32 *numColors) {
	FileMgr *fileMgr = g_engine->getFileMgr();
	byte fileHeader[14];
	byte infoHeader[40];

	if (fileMgr->read(file, fileHeader, 14, 1) != 1 || READ_LE_UINT16(&fileHeader[0]) != 19778)
		error("%s is not a valid 8-bit or 24-bit BMP file", name);

	if (fileMgr->read(file, infoHeader, 40, 1) != 1)
		error("%s is not a valid 8-bit or 24-bit BMP file", name);

	uint32 headerSize = READ_LE_UINT32(&infoHeader[0]);
	int32 width = READ_LE_INT32(&infoHeader[4]);
	int32 height = READ_LE_INT32(&infoHeader[8]);
	uint16 planes = READ_LE_UINT16(&infoHeader[12]);
	uint16 bitCount = READ_LE_UINT16(&infoHeader[14]);
	uint32 compression = READ_LE_UINT32(&infoHeader[16]);
	int32 colorsUsed = READ_LE_INT32(&infoHeader[32]);
	int32 dataOffset = READ_LE_INT32(&fileHeader[10]);

	if (headerSize != 40 || planes != 1 || compression || (bitCount != 8 && bitCount != 24) || width <= 0 || height <= 0)
		error("%s is not a valid 8-bit or 24-bit BMP file", name);

	int32 stride = ((width * bitCount + 31) >> 3) & ~3;
	int32 bufferSize = stride * height;
	byte *buffer = new byte[bufferSize];
	uint8 *map = nullptr;

	size->x = width;
	size->y = height;

	if (!fileMgr->seek(file, dataOffset, 0) && fileMgr->read(file, buffer, 1, bufferSize) == bufferSize) {
		map = new uint8[height * width];

		uint8 *destination = map;

		if (bitCount == 8) {
			byte *source = buffer + stride * (height - 1);

			for (int32 row = 0; row < height; row++) {
				memcpy(destination, source, width);
				source -= stride;
				destination += width;
			}

			*numColors = colorsUsed ? colorsUsed : 256;

			byte paletteData[1024];

			if (*numColors < 0 || *numColors > 256)
				error("%s is not a valid 8-bit or 24-bit BMP file", name);

			if (fileMgr->seek(file, 54, 0) || fileMgr->read(file, paletteData, 4 * *numColors, 1) != 1)
				g_engine->fatalReadError(name);

			for (int32 i = 0; i < *numColors; i++)
				palette[i] = paletteData[4 * i + 2] | (paletteData[4 * i + 1] << 8) | (paletteData[4 * i] << 16);
		} else {
			if (Gk3Engine::isDeveloperMode())
				warning("Collision::readBoundMapBmp(): %s is a 24-bit file - must be indexed (8-bit) to work as collision map", name);

			byte *source = buffer + stride * (height - 1);

			for (int32 row = 0; row < height; row++) {
				byte *pixel = source;

				for (int32 column = 0; column < width; column++) {
					bool white = pixel[0] == 0xFF && pixel[1] == 0xFF && pixel[2] == 0xFF;

					*destination = white ? 0 : 255;
					destination++;
					pixel += 3;
				}

				source -= stride;
			}

			for (int32 i = 0; i < 256; i++)
				palette[i] = i | (i << 8) | (i << 16);

			*numColors = 256;
		}
	}

	delete[] buffer;
	return map;
}

bool Collision::setBoundMap(uint8 *map, const Point *size, const float *worldSize, const float *offset) {
	_mapSize.x = size->x;
	_mapSize.y = size->y;
	_worldSize.x = worldSize[0];
	_worldSize.y = worldSize[1];
	_boundWorldOffset.x = offset[0];
	_boundWorldOffset.y = offset[1];
	_boundMap = map;
	_worldToMapScale.x = (float)_mapSize.x / _worldSize.x;
	_worldToMapScale.y = (float)_mapSize.y / _worldSize.y;
	_sizeOfHalfSquare.x = 0.5f / _worldToMapScale.x;
	_sizeOfHalfSquare.y = 0.5f / _worldToMapScale.y;
	_localBoundMap = new uint8[_mapSize.x * _mapSize.y];
	initLocalBoundMap(true);

	bool dump = Gk3Engine::isDeveloperMode() && g_engine->getDebugManagerFlag(24);
	if (dump)
		dumpMap(nullptr);

	return dump;
}

void Collision::worldToMap(float x, float z, int32 *outX, int32 *outY) const {
	float scaledZ = z + _boundWorldOffset.y;

	*outX = (int32)(int64)((x + _boundWorldOffset.x) * _worldToMapScale.x);

	int32 cellY = (int32)(int64)(scaledZ * _worldToMapScale.y);

	*outY = _mapSize.y - cellY - 1;
}

Vec2 *Collision::mapToWorld(const Point *cell, Vec2 *out) const {
	Vec2 world;

	Gk3Engine::pixelToWorld(&world, &_mapSize, &_worldSize, cell);
	out->x = world.x;
	out->y = world.y;
	out->x = out->x - _boundWorldOffset.x;
	out->y = out->y - _boundWorldOffset.y;
	out->x = _sizeOfHalfSquare.x + out->x;
	out->y = _sizeOfHalfSquare.y + out->y;
	return out;
}

Point *Collision::worldToMapClamped(Point *out, const float *pos) const {
	int32 cellX;
	int32 cellY;

	worldToMap(pos[0], pos[1], &cellX, &cellY);

	if (cellX >= _mapSize.x)
		cellX = _mapSize.x - 1;
	else if (cellX < 0)
		cellX = 0;

	if (cellY >= _mapSize.y)
		cellY = _mapSize.y - 1;
	else if (cellY < 0)
		cellY = 0;

	out->x = cellX;
	out->y = cellY;
	return out;
}

void Collision::setLocalBoundCell(int32 x, int32 y, int value, bool notify) {
	if (x >= 0 && y >= 0 && x < _mapSize.x && y < _mapSize.y) {
		uint8 cell = value;

		if (value >= 0) {
			if (value > 255)
				cell = 255;
		} else {
			cell = 0;
		}

		_localBoundMap[y * _mapSize.x + x] = cell;

		if (notify)
			notifyObservers();
	}
}

void Collision::raiseLocalBoundCell(int32 x, int32 y, int value, bool notify) {
	if (x >= 0 && y >= 0 && x < _mapSize.x && y < _mapSize.y) {
		int cellValue = value;

		if (value >= 0) {
			if (value > 255)
				cellValue = 255;
		} else {
			cellValue = 0;
		}

		uint8 *cell = &_localBoundMap[y * _mapSize.x + x];
		uint8 currentCost = GridPathFinder::getCellCost(*cell);

		if ((uint8)GridPathFinder::getCellCost(cellValue) > currentCost) {
			*cell = cellValue;

			if (notify)
				notifyObservers();
		}
	}
}

void Collision::addModelBlock(int model) {
	BoundingBox *box = g_engine->getModelBoundingBox(model);
	Vec3 minimum = box->min;
	Vec3 maximum = box->max;
	float pos[2];
	Point first;
	Point second;

	pos[0] = minimum.x;
	pos[1] = minimum.z;
	worldToMapClamped(&first, pos);
	pos[0] = maximum.x;
	pos[1] = maximum.z;
	worldToMapClamped(&second, pos);

	Rect block;

	block.left = second.x >= first.x ? first.x : second.x;
	block.right = first.x < second.x ? second.x : first.x;
	block.top = first.y >= second.y ? first.y : second.y;
	block.bottom = second.y >= first.y ? first.y : second.y;

	if (block.left < 0)
		block.left = 0;

	if (_mapSize.x < block.right)
		block.right = _mapSize.x;

	if (block.bottom < 0)
		block.bottom = 0;

	if (_mapSize.y < block.top)
		block.top = _mapSize.y;

	_modelBlock[model] = block;
	rebuildLocalBoundMap(true);

	StdDeque<Actor *> &actors = g_engine->getCurrentScene()->getSceneData()->getActors();
	for (uint32 i = 0; i < actors.size(); i++)
		actors[i]->getWalkerMgr()->restartCurrentWalk();
}

void Collision::removeModelBlock(int model) {
	_modelBlock.erase(model);
	rebuildLocalBoundMap(true);
}

int32 *Collision::findBlockedRegion(int region) {
	for (uint32 i = 0; i < _blockedRegions.size(); i++) {
		if (_blockedRegions[i] == region)
			return &_blockedRegions[i];
	}

	return nullptr;
}

int32 *Collision::findExpensiveRegion(int region) {
	for (uint32 i = 0; i < _expensiveRegions.size(); i++) {
		if (_expensiveRegions[i] == region)
			return &_expensiveRegions[i];
	}

	return nullptr;
}

void Collision::blockRegion(int region, int assocRegion) {
	if (!findBlockedRegion(region))
		_blockedRegions.push_back(region);

	if (assocRegion != region) {
		_regionAssoc[region] = assocRegion;

		if (!findExpensiveRegion(assocRegion))
			_expensiveRegions.push_back(assocRegion);
	}

	rebuildLocalBoundMap(true);

	StdDeque<Actor *> &actors = g_engine->getCurrentScene()->getSceneData()->getActors();
	for (uint32 i = 0; i < actors.size(); i++)
		actors[i]->getWalkerMgr()->restartCurrentWalk();
}

void Collision::unblockRegion(int region, int assocRegion) {
	int32 *blocked = findBlockedRegion(region);
	if (blocked)
		_blockedRegions.erase(blocked);

	int32 *expensive = findExpensiveRegion(assocRegion);
	if (expensive) {
		Common::StableMap<int32, int32>::iterator found = _regionAssoc.find(region);
		if (found != _regionAssoc.end())
			_regionAssoc.erase(found);

		_expensiveRegions.erase(expensive);
	}

	rebuildLocalBoundMap(true);
}

bool Collision::isPointInRegion(const float *pos, int region) {
	if (region < 128)
		return false;

	if (region > 254)
		return false;

	int32 cellX;
	int32 cellY;

	worldToMap(pos[0], pos[2], &cellX, &cellY);

	if (cellX < 0)
		return false;

	if (cellY < 0)
		return false;

	if (cellX >= _mapSize.x || cellY >= _mapSize.y)
		return false;

	int cellValue = _boundMap[cellY * _mapSize.x + cellX];
	bool result = cellValue == region;

	if (cellValue != region) {
		Common::StableMap<int32, int32>::iterator found = _regionAssoc.find(region);
		if (found != _regionAssoc.end()) {
			int associated = found->second;
			if (associated != region)
				return isPointInRegion(pos, associated);
		}
	}

	return result;
}

void Collision::initLocalBoundMap(bool notify) {
	uint8 blocked[256];
	uint8 expensive[256];

	memset(blocked, 0, sizeof(blocked));
	memset(expensive, 0, sizeof(expensive));

	for (uint32 i = 0; i < _blockedRegions.size(); i++) {
		if (_blockedRegions[i] < 0 || _blockedRegions[i] > 255)
			warning("Collision::initLocalBoundMap(): blocked region %d is out of range", _blockedRegions[i]);
		else
			blocked[_blockedRegions[i]] = 1;
	}

	for (uint32 i = 0; i < _expensiveRegions.size(); i++) {
		if (_expensiveRegions[i] < 0 || _expensiveRegions[i] > 255)
			warning("Collision::initLocalBoundMap(): expensive region %d is out of range", _expensiveRegions[i]);
		else
			expensive[_expensiveRegions[i]] = 1;
	}

	blocked[255] = 1;

	for (int32 i = 0; i < _mapSize.x * _mapSize.y; i++) {
		uint8 value = _boundMap[i];
		if (blocked[value])
			_localBoundMap[i] = 255;
		else if (expensive[value])
			_localBoundMap[i] = 7;
		else if (value >= 0x80)
			_localBoundMap[i] = 0;
		else
			_localBoundMap[i] = value;
	}

	if (notify)
		notifyObservers();
}

int32 Collision::getWalkerRadiusCells(Actor *actor) const {
	int32 radius = (int32)(int64)((_worldToMapScale.y + _worldToMapScale.x) * 0.5f * actor->getWalkerMgr()->getCollisionRadius() + 0.5f);
	if (radius <= 0)
		radius = 1;

	return radius;
}

void Collision::rebuildLocalBoundMap(bool notify) {
	initLocalBoundMap(false);

	for (Common::StableMap<int32, Rect>::iterator it = _modelBlock.begin(); it != _modelBlock.end(); ++it)
		blockRect(&it->second);

	if (notify)
		notifyObservers();
}

void Collision::markWalkerPosition(Actor *actor, int32 radius, bool notify) {
	int32 rings = radius + getWalkerRadiusCells(actor);
	Vec2 walkerPos;

	actor->getWalkerPosXZ(&walkerPos);

	Point cell;

	worldToMapClamped(&cell, &walkerPos.x);
	markWalkerRings(&cell, rings, false);

	ActorWalker *walker = actor->getWalkerMgr();
	if (walker->getCurWalkState() < 3) {
		float collisionRadius = walker->getCollisionRadius();
		double heading = walker->getCurHeading();
		float stepX = sin(heading) * collisionRadius;
		float stepZ = cos(heading) * collisionRadius;
		float ahead[2];
		Point aheadCell;

		ahead[0] = walkerPos.x + stepX;
		ahead[1] = walkerPos.y + stepZ;
		worldToMapClamped(&aheadCell, ahead);

		if (aheadCell.x != cell.x || aheadCell.y != cell.y)
			markWalkerRings(&aheadCell, rings, false);
	}

	if (notify)
		notifyObservers();
}

void Collision::openSpecialPoint(const float *pos) {
	float xz[2];
	Point cell;

	xz[0] = pos[0];
	xz[1] = pos[2];
	worldToMapClamped(&cell, xz);

	if (cell.x >= 0 && cell.y >= 0 && cell.x < _mapSize.x && cell.y < _mapSize.y) {
		uint8 *value = &_localBoundMap[cell.y * _mapSize.x + cell.x];
		if (*value == kCellBlocked)
			*value = kCellWalkerSpecial;
	}
}

void Collision::closeSpecialPoint(const float *pos) {
	float xz[2];
	Point cell;

	xz[0] = pos[0];
	xz[1] = pos[2];
	worldToMapClamped(&cell, xz);

	if (cell.x >= 0 && cell.y >= 0 && cell.x < _mapSize.x && cell.y < _mapSize.y) {
		uint8 *value = &_localBoundMap[cell.y * _mapSize.x + cell.x];
		if (*value == kCellWalkerSpecial)
			*value = kCellBlocked;
	}
}

bool Collision::isAreaBlocked(const float *pos) {
	float xz[2];
	Point cell;

	xz[0] = pos[0];
	xz[1] = pos[2];
	worldToMapClamped(&cell, xz);

	int32 x = cell.x;
	int32 y = cell.y;
	if (x >= 0 && y >= 0 && x < _mapSize.x && y < _mapSize.y) {
		int32 width = _mapSize.x;
		int32 height = _mapSize.y;
		int32 left = x - 1;
		int32 above = y - 1;
		if (left >= 0 && ((above >= 0 && left < width && above < height && _localBoundMap[width * above - 1 + x] != 0xFF) || (left >= 0 && left < width && _localBoundMap[y * width - 1 + x] != 0xFF)))
			return false;

		int32 below = y + 1;
		if (left >= 0 && below >= 0 && left < width && below < height && _localBoundMap[width * below - 1 + x] != 0xFF)
			return false;

		if (above >= 0 && above < height && _localBoundMap[width * above + x] != 0xFF)
			return false;

		uint8 *center = &_localBoundMap[y * width + x];
		if (*center != 0xFF)
			return false;

		if (below >= 0 && below < height && _localBoundMap[width * below + x] != 0xFF)
			return false;

		int32 right = x + 1;
		if (right < 0)
			return true;

		if (above < 0 || right >= width)
			return right < 0 || ((right >= width || center[1] == 0xFF) && (below < 0 || right >= width || below >= height || _localBoundMap[width * below + 1 + x] == 0xFF));

		if (above >= height || _localBoundMap[width * above + 1 + x] == 0xFF)
			return right < 0 || ((right >= width || center[1] == 0xFF) && (below < 0 || right >= width || below >= height || _localBoundMap[width * below + 1 + x] == 0xFF));

		return false;
	}

	return true;
}

bool Collision::isSameCell(const float *posA, const float *posB) {
	float xz[2];
	Point first;
	Point second;

	xz[0] = posA[0];
	xz[1] = posA[2];
	worldToMapClamped(&first, xz);
	xz[0] = posB[0];
	xz[1] = posB[2];
	worldToMapClamped(&second, xz);
	return first.x == second.x && first.y == second.y;
}

void Collision::blockRect(const Rect *rect) {
	int32 left = rect->left;
	int32 top = rect->bottom;
	int32 right = rect->right;
	int32 bottom = rect->top;

	if (top < 0)
		top = 0;

	if (left < 0)
		left = 0;

	if (bottom > _mapSize.y - 1)
		bottom = _mapSize.y - 1;

	if (right > _mapSize.x - 1)
		right = _mapSize.x - 1;

	for (int32 y = top; y <= bottom; y++)
		memset(&_localBoundMap[y * _mapSize.x + left], 255, right - left + 1);

	int32 outerBottom = bottom + 1;
	bool hasTop = true;
	int32 outerTop = top - 1;
	int32 outerLeft = left - 1;
	bool hasBottom = true;
	bool hasRight = true;
	bool hasLeft = true;
	int32 outerRight = right + 1;
	int32 startX = left - 1;

	if (top - 1 < 0) {
		outerTop = 0;
		hasTop = false;
	}

	if (outerLeft < 0) {
		hasLeft = false;
		startX = 0;
	}

	if (outerBottom > _mapSize.y - 1) {
		hasBottom = false;
		outerBottom = _mapSize.y - 1;
	}

	if (outerRight > _mapSize.x - 1) {
		hasRight = false;
		outerRight = _mapSize.x - 1;
	}

	if (hasTop) {
		for (int32 x = startX; x <= outerRight; x++)
			raiseLocalBoundCell(x, outerTop, 7, false);
	}

	if (hasBottom) {
		for (int32 x = startX; x <= outerRight; x++)
			raiseLocalBoundCell(x, outerBottom, 7, false);
	}

	if (hasLeft) {
		for (int32 y = outerTop; y <= outerBottom; y++)
			raiseLocalBoundCell(startX, y, 7, false);
	}

	if (hasRight) {
		while (outerTop <= outerBottom) {
			raiseLocalBoundCell(outerRight, outerTop, 7, false);
			outerTop++;
		}
	}
}

void Collision::markWalkerRings(const Point *cell, int32 radius, bool notify) {
	int value = 23;

	for (int32 i = 0; i < 7; i++) {
		if (i >= radius)
			value--;

		markRing(cell, i, value, false);
	}

	if (notify)
		notifyObservers();
}

void Collision::markRing(const Point *cell, int32 radius, int value, bool notify) {
	if (radius) {
		raiseLocalBoundCell(cell->x - 1, radius + cell->y, value, false);
		raiseLocalBoundCell(cell->x, radius + cell->y, value, false);
		raiseLocalBoundCell(cell->x + 1, radius + cell->y, value, false);
		raiseLocalBoundCell(cell->x - 1, cell->y - radius, value, false);
		raiseLocalBoundCell(cell->x, cell->y - radius, value, false);
		raiseLocalBoundCell(cell->x + 1, cell->y - radius, value, false);
		raiseLocalBoundCell(radius + cell->x, cell->y - 1, value, false);
		raiseLocalBoundCell(radius + cell->x, cell->y, value, false);
		raiseLocalBoundCell(radius + cell->x, cell->y + 1, value, false);
		raiseLocalBoundCell(cell->x - radius, cell->y - 1, value, false);
		raiseLocalBoundCell(cell->x - radius, cell->y, value, false);
		raiseLocalBoundCell(cell->x - radius, cell->y + 1, value, false);

		if (radius > 2) {
			for (int32 i = 2; i < radius; i++) {
				raiseLocalBoundCell(i + cell->x, cell->y - i + radius + 1, value, false);
				raiseLocalBoundCell(i + cell->x, cell->y - radius + i - 1, value, false);
				raiseLocalBoundCell(cell->x - i, cell->y - i + radius + 1, value, false);
				raiseLocalBoundCell(cell->x - i, cell->y - radius + i - 1, value, false);
			}
		}
	} else {
		raiseLocalBoundCell(cell->x, cell->y, value, false);
	}

	if (notify)
		notifyObservers();
}

uint8 Collision::getBoundCellAt(const float *pos) {
	float xz[2];
	Point cell;

	xz[0] = pos[0];
	xz[1] = pos[2];
	worldToMapClamped(&cell, xz);
	return _boundMap[cell.y * _mapSize.x + cell.x];
}

uint8 Collision::getLocalCellAt(const float *pos) {
	float xz[2];
	Point cell;

	xz[0] = pos[0];
	xz[1] = pos[2];
	worldToMapClamped(&cell, xz);
	return _localBoundMap[cell.y * _mapSize.x + cell.x];
}

bool Collision::hasRegionValue(int value) const {
	int32 stride = (_mapSize.x + 3) & ~3;
	int32 offset = 0;

	for (int32 row = 0; row < _mapSize.y; row++) {
		if (offset + _mapSize.x > _mapSize.x * _mapSize.y) {
			warning("Collision::hasRegionValue(): row %d reads past the end of the bound map", row);
			return false;
		}

		for (int32 column = 0; column < _mapSize.x; column++) {
			if (_boundMap[offset + column] == (uint8)value)
				return true;
		}

		offset += stride;
	}

	return false;
}

int Collision::findPath(float startAngle, const float *startPos, float goalAngle, const float *goalPos, float walkerRadius, Common::Array<Vec2> *outPath, bool trim) {
	int result = 0;
	float goalX = goalPos[0];
	float goalZ = goalPos[2];

	outPath->clear();

	uint8 *localMap = _localBoundMap;
	float pos[2];
	Point start;
	Point goal;

	pos[0] = startPos[0];
	pos[1] = startPos[2];
	worldToMapClamped(&start, pos);
	pos[0] = goalX;
	pos[1] = goalZ;
	worldToMapClamped(&goal, pos);

	Point unclamped;

	worldToMap(goalX, goalZ, &unclamped.x, &unclamped.y);

	if (goal.x != unclamped.x || goal.y != unclamped.y) {
		Vec2 world;

		mapToWorld(&unclamped, &world);
		result = 4;
		goalX = world.x;
		goalZ = world.y;
	}

	Vec2 point;

	if (start.x == goal.x && start.y == goal.y) {
		point.x = startPos[0];
		point.y = startPos[2];
		outPath->push_back(point);
		point.x = goalX;
		point.y = goalZ;
		outPath->push_back(point);
		return result | 1;
	}

	int32 maxRange = (int32)(int64)((_worldToMapScale.y + _worldToMapScale.x) * 0.5f * walkerRadius + 0.5f);
	if (maxRange > 0)
		maxRange = maxRange - 1;

	Common::Array<Point> cells;
	int found = GridPathFinder::findGridPath(localMap, &start, &goal, &_mapSize, startAngle, goalAngle, maxRange, &cells);
	int flags = found;
	uint32 count = cells.size();

	if ((found & 1) != 0) {
		result |= found;

		if (count > 1 && trim) {
			int expensiveCost = GridPathFinder::getCellCost(7);

			do {
				const Point &last = cells[count - 1];
				if (GridPathFinder::getCellCost(_localBoundMap[last.x + _mapSize.x * last.y]) != expensiveCost)
					break;

				cells.pop_back();
				flags |= 4;
				count = cells.size();
			} while (count);
		}

		outPath->clear();
		outPath->reserve(count + 2);
		point.x = startPos[0];
		point.y = startPos[2];
		outPath->push_back(point);

		if (count > 1) {
			uint32 first = 0;
			uint32 end = count - 1;

			if ((flags & 2) == 0)
				first = 1;

			if ((flags & 0xC) != 0)
				end = count;

			for (uint32 i = first; i != end; i++) {
				Vec2 world;

				mapToWorld(&cells[i], &world);
				outPath->push_back(world);
			}
		}

		if ((flags & 0xC) == 0) {
			point.x = goalX;
			point.y = goalZ;
			outPath->push_back(point);
		}
	}

	return result;
}

void Collision::getWorldExtents(float *outMin, float *outMax) {
	Point cell;
	Vec2 first;
	Vec2 second;

	cell.x = 0;
	cell.y = 0;
	mapToWorld(&cell, &first);
	cell.x = _mapSize.x - 1;
	cell.y = _mapSize.y - 1;
	mapToWorld(&cell, &second);
	outMin[0] = first.x;
	outMin[2] = first.y;
	outMin[1] = 0.0f;
	outMax[0] = second.x;
	outMax[2] = second.y;
	outMax[1] = 0.0f;
}

void Collision::moveActorFromRegion(Actor *actor, int region, float heading, const Notify *notify) {
	ActorWalker *walker = actor->getWalkerMgr();
	double angle = heading;

	if (heading == 2147483648.0f)
		angle = walker->getCurHeading();

	float step = kRegionStepScale / (_worldToMapScale.y + _worldToMapScale.x);
	float stepX = sin(angle) * step;
	float stepZ = cos(angle) * step;
	Vec3 position = *walker->getCurPos();
	for (;; position.z = position.z + stepZ) {
		int32 cellX;
		int32 cellY;

		worldToMap(position.x, position.z, &cellX, &cellY);

		if (cellX < 0)
			break;

		if (cellY < 0)
			break;

		if (cellX >= _mapSize.x || cellY >= _mapSize.y)
			break;

		int cellValue = _boundMap[cellY * _mapSize.x + cellX];
		if (cellValue != region && cellValue != 255) {
			actor->walkToPosition(&position, notify, true, true, false);
			return;
		}

		position.x = position.x + stepX;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("Collision::moveActorFromRegion(): Unable to find a path out of region %d", region);
}

void Collision::dumpMap(const float *marker) {
	Common::String fileName = Common::String::format("map%d.dat", g_engine->takeCollisionDumpCounter());
	Common::DumpFile file;
	int32 markerCell = -1;

	file.open(Common::Path(fileName));

	if (marker) {
		float xz[2];
		Point cell;

		xz[0] = marker[0];
		xz[1] = marker[2];
		worldToMapClamped(&cell, xz);
		markerCell = cell.x + cell.y * _mapSize.x;
	}

	int32 cells = _mapSize.x * _mapSize.y;
	Common::String line = "Legend: Solid(#), Open( ), Extents(|+-), Boundary(0-9), Walker(a-j), Region(&), Specified Point(@), Undefined(X)";

	file.writeString(line + "\n");
	line = "+";

	for (int32 i = 0; i < _mapSize.x; i++)
		line += '-';

	line += '+';
	file.writeString(line + "\n");
	line = "|";

	for (int32 j = 1; j <= cells; j++) {
		if (j - 1 == markerCell) {
			line += '@';
		} else {
			uint8 value = _localBoundMap[j - 1];
			if (value == 0) {
				line += ' ';
			} else if (value == 0xFF) {
				line += '#';
			} else if (value < 10) {
				line += (char)(value + 48);
			} else if (value >= 0x10 && value <= 0x17) {
				line += (char)(value + 81);
			} else if (value < 0x80) {
				line += 'X';
			} else {
				line += '&';
			}
		}

		if (j && !(j % _mapSize.x)) {
			line += '|';
			file.writeString(line + "\n");
			line = "|";
		}
	}

	line = "+";

	for (int32 i = 0; i < _mapSize.x; i++)
		line += '-';

	line += '+';
	file.writeString(line + "\n");
	file.close();

	if (Gk3Engine::isDeveloperMode())
		debug("Collision map dumped to '%s'.", fileName.c_str());
}

bool Collision::isInsideMap(const float *pos) const {
	int32 cellX;
	int32 cellY;

	worldToMap(pos[0], pos[2], &cellX, &cellY);
	return !(cellX < 0 || cellY < 0 || cellX >= _mapSize.x || cellY >= _mapSize.y);
}

bool Collision::isWalkable(const float *pos) {
	return isInsideMap(pos) && getLocalCellAt(pos) != 0xFF;
}

} // End of namespace Gk3
