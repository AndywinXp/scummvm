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

#ifndef GK3_GAME_GRID_PATH_FINDER_H
#define GK3_GAME_GRID_PATH_FINDER_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/base/point.h"

namespace Gk3 {

struct PathOpenCell {
	uint16 x;
	uint16 y;
	uint32 priority;
	uint8 dir;
};

class PathCellGrid {
public:
	PathCellGrid() : _cells(nullptr), _width(0), _height(0) {}
	~PathCellGrid() { delete[] _cells; }

	void allocate(int32 width, int32 height);

	uint8 *_cells;
	int32 _width;
	int32 _height;
};

class GridPathFinder {
public:
	static const uint8 kNoDirection = 255;

	GridPathFinder();
	~GridPathFinder();

	int32 heuristic(int32 x, int32 y) const;
	void setMap(const Point *mapSize, uint8 *map);
	void allocateGrid();
	void adjustStart();
	void setGoalDirection(int goalDirection);
	bool stepPoint(Point *point, int direction);
	void initSearch(int startDirection);
	void dumpOpenList() const;
	void popBest(Point *xy, int *direction);
	void setOpenCellPriority(const PathOpenCell *cell);
	void updateOpenCell(const PathOpenCell *cell);
	bool relax(const Point *xy, int direction, float costFactor);
	void buildPath(int32 x, int32 y, Common::Array<Point> *result);
	int findPath(uint8 *map, const Point *start, const Point *goal, const Point *mapSize, int startDirection, int goalDirection, int32 maxRange, Common::Array<Point> *result);

	static int getCellCost(int cellValue);
	static int angleToDirection(float angle);
	static int findGridPath(uint8 *map, const Point *start, const Point *goal, const Point *mapSize, float startAngle, float goalAngle, int32 maxRange, Common::Array<Point> *result);

private:
	void growOpenList();

	int _flags;
	Point _originalStart;
	uint8 _hasAltGoal;
	Point _originalGoal;
	int _goalDirection;
	int32 _openCount;
	Common::Array<PathOpenCell> _open;
	PathCellGrid _grid;
	int32 _maxRange;
	int32 _mapWidth;
	int32 _mapHeight;
	Point _start;
	Point _goal;
	uint8 *_map;
};

} // End of namespace Gk3

#endif // GK3_GAME_GRID_PATH_FINDER_H
