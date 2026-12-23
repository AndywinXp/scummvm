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
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/game/grid_path_finder.h"

namespace Gk3 {

static const uint8 kCellCostTable[256] = {
	7, 9, 12, 16, 24, 50, 100, 254, 254, 254, 254, 254, 254, 254, 254, 254,
	7, 9, 12, 16, 24, 50, 100, 254, 254, 254, 254, 254, 254, 254, 254, 254,
	254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254,
	254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254,
	254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254,
	254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254,
	254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254,
	254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254, 254,
	255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
	255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
	255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
	255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
	255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
	255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
	255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
	255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255
};

static const int kNeighborOrder[8][7] = {
	{ 0, 1, 7, 2, 6, 3, 5 },
	{ 1, 2, 0, 3, 7, 4, 6 },
	{ 2, 3, 1, 4, 0, 5, 7 },
	{ 3, 4, 2, 5, 1, 6, 0 },
	{ 4, 5, 3, 6, 2, 7, 1 },
	{ 5, 6, 4, 7, 3, 0, 2 },
	{ 6, 7, 5, 0, 4, 1, 3 },
	{ 7, 0, 6, 1, 5, 2, 4 }
};

static const int kDirectionOffsets[8][2] = {
	{ 0, 1 }, { 1, 1 }, { 1, 0 }, { 1, -1 }, { 0, -1 }, { -1, -1 }, { -1, 0 }, { -1, 1 }
};

static const int kOppositeDirection[8] = { 4, 5, 6, 7, 0, 1, 2, 3 };

static const float kGridCostTurn0 = 1.0f;
static const float kGridCostTurn45A = 1.414f;
static const float kGridCostTurn45B = 1.414f;
static const float kGridCostTurn90A = 2.5f;
static const float kGridCostTurn90B = 2.5f;
static const float kGridCostTurn135A = 5.0f;
static const float kGridCostTurn135B = 5.0f;
static const float kGridDiagonalCost = 1.414f;
static const int32 kMaxExpansions = 35000;
static const int kOpenListGrowth = 10;

void PathCellGrid::allocate(int32 width, int32 height) {
	_width = width;
	_height = height;
	_cells = new uint8[3 * height * width];

	for (int32 i = 0; i < height * width; i++) {
		_cells[3 * i] = 0xFF;
		_cells[3 * i + 1] = 0xFF;
		_cells[3 * i + 2] = 0;
	}
}

GridPathFinder::GridPathFinder() : _flags(0), _hasAltGoal(0), _goalDirection(0), _openCount(0), _maxRange(0), _mapWidth(0), _mapHeight(0), _map(nullptr) {
	_originalStart.x = 0;
	_originalStart.y = 0;
	_originalGoal.x = 0;
	_originalGoal.y = 0;
	_start.x = 0;
	_start.y = 0;
	_goal.x = 0;
	_goal.y = 0;
}

GridPathFinder::~GridPathFinder() {
}

int GridPathFinder::getCellCost(int cellValue) {
	return kCellCostTable[cellValue];
}

int32 GridPathFinder::heuristic(int32 x, int32 y) const {
	int32 deltaX = ABS(x - _goal.x);
	int32 deltaY = ABS(y - _goal.y);
	int32 smaller = deltaY >= deltaX ? deltaX : deltaY;
	int32 distance = (int32)(int64)((float)smaller * kGridDiagonalCost + 0.5f) + ABS(deltaX - deltaY);
	if (distance <= _maxRange)
		return 0;

	return 7 * distance - 7 * _maxRange;
}

void GridPathFinder::setMap(const Point *mapSize, uint8 *map) {
	_map = map;
	_mapWidth = mapSize->x;
	_mapHeight = mapSize->y;
}

void GridPathFinder::allocateGrid() {
	_grid.allocate(_mapWidth, _mapHeight);
}

void GridPathFinder::adjustStart() {
	_originalStart.x = _start.x;
	_originalStart.y = _start.y;

	if (_map[_mapWidth * _start.y + _start.x] != 0xFF)
		return;

	float step = 1.0f;
	float deltaX = (float)(_start.x - _goal.x);

	do {
		float goalX = (float)_goal.x;
		int32 cellX = (int32)(int64)(deltaX * step + goalX + 0.5f);
		float goalY = (float)_goal.y;
		float deltaY = (float)(_start.y - _goal.y);
		int32 cellY = (int32)(int64)(deltaY * step + goalY + 0.5f);
		if (cellX < 0 || cellX >= _mapWidth || cellY < 0 || cellY >= _mapHeight)
			break;

		if (_map[cellY * _mapWidth + cellX] != 0xFF) {
			_start.y = cellY;
			_start.x = cellX;
			_flags |= 2;
			return;
		}

		step = step - 0.050000001f;
	} while (step > 0.0f);
}

void GridPathFinder::setGoalDirection(int goalDirection) {
	_originalGoal.x = _goal.x;
	_originalGoal.y = _goal.y;
	_hasAltGoal = 0;
	_goalDirection = goalDirection;

	if (goalDirection == kNoDirection)
		return;

	int32 deltaY = _start.y - _goal.y;
	if ((_start.x - _goal.x) * (_start.x - _goal.x) + deltaY * deltaY > 8) {
		_hasAltGoal = stepPoint(&_goal, goalDirection) ? 1 : 0;
		if (_hasAltGoal)
			_hasAltGoal |= stepPoint(&_goal, goalDirection) ? 1 : 0;
	}
}

bool GridPathFinder::stepPoint(Point *point, int direction) {
	int opposite = kOppositeDirection[direction];
	int32 cellX = point->x + kDirectionOffsets[opposite][0];
	int32 cellY = point->y + kDirectionOffsets[opposite][1];
	if (cellX < 0 || cellX >= _mapWidth || cellY < 0 || cellY >= _mapHeight)
		return false;

	uint8 target = _map[cellY * _mapWidth + cellX];
	uint8 current = _map[point->y * _mapWidth + point->x];
	if (current == 255 || target >= 0xFF || target > current)
		return false;

	point->y = cellY;
	point->x = cellX;
	return true;
}

void GridPathFinder::growOpenList() {
	if (_openCount + 1 >= (int32)_open.size()) {
		PathOpenCell empty;

		empty.x = 0;
		empty.y = 0;
		empty.priority = 0;
		empty.dir = 0;
		_open.resize(_open.size() + kOpenListGrowth, empty);
	}
}

void GridPathFinder::initSearch(int startDirection) {
	allocateGrid();
	_openCount = 0;

	int32 index = 3 * (_start.x + _start.y * _grid._width);
	_grid._cells[index] = 0;
	_grid._cells[index + 1] = 0;
	_grid._cells[index + 2] &= 0xF0;

	if (startDirection == kNoDirection) {
		for (int direction = 0; direction <= 7; direction++)
			relax(&_start, direction, 1.0f);
	} else {
		PathOpenCell cell;

		cell.x = (uint16)_start.x;
		cell.y = (uint16)_start.y;
		cell.priority = (uint32)heuristic(_start.x, _start.y);
		cell.dir = (uint8)startDirection;
		_grid._cells[3 * cell.x + 2 + 3 * cell.y * _grid._width] |= 0x20;
		growOpenList();
		_open[_openCount] = cell;
		_openCount++;
	}
}

void GridPathFinder::dumpOpenList() const {
	debug("----DumpCells(%d)----", _openCount);

	for (int32 i = 0; i < _openCount; i++)
		debug("x(%-5d) y(%-5d) heur(%-6d) dir(%-2d)", _open[i].x, _open[i].y, (int)_open[i].priority, _open[i].dir);
}

void GridPathFinder::popBest(Point *xy, int *direction) {
	int32 best = 0;
	uint32 priority = _open[0].priority;

	for (int32 i = 0; i < _openCount; i++) {
		if (_open[i].priority < priority) {
			best = i;
			priority = _open[i].priority;
		}
	}

	xy->x = _open[best].x;
	xy->y = _open[best].y;
	*direction = _open[best].dir;
	_openCount--;
	_open[best] = _open[_openCount];
	_grid._cells[3 * (xy->x + xy->y * _grid._width) + 2] &= ~0x20;
}

void GridPathFinder::setOpenCellPriority(const PathOpenCell *cell) {
	for (int32 i = 0; i < _openCount; i++) {
		if (_open[i].x == cell->x && _open[i].y == cell->y) {
			_open[i].priority = cell->priority;
			return;
		}
	}
}

void GridPathFinder::updateOpenCell(const PathOpenCell *cell) {
	setOpenCellPriority(cell);
}

bool GridPathFinder::relax(const Point *xy, int direction, float costFactor) {
	int32 cellX = xy->x + kDirectionOffsets[direction][0];
	int32 cellY = xy->y + kDirectionOffsets[direction][1];
	if (cellX < 0 || cellX >= _mapWidth || cellY < 0 || cellY >= _mapHeight)
		return false;

	int32 index = cellX + cellY * _mapWidth;
	int cellValue = _map[index];
	if (cellValue >= 255)
		return false;

	uint8 *grid = &_grid._cells[3 * index];
	if ((grid[2] & 0x10) != 0)
		return false;

	int32 oldCost = READ_LE_UINT16(&_grid._cells[3 * (xy->x + xy->y * _grid._width)]);
	int32 stepCost = kCellCostTable[cellValue];
	int32 newCost = (int32)(int64)((float)stepCost * costFactor + 0.5f) + oldCost;
	if (newCost >= (int32)READ_LE_UINT16(grid))
		return false;

	uint16 storedCost = newCost > 0xFFFF ? 0xFFFF : (uint16)newCost;

	WRITE_LE_UINT16(grid, storedCost);
	grid[2] ^= (direction ^ grid[2]) & 0xF;

	PathOpenCell cell;

	cell.priority = (uint32)(newCost + heuristic(cellX, cellY));
	cell.x = (uint16)cellX;
	cell.y = (uint16)cellY;
	cell.dir = (uint8)direction;

	if ((grid[2] & 0x20) != 0) {
		updateOpenCell(&cell);
		return true;
	}

	_grid._cells[3 * cell.x + 2 + 3 * cell.y * _grid._width] |= 0x20;
	growOpenList();
	_open[_openCount] = cell;
	_openCount++;
	return true;
}

void GridPathFinder::buildPath(int32 x, int32 y, Common::Array<Point> *result) {
	Common::Array<Point> cells;
	Point cell;

	_flags |= 1;

	if (_hasAltGoal)
		cells.push_back(_originalGoal);

	int32 cellX = x;
	int32 cellY = y;

	if (!(x == _originalGoal.x && y == _originalGoal.y)) {
		cell.x = cellX;
		cell.y = cellY;
		cells.push_back(cell);
	}

	while (!(cellX == _start.x && cellY == _start.y)) {
		int opposite = kOppositeDirection[_grid._cells[3 * cellX + 2 + 3 * cellY * _grid._width] & 7];

		cellX += kDirectionOffsets[opposite][0];
		cellY += kDirectionOffsets[opposite][1];
		cell.x = cellX;
		cell.y = cellY;
		cells.push_back(cell);
	}

	if ((_flags & 2) != 0)
		cells.push_back(_originalStart);

	int32 count = (int32)cells.size();

	result->clear();
	result->resize(count);

	for (int32 i = 0; i < count; i++)
		(*result)[i] = cells[count - 1 - i];
}

int GridPathFinder::findPath(uint8 *map, const Point *start, const Point *goal, const Point *mapSize, int startDirection, int goalDirection, int32 maxRange, Common::Array<Point> *result) {
	result->clear();
	setMap(mapSize, map);
	_start.x = start->x;
	_start.y = start->y;
	_goal.x = goal->x;
	_goal.y = goal->y;
	_maxRange = maxRange;
	adjustStart();
	setGoalDirection(goalDirection);

	if (_start.x == _goal.x && _start.y == _goal.y)
		return 0;

	initSearch(startDirection);

	int32 maxRangeSquared = _maxRange * _maxRange;
	int32 bestDistance = 0x7FFFFFFF;
	int32 bestX = -1;
	int32 bestY = -1;
	int32 expansions = 0;

	do {
		if (!_openCount)
			break;

		Point current;
		int direction;

		popBest(&current, &direction);
		_grid._cells[3 * current.x + 2 + 3 * current.y * _grid._width] |= 0x10;

		if (_hasAltGoal && (current.y - _originalGoal.y) * (current.y - _originalGoal.y) + (current.x - _originalGoal.x) * (current.x - _originalGoal.x) <= maxRangeSquared) {
			buildPath(current.x, current.y, result);
			return _flags;
		}

		int32 distanceY = (current.y - _goal.y) * (current.y - _goal.y);
		int32 distance = distanceY + (current.x - _goal.x) * (current.x - _goal.x);
		if (distance <= maxRangeSquared) {
			buildPath(current.x, current.y, result);
			return _flags;
		}

		if (distance < bestDistance) {
			bestDistance = distance;
			bestX = current.x;
			bestY = current.y;
		}

		const int *order = kNeighborOrder[direction];

		relax(&current, order[0], kGridCostTurn0);
		relax(&current, order[1], kGridCostTurn45A);
		relax(&current, order[2], kGridCostTurn45B);
		relax(&current, order[3], kGridCostTurn90A);
		relax(&current, order[4], kGridCostTurn90B);
		relax(&current, order[5], kGridCostTurn135A);
		relax(&current, order[6], kGridCostTurn135B);
		expansions++;
	} while (expansions < kMaxExpansions);

	if (bestX >= 0 && bestY >= 0) {
		buildPath(bestX, bestY, result);
		_flags |= 8;
	}

	return _flags;
}

int GridPathFinder::angleToDirection(float angle) {
	if (angle == 2147483648.0f)
		return 255;

	while (angle < 0.0f)
		angle = angle + 6.2831855f;

	while (angle > 6.2831855f)
		angle = angle - 6.2831855f;

	if (angle < 0.39269909f)
		return 4;

	if (angle < 1.1780972f)
		return 3;

	if (angle < 1.9634954f)
		return 2;

	if (angle < 2.7488935f)
		return 1;

	if (angle < 3.5342917f)
		return 0;

	if (angle < 4.3196898f)
		return 7;

	if (angle < 5.1050882f)
		return 6;

	if (angle >= 5.8904862f)
		return 0;

	return 5;
}

int GridPathFinder::findGridPath(uint8 *map, const Point *start, const Point *goal, const Point *mapSize, float startAngle, float goalAngle, int32 maxRange, Common::Array<Point> *result) {
	GridPathFinder finder;
	int startDirection = angleToDirection(startAngle);
	int goalDirection = angleToDirection(goalAngle);
	return finder.findPath(map, start, goal, mapSize, startDirection, goalDirection, maxRange, result);
}

} // End of namespace Gk3
