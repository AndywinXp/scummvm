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

#include "common/scummsys.h"
#include "common/str.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "zerocomico/anim_set.h"
#include "zerocomico/character.h"
#include "zerocomico/cutscene.h"
#include "zerocomico/e3d/api.h"
#include "zerocomico/engine_state.h"
#include "zerocomico/interface.h"
#include "zerocomico/sound/audio_manager.h"
#include "zerocomico/sound/sfx.h"
#include "zerocomico/sound/speech.h"
#include "zerocomico/text_stream.h"
#include "zerocomico/token_reader.h"
#include "zerocomico/world.h"
#include "zerocomico/zerocomico.h"

namespace ZeroComico {

static const double kWalkEpsilon = 0.001;
static const double kPi = 3.141592653589793;
static const float kFloatPi = 3.14159265f;
static const int kCameraFieldOfView = 1111490560;
static const char kDoorSetPattern[] = "*s1_2* *d1_2* *d15_2* *d2_2* *d22_3* *d2_25*";
static const char *const kDoorAnimNames[4] = { "tira", "spinge", "spinge", "tira" };
static const char *const kDoorOpenerSuffixes[4] = { "t", "s", "s", "t" };
static const char kDoorBackLetters[4] = { 'r', 'f', 'l', 'b' };
static const char kSingleDoorAlias[] = "s1_2a";
static const int kLightsOnTopCount = 40;
static const int kEntityKindLight = 2;
static const int kDebugLineColor = 16711680;
static const int kStatusMessageColor = 16776960;

static const char *const kMaterialScripts[] = {
	" Material ge_bianco { none Ambient 1 1 1 Diffuse256 255 255 255 Specular 0 0 0 /*transparency { additive }*/  } ",
	" Material ge_giallo { none Ambient 1 1 1 Diffuse256 231 244 57 Specular 0 0 0 /*transparency { additive }*/  } ",
	" Material ge_rosa { none Ambient 1 1 1 Diffuse256 206 151 183 Specular 0 0 0 /*transparency { additive }*/  } ",
	" Material ge_grigio { none Ambient 1 1 1 Diffuse256 121 119 115 Specular 0 0 0 /*transparency { additive }*/  } ",
	" Material ge_arancio { none Ambient 1 1 1 Diffuse256 251 132 0 Specular 0 0 0 /*transparency { additive }*/  } ",
	" Material ge_viola { none Ambient 1 1 1 Diffuse256 151 17 118 Specular 0 0 0 /*transparency { additive }*/  } ",
	" Material ge_marrone { none Ambient 1 1 1 Diffuse256 109 38 7 Specular 0 0 0 /*transparency { additive }*/  } ",
	" Material ge_nero { none Ambient 1 1 1 Diffuse256 0 0 0 Specular 0 0 0 /*transparency { additive }*/ transparency { blending 0.8 } } ",
	" Material ge_rosso { none Ambient 1 1 1 Diffuse 1 0 0 Specular 0 0 0 /*transparency { additive }*/ transparency { blending 0.8 } } ",
	" Material ge_verde { none Ambient 1 1 1 Diffuse 0 1 0 Specular 0 0 0 /*transparency { additive }*/ transparency { blending 0.8 } } ",
	" Material ge_blu { none Ambient 1 1 1 Diffuse 0 0 1 Specular 0 0 0 /*transparency { additive }*/ transparency { blending 0.8 } } ",
	" Material ge_Polygon { none Ambient 1 1 1 Diffuse 0 0 1 Specular 0 0 0 /*transparency { additive }*/ transparency { blending 0.8 } } ",
	" Material ge_Position { none Ambient 1 1 1 Diffuse256 121 119 115 Specular 0 0 0 /*transparency { additive }*/ transparency { blending 0.8 } } ",
	" Material ge_Range { none Ambient 1 1 1 Diffuse 0 1 0 Specular 0 0 0 /*transparency { additive }*/ transparency { blending 0.8 } } ",
	" Material ge_Portal { none Ambient 1 1 1 Diffuse256 251 132 0 Specular 0 0 0 /*transparency { additive }*/ transparency { blending 0.8 } } "
};

static const struct {
	const char *name;
	const char *fieldOfView;
} kSceneCameras[] = {
	{ "FirstPerson", "75.0" },
	{ "Spot", "60.0" },
	{ "Navigator", "60.0" },
	{ "Around", "60.0" },
	{ "Top", "60.0" },
	{ "Fly", "60.0" },
	{ "Dialog", "60.0" }
};

static const int kShadowModeTable[] = {
	0, 0, 65793, 1, 65794, 1, 65795, 1, 257, 1, 258, 1, 259, 1, 66049, 1, 66049, 2, 66049, 3, 66050, 1, 66050, 2, 66050, 3,
	66051, 1, 66051, 2, 66051, 3, 513, 1, 513, 2, 513, 3, 514, 1, 514, 2, 514, 3, 515, 1, 515, 2, 515, 3, 515, 3, -1, -1
};

Polygon::Polygon(ZeroComicoEngine *engine, const char *polygonName) : _points(nullptr), _pointCount(0), _engine(engine) {
	setName(polygonName);
}

Polygon::~Polygon() {
	delete[] _points;
}

int Polygon::parse(TextStream *stream) {
	char token[256];

	++_engine->_progressCounter;
	stream->readInt(&_pointCount, 0);

	if (_pointCount < 0) {
		warning("Polygon::parse(): negative point count %d in polygon %s", _pointCount, _name);
		_pointCount = 0;
	}

	_points = new Vec3[_pointCount];

	int32 result = stream->getToken(token);

	if (result < 0) {
		return _engine->_debugLog->logError("Errore nel parsing %d", result);
	}

	for (int32 i = 0; i < _pointCount; ++i) {
		stream->readFloat(&_points[i]._x, 0);
		stream->readFloat(&_points[i]._y, 0);
		stream->readFloat(&_points[i]._z, 0);
	}

	result = stream->getToken(token);

	if (result < 0) {
		return _engine->_debugLog->logError("Errore nel parsing %d", result);
	}

	return 1;
}

int Polygon::containsXZ(float x, float y, float z) {
	bool inside = false;
	int32 previous = _pointCount - 1;

	for (int32 i = 0; i < _pointCount; ++i) {
		if ((_points[i]._z <= z && z < _points[previous]._z) || (_points[previous]._z <= z && z < _points[i]._z)) {
			if ((_points[previous]._x - _points[i]._x) * (z - _points[i]._z) / (_points[previous]._z - _points[i]._z) + _points[i]._x > x) {
				inside = !inside;
			}
		}

		previous = i;
	}

	return inside;
}

Shape::Shape(ZeroComicoEngine *engine, const char *shapeName) : _type(kTypePosition), _engine(engine) {
	setName(shapeName);
}

int Shape::parse(void *source, int fromMemory) {
	TextStream memoryStream(_engine->_textContext);
	TextStream *stream = &memoryStream;
	char token[1028];
	bool finished = false;

	if (fromMemory) {
		stream->openMemory(static_cast<const char *>(source), -1);
	} else {
		stream = static_cast<TextStream *>(source);
	}

	while (!finished && stream->getToken(token) >= 0) {
		++_engine->_progressCounter;

		if (scumm_stricmp(token, "Position") == 0) {
			_type = kTypePosition;
		} else if (scumm_stricmp(token, "Portal") == 0) {
			_type = kTypePortal;
		} else if (scumm_stricmp(token, "Range") == 0) {
			_type = kTypeRange;
		} else if (scumm_stricmp(token, "Entity") == 0) {
			_type = kTypeEntity;
		} else if (scumm_stricmp(token, "}") == 0) {
			finished = true;
		} else if (scumm_stricmp(token, "{") != 0) {
			if (scumm_stricmp(token, "A:") == 0) {
				stream->readFloat(&_pointA._x, 0);
				stream->readFloat(&_pointA._y, 0);
				stream->readFloat(&_pointA._z, 0);
			} else if (scumm_stricmp(token, "B:") == 0) {
				stream->readFloat(&_pointB._x, 0);
				stream->readFloat(&_pointB._y, 0);
				stream->readFloat(&_pointB._z, 0);
			}
		}
	}

	return 1;
}

Shape *Shape::createReversedPortal(Shape *shape) {
	char firstPart[32];
	char secondPart[32];
	char rest[32];
	char reversedName[256];
	const char *source = shape->_name;
	int32 length = 0;

	while (*source && *source != '_') {
		firstPart[length++] = *source++;
	}

	firstPart[length] = 0;

	if (*source) {
		++source;
	} else {
		warning("Shape::createReversedPortal(): name %s has no two parts", shape->_name);
	}

	length = 0;

	while (*source && *source != '_') {
		secondPart[length++] = *source++;
	}

	if (*source) {
		++source;
	} else {
		warning("Shape::createReversedPortal(): name %s has no two parts", shape->_name);
	}

	secondPart[length] = 0;
	Common::strlcpy(rest, source, sizeof(rest));
	snprintf(reversedName, sizeof(reversedName), "%s_%s_%s", secondPart, firstPart, rest);

	if (shape->_engine->_world._shapes.find(reversedName)) {
		return nullptr;
	}

	Shape *reversed = new Shape(shape->_engine, reversedName);

	reversed->_pointA = shape->_pointB;
	reversed->_pointB = shape->_pointA;
	reversed->_type = kTypePortal;
	shape->_engine->_world._shapes.append(reversed, nullptr);

	return reversed;
}

RoomShape::RoomShape() {
}

RoomShape::~RoomShape() {
}

void RoomShape::clear() {
	_outline.clear();

	for (Polygon2List::iterator hole = _holes.begin(); hole != _holes.end(); ++hole) {
		hole->clear();
	}

	_holes.clear();
}

Common::SeekableReadStream *RoomShape::readText(Common::SeekableReadStream *stream, RoomShape *shape) {
	char word[256];

	shape->clear();
	stream->seek(0);

	do {
		if (stream->eos()) {
			return stream;
		}

		WordReader::readWord(stream, word, sizeof(word));
	} while (strcmp(word, "scene") != 0);

	WordReader::readWord(stream, word, sizeof(word));

	if (strcmp(word, "room") != 0) {
		return stream;
	}

	if (Polygon2::readText(stream, &shape->_outline)) {
		shape->clear();

		return stream;
	}

	int holeCount = 0;

	WordReader::readInt(stream, &holeCount);

	for (int i = 0; i < holeCount; ++i) {
		Polygon2 hole;

		if (Polygon2::readText(stream, &hole)) {
			shape->clear();

			return stream;
		}

		shape->_holes.push_back(hole);
	}

	WordReader::readWord(stream, word, sizeof(word));

	if (strcmp(word, "scene_end") != 0) {
		shape->clear();
	}

	return stream;
}

BspNode::BspNode(int edgeIndex) : _edge(edgeIndex), _indices(nullptr), _indexCount(0), _region(-1), _front(nullptr), _back(nullptr), _parent(nullptr) {
}

BspNode::~BspNode() {
	delete[] _indices;
	delete _front;
	delete _back;
}

int BspNode::appendIndex(int index) {
	int *grown = new int[_indexCount + 1];

	if (_indices) {
		memcpy(grown, _indices, _indexCount * sizeof(int));
		delete[] _indices;
	}

	_indices = grown;
	_indices[_indexCount] = index;

	return _indexCount++;
}

void BspNode::freeIndexList() {
	if (_indices) {
		delete[] _indices;
		_indices = nullptr;
		_indexCount = 0;
	}
}

BspEdge::BspEdge() : _first(-1), _second(-1), _third(0), _fourth(-1) {
}

BspPolygon::BspPolygon() {
	reset();
}

BspPolygon::~BspPolygon() {
	if (_indices) {
		delete[] _indices;
		_indices = nullptr;
		_indexCount = 0;
	}
}

void BspPolygon::reset() {
	_id = -1;
	_indices = nullptr;
	_indexCount = 0;
}

BspGeometry::BspGeometry() : _points(nullptr), _pointCount(0), _edges(nullptr), _edgeCount(0), _polygons(nullptr), _polygonCount(0) {
}

void BspGeometry::freeArrays() {
	if (_points) {
		delete[] _points;
		_points = nullptr;
		_pointCount = 0;
	}

	if (_edges) {
		delete[] _edges;
		_edges = nullptr;
		_edgeCount = 0;
	}

	if (_polygons) {
		delete[] _polygons;
		_polygons = nullptr;
		_polygonCount = 0;
	}
}

void BspGeometry::destroy() {
	freeArrays();
}

BspNodeRef::BspNodeRef(BspNode *source) : _node(source) {
}

BspNodeRef *BspNodeRef::copyFrom(BspNodeRef *other) {
	_node = other->_node;

	return this;
}

int BspNodeRef::getEdge() {
	if (_node) {
		return _node->_edge;
	}

	return -1;
}

int BspNodeRef::getIndices(int **indices) {
	if (_node) {
		if (indices) {
			*indices = _node->_indices;
		}

		return _node->_indexCount;
	}

	if (indices) {
		*indices = nullptr;
	}

	return -1;
}

BspNodeRef *BspNodeRef::getFront(BspNodeRef *result) {
	if (_node && _node->_front) {
		result->_node = _node->_front;
	} else {
		result->_node = nullptr;
	}

	return result;
}

BspNodeRef *BspNodeRef::getBack(BspNodeRef *result) {
	if (_node && _node->_back) {
		result->_node = _node->_back;
	} else {
		result->_node = nullptr;
	}

	return result;
}

int BspNodeRef::isNull() {
	return _node == nullptr;
}

int BspNodeRef::isNotNull() {
	return _node != nullptr;
}

void *BspNodeRef::setToParent(Bsp *bsp) {
	_node = bsp->_root;

	return this;
}

int BspNodeRef::getRegion() {
	if (_node) {
		return _node->_region;
	}

	return -1;
}

void *BspNodeRef::moveToFront() {
	if (_node) {
		_node = _node->_front;
	}

	return this;
}

void *BspNodeRef::moveToBack() {
	if (_node) {
		_node = _node->_back;
	}

	return this;
}

Bsp::Bsp() : _root(nullptr) {
	_outline.clear();
}

Bsp::~Bsp() {
	clear();
	destroy();
}

int Bsp::pointStateAtNode(BspNode *node, Point2 *point, double epsilon) {
	BspNodeRef self(node);
	BspNodeRef scratch;
	BspNodeRef front;
	BspNodeRef back;
	int edgeIndex = self.getEdge();

	if (edgeIndex < 0 || edgeIndex >= _edgeCount) {
		warning("Bsp::pointStateAtNode(): edge index %d is out of range", edgeIndex);

		return 0;
	}

	Segment2 edge(&_points[_edges[edgeIndex]._first], &_points[_edges[edgeIndex]._second]);

	edge.computeNormal();

	int side = edge.classifyPoint(point, epsilon);

	front.copyFrom(self.getFront(&scratch));

	if (side == 1) {
		if (front.isNull()) {
			return 1;
		}

		return pointStateAtNode(front._node, point, epsilon);
	}

	back.copyFrom(self.getBack(&scratch));

	if (side) {
		Segment2 toStart(&edge._start, point);
		Segment2 toEnd(&edge._end, point);
		double reach = (double)(float)(edge.length() + epsilon);

		if (toStart.length() > reach || toEnd.length() > reach) {
			int *indexList;
			int indexTotal = self.getIndices(&indexList);

			for (int i = 0; i < indexTotal; ++i) {
				int polygonEdge = indexList[i];

				if (polygonEdge < 0 || polygonEdge >= _edgeCount) {
					warning("Bsp::pointStateAtNode(): edge index %d is out of range", polygonEdge);

					continue;
				}

				Segment2 candidate(&_points[_edges[polygonEdge]._first], &_points[_edges[polygonEdge]._second]);
				double candidateReach = (double)(float)(candidate.length() + epsilon);
				Segment2 candidateToStart(&candidate._start, point);
				Segment2 candidateToEnd(&candidate._end, point);

				if (candidateToStart.length() <= candidateReach && candidateToEnd.length() <= candidateReach) {
					return 2;
				}
			}

			int frontState = 1;

			if (!front.isNull()) {
				frontState = pointStateAtNode(front._node, point, epsilon);
			}

			int backState = 0;

			if (!back.isNull()) {
				backState = pointStateAtNode(back._node, point, epsilon);
			}

			if (frontState == backState) {
				return frontState;
			}

			if (frontState == 2 || backState == 2) {
				return 2;
			}

			return 0;
		}

		return 2;
	}

	if (back.isNull()) {
		return 0;
	}

	return pointStateAtNode(back._node, point, epsilon);
}

Segment2 *Bsp::copyLastWallEdge(Segment2 *result) {
	double *wall = g_engine->_lastWallEdge;

	result->_start._x = wall[0];
	result->_start._y = wall[1];
	result->_end._x = wall[2];
	result->_end._y = wall[3];
	result->_normal = Point2();

	return result;
}

void Bsp::setLastWallEdge(float firstX, float firstY, float secondX, float secondY) {
	double *wall = g_engine->_lastWallEdge;

	wall[0] = firstX;
	wall[1] = firstY;
	wall[2] = secondX;
	wall[3] = secondY;
}

int Bsp::classifySegmentAtNode(BspNode *node, Segment2 *segment, double epsilon) {
	BspNodeRef self(node);
	BspNodeRef scratch;
	BspNodeRef front;
	BspNodeRef back;
	int edgeIndex = self.getEdge();

	if (edgeIndex < 0 || edgeIndex >= _edgeCount) {
		warning("Bsp::classifySegmentAtNode(): edge index %d is out of range", edgeIndex);

		return 0;
	}

	Segment2 edge(&_points[_edges[edgeIndex]._first], &_points[_edges[edgeIndex]._second]);

	edge.computeNormal();

	int side = edge.classifySegment(segment, epsilon);

	front.copyFrom(self.getFront(&scratch));
	back.copyFrom(self.getBack(&scratch));

	if (side == 0) {
		if (back.isNull()) {
			return 0;
		}

		return classifySegmentAtNode(back._node, segment, epsilon);
	}

	if (side == 1) {
		if (front.isNull()) {
			return 1;
		}

		return classifySegmentAtNode(front._node, segment, epsilon);
	}

	if (side == 2) {
		int parallelFree;
		int ahead;
		double parameter = segment->intersectParam(&edge, &parallelFree, &ahead, epsilon);
		Segment2 frontPart;
		Segment2 backPart;
		Point2 split;

		segment->pointAt(&split, parameter);

		if (ahead) {
			frontPart._start = segment->_start;
			frontPart._end = split;
			backPart._start = split;
			backPart._end = segment->_end;
		} else {
			frontPart._start = split;
			frontPart._end = segment->_end;
			backPart._start = segment->_start;
			backPart._end = split;
		}

		int frontState = 1;

		if (front.isNotNull()) {
			frontState = classifySegmentAtNode(front._node, &frontPart, epsilon);
		}

		int backState = 0;

		if (back.isNotNull()) {
			backState = classifySegmentAtNode(back._node, &backPart, epsilon);
		}

		if (frontState == backState) {
			return frontState;
		}

		if (frontState == 1 || backState == 1 || frontState == 2 || backState == 2) {
			double *wall = g_engine->_lastWallEdge;

			if (wall[0] == 0.0 && wall[1] == 0.0 && wall[2] == 0.0 && wall[3] == 0.0) {
				wall[0] = edge._start._x;
				wall[1] = edge._start._y;
				wall[2] = edge._end._x;
				wall[3] = edge._end._y;
			}

			return 2;
		}

		return 0;
	}

	int frontState = 1;

	if (!front.isNull()) {
		frontState = classifySegmentAtNode(front._node, segment, epsilon);
	}

	int backState = 0;

	if (!back.isNull()) {
		backState = classifySegmentAtNode(back._node, segment, epsilon);
	}

	if (frontState == backState) {
		return frontState;
	}

	if (frontState == 2 || backState == 2) {
		if (frontState && backState) {
			return 2;
		}

		return 0;
	}

	return 3;
}

void Bsp::clear() {
	_outline.clear();
	freeArrays();

	if (_root) {
		delete _root;
		_root = nullptr;
	}
}

int Bsp::containsPoint(Point2 *point, double epsilon) {
	BspNodeRef ref;

	ref.setToParent(this);

	return pointStateAtNode(ref._node, point, epsilon);
}

int Bsp::classify(Segment2 *segment, double epsilon) {
	BspNodeRef ref;

	ref.setToParent(this);

	return classifySegmentAtNode(ref._node, segment, epsilon);
}

int Bsp::findRegion(Point2 *point, double epsilon) {
	BspNodeRef ref;
	int region;

	ref.setToParent(this);

	if (ref.isNull()) {
		return -1;
	}

	do {
		int state;

		do {
			int edgeIndex = ref.getEdge();

			if (edgeIndex < 0 || edgeIndex >= _edgeCount) {
				warning("Bsp::findRegion(): edge index %d is out of range", edgeIndex);

				return -1;
			}

			Segment2 edge(&_points[_edges[edgeIndex]._first], &_points[_edges[edgeIndex]._second]);

			edge.computeNormal();
			state = edge.classifyPoint(point, epsilon);

			if (state != 1) {
				break;
			}

			ref.moveToFront();

			if (ref.isNull()) {
				return -1;
			}
		} while (true);

		region = ref.getRegion();
		ref.moveToBack();
	} while (!ref.isNull());

	return region;
}

Common::SeekableReadStream *Bsp::load(Common::SeekableReadStream *stream, Bsp *bsp) {
	char word[256];

	bsp->clear();
	stream->seek(0);
	RoomShape::readText(stream, &bsp->_outline);
	stream->seek(0);

	do {
		if (stream->eos()) {
			return stream;
		}

		WordReader::readWord(stream, word, sizeof(word));
	} while (strcmp(word, "bsp") != 0);

	WordReader::readWord(stream, word, sizeof(word));

	if (strcmp(word, "bsp_points") != 0) {
		return stream;
	}

	WordReader::readInt(stream, &bsp->_pointCount);
	bsp->_points = new Point2[bsp->_pointCount];

	for (int32 i = 0; i < bsp->_pointCount; ++i) {
		WordReader::readDouble(stream, &bsp->_points[i]._x);
		WordReader::readDouble(stream, &bsp->_points[i]._y);
	}

	WordReader::readWord(stream, word, sizeof(word));

	if (strcmp(word, "bsp_edges") != 0) {
		bsp->clear();

		return stream;
	}

	WordReader::readInt(stream, &bsp->_edgeCount);
	bsp->_edges = new BspEdge[bsp->_edgeCount];

	for (int32 i = 0; i < bsp->_edgeCount; ++i) {
		WordReader::readInt(stream, &bsp->_edges[i]._first);
		WordReader::readInt(stream, &bsp->_edges[i]._second);
		WordReader::readInt(stream, &bsp->_edges[i]._third);
		WordReader::readInt(stream, &bsp->_edges[i]._fourth);
	}

	WordReader::readWord(stream, word, sizeof(word));

	if (strcmp(word, "bsp_polygons") != 0) {
		bsp->clear();

		return stream;
	}

	WordReader::readInt(stream, &bsp->_polygonCount);
	bsp->_polygons = new BspPolygon[bsp->_polygonCount];

	for (int32 i = 0; i < bsp->_polygonCount; ++i) {
		BspPolygon *polygon = &bsp->_polygons[i];

		WordReader::readInt(stream, &polygon->_id);
		WordReader::readInt(stream, &polygon->_indexCount);
		polygon->_indices = new int[polygon->_indexCount];

		for (int32 j = 0; j < polygon->_indexCount; ++j) {
			WordReader::readInt(stream, &polygon->_indices[j]);
		}
	}

	WordReader::readWord(stream, word, sizeof(word));

	if (strcmp(word, "bsp_tree") == 0) {
		bsp->_root = loadNode(stream);
		WordReader::readWord(stream, word, sizeof(word));

		if (strcmp(word, "bsp_end") != 0) {
			bsp->clear();
		}
	} else {
		bsp->clear();
	}

	return stream;
}

BspNode *Bsp::loadNode(Common::SeekableReadStream *stream) {
	int value = 0;

	WordReader::readInt(stream, &value);

	if (value == -1) {
		return nullptr;
	}

	BspNode *node = new BspNode(value);

	WordReader::readInt(stream, &node->_region);
	WordReader::readInt(stream, &value);

	while (value != -1) {
		if (stream->eos()) {
			warning("Bsp::loadNode(): unexpected end of data");

			break;
		}

		node->appendIndex(value);
		WordReader::readInt(stream, &value);
	}

	node->_front = loadNode(stream);

	if (node->_front) {
		node->_front->_parent = node;
	}

	node->_back = loadNode(stream);

	if (node->_back) {
		node->_back->_parent = node;
	}

	node->_parent = nullptr;

	return node;
}

int Bsp::isInsideOrOn(Segment2 *segment) {
	int state = classify(segment, kWalkEpsilon);

	return state == 1 || state == 2;
}

VisibleNode::VisibleNode() : _node(0), _fraction(0.0) {
}

PathNode::PathNode() : _cost(-1.0), _parent(-1), _closed(0), _heuristic(-1.0), _total(0.0) {
}

PathNode::~PathNode() {
}

RegionNodes::RegionNodes() : _indices(nullptr), _indexCount(0), _visible(nullptr), _visibleCount(0) {
}

RegionNodes::~RegionNodes() {
	delete[] _indices;
	delete[] _visible;
}

PathGraph::PathGraph() : _nodes(nullptr), _nodeCount(0), _support(nullptr), _supportCount(0) {
}

PathGraph::~PathGraph() {
	clear();
}

void PathGraph::nearestWallHit(WalkMap *walkMap, Segment2 segment, float limit) {
	RoomShape *shape = walkMap->getOutline();
	Point2List::iterator current = shape->_outline.begin();
	Point2List::iterator next = current;

	if (current != shape->_outline.end()) {
		++next;
	}

	while (current != shape->_outline.end()) {
		if (next == shape->_outline.end()) {
			next = shape->_outline.begin();
		}

		Segment2 edge(&*current, &*next);

		edge.computeNormal();

		int kind = segment.classifySegment(&edge, kWalkEpsilon);

		if (kind == 2) {
			int parallelFree;
			double alongSegment = segment.intersectParam(&edge, &parallelFree, nullptr, kWalkEpsilon);

			if (alongSegment >= 0.0 && alongSegment <= 1.0) {
				if (edge.isFront(&segment._start, kWalkEpsilon)) {
					float alongEdge = (float)edge.intersectParam(&segment, &parallelFree, nullptr, kWalkEpsilon);
					Point2 hit;

					edge.pointAt(&hit, alongEdge);

					float deltaX = (float)(hit._x - segment._start._x);
					float deltaY = (float)(hit._y - segment._start._y);
					float distance = deltaX * deltaX + deltaY * deltaY;

					if (distance < limit) {
						Bsp::setLastWallEdge((float)segment._end._x, (float)segment._end._y, (float)segment._start._x, (float)segment._start._y);
						limit = distance;
					}
				}
			}
		}

		++current;
		++next;
	}

	for (Polygon2List::iterator hole = shape->_holes.begin(); hole != shape->_holes.end(); ++hole) {
		current = hole->begin();
		next = current;

		if (current != hole->end()) {
			++next;
		}

		while (current != hole->end()) {
			if (next == hole->end()) {
				next = hole->begin();
			}

			Segment2 edge(&*current, &*next);

			edge.computeNormal();

			int kind = segment.classifySegment(&edge, kWalkEpsilon);

			if (kind == 2) {
				int parallelFree;
				double alongSegment = segment.intersectParam(&edge, &parallelFree, nullptr, kWalkEpsilon);

				if (alongSegment >= 0.0 && alongSegment <= 1.0) {
					if (edge.isFront(&segment._start, kWalkEpsilon)) {
						float alongEdge = (float)edge.intersectParam(&segment, &parallelFree, nullptr, kWalkEpsilon);
						Point2 hit;

						edge.pointAt(&hit, alongEdge);

						float deltaX = (float)(hit._x - segment._start._x);
						float deltaY = (float)(hit._y - segment._start._y);
						float distance = deltaX * deltaX + deltaY * deltaY;

						if (distance < limit) {
							Bsp::setLastWallEdge((float)segment._end._x, (float)segment._end._y, (float)segment._start._x, (float)segment._start._y);
							limit = distance;
						}
					}
				}
			}

			++current;
			++next;
		}
	}
}

RoomShape *PathGraph::getOutline() {
	return &_bsp._outline;
}

int PathGraph::containsPoint(WalkMap *map, Vec3 point) {
	Point2 position(point._x, point._z);

	return map->_bsp.containsPoint(&position, kWalkEpsilon) == 0;
}

void PathGraph::clear() {
	_bsp.clear();

	if (_nodes) {
		delete[] _nodes;
		_nodes = nullptr;
		_nodeCount = 0;
	}

	if (_support) {
		delete[] _support;
		_support = nullptr;
		_supportCount = 0;
	}
}

double PathGraph::heuristic(int first, int second) {
	Segment2 line(&_nodes[first]._position, &_nodes[second]._position);

	return line.length();
}

int PathGraph::initSearch(int start, int goal) {
	int result = 0;

	for (int i = 0; i < _nodeCount; ++i) {
		PathNode *node = &_nodes[i];

		if (i == start) {
			node->_cost = 0.0;
		} else {
			node->_cost = 10000000.0;
		}

		node->_heuristic = heuristic(i, goal);
		node->_total = (double)(float)(node->_cost + node->_heuristic);
		node->_parent = -1;
		node->_closed = 0;
		result = i + 1;
	}

	return result;
}

int PathGraph::pickOpenNode() {
	int best = -1;
	double bestTotal = 0.0;

	for (int i = 0; i < _nodeCount; ++i) {
		if (!_nodes[i]._closed && (best < 0 || _nodes[i]._total < bestTotal)) {
			bestTotal = _nodes[i]._total;
			best = i;
		}
	}

	return best;
}

void PathGraph::relax(int from, int to) {
	PathEdgeList::iterator edge = _nodes[from]._edges.begin();

	while (edge != _nodes[from]._edges.end() && edge->target != to) {
		++edge;
	}

	if (edge != _nodes[from]._edges.end()) {
		double candidate = (double)(float)(_nodes[from]._cost + edge->cost);

		if (_nodes[to]._cost > candidate) {
			_nodes[to]._cost = candidate;
			_nodes[to]._total = (double)(float)(_nodes[to]._heuristic + _nodes[to]._cost);
			_nodes[to]._parent = from;
		}
	}
}

int PathGraph::search(int start, int goal) {
	int result;

	initSearch(start, goal);

	while (true) {
		result = pickOpenNode();

		if (result == -1 || result == goal) {
			break;
		}

		_nodes[result]._closed = 1;

		for (PathEdgeList::iterator edge = _nodes[result]._edges.begin(); edge != _nodes[result]._edges.end(); ++edge) {
			relax(result, edge->target);
		}
	}

	return result;
}

int PathGraph::buildPath(int start, int goal, Point2List *result) {
	int last = 0;
	int index = _nodes[goal]._parent;

	while (index != start) {
		if (index < 0) {
			warning("PathGraph::buildPath(): the goal is not connected to the start");

			break;
		}

		result->push_front(_nodes[index]._position);
		last = _nodes[index]._parent;
		index = last;
	}

	return last;
}

int PathGraph::clipToOutline(Segment2 *segment) {
	RoomShape *shape = getOutline();
	Point2List::iterator current = shape->_outline.begin();
	Point2List::iterator next = current;
	double largest = -1.0;

	if (current != shape->_outline.end()) {
		++next;
	}

	while (current != shape->_outline.end()) {
		if (next == shape->_outline.end()) {
			next = shape->_outline.begin();
		}

		Segment2 edge(&*current, &*next);
		int kind = segment->classifySegment(&edge, kWalkEpsilon);

		if (kind == 2) {
			int parallelFree;

			edge.computeNormal();

			double along = segment->intersectParam(&edge, &parallelFree, nullptr, kWalkEpsilon);

			if (along > 0.0 && along < 1.0 && along > largest) {
				largest = along;
			}
		}

		++current;
		++next;
	}

	for (Polygon2List::iterator hole = shape->_holes.begin(); hole != shape->_holes.end(); ++hole) {
		current = hole->begin();
		next = current;

		if (current != hole->end()) {
			++next;
		}

		while (current != hole->end()) {
			if (next == hole->end()) {
				next = hole->begin();
			}

			Segment2 edge(&*current, &*next);
			int kind = segment->classifySegment(&edge, kWalkEpsilon);

			if (kind == 2) {
				int parallelFree;

				edge.computeNormal();

				double along = segment->intersectParam(&edge, &parallelFree, nullptr, kWalkEpsilon);

				if (along > 0.0 && along < 1.0 && along > largest) {
					largest = along;
				}
			}

			++current;
			++next;
		}
	}

	Point2 clipped;

	segment->pointAt(&clipped, largest);
	segment->_end = clipped;
	segment->computeNormal();

	return 0;
}

Point2List *PathGraph::findPath(Point2 *from, Point2 *to) {
	if (!_nodes) {
		return nullptr;
	}

	Point2List *path = new Point2List();

	if (_bsp.containsPoint(from, kWalkEpsilon) == 1) {
		return path;
	}

	Segment2 line(from, to);

	line.computeNormal();

	Point2 target = *to;

	if (_bsp.containsPoint(to, kWalkEpsilon) == 1) {
		clipToOutline(&line);
		target = line._end;
	}

	if (_bsp.isInsideOrOn(&line)) {
		int fromNode = _nodeCount - 2;
		int toNode = _nodeCount - 1;

		_nodes[fromNode]._position = *from;
		_nodes[toNode]._position = target;

		int region = _bsp.findRegion(from, kWalkEpsilon);

		if (region < 0 || region >= _supportCount) {
			warning("PathGraph::findPath(): region %d is out of range", region);
		} else {
			RegionNodes *fromRegion = &_support[region];

			for (int i = 0; i < fromRegion->_indexCount; ++i) {
				PathEdge edge;
				Segment2 toNodePosition(from, &_nodes[fromRegion->_indices[i]]._position);

				edge.target = fromRegion->_indices[i];
				edge.cost = toNodePosition.length();
				_nodes[fromNode]._edges.push_back(edge);
			}

			for (int i = 0; i < fromRegion->_visibleCount; ++i) {
				VisibleNode *visible = &fromRegion->_visible[i];
				Segment2 toVisible(from, &_nodes[visible->_node]._position);

				toVisible.computeNormal();

				if (!_bsp.isInsideOrOn(&toVisible)) {
					PathEdge edge;

					edge.target = visible->_node;
					edge.cost = toVisible.length();
					_nodes[fromNode]._edges.push_back(edge);
				}
			}
		}

		region = _bsp.findRegion(&target, kWalkEpsilon);

		if (region < 0 || region >= _supportCount) {
			warning("PathGraph::findPath(): region %d is out of range", region);
		} else {
			RegionNodes *toRegion = &_support[region];

			for (int i = 0; i < toRegion->_indexCount; ++i) {
				PathEdge edge;
				Segment2 toNodePosition(&target, &_nodes[toRegion->_indices[i]]._position);
				int other = toRegion->_indices[i];

				edge.target = other;
				edge.cost = toNodePosition.length();
				_nodes[toNode]._edges.push_back(edge);
				edge.target = toNode;
				_nodes[other]._edges.push_front(edge);
			}

			for (int i = 0; i < toRegion->_visibleCount; ++i) {
				VisibleNode *visible = &toRegion->_visible[i];
				Segment2 toVisible(&target, &_nodes[visible->_node]._position);

				toVisible.computeNormal();

				if (!_bsp.isInsideOrOn(&toVisible)) {
					PathEdge edge;

					edge.target = visible->_node;
					edge.cost = toVisible.length();
					_nodes[toNode]._edges.push_back(edge);
					edge.target = toNode;
					_nodes[visible->_node]._edges.push_front(edge);
				}
			}
		}

		search(fromNode, toNode);
		path->push_front(target);
		buildPath(fromNode, toNode, path);
		path->push_front(*from);

		for (PathEdgeList::iterator edge = _nodes[toNode]._edges.begin(); edge != _nodes[toNode]._edges.end(); ++edge) {
			_nodes[edge->target]._edges.pop_front();
		}

		_nodes[toNode]._edges.clear();
		_nodes[fromNode]._edges.clear();

		return path;
	}

	path->push_back(*from);
	path->push_back(target);

	return path;
}

Common::SeekableReadStream *PathGraph::load(Common::SeekableReadStream *stream, PathGraph *graph) {
	char word[256];
	int count = 0;

	graph->clear();
	stream->seek(0);
	Bsp::load(stream, &graph->_bsp);

	do {
		if (stream->eos()) {
			return stream;
		}

		WordReader::readWord(stream, word, sizeof(word));
	} while (strcmp(word, "pathfinding") != 0);

	WordReader::readWord(stream, word, sizeof(word));

	if (strcmp(word, "graph") != 0) {
		graph->clear();

		return stream;
	}

	WordReader::readInt(stream, &count);

	if (count) {
		graph->_nodeCount = count + 2;
		graph->_nodes = new PathNode[graph->_nodeCount];

		for (int i = 0; i < graph->_nodeCount - 2; ++i) {
			PathEdge edge;

			edge.target = 0;
			edge.cost = 0.0;
			WordReader::readDouble(stream, &graph->_nodes[i]._position._x);
			WordReader::readDouble(stream, &graph->_nodes[i]._position._y);
			WordReader::readInt(stream, &edge.target);

			while (edge.target != -1) {
				if (stream->eos()) {
					warning("PathGraph::load(): unexpected end of data");

					break;
				}

				WordReader::readDouble(stream, &edge.cost);
				graph->_nodes[i]._edges.push_back(edge);
				WordReader::readInt(stream, &edge.target);
			}
		}
	}

	WordReader::readWord(stream, word, sizeof(word));

	if (strcmp(word, "support") != 0) {
		graph->clear();

		return stream;
	}

	WordReader::readInt(stream, &graph->_supportCount);

	if (graph->_supportCount > 0) {
		graph->_support = new RegionNodes[graph->_supportCount];

		for (int i = 0; i < graph->_supportCount; ++i) {
			RegionNodes *region = &graph->_support[i];

			WordReader::readInt(stream, &region->_indexCount);
			region->_indices = new int[region->_indexCount];

			for (int j = 0; j < region->_indexCount; ++j) {
				WordReader::readInt(stream, &region->_indices[j]);
			}

			WordReader::readInt(stream, &region->_visibleCount);
			region->_visible = new VisibleNode[region->_visibleCount];

			for (int j = 0; j < region->_visibleCount; ++j) {
				WordReader::readInt(stream, &region->_visible[j]._node);
				WordReader::readDouble(stream, &region->_visible[j]._fraction);
			}
		}
	}

	WordReader::readWord(stream, word, sizeof(word));

	if (strcmp(word, "pathfinding_end") != 0) {
		graph->clear();
	}

	return stream;
}

SpotCamera::SpotCamera(ZeroComicoEngine *engine) : _engine(engine) {
}

int SpotCamera::loadMap(const char *fileName, float x, float y, float z) {
	_pathGraph.clear();

	Common::SeekableReadStream *stream = _engine->openTextFile(fileName);

	if (stream) {
		PathGraph::load(stream, &_pathGraph);
		delete stream;
	} else {
		warning("SpotCamera::loadMap(): cannot open %s", fileName);
	}

	setPositions(x, y, z);

	return 0;
}

int SpotCamera::setPositions(float x, float y, float z) {
	_position = Vec3(x, y, z);

	return 0;
}

Vec3 *SpotCamera::computeClippedMove(Vec3 *result, float endX, float endY, float endZ, float startX, float startY, float startZ) {
	Point2 start(startX, startZ);
	Point2 end(endX, endZ);
	Segment2 move(&start, &end);

	Room::clipToOutlineNearest(&_pathGraph, &move);

	Vec3 clipped;

	clipped._x = (float)move._end._x;
	clipped._z = (float)move._end._y;
	clipped._y = _position._y;
	*result = clipped;

	return result;
}

CandleFxRecord::CandleFxRecord() : mode(0) {
}

Portal::Portal(const char *portalName) : _set(nullptr), _targetRoom(nullptr), _crossed(0), _visible(0) {
	memset(_targetRoomName, 0, sizeof(_targetRoomName));
	memset(_shapeName, 0, sizeof(_shapeName));
	setName(portalName);
}

Portal::~Portal() {
	if (_set) {
		_set->clear();
		delete _set;
		_set = nullptr;
	}
}

int Portal::isVisibleFrom(float eyeX, float eyeY, float eyeZ, float targetX, float targetY, float targetZ, float fieldOfView) {
	Vec3 eye(eyeX, eyeY, eyeZ);
	Vec3 target(targetX, targetY, targetZ);
	Vec3 toA;
	Vec3 toB;
	Vec3 toTarget;

	Vec3::subtract(&toA, &_pointA, &eye);
	Vec3::subtract(&toB, &_pointB, &eye);
	Vec3::subtract(&toTarget, &target, &eye);
	toA._y = 0.0f;
	toB._y = 0.0f;
	toTarget._y = 0.0f;
	Vec3::normalize(&toA, &toA);
	Vec3::normalize(&toB, &toB);
	Vec3::normalize(&toTarget, &toTarget);

	float angleA = Vec3::dot(&toTarget, &toA);
	float angleB = Vec3::dot(&toTarget, &toB);

	if (angleA >= 1.0 || angleA <= -1.0 || angleB >= 1.0 || angleB <= -1.0) {
		return 0;
	}

	angleA = (float)acos((double)angleA);
	angleB = (float)acos((double)angleB);

	double halfView = (double)(float)((double)(float)((double)(float)((double)fieldOfView / 2.0) * kPi) / 180.0);

	if (halfView >= angleA || halfView >= angleB) {
		return 1;
	}

	Vec3 crossA;
	Vec3 crossB;

	Vec3::cross(&crossA, &toTarget, &toA);
	Vec3::cross(&crossB, &toTarget, &toB);

	return (crossA._y >= 0.0 || crossB._y >= 0.0) && (crossA._y < 0.0 || crossB._y < 0.0) && angleA + angleB <= 3.4;
}

Door::Door(const char *doorName) : _entitiesA(nullptr), _entitiesB(nullptr) {
	setName(doorName);
	_text[0] = 0;
}

Door::~Door() {
	if (_entitiesA) {
		_entitiesA->clear();
		delete _entitiesA;
		_entitiesA = nullptr;
	}

	if (_entitiesB) {
		_entitiesB->clear();
		delete _entitiesB;
		_entitiesB = nullptr;
	}
}

void Door::createDoorSet() {
	DoorSequenceState *state = &g_engine->_doorSequence;

	if (state->createdSet) {
		return;
	}

	state->createdSet = g_engine->_world._scene->newEntitySet(1, kDoorSetPattern, "createdset", 0, 0);

	if (!state->createdSet) {
		warning("Door::createDoorSet(): the scene has no door entities");

		return;
	}

	state->createdSet->beginIterate(0, nullptr);

	for (Entity *entity = state->createdSet->next(); entity; entity = state->createdSet->next()) {
		if (!entity->_animTable) {
			entity->_animTable = entity->buildAnimTable(nullptr, nullptr, 0);
		}
	}
}

void Door::destroyDoorSet() {
	DoorSequenceState *state = &g_engine->_doorSequence;

	if (state->createdSet) {
		state->createdSet->clear();
		delete state->createdSet;
		state->createdSet = nullptr;
	}
}

void Door::alignDoorOpen(void *userData, float *parentMatrix, float *parentPosition, float *matrix, float *position, int time, int frames) {
	DoorHook *hook = static_cast<DoorHook *>(userData);
	DoorParameters *parameters = &g_engine->_doorSequence.parameters;
	Vec3 doorPosition;
	Vec3 toSensor;
	Vec3 direction;
	Vec3 sensorPosition(position[0], position[1], position[2]);
	Matrix3 rotation;
	Matrix3 combined;

	hook->entity->getVector(&doorPosition, 0);
	Vec3::subtract(&toSensor, &sensorPosition, &doorPosition);
	toSensor._y = 0.0f;
	Vec3::normalize(&direction, &toSensor);

	float angle = (float)acos((double)(direction._x * parameters->ddx[hook->side] + direction._z * parameters->ddz[hook->side]));

	angle = angle + parameters->dda[hook->side];

	float turn = angle * parameters->dds01[hook->side];

	rotation.fromEuler(0.0f, turn, 0.0f);
	combined.multiply(&rotation, &hook->entity->_animTable->startMatrix);
	hook->target->setMatrix(3, &combined);
}

void Door::alignDoorSwing(void *userData, float *parentMatrix, float *parentPosition, float *matrix, float *position, int time, int frames) {
	DoorHook *hook = static_cast<DoorHook *>(userData);
	DoorParameters *parameters = &g_engine->_doorSequence.parameters;
	Vec3 doorPosition;
	Vec3 toSensor;
	Vec3 direction;
	Vec3 sensorPosition(position[0], position[1], position[2]);
	Matrix3 rotation;
	Matrix3 combined;

	hook->entity->getVector(&doorPosition, 0);
	Vec3::subtract(&toSensor, &sensorPosition, &doorPosition);
	toSensor._y = 0.0f;
	Vec3::normalize(&direction, &toSensor);

	float angle = (float)acos((double)(direction._x * parameters->ddx[hook->side] + direction._z * parameters->ddz[hook->side]));

	angle = angle + parameters->ddaa[hook->side];
	angle = angle + parameters->dda[hook->side];

	float turn = angle * parameters->dds02[hook->side];

	rotation.fromEuler(0.0f, turn, 0.0f);
	combined.multiply(&rotation, &hook->entity->_animTable->startMatrix);
	hook->target->setMatrix(3, &combined);
}

DoorParameters::DoorParameters() {
	actAngle[0] = 1.5707964f;
	actAngle[1] = kFloatPi;
	actAngle[2] = -1.5707964f;
	actAngle[3] = 0.0f;
	changeAngle[0] = 1.5707964f;
	changeAngle[1] = kFloatPi;
	changeAngle[2] = -1.5707964f;
	changeAngle[3] = 0.0f;
	ddx[0] = 1.0f;
	ddx[1] = 1.0f;
	ddx[2] = 1.0f;
	ddx[3] = 1.0f;
	ddz[0] = 0.0f;
	ddz[1] = 0.0f;
	ddz[2] = 0.0f;
	ddz[3] = 0.0f;
	dda[0] = -1.5707964f;
	dda[1] = kFloatPi;
	dda[2] = -1.5707964f;
	dda[3] = 0.0f;
	asa = kFloatPi;
	ddaa[0] = 0.0f;
	ddaa[1] = kFloatPi;
	ddaa[2] = 0.0f;
	ddaa[3] = kFloatPi;
	dds01[0] = -1.0f;
	dds01[1] = 1.0f;
	dds01[2] = 1.0f;
	dds01[3] = 1.0f;
	dds02[0] = 1.0f;
	dds02[1] = 1.0f;
	dds02[2] = -1.0f;
	dds02[3] = 1.0f;
}

DoorHook::DoorHook() : entity(nullptr), target(nullptr), sign(0.0f), side(0) {
}

DoorSequenceState::DoorSequenceState() : state(0), isDouble(0), side(0), sideLetter(0), baseNameLength(0), timeFrozen(0), entity1(nullptr), entity2(nullptr), backdoorA(nullptr), backdoorB(nullptr), positionEntity(nullptr), animSet(nullptr), createdSet(nullptr) {
	name[0] = 0;
	dirEntityName[0] = 0;
	backdoorNameBuffer[0] = 0;
}

ScriptInstruction *Door::runOpenDoor(ScriptInstruction *instr, int reverse, int variant, int crossing) {
	ZeroComicoEngine *engine = g_engine;
	DoorSequenceState *sequence = &engine->_doorSequence;
	DebugLog *debugLog = engine->_debugLog;
	Room *room = instr->_args[1].getRoom();
	Entity *opener = instr->_args[0].getEntity();
	World *world = instr->_world;
	Character *character = world ? world->findCharacter(nullptr) : nullptr;
	ScriptCode *script = instr->_script;
	const char *entityName = nullptr;
	const char *backdoorBase = nullptr;
	Vec3 offset;
	Vec3 openerPosition;
	Vec3 target;

	if (!character || !opener || !room) {
		warning("Door::runOpenDoor(): the command has no main character, door entity or room");

		return instr->_next;
	}

	engine->_cutRunningThisTick = 1;
	engine->_busyThisTick = 1;
	createDoorSet();

	if (!sequence->createdSet) {
		return instr->_next;
	}

	switch (sequence->state) {
	case 0: {
		engine->_doorSequenceRunning = 1;
		sequence->entity1 = nullptr;
		sequence->entity2 = nullptr;
		sequence->timeFrozen = 1;
		engine->_lucifer->setTimeScale(0.0f);
		world->setShadowType(0, 0);
		character->_pushing = 0;
		room->_soundSet.activate();

		char *baseName = NamedNode::nameAfterPrefix(opener->getName());

		sequence->baseNameLength = strlen(baseName);

		if (sequence->baseNameLength < 3) {
			warning("Door::runOpenDoor(): door entity name '%s' is too short", baseName);

			return instr->_next;
		}

		sequence->sideLetter = toLowerAscii(baseName[sequence->baseNameLength - 3]);

		switch (sequence->sideLetter) {
		case 'b':
			sequence->side = 1;
			break;

		case 'f':
			sequence->side = 3;
			break;

		case 'l':
			sequence->side = 0;
			break;

		case 'r':
			sequence->side = 2;
			break;

		default:
			break;
		}

		script->_lastEntity = character->_entity;
		Common::strlcpy(sequence->name, baseName, sizeof(sequence->name));
		sequence->name[sequence->baseNameLength - 3] = 0;
		sequence->animSet = character->_animSet;

		AnimSet *walkAnimSet = static_cast<AnimSet *>(character->_animSets.find("walk"));

		if (walkAnimSet && walkAnimSet != character->_animSet) {
			character->setAnimSet(walkAnimSet);
		}
	}

	// fall through
	case 2: {
		entityName = sequence->name;
		backdoorBase = sequence->name;

		if (variant == 2 && sequence->sideLetter == 'r') {
			backdoorBase = kSingleDoorAlias;
			entityName = kSingleDoorAlias;
		}

		if (variant == 1 && sequence->sideLetter == 'l') {
			backdoorBase = kSingleDoorAlias;
			entityName = kSingleDoorAlias;
		}

		if (variant == 4 && sequence->sideLetter == 'b') {
			backdoorBase = kSingleDoorAlias;
			entityName = kSingleDoorAlias;
		}

		if (variant == 3 && sequence->sideLetter == 'f') {
			backdoorBase = kSingleDoorAlias;
			entityName = kSingleDoorAlias;
		}

		snprintf(sequence->backdoorNameBuffer, sizeof(sequence->backdoorNameBuffer), "d_%spos", entityName);
		sequence->positionEntity = sequence->createdSet->find(sequence->backdoorNameBuffer);
		script->_lastEntity = sequence->positionEntity;

		if (world->_currentCameraMode != 3) {
			engine->_scriptEngine->_savedCameraMode = world->_currentCameraMode;
		}

		world->_currentCameraEntity = sequence->positionEntity;
		world->_scene->setCamera(sequence->positionEntity);
		world->updateCamera(character, 3);
		world->_scene->show(sequence->positionEntity, 1);
		world->enterRoom(room, 1);

		if (sequence->name[0] == 's' || sequence->name[0] == 'S') {
			AnimTableEntry *doorRecord;
			AnimTableEntry *positionRecord;

			sequence->isDouble = 0;
			entityName = sequence->name;

			if (variant == 2 && sequence->sideLetter == 'r') {
				entityName = kSingleDoorAlias;
			}

			if (variant == 1 && sequence->sideLetter == 'l') {
				entityName = kSingleDoorAlias;
			}

			if (variant == 4 && sequence->sideLetter == 'b') {
				entityName = kSingleDoorAlias;
			}

			if (variant == 3 && sequence->sideLetter == 'f') {
				entityName = kSingleDoorAlias;
			}

			snprintf(sequence->backdoorNameBuffer, sizeof(sequence->backdoorNameBuffer), "d_%sdoor", entityName);
			snprintf(sequence->dirEntityName, sizeof(sequence->dirEntityName), "d_%sdir", entityName);
			sequence->entity1 = sequence->createdSet->find(sequence->backdoorNameBuffer);
			doorRecord = &sequence->entity1->_animTable[sequence->entity1->findAnimIndex(kDoorAnimNames[sequence->side])];
			positionRecord = &sequence->positionEntity->_animTable[sequence->positionEntity->findAnimIndex(kDoorAnimNames[sequence->side])];
			offset._x = positionRecord->startPosition._x - doorRecord->startPosition._x;
			offset._z = positionRecord->startPosition._z - doorRecord->startPosition._z;
			offset._y = 0.0f;

			Matrix3 rotation;
			Vec3 rotated;

			rotation.fromEuler(0.0f, sequence->parameters.actAngle[sequence->side], 0.0f);
			rotation.transform(&rotated, &offset);
			offset = rotated;
			sequence->positionEntity->rotate(3, 0.0f, sequence->parameters.actAngle[sequence->side], 0.0f, 0.0f);
			entityName = sequence->name;

			if (variant == 3 && sequence->sideLetter == 'b') {
				entityName = kSingleDoorAlias;
			}

			if (variant == 4 && sequence->sideLetter == 'f') {
				entityName = kSingleDoorAlias;
			}

			snprintf(sequence->backdoorNameBuffer, sizeof(sequence->backdoorNameBuffer), "d_%sdoor", entityName);
			snprintf(sequence->dirEntityName, sizeof(sequence->dirEntityName), "d_%sdir", entityName);
			sequence->entity1 = sequence->createdSet->find(sequence->backdoorNameBuffer);
			sequence->entity1->rotate(3, 0.0f, sequence->parameters.actAngle[sequence->side], 0.0f, 0.0f);
			doorRecord = &sequence->entity1->_animTable[sequence->entity1->findAnimIndex(kDoorAnimNames[sequence->side])];
			world->_scene->show(sequence->entity1, 1);
			opener->getVector(&openerPosition, 0);
			Vec3::add(&target, &openerPosition, &offset);
			target._y = character->_position._y + character->_combatVector._y;
			sequence->positionEntity->setVector(&target, 0);

			if (crossing) {
				snprintf(sequence->backdoorNameBuffer, sizeof(sequence->backdoorNameBuffer), "%s", NamedNode::nameAfterPrefix(opener->getName()));
				sequence->backdoorNameBuffer[sequence->baseNameLength - 3] = kDoorBackLetters[sequence->side];

				char backdoorName[256];

				snprintf(backdoorName, sizeof(backdoorName), "%s%s", room->_prefix, sequence->backdoorNameBuffer);
				sequence->backdoorA = world->_scene->findEntity(backdoorName);

				if (!sequence->backdoorA) {
					debugLog->showMessage("OPENDOOR: Singola, Manca la backdoor %s per la porta %s", backdoorName, opener->getName());

					return instr->_next;
				}

				sequence->backdoorA->setVisibility(4, 1);
			}

			opener->playAnim(0, 1);
			sequence->hookA.rotation.transposeFrom(&doorRecord->startMatrix);
			sequence->hookA.target = opener;
			sequence->hookA.entity = sequence->entity1;
			sequence->hookA.side = sequence->side;
			sequence->hookA.sign = 1.0f;

			if (reverse) {
				sequence->hookA.sign = -1.0f;
			}

			sequence->entity1->setChildHook(sequence->dirEntityName, alignDoorOpen, &sequence->hookA);

			if (variant == 2 && sequence->sideLetter == 'l') {
				sequence->entity1->setChildHook(sequence->dirEntityName, alignDoorSwing, &sequence->hookA);
			}

			if (variant == 1 && sequence->sideLetter == 'r') {
				sequence->entity1->setChildHook(sequence->dirEntityName, alignDoorSwing, &sequence->hookA);
			}

			sequence->entity1->playAnimByName(kDoorAnimNames[sequence->side], 0);
			sequence->entity1->setVisibility(4, 1);
		} else {
			AnimTableEntry *firstRecord;
			AnimTableEntry *secondRecord;
			AnimTableEntry *positionRecord;
			char partnerName[256];
			char backdoorName[256];

			sequence->isDouble = 1;
			snprintf(sequence->backdoorNameBuffer, sizeof(sequence->backdoorNameBuffer), "d_%sdoor1", sequence->name);
			sequence->entity1 = sequence->createdSet->find(sequence->backdoorNameBuffer);
			firstRecord = &sequence->entity1->_animTable[sequence->entity1->findAnimIndex(kDoorAnimNames[sequence->side])];
			snprintf(sequence->backdoorNameBuffer, sizeof(sequence->backdoorNameBuffer), "d_%sdoor2", sequence->name);
			sequence->entity2 = sequence->createdSet->find(sequence->backdoorNameBuffer);
			secondRecord = &sequence->entity2->_animTable[sequence->entity2->findAnimIndex(kDoorAnimNames[sequence->side])];
			positionRecord = &sequence->positionEntity->_animTable[sequence->positionEntity->findAnimIndex(kDoorAnimNames[sequence->side])];
			offset._x = positionRecord->startPosition._x - (firstRecord->startPosition._x + secondRecord->startPosition._x) * 0.5f;
			offset._z = positionRecord->startPosition._z - (firstRecord->startPosition._z + secondRecord->startPosition._z) * 0.5f;
			offset._y = 0.0f;
			world->_scene->show(sequence->entity1, 1);
			world->_scene->show(sequence->entity2, 1);

			Matrix3 rotation;
			Vec3 rotated;

			rotation.fromEuler(0.0f, sequence->parameters.actAngle[sequence->side], 0.0f);
			rotation.transform(&rotated, &offset);
			offset = rotated;
			sequence->positionEntity->rotate(3, 0.0f, sequence->parameters.actAngle[sequence->side], 0.0f, 0.0f);
			sequence->entity1->rotate(3, 0.0f, sequence->parameters.actAngle[sequence->side], 0.0f, 0.0f);
			sequence->entity2->rotate(3, 0.0f, sequence->parameters.actAngle[sequence->side], 0.0f, 0.0f);
			Common::strlcpy(sequence->backdoorNameBuffer, opener->getName(), sizeof(sequence->backdoorNameBuffer));

			int32 nameLength = strlen(sequence->backdoorNameBuffer);

			if (nameLength < 2) {
				warning("Door::runOpenDoor(): door entity name '%s' is too short", sequence->backdoorNameBuffer);

				return instr->_next;
			}

			int partnerNumber = atoi(sequence->backdoorNameBuffer + nameLength - 2);

			sequence->backdoorNameBuffer[nameLength - 2] = 0;
			snprintf(partnerName, sizeof(partnerName), "%s%02d", sequence->backdoorNameBuffer, ++partnerNumber);

			Entity *partner = world->_scene->findEntity(partnerName);

			if (!partner) {
				warning("Door::runOpenDoor(): the partner entity '%s' does not exist", partnerName);

				return instr->_next;
			}

			if (crossing) {
				snprintf(sequence->backdoorNameBuffer, sizeof(sequence->backdoorNameBuffer), "%s", NamedNode::nameAfterPrefix(opener->getName()));
				sequence->backdoorNameBuffer[sequence->baseNameLength - 3] = kDoorBackLetters[sequence->side];
				snprintf(backdoorName, sizeof(backdoorName), "%s%s", room->_prefix, sequence->backdoorNameBuffer);
				sequence->backdoorA = world->_scene->findEntity(backdoorName);

				if (!sequence->backdoorA) {
					debugLog->showMessage("OPENDOOR: Doopia 01, Manca la backdoor01 %s per la porta %s", backdoorName, opener->getName());

					return instr->_next;
				}

				sequence->backdoorA->setVisibility(4, 1);
				snprintf(sequence->backdoorNameBuffer, sizeof(sequence->backdoorNameBuffer), "%s", NamedNode::nameAfterPrefix(partner->getName()));
				sequence->backdoorNameBuffer[sequence->baseNameLength - 3] = kDoorBackLetters[sequence->side];
				snprintf(backdoorName, sizeof(backdoorName), "%s%s", room->_prefix, sequence->backdoorNameBuffer);
				sequence->backdoorB = world->_scene->findEntity(backdoorName);

				if (!sequence->backdoorB) {
					debugLog->showMessage("OPENDOOR: Doopia 02, Manca la backdoor02 %s per la porta %s", backdoorName, partner->getName());

					return instr->_next;
				}

				sequence->backdoorB->setVisibility(4, 1);
			}

			Vec3 center;
			Vec3 half;
			Vec3 position;

			opener->getVector(&position, 0);
			Vec3::scale(&half, &position, 0.5f);
			center.addAssign(&half);
			partner->getVector(&position, 0);
			Vec3::scale(&half, &position, 0.5f);
			center.addAssign(&half);
			opener->playAnim(0, 1);
			partner->playAnim(0, 1);
			sequence->hookA.rotation.transposeFrom(&firstRecord->startMatrix);
			sequence->hookA.target = opener;
			sequence->hookA.entity = sequence->entity1;
			sequence->hookA.side = sequence->side;
			sequence->hookA.sign = 1.0f;
			sequence->hookB.rotation.transposeFrom(&secondRecord->startMatrix);
			sequence->hookB.target = partner;
			sequence->hookB.entity = sequence->entity2;
			sequence->hookB.side = sequence->side;
			sequence->hookB.sign = -1.0f;
			snprintf(sequence->backdoorNameBuffer, sizeof(sequence->backdoorNameBuffer), "d_%sdir1", sequence->name);
			sequence->entity1->setChildHook(sequence->backdoorNameBuffer, alignDoorOpen, &sequence->hookA);
			snprintf(sequence->backdoorNameBuffer, sizeof(sequence->backdoorNameBuffer), "d_%sdir2", sequence->name);
			sequence->entity2->setChildHook(sequence->backdoorNameBuffer, alignDoorSwing, &sequence->hookB);
			Vec3::add(&target, &center, &offset);
			target._y = character->_position._y + character->_combatVector._y;
			sequence->positionEntity->setVector(&target, 0);
			sequence->entity1->playAnimByName(kDoorAnimNames[sequence->side], 0);
			sequence->entity2->playAnimByName(kDoorAnimNames[sequence->side], 0);
			sequence->entity1->setVisibility(4, 1);
			sequence->entity2->setVisibility(4, 1);
		}

		character->_entity->setVector(&target, 0);
		character->_entity->rotate(3, 0.0f, sequence->parameters.changeAngle[sequence->side], 0.0f, 0.0f);
		snprintf(sequence->backdoorNameBuffer, sizeof(sequence->backdoorNameBuffer), "%s%s", backdoorBase, kDoorOpenerSuffixes[sequence->side]);
		character->_entity->playAnimByName(sequence->backdoorNameBuffer, 0);
		snprintf(sequence->backdoorNameBuffer, sizeof(sequence->backdoorNameBuffer), "snd_%s%s.mp3", sequence->name, kDoorOpenerSuffixes[sequence->side]);

		Sound *sample = engine->_audioManager->loadSample(sequence->backdoorNameBuffer, "sound/doors", 0);

		if (sample) {
			sample->play(0, 8);
			sample->setVolume(60.0f);
		}

		sequence->positionEntity->playAnimByName(kDoorAnimNames[sequence->side], 0);
		sequence->state = 3;

		return instr;
	}

	case 1:
		if (script->_lastEntity->getAnimStatus() != 2) {
			sequence->state = 2;
		}

		return instr;

	case 3:
		if (sequence->timeFrozen) {
			sequence->timeFrozen = 0;
			engine->_lucifer->setTimeScale(engine->_gameTick->_ticksPerSecond);
		}

		if (script->_lastEntity->getAnimStatus() == 2) {
			engine->_cutRunningThisTick = 1;
			engine->_busyThisTick = 1;

			return instr;
		}

		if (sequence->entity1) {
			sequence->entity1->clearChildHooks();
		}

		if (sequence->entity2) {
			sequence->entity2->clearChildHooks();
		}

		sequence->state = 0;

		if (crossing) {
			if (sequence->isDouble) {
				sequence->backdoorA->setVisibility(4, 0);
				sequence->backdoorB->setVisibility(4, 0);
			} else {
				sequence->backdoorA->setVisibility(4, 0);
			}
		}

		character->setPlace(room);
		world->enterRoom(room, 0);
		world->_currentCameraMode = engine->_scriptEngine->_savedCameraMode;
		character->setAnimSet(sequence->animSet);
		world->setShadowType(engine->_shadowsType, engine->_shadowsQuality);
		engine->_doorSequenceRunning = 0;

		return instr->_next;

	default:
		return instr->_next;
	}
}

int Door::toLowerAscii(int character) {
	if (character >= 'A' && character <= 'Z') {
		character += 32;
	}

	return character;
}

void Room::clipToOutlineNearest(WalkMap *walkMap, Segment2 *segment) {
	RoomShape *shape = walkMap->getOutline();
	Point2List::iterator current = shape->_outline.begin();
	Point2List::iterator next = current;
	double smallest = 2.0;

	if (current != shape->_outline.end()) {
		++next;
	}

	segment->computeNormal();

	while (current != shape->_outline.end()) {
		if (next == shape->_outline.end()) {
			next = shape->_outline.begin();
		}

		Segment2 edge(&*current, &*next);
		int kind = segment->classifySegment(&edge, kWalkEpsilon);

		if (kind == 2) {
			int parallelFree;

			edge.computeNormal();

			double along = segment->intersectParam(&edge, &parallelFree, nullptr, kWalkEpsilon);

			if (along > 0.0 && along < 1.0 && along < smallest) {
				smallest = along;
			}
		}

		if (kind == 3) {
			segment->_end = segment->_start;
			segment->computeNormal();
		}

		++current;
		++next;
	}

	for (Polygon2List::iterator hole = shape->_holes.begin(); hole != shape->_holes.end(); ++hole) {
		current = hole->begin();
		next = current;

		if (current != hole->end()) {
			++next;
		}

		while (current != hole->end()) {
			if (next == hole->end()) {
				next = hole->begin();
			}

			Segment2 edge(&*current, &*next);
			int kind = segment->classifySegment(&edge, kWalkEpsilon);

			if (kind == 2) {
				int parallelFree;

				edge.computeNormal();

				double along = segment->intersectParam(&edge, &parallelFree, nullptr, kWalkEpsilon);

				if (along > 0.0 && along < 1.0 && along < smallest) {
					smallest = along;
				}
			}

			if (kind == 3) {
				segment->_end = segment->_start;
				segment->computeNormal();
			}

			++current;
			++next;
		}
	}

	if (smallest >= 0.0 && smallest <= 1.0) {
		Point2 clipped;

		segment->pointAt(&clipped, smallest);
		segment->_end = clipped;
		segment->computeNormal();
	}
}

GameObject::GameObject(ZeroComicoEngine *engine, const char *objectName) : _entity(nullptr), _entity2(nullptr), _flags(kFlagExaminable | kFlagEnabled), _takeKind(0), _operateRange(0.0f), _polygon(nullptr), _rangeShape(nullptr), _nextActive(nullptr), _owner(nullptr), _examineAnim(-1), _state(0), _engine(engine) {
	_flagsInitial = _flags;
	setName(objectName);
	_range = _engine->metersToUnits(1.5f);
	_size = Vec3(1.0f, 1.0f, 1.0f);
	_fighterAux = FighterAux::create(this);
	memset(_roomScope, 0, sizeof(_roomScope));
}

GameObject::~GameObject() {
	delete _fighterAux;
	_examineText.freeLines();
}

int GameObject::parseText(Character *character, const char *text) {
	return parse(character, const_cast<char *>(text), 1);
}

int GameObject::parse(Character *character, void *source, int fromMemory) {
	static const struct {
		const char *keyword;
		uint32 mask;
	} flagKeywords[] = {
		{ "pickable", kFlagPickable },
		{ "examinable", kFlagExaminable },
		{ "operated", kFlagOperated },
		{ "examinated", kFlagExaminated },
		{ "autocamera", kFlagAutoCamera },
		{ "randompos", kFlagRandomPos },
		{ "assigned", kFlagAssigned },
		{ "combined", kFlagCombined },
		{ "Enabled", kFlagEnabled },
		{ "Inside", kFlagInside },
		{ "Collision", kFlagCollision },
		{ "SoundState", kFlagSoundState }
	};

	TextStream memoryStream(_engine->_textContext);
	TextStream *stream = &memoryStream;
	char token[TextStream::kTokenBufferSize];
	char value[TextStream::kTokenBufferSize];
	DebugLog *debugLog = _engine->_debugLog;
	bool finished = false;

	_engine->_progressCounter += 2;

	if (fromMemory) {
		stream->openMemory(static_cast<const char *>(source), -1);
	} else {
		stream = static_cast<TextStream *>(source);
	}

	while (!finished) {
		int32 result = stream->getToken(token);

		if (result < 0) {
			break;
		}

		if (scumm_stricmp(token, "}") == 0) {
			finished = true;

			continue;
		}

		if (scumm_stricmp(token, "{") == 0) {
			continue;
		}

		bool isFlag = false;

		for (uint i = 0; i < ARRAYSIZE(flagKeywords); ++i) {
			if (scumm_stricmp(token, flagKeywords[i].keyword) == 0) {
				isFlag = true;
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("Errore nel parsing %d", 0);
				}

				if (scumm_stricmp(value, "FALSE") != 0 && scumm_stricmp(value, "0") != 0) {
					_flags |= flagKeywords[i].mask;
				} else {
					_flags &= ~flagKeywords[i].mask;
				}

				break;
			}
		}

		if (isFlag) {
			continue;
		}

		if (scumm_stricmp(token, "entity:") == 0) {
			result = stream->getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", 0);
			}

			Entity *found = _engine->_world._scene->findEntity(value);

			if (!found) {
				return debugLog->logError("Can't create entity %s for object %s in character %s", value, _name, character->_name);
			}

			_entity = found;
		} else if (scumm_stricmp(token, "polygon:") == 0) {
			result = stream->getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", 0);
			}

			_polygon = static_cast<Polygon *>(_engine->_world._polygons.find(value));

			if (!_polygon) {
				return debugLog->logError("Cant find definition of the polygon %s for object %s in character %s", value, _name, character->_name);
			}
		} else if (scumm_stricmp(token, "range:") == 0) {
			float meters;

			stream->readFloat(&meters, 0);
			_range = _engine->metersToUnits(meters);
		} else if (scumm_stricmp(token, "oprange:") == 0) {
			float meters;

			stream->readFloat(&meters, 0);
			_operateRange = _engine->metersToUnits(meters);
		} else if (scumm_stricmp(token, "rangeshape:") == 0) {
			result = stream->getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", 0);
			}

			_rangeShape = static_cast<Shape *>(_engine->_world._shapes.find(value));

			if (!_rangeShape) {
				return debugLog->logError("Cant find definition of the range %s for object %s in character %s", value, _name, character->_name);
			}

			if (_rangeShape->_type != Shape::kTypeRange) {
				return debugLog->logError("Shape %s for object %s in character %s was found but is not a range", value, _name, character->_name);
			}
		} else if (scumm_stricmp(token, "examine_text:") == 0) {
			_examineText.reset();
			snprintf(_examineText._name, sizeof(_examineText._name), "Examine_%s", _name);

			if (!_examineText.load(stream, character->_name)) {
				return 0;
			}
		} else if (scumm_stricmp(token, "add_examine_text:") == 0) {
			snprintf(_examineText._name, sizeof(_examineText._name), "Examine_%s", _name);

			if (!_examineText.load(stream, character->_name)) {
				return 0;
			}
		} else if (scumm_stricmp(token, "examine_anim:") == 0) {
			result = stream->getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", 0);
			}

			if (character->_entity) {
				_examineAnim = character->_entity->findAnimIndex(value);

				if (_examineAnim < 0) {
					return debugLog->logError("Cant enum anim %s in character %s", value, token);
				}
			}
		} else if (scumm_stricmp(token, "examine:") == 0) {
			_examineCode.clear();

			if (!_examineCode.compile(stream, &_engine->_world, character, "end", 2)) {
				return debugLog->logError("Error Compiling Code");
			}
		} else if (scumm_stricmp(token, "operate:") == 0) {
			_operateCode.clear();

			if (!_operateCode.compile(stream, &_engine->_world, character, "end", 2)) {
				return debugLog->logError("Error Compiling Code");
			}
		} else if (scumm_stricmp(token, "in:") == 0) {
			_inCode.clear();

			if (!_inCode.compile(stream, &_engine->_world, character, "end", 2)) {
				return debugLog->logError("Error Compiling Code");
			}
		} else if (scumm_stricmp(token, "out:") == 0) {
			_outCode.clear();

			if (!_outCode.compile(stream, &_engine->_world, character, "end", 2)) {
				return debugLog->logError("Error Compiling Code");
			}
		} else if (scumm_stricmp(token, "run:") == 0) {
			_runCode.clear();

			if (!_runCode.compile(stream, &_engine->_world, character, "end", 2)) {
				return debugLog->logError("Error Compiling Code");
			}
		} else if (scumm_stricmp(token, "size:") == 0) {
			float extent;

			stream->readFloat(&extent, 0);
			_size = Vec3(extent, extent, extent);
		} else if (scumm_stricmp(token, "take_low") == 0) {
			_takeKind = kTakeLow;
		} else if (scumm_stricmp(token, "take_mid") == 0) {
			_takeKind = kTakeMid;
		} else if (scumm_stricmp(token, "take_high") == 0) {
			_takeKind = kTakeHigh;
		} else if (scumm_stricmp(token, "take_none") == 0) {
			_takeKind = kTakeNone;
		} else if (scumm_stricmp(token, "RoomScope:") == 0) {
			result = stream->getToken(value);
			if (result < 0) {
				return debugLog->logError("error nell' oggetto: %s in roomscope", _name);
			}

			Common::strlcpy(_roomScope, value, sizeof(_roomScope));
		}
	}

	if (!fromMemory) {
		_flagsInitial = _flags;
	}

	if (_examineAnim < 0) {
		_examineAnim = character->_slots->_animIndex[0];
	}

	if (!_entity && !_polygon && !_rangeShape) {
		Entity *found = _engine->_world._scene->findEntity(_name);

		if (!found) {
			debugLog->showMessage("Can't create entity %s for object %s in character %s", _name, _name, character->_name);

			return 0;
		}

		_entity = found;
	}

	if (_entity) {
		if (!TextStream::matchesAnyPatternNoCase(_engine->_textContext, kDoorSetPattern, _entity->getName())) {
			char *baseName = NamedNode::nameAfterPrefix(_entity->getName());

			if (*baseName == 's' || *baseName == 'S') {
				if (_engine->_verboseParsing) {
					debugLog->logError("[%s] This Entity is a Single Door!", _entity->getName());
				}
			} else {
				char doorName[256];
				char partnerName[256];

				Common::strlcpy(doorName, _entity->getName(), sizeof(doorName));

				int32 length = strlen(doorName);

				if (length < 2) {
					warning("GameObject::parse(): door entity name '%s' is too short", doorName);
				} else {
					int number = atoi(doorName + length - 2);

					doorName[length - 2] = 0;
					snprintf(partnerName, sizeof(partnerName), "%s%02d", doorName, ++number);
					_entity2 = _engine->_world._scene->findEntity(partnerName);
				}

				if (_engine->_verboseParsing) {
					debugLog->logError("[%s] This Entity is a Double Door!", _entity->getName());
				}
			}

			_flags |= kFlagDoor;
		}
	}

	return 1;
}

void GameObject::centerRadius(Vec3 *center, float *radius) {
	if (_rangeShape) {
		*center = _rangeShape->_pointA;
		*radius = Vec3::distance(&_rangeShape->_pointB, &_rangeShape->_pointA);
	} else {
		_entity->getVector(center, 0);
		*radius = _range;

		if ((_flags & kFlagDoor) != 0) {
			if (_entity2) {
				Vec3 secondPosition;
				Vec3 firstPosition;
				Vec3 sum;
				Vec3 half;

				_entity2->getVector(&secondPosition, 8);
				_entity->getVector(&firstPosition, 8);
				Vec3::add(&sum, &secondPosition, &firstPosition);
				Vec3::scale(&half, &sum, 0.5f);
				*center = half;
			} else {
				_entity->getVector(center, 8);
			}
		}
	}
}

int GameObject::flagsMatch(const char *keywords) {
	static const struct {
		const char *keyword;
		uint32 mask;
	} testKeywords[] = {
		{ "examinable", kFlagExaminable },
		{ "pickable", kFlagPickable },
		{ "operated", kFlagOperated },
		{ "examinated", kFlagExaminated },
		{ "autocamera", kFlagAutoCamera },
		{ "randompos", kFlagRandomPos },
		{ "assigned", kFlagAssigned },
		{ "enabled", kFlagEnabled },
		{ "inside", kFlagInside },
		{ "collision", kFlagCollision },
		{ "combined", kFlagCombined },
		{ "soundstate", kFlagSoundState }
	};

	static const struct {
		const char *keyword;
		uint32 mask;
	} notKeywords[] = {
		{ "!examinable", kFlagExaminable },
		{ "!pickable", kFlagPickable },
		{ "!operated", kFlagOperated },
		{ "!examinated", kFlagExaminated },
		{ "!autocamera", kFlagAutoCamera },
		{ "!randompos", kFlagRandomPos },
		{ "!assigned", kFlagAssigned },
		{ "!enabled", kFlagEnabled },
		{ "!inside", kFlagInside },
		{ "!collision", kFlagCollision },
		{ "!combined", kFlagCombined },
		{ "!soundstate", kFlagSoundState }
	};

	TextStream stream(_engine->_textContext);
	char token[TextStream::kTokenBufferSize];
	int matched = 0;

	stream.openMemory(keywords, -1);

	while (stream.getToken(token) >= 0) {
		bool known = false;

		for (uint i = 0; i < ARRAYSIZE(testKeywords) && !known; ++i) {
			if (scumm_stricmp(token, testKeywords[i].keyword) == 0) {
				matched |= (int)(_flags & testKeywords[i].mask);
				known = true;
			}
		}

		for (uint i = 0; i < ARRAYSIZE(notKeywords) && !known; ++i) {
			if (scumm_stricmp(token, notKeywords[i].keyword) == 0) {
				matched |= (_flags & notKeywords[i].mask) == 0;
				known = true;
			}
		}
	}

	return matched;
}

int GameObject::setInside(int inside) {
	if (inside != -1) {
		if (inside) {
			_flags |= kFlagInside;
		} else {
			_flags &= ~kFlagInside;
		}
	}

	return _flags & kFlagInside;
}

int GameObject::testPoint(float x, float y, float z) {
	if (_polygon) {
		if (_polygon->containsXZ(x, y, z)) {
			return setInside(1);
		}

		return setInside(0);
	}

	Vec3 center;
	Vec3 point(x, y, z);
	float reach = 0.0f;
	bool inside = false;

	if (_entity || _rangeShape) {
		if (_rangeShape) {
			center = _rangeShape->_pointA;
			reach = Vec3::distance(&_rangeShape->_pointB, &_rangeShape->_pointA);
		} else {
			_entity->getVector(&center, 0);
			reach = _range;
		}

		center._y = y;
		inside = Vec3::distance(&center, &point) < reach;
	}

	if (inside) {
		return setInside(1);
	}

	return setInside(0);
}

Room::Room(ZeroComicoEngine *engine, const char *roomName) : _flags(0), _backgroundSet(nullptr), _objectSet(nullptr), _cameraEntity(nullptr), _spotCameraEntity(nullptr), _dynamicLightSet(nullptr), _mapCount(0), _currentMap(nullptr), _spotCamera(engine), _engine(engine) {
	setName(roomName);
	_hint[0] = 0;
	_prefix[0] = 0;
	_cameraMapName[0] = 0;
	memset(_mapNames, 0, sizeof(_mapNames));
}

void Room::release() {
	Portal *following;

	for (Portal *portal = static_cast<Portal *>(_portals._first); portal; portal = following) {
		following = static_cast<Portal *>(portal->_next);
		delete portal;
	}

	_portals.clear();

	if (_backgroundSet) {
		_backgroundSet->clear();
		delete _backgroundSet;
		_backgroundSet = nullptr;
	}

	if (_objectSet) {
		_objectSet->clear();
		delete _objectSet;
		_objectSet = nullptr;
	}

	if (_dynamicLightSet) {
		_dynamicLightSet->clear();
		delete _dynamicLightSet;
		_dynamicLightSet = nullptr;
	}

	_soundSet.clear();
}

int Room::parse(World *world, TextStream *stream) {
	char token[TextStream::kTokenBufferSize];
	char value[TextStream::kTokenBufferSize];
	DebugLog *debugLog = _engine->_debugLog;
	bool finished = false;

	if (world->_spotCamera) {
		_spotCameraEntity = world->_spotCamera;
	}

	if (!_engine->_allInRoot) {
		_engine->_lucifer->changeDirectory(_engine->_gamePath);
	}

	Common::strlcpy(_hint, world->_roomHintText, sizeof(_hint));

	while (!finished && stream->getToken(token) >= 0) {
		++_engine->_progressCounter;

		if (scumm_stricmp(token, "}") == 0) {
			finished = true;
		} else if (scumm_stricmp(token, "{") != 0) {
			int32 result;

			if (scumm_stricmp(token, "hint:") == 0) {
				stream->getToken(value);
				stream->getToken(token);
				Common::strlcpy(_hint, token, sizeof(_hint));

				if (!_engine->_speechTracingOnlyCutScene) {
					_engine->_speech->registerText(value, _hint);
				}

				Common::strlcpy(world->_roomHintText, _hint, sizeof(world->_roomHintText));
			} else if (scumm_stricmp(token, "nohint") == 0) {
				_hint[0] = 0;
				world->_roomHintText[0] = 0;
			} else if (scumm_stricmp(token, "Prefix:") == 0) {
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s in back", _name);
				}

				Common::strlcpy(_prefix, value, sizeof(_prefix));
			} else if (scumm_stricmp(token, "backgrd:") == 0) {
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s in back", _name);
				}

				_backgroundSet = world->_scene->newEntitySet(1, value, "createdset", 0, 0);

				if (_backgroundSet) {
					_engine->_progressCounter += 6 * _backgroundSet->_liveCount;
				} else {
					warning("Room::parse(): room %s has no entities for the set '%s'", _name, value);
				}
			} else if (scumm_stricmp(token, "door:") == 0) {
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s door", _name);
				}

				Door *door = new Door(value);

				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s change", _name);
				}

				door->_entitiesA = world->_scene->newEntitySet(1, value, "createdset", 0, 0);
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s", _name);
				}

				Common::strlcpy(door->_text, value, sizeof(door->_text));
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s", _name);
				}

				door->_entitiesB = world->_scene->newEntitySet(1, value, "createdset", 0, 0);
				world->_doors.append(door, nullptr);
			} else if (scumm_stricmp(token, "portal:") == 0) {
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s portal", _name);
				}

				debugLog->logError("Portal %s", value);

				Portal *portal = static_cast<Portal *>(_portals.find(value));
				bool created = false;

				if (!portal) {
					portal = new Portal(value);
					created = true;
				}

				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s portal", _name);
				}

				Common::strlcpy(portal->_targetRoomName, value, sizeof(portal->_targetRoomName));
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("Errore nel parsing %d", result);
				}

				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s portal", _name);
				}

				portal->_set = world->_scene->newEntitySet(1, value, "createdset", 0, 0);

				if (portal->_set) {
					_engine->_progressCounter += 2 * portal->_set->_liveCount;
				} else {
					warning("Room::parse(): portal %s has no entities for the set '%s'", portal->_name, value);
				}

				if (created) {
					_portals.append(portal, nullptr);
				} else {
					warning("Room::parse(): portal %s is defined twice in room %s", portal->_name, _name);
				}

				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("Errore nel parsing %d", result);
				}

				Common::strlcpy(portal->_shapeName, value, sizeof(portal->_shapeName));
			} else if (scumm_stricmp(token, "objects:") == 0) {
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s", _name);
				}

				_objectSet = world->_scene->newEntitySet(1, value, "createdset", 0, 0);
			} else if (scumm_stricmp(token, "map:") == 0) {
				if (_mapCount >= kMaxMaps) {
					debugLog->showMessage("Too many maps in room %s (Max %d maps for room, other maps were discarded)!", _name, kMaxMaps);
				} else {
					result = stream->getToken(value);
					if (result < 0) {
						return debugLog->logError("error nella room: %s", _name);
					}

					Common::strlcpy(_mapNames[_mapCount], value, sizeof(_mapNames[_mapCount]));
					++_mapCount;
				}
			} else if (scumm_stricmp(token, "cameramap:") == 0) {
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s", _name);
				}

				Common::strlcpy(_cameraMapName, value, sizeof(_cameraMapName));
			} else if (scumm_stricmp(token, "camera:") == 0) {
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s", _name);
				}

				_cameraEntity = world->_scene->findEntity(value);

				if (!_cameraEntity) {
					return debugLog->logError("error nella room: %s, manca la camera %s", _name, value);
				}

				world->_scene->setCameraByName(value, kCameraFieldOfView);
			} else if (scumm_stricmp(token, "code:") == 0) {
				_code.clear();

				if (!_code.compile(stream, world, nullptr, "end", 3)) {
					return debugLog->logError("Error Compiling Code");
				}
			} else if (scumm_stricmp(token, "DinamicLights:") == 0) {
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s, nella definizione dinamic lights", _name);
				}

				_dynamicLightSet = world->_scene->newEntitySet(1, value, "createdset", 0, 0);
			} else {
				_soundSet.parseKeyword(this, world, stream, token);
			}
		}
	}

	return finishLoad() ? 1 : 0;
}

int Room::finishLoad() {
	char path[512];

	for (int i = 0; i < kMaxMaps; ++i) {
		if (_mapNames[i][0] && scumm_stricmp(_mapNames[i], " ") != 0) {
			if (_engine->_allInRoot) {
				Common::strlcpy(path, _mapNames[i], sizeof(path));
			} else {
				snprintf(path, sizeof(path), "%s/%s/gameplay/%s", _engine->_gamePath, _engine->_mainplaceName, _mapNames[i]);
			}

			_maps[i].clear();

			Common::SeekableReadStream *stream = _engine->openTextFile(path);

			if (!stream) {
				return _engine->_debugLog->logError("Cant open %s%s", _engine->_gamePath, path);
			}

			PathGraph::load(stream, &_maps[i]);
			delete stream;
		}
	}

	_currentMap = _maps;

	if (_cameraMapName[0] && scumm_stricmp(_cameraMapName, " ") != 0) {
		if (_engine->_allInRoot) {
			Common::strlcpy(path, _cameraMapName, sizeof(path));
		} else {
			snprintf(path, sizeof(path), "%s/%s/gameplay/%s", _engine->_gamePath, _engine->_mainplaceName, _cameraMapName);
		}

		if (_spotCamera.loadMap(path, 0.0f, 0.0f, 0.0f)) {
			return _engine->_debugLog->logError("SpotCamTest: error during initialization");
		}
	}

	for (Portal *portal = static_cast<Portal *>(_portals._first); portal; portal = static_cast<Portal *>(portal->_next)) {
		Shape *shape = static_cast<Shape *>(_engine->_world._shapes.find(portal->_shapeName));

		if (!shape) {
			return _engine->_debugLog->logError("Cant Find Shape %s", portal->_shapeName);
		}

		if (shape->_type != Shape::kTypePortal) {
			return _engine->_debugLog->logError("Non trovo il portale %s", portal->_shapeName);
		}

		portal->_pointA = Vec3(shape->_pointA._x, 0.0f, shape->_pointA._z);
		portal->_pointB = Vec3(shape->_pointB._x, 0.0f, shape->_pointB._z);
	}

	if (_objectSet) {
		_objectSet->beginIterate(0, nullptr);

		for (Entity *entity = _objectSet->next(); entity; entity = _objectSet->next()) {
			if (!entity->_animTable) {
				entity->_animTable = entity->buildAnimTable(nullptr, nullptr, 0);
			}

			entity->setVector(&entity->_animTable->startPosition, 0);
			entity->setMatrix(3, &entity->_animTable->startMatrix);
			entity->playAnim(0, 0);
		}
	}

	return 1;
}

World::World(ZeroComicoEngine *engine) : _scene(nullptr), _labialInfoCount(0), _morphInfoCount(0), _mainCharacter(nullptr), _currentRoom(nullptr), _candleLightSet(nullptr), _candleSpriteSet(nullptr), _savedStateEntities(nullptr), _markerEntities(nullptr), _tempActiveEntities(nullptr), _specialEntitySet(nullptr), _startPlaceShape(nullptr), _currentCameraMode(-1), _currentCameraModeArg(0), _currentCameraEntity(nullptr), _cameraModeBeforeDialog(0), _firstPersonCamera(nullptr), _spotCamera(nullptr), _navigatorCamera(nullptr), _aroundCamera(nullptr), _topCamera(nullptr), _flyCamera(nullptr), _dialogCameraEntity(nullptr), _pendingCameraBody(nullptr), _otherEntities(nullptr), _fightArbiter(nullptr), _attractTimeout(0), _shadowMaxIntensity(1.0f), _shadowMinIntensity(0.0f), _portalRange(0.0f), _showInfo(0), _shownFixedImage(nullptr), _mpCodePending(0), _cutPlayPending(0), _navigatorSpeed(0.0f), _aroundDistance(0.0f), _navigatorStep(0.0f), _navigatorYaw(0.0f), _navigatorPitch(0.0f), _dialogCameraFirst(nullptr), _dialogCameraSecond(nullptr), _showImage(nullptr), _cdWarningImage(nullptr), _progressBarImage(nullptr), _menuInterface(nullptr), _cameraChangedFlag(0), _disableChangeOfWeapon(0), _disableCollision(0), _appliedShadowQuality(0), _appliedShadowType(0), _appliedShadowFlags(0), _appliedMaxShadows(0), _shadowTableCount(0), _navigatorCameraMoveA(0.0f), _navigatorCameraMoveB(0.0f), _navigatorCameraMoveC(0.0f), _aroundCameraMoveA(0.0f), _aroundCameraMoveB(0.0f), _aroundCameraYawDegrees(0.0f), _aroundCameraRadialInput(0.0f), _firstPersonPitchOffset(0.0f), _spotCameraPitch(0.0f), _candleLightRecords(nullptr), _candleSpriteRecords(nullptr), _engine(engine) {
	static const int kShortcutScanCodes[kShortcutCount] = { 44, 45, 46, 47, 50 };
	static const int kLabialDefaults[5] = { 8, 256, 256, 2, 2 };

	_mainPlaceName[0] = 0;
	_sceneName[0] = 0;
	_startPlaceName[0] = 0;
	_startPlaceEntityName[0] = 0;
	_cutPlayName[0] = 0;
	_roomHintText[0] = 0;
	_lastHintText[0] = 0;
	_debugLine1[0] = 0;
	_debugLine2[0] = 0;
	_debugLine3[0] = 0;
	Common::strlcpy(_defaultTextTableSpeaker, "Barbara", sizeof(_defaultTextTableSpeaker));
	memset(_defaultLabialSequence, 0, sizeof(_defaultLabialSequence));
	memset(_defaultMorphSequence, 0, sizeof(_defaultMorphSequence));
	memset((void *)_labialInfo, 0, sizeof(_labialInfo));
	memset((void *)_morphInfo, 0, sizeof(_morphInfo));
	memset((void *)_overrideSubObjects, 0, sizeof(_overrideSubObjects));
	memset(_shortcutKeyDown, 0, sizeof(_shortcutKeyDown));

	for (int i = 0; i < kShortcutCount; ++i) {
		_shortcutKeys[i] = kShortcutScanCodes[i];
	}

	for (int i = 0; i < 5; ++i) {
		_labialParams[i] = kLabialDefaults[i];
	}
}

int World::setupShadowMaterials() {
	int result = 0;
	char script[256];

	_scene->makeCurrent();
	_appliedShadowType = 0;
	_appliedShadowQuality = 0;
	_scene->runScript("material ge_ShadowMapMaterial_LO { none diffuse .5 .5 .5 Texture *ge_shadowmap_LO { size 64 64 bilinear persp } transparency { modulate } shadow_buffer\t}  ");
	_scene->runScript("material ge_ShadowMapMaterial_MD { none diffuse .5 .5 .5 Texture *ge_shadowmap_MD { size 128 128 bilinear persp } transparency { modulate } shadow_buffer\t}  ");
	_scene->runScript("material ge_ShadowMapMaterial_HI { none diffuse .5 .5 .5 Texture *ge_shadowmap_HI { size 256 256 bilinear persp } transparency { modulate } shadow_buffer\t}  ");
	_scene->runScript("ShadowMapMaterial: ge_ShadowMapMaterial_MD");
	_scene->runScript("MaxShadowsPerBody: 1 0");
	_scene->runScript("light ge_LightOnTop {  fake falloff 35.0 OFF }");
	result = _scene->runScript("body ge_LightOnTop  {  object light ge_LightOnTop NULL }");

	for (int i = 0; i < kLightsOnTopCount; ++i) {
		snprintf(script, sizeof(script), "light ge_LightOnTop_%02d {  fake falloff 35.0 OFF } ", i);
		_scene->runScript(script);
		snprintf(script, sizeof(script), "body ge_LightOnTop_%02d  {  object light ge_LightOnTop_%02d NULL }", i, i);
		result = _scene->runScript(script);
	}

	return result;
}

int World::setShadowQuality(int flags, int maxShadows) {
	return applyShadowQuality(flags, maxShadows, &_appliedShadowType, &_appliedShadowQuality);
}

int World::reapplyShadowQuality() {
	int previousFlags;
	int previousMaxShadows;

	return applyShadowQuality(_appliedShadowType, _appliedShadowQuality, &previousFlags, &previousMaxShadows);
}

int World::applyShadowQuality(int flags, int maxShadows, int *previousFlags, int *previousMaxShadows) {
	char script[1024];
	int characterIndex = 0;

	*previousFlags = _appliedShadowFlags;
	*previousMaxShadows = _appliedMaxShadows;

	switch (flags & 0xFF) {
	case 1:
		_scene->runScript("ShadowMapMaterial: ge_ShadowMapMaterial_LO");
		break;

	case 2:
		_scene->runScript("ShadowMapMaterial: ge_ShadowMapMaterial_MD");
		break;

	case 3:
		_scene->runScript("ShadowMapMaterial: ge_ShadowMapMaterial_HI");
		break;

	default:
		break;
	}

	snprintf(script, sizeof(script), "MaxShadowsPerBody: %d %d", maxShadows, (flags & 0xFF00) != 0x100);
	_scene->runScript(script);

	if (!maxShadows) {
		_scene->runScript("ShadowMapMaterial: questo_mat_non_esiste");
	}

	for (Character *character = static_cast<Character *>(_characters._first); character; character = static_cast<Character *>(character->_next)) {
		if (!character->_entity) {
			continue;
		}

		if (!character->_controlType) {
			Entity *lightOnTop = _scene->findEntity("ge_LightOnTop");

			for (AnimSet *animSet = static_cast<AnimSet *>(character->_animSets._first); animSet; animSet = static_cast<AnimSet *>(animSet->_next)) {
				Entity *body = animSet->_entity;

				if (body) {
					body->setFlag(0x30000, character->_flags & 8);
					body->setFlag(0x40000, 0);
					body->setFlag(0x3000000, character->_flags & 8);
					character->_flags |= 8;

					if (!lightOnTop) {
						warning("World::applyShadowQuality(): the scene has no ge_LightOnTop entity");
					} else if ((flags & 0xFF00) == 0x100) {
						lightOnTop->setFlag(0x20000, 1);
						character->_lightOnTop = lightOnTop;
					} else {
						character->_lightOnTop = nullptr;
						lightOnTop->setFlag(0x20000, 0);
					}
				}
			}
		}

		if (character->_controlType == 2) {
			char name[256];
			Entity *lightOnTop;
			int enable;

			snprintf(name, sizeof(name), "ge_LightOnTop_%02d", characterIndex);
			lightOnTop = _scene->findEntity(name);

			if (lightOnTop) {
				lightOnTop->setFlag(0x20000, 0);
			}

			if ((flags & 0xFF0000) == 0x10000) {
				lightOnTop = nullptr;
				enable = 0;
				character->_flags &= ~8u;
			} else {
				enable = 1;
				character->_flags |= 8;
			}

			for (AnimSet *animSet = static_cast<AnimSet *>(character->_animSets._first); animSet; animSet = static_cast<AnimSet *>(animSet->_next)) {
				Entity *body = animSet->_entity;

				if (body) {
					body->setFlag(0x30000, enable);
					body->setFlag(0x40000, 0);
					body->setFlag(0x3000000, enable);

					if (enable) {
						if ((flags & 0xFF00) == 0x100) {
							if (!lightOnTop) {
								warning("World::applyShadowQuality(): the scene has no %s entity", name);
							} else {
								lightOnTop->setFlag(0x20000, 1);
								character->_lightOnTop = lightOnTop;
							}

							continue;
						}

						character->_lightOnTop = nullptr;

						if (lightOnTop) {
							lightOnTop->setFlag(0x20000, 0);
						}
					}
				}
			}
		}

		++characterIndex;
	}

	_appliedShadowFlags = flags;
	_appliedMaxShadows = maxShadows;

	return flags;
}

int World::setShadowType(int type, int quality) {
	static const int kQualityFlags[3] = { 1, 2, 3 };
	int flags;
	int maxShadows = 0;
	int previousFlags;
	int previousMaxShadows;

	if (quality < 0 || quality > 2) {
		warning("World::setShadowType(): shadow quality %d is out of range", quality);
		quality = 0;
	}

	flags = kQualityFlags[quality];

	switch (type) {
	case 0:
		return applyShadowQuality(0, 0, &previousFlags, &previousMaxShadows);

	case 1:
		return applyShadowQuality(flags | 0x10100, 1, &previousFlags, &previousMaxShadows);

	case 2:
		return applyShadowQuality(flags | 0x100, 1, &previousFlags, &previousMaxShadows);

	case 3:
		return applyShadowQuality(flags | 0x10200, 2, &previousFlags, &previousMaxShadows);

	case 4:
		flags |= 0x200;
		maxShadows = 2;
		break;

	default:
		break;
	}

	return applyShadowQuality(flags, maxShadows, &previousFlags, &previousMaxShadows);
}

int World::prepareShadowMapping() {
	int result;

	_shadowTableCount = 0;

	for (int i = 0; kShadowModeTable[2 * i] != -1; ++i) {
		++_shadowTableCount;
	}

	_scene->runScript("Set_PerBodyShadowMapping_MeshAttributes");
	setShadowType(_engine->_shadowsType, _engine->_shadowsQuality);
	result = _scene->runScript("Prepare_PerBodyShadowMapping_System");

	return result;
}

void World::updateLightsOnTop(Room *room, Vec3 cameraPosition) {
	for (Character *character = static_cast<Character *>(_characters._first); character; character = static_cast<Character *>(character->_next)) {
		if ((character->_flags & 4) != 0 && (character->_flags & 8) != 0) {
			if (character->_lightOnTop) {
				Entity *lightOnTop = character->_lightOnTop;
				Vec3 offset;
				Vec3 position;
				float offsetZ = _engine->metersToUnits(-0.69999999f);
				float offsetY = _engine->metersToUnits(4.0f);
				float offsetX = -_engine->metersToUnits(-0.80000001f);

				offset = Vec3(offsetX, offsetY, offsetZ);
				character->_entity->getVector(&position, 0);
				lightOnTop->setVector(&position, 1);
				position.addAssign(&offset);
				lightOnTop->setVector(&position, 0);
				lightOnTop->setFlag(0x20000, 1);
			}
		} else if (character->_lightOnTop) {
			character->_lightOnTop->setFlag(0x20000, 0);
		}
	}
}

int World::addPortalLightsToRoomSets() {
	for (Room *room = static_cast<Room *>(_rooms._first); room; room = static_cast<Room *>(room->_next)) {
		for (Portal *portal = static_cast<Portal *>(room->_portals._first); portal; portal = static_cast<Portal *>(portal->_next)) {
			if (!portal->_set) {
				warning("World::addPortalLightsToRoomSets(): portal %s of room %s has no entity set", portal->_name, room->_name);

				continue;
			}

			portal->_set->beginIterate(0, nullptr);

			for (Entity *entity = portal->_set->next(); entity; entity = portal->_set->next()) {
				if (entity->_kind == kEntityKindLight) {
					if (!room->_backgroundSet) {
						warning("World::addPortalLightsToRoomSets(): room %s has no background set", room->_name);

						continue;
					}

					room->_backgroundSet->add(entity);
				}
			}
		}
	}

	return 1;
}

int World::clearAnimSetEntityFlags() {
	char pattern[256];

	if (_scene->_entities._liveCount) {
		for (Character *character = static_cast<Character *>(_characters._first); character; character = static_cast<Character *>(character->_next)) {
			for (AnimSet *animSet = static_cast<AnimSet *>(character->_animSets._first); animSet; animSet = static_cast<AnimSet *>(animSet->_next)) {
				const char *prefix = NamedNode::namePrefix(animSet->_entity->getName());

				snprintf(pattern, sizeof(pattern), "%s*", prefix);

				EntitySet *set = _scene->newEntitySet(1, pattern, "createdset", 0, 0);

				if (set && set->_liveCount) {
					set->beginIterate(0, nullptr);

					for (Entity *entity = set->next(); entity; entity = set->next()) {
						entity->setFlag(0x20000, 0);
					}

					set->clear();
					delete set;
				}
			}
		}
	}

	return 1;
}

void World::stopAllSay() {
	if (_engine->_audioSystemOpen) {
		for (Character *character = static_cast<Character *>(_characters._first); character; character = static_cast<Character *>(character->_next)) {
			character->stopSay();
		}
	}
}

int World::clear() {
	NamedNode *next;

	_textTable.freeLines();
	_disableCollision = 0;
	_navigatorSpeed = 50.0f;
	_aroundDistance = 50.0f;
	_navigatorStep = 0.5f;
	_navigatorYaw = 0.0f;
	_navigatorPitch = 0.0f;
	_engine->_creditsLineIndex = 0;
	_engine->_creditsHold = 0;
	_engine->_creditsFrameCount = 0;
	_shownFixedImage = nullptr;
	_startPlaceName[0] = 0;
	_startPlaceEntityName[0] = 0;
	_cutPlayName[0] = 0;
	_startPlaceShape = nullptr;
	_scene = nullptr;
	_currentCameraMode = -1;
	_mainCharacter = nullptr;
	_engine->_creditsTextColor = 0xFFFFFF;
	_sceneName[0] = 0;
	_savedStateEntities = nullptr;
	_markerEntities = nullptr;
	_mpCodePending = 1;
	_cutPlayPending = 0;
	_dialogCameraFirst = nullptr;
	_dialogCameraSecond = nullptr;

	if (_fightArbiter) {
		delete _fightArbiter;
		_fightArbiter = nullptr;
	}

	_fightArbiter = FightArbiter::create(this);
	_shadowMaxIntensity = 1.0f;
	_shadowMinIntensity = 0.0f;

	if (_otherEntities) {
		delete _otherEntities;
	}

	_otherEntities = nullptr;
	_portalRange = _engine->metersToUnits(1.0f);
	_pendingCameraBody = nullptr;
	_showInfo = 0;
	_tempActiveEntities = nullptr;
	_currentCameraEntity = nullptr;
	_pendingCameraBody = nullptr;
	_firstPersonCamera = nullptr;
	_spotCamera = nullptr;
	_navigatorCamera = nullptr;
	_aroundCamera = nullptr;
	_topCamera = nullptr;
	_flyCamera = nullptr;
	_dialogCameraEntity = nullptr;

	if (_menuInterface) {
		_menuInterface->_startUpCode.clear();
		_menuInterface->_menuCode.clear();
		delete _menuInterface;
		_menuInterface = nullptr;
	}

	_labialInfoCount = 0;
	memset((void *)_labialInfo, 0, sizeof(_labialInfo));
	memset(_defaultLabialSequence, 0, sizeof(_defaultLabialSequence));
	_morphInfoCount = 0;
	memset((void *)_morphInfo, 0, sizeof(_morphInfo));
	memset(_defaultMorphSequence, 0, sizeof(_defaultMorphSequence));
	memset((void *)_overrideSubObjects, 0, sizeof(_overrideSubObjects));

	for (NamedNode *node = _genericArrays._first; node; node = next) {
		next = node->_next;
		delete static_cast<GenericArray *>(node);
	}

	_genericArrays.clear();

	for (NamedNode *node = _rooms._first; node; node = next) {
		Room *room = static_cast<Room *>(node);

		next = node->_next;
		room->release();
		delete room;
	}

	_rooms.clear();

	for (NamedNode *node = _characters._first; node; node = next) {
		Character *character = static_cast<Character *>(node);

		next = node->_next;
		character->destroyOwnedObjects();
		delete character;
	}

	_characters.clear();

	for (NamedNode *node = _variables._first; node; node = next) {
		next = node->_next;
		delete static_cast<ScriptVariable *>(node);
	}

	_variables.clear();

	for (NamedNode *node = _arrays._first; node; node = next) {
		next = node->_next;
		delete static_cast<ScriptArray *>(node);
	}

	_arrays.clear();

	for (NamedNode *node = _polygons._first; node; node = next) {
		next = node->_next;
		delete static_cast<Polygon *>(node);
	}

	_polygons.clear();

	for (NamedNode *node = _shapes._first; node; node = next) {
		next = node->_next;
		delete static_cast<Shape *>(node);
	}

	_shapes.clear();

	for (NamedNode *node = _doors._first; node; node = next) {
		next = node->_next;
		delete static_cast<Door *>(node);
	}

	_doors.clear();

	for (NamedNode *node = _images._first; node; node = next) {
		GameImage *image = static_cast<GameImage *>(node);

		next = node->_next;
		image->release();
		delete image;
	}

	_images.clear();

	if (_candleLightSet) {
		_candleLightSet->clear();
		delete _candleLightSet;
		_candleLightSet = nullptr;
	}

	if (_candleSpriteSet) {
		_candleSpriteSet->clear();
		delete _candleSpriteSet;
		_candleSpriteSet = nullptr;
	}

	delete[] _candleLightRecords;
	_candleLightRecords = nullptr;
	delete[] _candleSpriteRecords;
	_candleSpriteRecords = nullptr;

	if (_savedStateEntities) {
		_savedStateEntities->clear();
		delete _savedStateEntities;
		_savedStateEntities = nullptr;
	}

	if (_markerEntities) {
		_markerEntities->clear();
		delete _markerEntities;
		_markerEntities = nullptr;
	}

	if (_tempActiveEntities) {
		_tempActiveEntities->clear();
		delete _tempActiveEntities;
		_tempActiveEntities = nullptr;
	}

	if (_otherEntities) {
		_otherEntities->clear();
		delete _otherEntities;
		_otherEntities = nullptr;
	}

	if (_specialEntitySet) {
		_specialEntitySet->clear();
		delete _specialEntitySet;
		_specialEntitySet = nullptr;
	}

	_startupCode.clear();
	_runtimeCode.clear();
	_beginTimeCode.clear();
	_cutPlayCode.clear();

	for (int i = 0; i < kShortcutCount; ++i) {
		_shortcutCode[i].clear();
	}

	if (_progressBarImage) {
		delete _progressBarImage;
		_progressBarImage = nullptr;
	}

	if (_showImage) {
		delete _showImage;
		_showImage = nullptr;
	}

	if (_cdWarningImage) {
		delete _cdWarningImage;
		_cdWarningImage = nullptr;
	}

	_cameraChangedFlag = 1;
	_disableChangeOfWeapon = 0;
	_cameraModeBeforeDialog = 0;

	return 0;
}

Room *World::findRoom(const char *name) {
	return static_cast<Room *>(_rooms.find(name));
}

int World::enterRoomByName(const char *name, int showOnly) {
	Room *room = findRoom(name);

	return enterRoom(room, showOnly);
}

int World::enterRoom(Room *room, int showOnly) {
	if (!room) {
		warning("World::enterRoom(): the room does not exist");

		return 0;
	}

	_engine->_lucifer->setTimeScale(0.0f);

	if (!showOnly) {
		_scene->resetTransient();
	}

	_engine->_interfaceSpan->showPanelSprites(0);
	_engine->_interfaceSpan->showIconSprites(0);

	if (_specialEntitySet && _specialEntitySet->_liveCount) {
		_scene->showSet(_specialEntitySet);
	}

	_scene->showSet(room->_backgroundSet);
	_scene->showSet(room->_objectSet);

	if (_otherEntities && _otherEntities->_liveCount) {
		_otherEntities->beginIterate(0, nullptr);

		for (Entity *entity = _otherEntities->next(); entity; entity = _otherEntities->next()) {
			_scene->show(entity, 1);
		}
	}

	for (Character *character = static_cast<Character *>(_characters._first); character; character = static_cast<Character *>(character->_next)) {
		character->_inMainRoomZone = 0;

		if (character->_room == room && (character->_flags & 4) != 0) {
			_scene->show(character->_entity, 1);
		}
	}

	if (showOnly) {
		_engine->_lucifer->setTimeScale(_engine->_gameTick->_ticksPerSecond);

		return 1;
	}

	if (_pendingCameraBody) {
		_currentRoom->_cameraEntity = _pendingCameraBody;
		_pendingCameraBody = nullptr;
	}

	_currentRoom = room;

	if (room->_spotCameraEntity && (room->_flags & Room::kSpotCameraPlaced) == 0) {
		Vec3 position;
		Vec3 raised;

		room->_spotCameraEntity->playAnim(0, 0);
		room->_spotCameraEntity->getVector(&position, 0);
		raised = position;
		raised._y = _engine->metersToUnits(0.1f) + position._y;
		room->_spotCamera.setPositions(raised._x, raised._y, raised._z);
		room->_flags |= Room::kSpotCameraPlaced;
	}

	_cameraChangedFlag = 1;

	if (_currentRoom->_backgroundSet && _currentRoom->_backgroundSet->_liveCount) {
		EntitySet *background = _currentRoom->_backgroundSet;

		background->beginIterate(0, nullptr);

		for (Entity *entity = background->next(); entity; entity = background->next()) {
			if (!TokenReader::matchWildcardLower("*_lit_shd*", entity->getName())) {
				entity->setFlag(0x20000, 0);
			}
		}
	}

	_engine->_audioManager->_currentEnvSoundSet = nullptr;
	_currentRoom->_soundSet.activate();
	_pendingCameraBody = room->_cameraEntity;
	_currentRoom->_code.run();
	_engine->_lucifer->setTimeScale(_engine->_gameTick->_ticksPerSecond);

	return 1;
}

int World::updateNavigatorCamera(int reset) {
	uint8 *keyState = _engine->_keyInput->_keyState;
	int result = 0;

	if (reset) {
		_navigatorCameraMoveC = 0.0f;
		_navigatorCameraMoveB = 0.0f;
		_navigatorCameraMoveA = 0.0f;

		return 0;
	}

	if ((keyState[15] & 0x80) != 0) {
		if ((keyState[16] & 0x80) != 0) {
			_navigatorCameraMoveA = 1.0f;
		}

		if ((keyState[30] & 0x80) != 0) {
			_navigatorCameraMoveA = -1.0f;
		}

		if ((keyState[17] & 0x80) != 0) {
			_navigatorCameraMoveB = _navigatorCameraMoveB + 1.0f;
		}

		if ((keyState[18] & 0x80) != 0) {
			_navigatorCameraMoveB = _navigatorCameraMoveB - 1.0f;
		}

		if ((keyState[34] & 0x80) != 0) {
			_navigatorYaw = _navigatorSpeed / 10.0f + _navigatorYaw;
		}

		if ((keyState[35] & 0x80) != 0) {
			_navigatorYaw = _navigatorYaw - _navigatorSpeed / 10.0f;
		}

		if ((keyState[22] & 0x80) != 0) {
			_navigatorPitch = _navigatorSpeed / 10.0f + _navigatorPitch;
		}

		if ((keyState[36] & 0x80) != 0) {
			_navigatorPitch = _navigatorPitch - _navigatorSpeed / 10.0f;
		}

		if ((keyState[208] & 0x80) != 0) {
			_navigatorPitch = _navigatorPitch + 5.0f;
		}

		if ((keyState[200] & 0x80) != 0) {
			_navigatorPitch = _navigatorPitch - 5.0f;
		}

		if ((keyState[203] & 0x80) != 0) {
			_navigatorYaw = _navigatorYaw - 5.0f;
		}

		if ((keyState[205] & 0x80) != 0) {
			_navigatorYaw = _navigatorYaw + 5.0f;
		}

		if ((keyState[201] & 0x80) != 0) {
			_navigatorSpeed = _navigatorSpeed + _navigatorStep;
		}

		if ((keyState[209] & 0x80) != 0) {
			_navigatorSpeed = _navigatorSpeed - _navigatorStep;
		}
	}

	int pressedKeys = 0;

	for (int i = 0; i < 256; ++i) {
		if (i != 15) {
			pressedKeys += keyState[i] & 0x80;
		}
	}

	if (!pressedKeys) {
		_navigatorCameraMoveA = 0.0f;
		_navigatorCameraMoveB = 0.0f;
	}

	if (_navigatorPitch > 80.0f) {
		_navigatorPitch = 80.0f;
	}

	if (_navigatorPitch < -80.0f) {
		_navigatorPitch = -80.0f;
	}

	Vec3 forward(0.0f, 0.0f, -1000.0f);
	Vec3 rotatedForward;
	Matrix3 rotation;
	float yawRadians = (float)((double)(float)((double)_navigatorYaw * kPi) / 180.0);
	float pitchRadians = (float)((double)(float)((double)_navigatorPitch * kPi) / 180.0);

	rotation.fromEuler(pitchRadians, yawRadians, 0.0f);
	rotation.transform(&rotatedForward, &forward);
	forward = rotatedForward;

	Vec3 position;
	Vec3 target;
	Vec3 direction;
	Vec3 step;

	_navigatorCamera->getVector(&position, 0);
	Vec3::add(&target, &position, &forward);
	_navigatorCamera->setVector(&target, 1);
	Vec3::subtract(&direction, &target, &position);
	Vec3::normalize(&step, &direction);

	float distance = _navigatorCameraMoveA * _navigatorSpeed;

	Vec3::scale(&step, &step, distance);
	position.addAssign(&step);
	target.addAssign(&step);
	Vec3::normalize(&step, &direction);
	distance = -_navigatorCameraMoveB * _navigatorSpeed;
	Vec3::scale(&step, &step, distance);
	position.addAssign(&step);
	target.addAssign(&step);
	_navigatorCamera->setVector(&position, 0);
	_navigatorCamera->setVector(&target, 1);
	result = keyState[15] & 0x80;

	if (result) {
		memset(keyState, 0, 256);
	}

	return result;
}

int World::updateAroundCamera(int reset) {
	uint8 *keyState = _engine->_keyInput->_keyState;
	float yawInput = 0.0f;
	int result = 0;

	if (reset) {
		_aroundCameraMoveB = 0.0f;
		_aroundCameraMoveA = 0.0f;

		return 0;
	}

	Vec3 characterPosition;

	_mainCharacter->_entity->getVector(&characterPosition, 0);
	_aroundCamera->setVector(&characterPosition, 1);

	if ((keyState[15] & 0x80) != 0) {
		if ((keyState[16] & 0x80) != 0) {
			_aroundCameraMoveA = 1.0f;
		}

		if ((keyState[30] & 0x80) != 0) {
			_aroundCameraMoveA = -1.0f;
		}

		if ((keyState[17] & 0x80) != 0) {
			_aroundCameraMoveB = (float)((double)_aroundCameraMoveB + 1.0);
		}

		if ((keyState[31] & 0x80) != 0) {
			_aroundCameraMoveB = (float)((double)_aroundCameraMoveB - 1.0);
		}

		if ((keyState[201] & 0x80) != 0) {
			_aroundDistance = (float)((double)_aroundDistance + 0.2);
		}

		if ((keyState[209] & 0x80) != 0) {
			_aroundDistance = (float)((double)_aroundDistance - 0.2);
		}

		if ((keyState[19] & 0x80) != 0) {
			Vec3 target;
			Vec3 position;

			_aroundCamera->getVector(&target, 1);
			_aroundCamera->getVector(&position, 0);
			position._y = target._y;
			_aroundCamera->setVector(&position, 0);
			_aroundCameraYawDegrees = 0.0f;
			_aroundCameraRadialInput = 0.0f;
		}

		if ((keyState[34] & 0x80) != 0) {
			yawInput = (float)((double)_aroundDistance / 50.0);
		}

		if ((keyState[35] & 0x80) != 0) {
			yawInput = (float)(-(double)_aroundDistance / 50.0);
		}

		if ((keyState[208] & 0x80) != 0) {
			_aroundCameraRadialInput = 1.0f;
		}

		if ((keyState[200] & 0x80) != 0) {
			_aroundCameraRadialInput = -1.0f;
		}

		if ((keyState[203] & 0x80) != 0) {
			yawInput = (float)((double)_aroundDistance / 5.0);
		}

		if ((keyState[205] & 0x80) != 0) {
			yawInput = (float)(-(double)_aroundDistance / 5.0);
		}
	}

	if ((keyState[208] & 0x80) == 0 && (keyState[200] & 0x80) == 0 && (keyState[203] & 0x80) == 0 && (keyState[205] & 0x80) == 0) {
		_aroundCameraRadialInput = 0.0f;
	}

	int pressedKeys = 0;

	for (int i = 0; i < 256; ++i) {
		if (i != 15) {
			pressedKeys += keyState[i] & 0x80;
		}
	}

	if (!pressedKeys) {
		_aroundCameraMoveA = 0.0f;
		_aroundCameraMoveB = 0.0f;
	}

	Vec3 up(0.0f, 1.0f, 0.0f);

	_aroundCameraYawDegrees = yawInput;

	Vec3 position;
	Vec3 target;
	Vec3 step;
	Vec3 scaled;

	_aroundCamera->getVector(&position, 0);
	_aroundCamera->getVector(&target, 1);
	Vec3::scale(&scaled, &up, _aroundCameraMoveA);
	Vec3::scale(&step, &scaled, _aroundDistance);
	position.addAssign(&step);
	Vec3::scale(&scaled, &up, _aroundCameraMoveB);
	Vec3::scale(&step, &scaled, _aroundDistance);
	target.addAssign(&step);

	Vec3 offset;
	Vec3 rotatedOffset;
	Matrix3 rotation;
	float yawRadians = (float)((double)(float)((double)_aroundCameraYawDegrees * kPi) / 180.0);

	Vec3::subtract(&offset, &position, &target);
	rotation.fromEuler(0.0f, yawRadians, 0.0f);
	rotation.transform(&rotatedOffset, &offset);
	offset = rotatedOffset;
	Vec3::add(&position, &target, &offset);

	float radial = _aroundCameraRadialInput * _aroundDistance;
	Vec3 direction;

	Vec3::subtract(&direction, &position, &target);
	Vec3::normalize(&offset, &direction);
	Vec3::scale(&step, &offset, radial);
	position.addAssign(&step);
	_aroundCamera->setVector(&position, 0);
	_aroundCamera->setVector(&target, 1);
	result = keyState[15] & 0x80;

	if (result) {
		memset(keyState, 0, 256);
	}

	return result;
}

Entity *World::applyCameraMode(int mode) {
	switch (mode) {
	case 0:
		_currentCameraEntity = _currentRoom->_cameraEntity;
		break;

	case 1:
		_currentCameraEntity = _firstPersonCamera;
		break;

	case 2:
		_currentCameraEntity = _currentRoom->_spotCameraEntity;
		break;

	case 4:
		_currentCameraEntity = _topCamera;
		break;

	case 5:
		_currentCameraEntity = _navigatorCamera;
		break;

	case 6:
		_currentCameraEntity = _aroundCamera;
		break;

	case 7:
		_currentCameraEntity = _flyCamera;
		break;

	default:
		return _currentCameraEntity;
	}

	_scene->setCamera(_currentCameraEntity);

	return _currentCameraEntity;
}

int World::updateCamera(Character *character, int mode) {
	uint8 *keyState = _engine->_keyInput->_keyState;
	KeyAction *keyActions = _engine->_keyInput->_actions;
	CameraSystem *cameraSystem = _engine->_cameraSystem;
	Vec3 eye;
	Vec3 forward;

	_mainCharacter = character;

	if (character->_animSet && character->_animSet->_lookAtName[0]) {
		if (!character->_animSet->_entity->queryState(4)) {
			character->_animSet->_entity->setChildFlags(character->_animSet->_lookAtName, 4, 0);
		}

		character->_animSet->_entity->setChildFlags(character->_animSet->_lookAtName, 256, 0);
	}

	if (mode < 0) {
		if (_currentCameraModeArg == 2) {
			applyCameraMode(_currentCameraMode);
			_currentCameraModeArg = 3;
		}

		if (_currentCameraModeArg == 1) {
			_currentCameraModeArg = 2;

			return 1;
		}
	} else {
		if (_currentCameraMode != mode) {
			applyCameraMode(mode);
		}

		_currentCameraMode = mode;
	}

	switch (_currentCameraMode) {
	case 0:
		if (_pendingCameraBody) {
			_currentCameraEntity = _pendingCameraBody;
			_currentRoom->_cameraEntity = _currentCameraEntity;
			_pendingCameraBody = nullptr;
		} else {
			_currentCameraEntity = _currentRoom->_cameraEntity;
		}

		if (!_engine->_fixCameraEnabled) {
			_currentCameraEntity->setVector(&character->_tickStartPosition, 1);
		}

		break;

	case 1: {
		bool hasLookAt = character->_animSet && character->_animSet->_lookAtName[0];
		Vec3 scaleVector;
		Vec3 scaled;
		Vec3 moved;

		if (hasLookAt) {
			character->_entity->getChildVector(character->_animSet->_lookAtName, &eye);
		} else {
			character->_entity->getVector(&eye, 0);
		}

		character->_entity->getForwardVector(&forward);
		character->_entity->getPosition(&scaleVector);

		if (!hasLookAt) {
			float meters = scaleVector._y * _mainCharacter->_cameraFactor;
			float units = _engine->metersToUnits(meters);

			eye._y = units + eye._y;
		}

		float distance = _engine->metersToUnits(0.125f);

		Vec3::scale(&scaled, &forward, distance);
		Vec3::add(&moved, &eye, &scaled);
		eye = moved;
		_firstPersonCamera->setVector(&eye, 0);
		Vec3::scale(&scaled, &forward, 40.0f);
		Vec3::add(&moved, &eye, &scaled);
		eye = moved;

		if ((keyState[keyActions[2]._scanCode] & 0x80) != 0) {
			_firstPersonPitchOffset = _firstPersonPitchOffset + 2.0f;

			if (_firstPersonPitchOffset > 55.0f) {
				_firstPersonPitchOffset = 55.0f;
			}
		}

		if ((keyState[keyActions[3]._scanCode] & 0x80) != 0) {
			_firstPersonPitchOffset = _firstPersonPitchOffset - 2.0f;

			if (_firstPersonPitchOffset < -150.0f) {
				_firstPersonPitchOffset = -150.0f;
			}
		}

		if ((keyState[keyActions[4]._scanCode] & 0x80) != 0) {
			_firstPersonPitchOffset = 0.0f;
		}

		eye._y = eye._y + _firstPersonPitchOffset;
		_firstPersonCamera->setVector(&eye, 1);
		_currentCameraEntity = _firstPersonCamera;

		if (character->_animSet && character->_animSet->_lookAtName[0]) {
			character->_entity->setChildFlags(character->_animSet->_lookAtName, 4, 1);
			character->_entity->setChildFlags(character->_animSet->_lookAtName, 256, 1);
		}

		break;
	}

	case 2: {
		Vec3 behind;
		Vec3 focus;
		Vec3 offset;
		Matrix3 orientation;
		Matrix3 pitchRotation;
		Vec3 backward(0.0f, 0.0f, _engine->_spotCameraDistance);
		Vec3 difference;
		Vec3 scaled;
		Vec3 moved;
		Vec3 outward;
		float height = _engine->_spotCameraHeight + character->_snapshotPosition._y;

		character->_entity->getForwardVector(&forward);
		focus = character->_lastGoodPosition;
		focus._y = height;
		character->_entity->getMatrix(&orientation);

		if ((keyState[keyActions[2]._scanCode] & 0x80) != 0) {
			_spotCameraPitch = (float)((double)_spotCameraPitch + 0.05235987755982988);
		}

		if ((keyState[keyActions[3]._scanCode] & 0x80) != 0) {
			_spotCameraPitch = (float)((double)_spotCameraPitch - 0.05235987755982988);
		}

		if ((keyState[keyActions[4]._scanCode] & 0x80) != 0) {
			_spotCameraPitch = 0.0f;
		}

		pitchRotation.fromEuler(0.0f, _spotCameraPitch, 0.0f);
		orientation.multiply(&orientation, &pitchRotation);
		orientation.transform(&offset, &backward);
		Vec3::add(&behind, &focus, &offset);

		PathGraph *spotMap = &_currentRoom->_spotCamera._pathGraph;
		RoomShape *outline = spotMap->getOutline();

		if (outline->_outline.size()) {
			Vec3 candidate;

			if (PathGraph::containsPoint(spotMap, focus)) {
				_currentRoom->_spotCamera.computeClippedMove(&candidate, behind._x, behind._y, behind._z, focus._x, focus._y, focus._z);

				Point2 segmentStart(focus._x, focus._z);
				Point2 segmentEnd(behind._x, behind._z);
				Segment2 movement(&segmentStart, &segmentEnd);

				movement.computeNormal();

				for (Portal *portal = static_cast<Portal *>(_currentRoom->_portals._first); portal; portal = static_cast<Portal *>(portal->_next)) {
					Point2 portalStart(portal->_pointA._x, portal->_pointA._z);
					Point2 portalEnd(portal->_pointB._x, portal->_pointB._z);
					Segment2 portalLine(&portalStart, &portalEnd);

					portalLine.computeNormal();

					int crossing = movement.classifySegment(&portalLine, kWalkEpsilon);

					if (crossing == 2) {
						int parallelFree;
						double along = movement.intersectParam(&portalLine, &parallelFree, nullptr, kWalkEpsilon);

						if (along >= 0.0 && along <= 1.0) {
							Point2 hit;
							Vec3 hitPosition;

							movement.pointAt(&hit, along);
							hitPosition._x = (float)hit._x;
							hitPosition._y = focus._y;
							hitPosition._z = (float)hit._y;

							float hitDistance = Vec3::distance(&focus, &hitPosition);

							if (Vec3::distance(&focus, &candidate) > hitDistance) {
								Room *targetRoom = static_cast<Room *>(_rooms.find(portal->_targetRoomName));

								if (!targetRoom) {
									warning("World::updateCamera(): portal %s leads to the unknown room %s", portal->_name, portal->_targetRoomName);
								} else {
									targetRoom->_spotCamera.computeClippedMove(&candidate, behind._x, behind._y, behind._z, focus._x, focus._y, focus._z);
								}
							}
						}
					}
				}
			} else {
				Vec3 ahead(0.0f, 0.0f, 10.0f);
				Vec3 rotatedAhead;

				orientation.transform(&rotatedAhead, &ahead);
				Vec3::add(&candidate, &focus, &rotatedAhead);
			}

			behind = candidate;
		}

		focus._y = height;
		behind._y = height;
		Vec3::subtract(&difference, &behind, &focus);

		float ratio = 0.0f;

		if (_engine->_spotCameraDistance == 0.0f) {
			warning("World::updateCamera(): the spot camera distance is zero");
		} else {
			float length = (float)Vec3::length(&difference);

			ratio = length / _engine->_spotCameraDistance;
		}

		behind._y = (1.0f - ratio) * _engine->_spotCameraRaise + behind._y;
		focus._y = (1.0f - ratio) * _engine->_spotCameraRaise / 2.0f + focus._y;

		if (!cameraSystem->_spotCameraPreviousValid) {
			cameraSystem->_spotCameraPreviousValid = true;
			cameraSystem->_spotCameraPreviousPosition = behind;
			cameraSystem->_spotCameraDesiredPosition = behind;
		}

		if (_cameraChangedFlag) {
			_cameraChangedFlag = 0;
		} else if (!cameraSystem->_spotCameraPreviousPosition.equals(&behind._x)) {
			Vec3 step;

			cameraSystem->_spotCameraDesiredPosition = behind;
			Vec3::subtract(&step, &cameraSystem->_spotCameraDesiredPosition, &cameraSystem->_spotCameraPreviousPosition);

			if (_engine->_spotCameraSmoothing == 0.0f) {
				warning("World::updateCamera(): the spot camera smoothing divisor is zero");
			} else {
				step.divideAssign(_engine->_spotCameraSmoothing);
			}

			Vec3::add(&moved, &cameraSystem->_spotCameraPreviousPosition, &step);
			behind = moved;
		}

		cameraSystem->_spotCameraPreviousPosition = behind;
		Vec3::subtract(&outward, &focus, &behind);
		outward._y = 0.0f;
		Vec3::normalize(&outward, &outward);
		Vec3::scale(&scaled, &outward, _engine->_spotCameraPullback);
		Vec3::subtract(&moved, &behind, &scaled);
		behind = moved;
		_currentRoom->_spotCameraEntity->setVector(&behind, 0);

		float lookAhead = _engine->metersToUnits(1.5f);

		Vec3::scale(&scaled, &outward, lookAhead);
		Vec3::add(&moved, &focus, &scaled);
		focus = moved;
		_currentRoom->_spotCameraEntity->setVector(&focus, 1);
		_currentCameraEntity = _currentRoom->_spotCameraEntity;

		break;
	}

	case 4: {
		Vec3 scaled;
		Vec3 moved;

		character->_entity->getVector(&eye, 0);
		character->_entity->getForwardVector(&forward);
		eye._y = _engine->metersToUnits(_engine->_topCameraHeight) + eye._y;
		_topCamera->setVector(&eye, 0);
		Vec3::scale(&scaled, &forward, 0.0099999998f);
		Vec3::add(&moved, &eye, &scaled);
		eye = moved;

		if ((keyState[201] & 0x80) != 0) {
			_engine->_topCameraHeight = (float)((double)_engine->_topCameraHeight + 0.5);
		}

		if ((keyState[209] & 0x80) != 0) {
			_engine->_topCameraHeight = (float)((double)_engine->_topCameraHeight - 0.5);
		}

		eye._y = (float)((double)eye._y - 10.0);
		_topCamera->setVector(&eye, 1);
		_currentCameraEntity = _topCamera;

		break;
	}

	case 5:
		updateNavigatorCamera(0);
		_currentCameraEntity = _navigatorCamera;
		break;

	case 6:
		updateAroundCamera(0);
		_currentCameraEntity = _aroundCamera;
		break;

	case 7: {
		Vec3 position;
		Vec3 offset(0.0f, 0.0f, 0.0099999998f);
		Vec3 axis(1.0f, 0.0f, 0.0f);
		Vec3 moved;

		position._x = _engine->_topCameraPosition._x;
		position._z = _engine->_topCameraPosition._z;
		position._y = _engine->metersToUnits(_engine->_topCameraHeight);
		_flyCamera->setVector(&position, 0);
		Vec3::add(&moved, &position, &offset);
		position = moved;

		if ((keyState[201] & 0x80) != 0) {
			_engine->_topCameraHeight = (float)((double)_engine->_topCameraHeight + 0.5);
		}

		if ((keyState[209] & 0x80) != 0) {
			_engine->_topCameraHeight = (float)((double)_engine->_topCameraHeight - 0.5);
		}

		if ((keyState[72] & 0x80) != 0) {
			_engine->_topCameraPosition._x = (float)((double)_engine->_topCameraPosition._x + 5.0);
		}

		if ((keyState[80] & 0x80) != 0) {
			_engine->_topCameraPosition._x = (float)((double)_engine->_topCameraPosition._x - 5.0);
		}

		if ((keyState[75] & 0x80) != 0) {
			_engine->_topCameraPosition._z = (float)((double)_engine->_topCameraPosition._z + 5.0);
		}

		if ((keyState[77] & 0x80) != 0) {
			_engine->_topCameraPosition._z = (float)((double)_engine->_topCameraPosition._z - 5.0);
		}

		position._y = (float)((double)position._y - 10.0);
		_flyCamera->rotateByVector(3, &axis, 0.0f);
		_flyCamera->setVector(&position, 1);
		_currentCameraEntity = _flyCamera;

		break;
	}

	default:
		break;
	}

	_scene->setCamera(_currentCameraEntity);

	return 1;
}

int World::runFrameScripts() {
	uint8 *keyState = _engine->_keyInput->_keyState;
	char script[2048];

	for (Character *character = static_cast<Character *>(_characters._first); character; character = static_cast<Character *>(character->_next)) {
		if (character->_currentDialog) {
			_engine->_creditsHold = 1;
			character->_currentDialog = character->runDialog();

			if (!character->_currentDialog && !character->_noCameraReset && _dialogCameraFirst) {
				if (_cameraModeBeforeDialog) {
					if (_cameraModeBeforeDialog == 1) {
						updateCamera(_mainCharacter, 1);
					}

					if (_cameraModeBeforeDialog == 2) {
						_cameraChangedFlag = 1;
						updateCamera(_mainCharacter, 2);
					}
				} else {
					if (_pendingCameraBody) {
						_currentCameraEntity = _pendingCameraBody;
						_pendingCameraBody = nullptr;
						_scene->setCamera(nullptr);
					} else {
						_currentCameraEntity = _currentRoom->_cameraEntity;
						_scene->setCamera(_currentRoom->_cameraEntity);
					}

					updateCamera(_mainCharacter, 0);
				}
			}
		}

		character->say(nullptr, 0, 0);
	}

	_engine->_debugLog->drawFrameOverlay();

	if (_debugLine1[0]) {
		_engine->_textOverlay->drawText(5.0f, 80.0f, kDebugLineColor, "%s", _debugLine1);
	}

	if (_debugLine2[0]) {
		_engine->_textOverlay->drawText(5.0f, 85.0f, kDebugLineColor, "%s", _debugLine2);
	}

	if (_debugLine3[0]) {
		_engine->_textOverlay->drawText(5.0f, 90.0f, kDebugLineColor, "%s", _debugLine3);
	}

	if (_engine->_statusMessageFrames) {
		_engine->_textOverlay->drawText(25.0f, 50.0f, kStatusMessageColor, "%s", _engine->_statusMessage);
	}

	if (_engine->_keyInput->_consoleActive) {
		_engine->_console.drawLine();
	}

	if (_engine->_secondConsoleActive) {
		_engine->_debugConsole.drawLine();
	}

	if (!_mainCharacter->_interfaceObject || !_mainCharacter->_interfaceObject->_isOpen) {
		if (_mpCodePending && !_engine->_loadState) {
			if (_menuInterface && _menuInterface->_startUpCode._first) {
				_menuInterface->_startUpCode.run();
			}

			_runtimeCode.run();
			_engine->_mpCode.clear();

			if (_engine->_nextMpCodeText[0]) {
				TextStream stream(_engine->_textContext);

				stream.openMemory(_engine->_nextMpCodeText, -1);

				if (_engine->_mpCode.compile(&stream, this, nullptr, "end", 3)) {
					if (_engine->_scriptEngine->resolvePendingScripts(this)) {
						_engine->_mpCode.run();
					} else {
						_engine->_debugLog->showMessage("Error Post Compiling Scripts");
					}
				}
			}

			_engine->_nextMpCodeText[0] = 0;
			_mpCodePending = 0;
		}

		if (_engine->_loadState == 3) {
			_engine->_loadState = 0;
			_engine->_nextMpCodeText[0] = 0;
			_mpCodePending = 0;
		}

		if (_cutPlayPending && !_engine->_scriptEngine->_executReserved) {
			if (_engine->_cutList->_list.find(_cutPlayName)) {
				snprintf(script, sizeof(script), "reserve_execut begin_thread \n play_cut %s \n wait_cut %s\n free_execut \n end_thread \n end", _cutPlayName, _cutPlayName);
				_cutPlayCode.clear();

				TextStream stream(_engine->_textContext);

				stream.openMemory(script, -1);

				if (_cutPlayCode.compile(&stream, this, nullptr, "end", 3)) {
					if (_engine->_scriptEngine->resolvePendingScripts(this)) {
						_cutPlayCode.run();
					} else {
						_engine->_debugLog->showMessage("Error Post Compiling Scripts");
					}
				}
			}

			_cutPlayPending = 0;
		}

		for (int i = 0; i < kShortcutCount; ++i) {
			if (!_shortcutKeyDown[i] && (keyState[_shortcutKeys[i]] & 0x80) != 0) {
				_shortcutCode[i].run();
			}

			_shortcutKeyDown[i] = keyState[_shortcutKeys[i]] & 0x80;
		}

		if ((!_mainCharacter->_interfaceObject || !_mainCharacter->_interfaceObject->_isOpen) && (!_menuInterface || !_menuInterface->_isOpen)) {
			_engine->_scriptEngine->runRenderThreads();
		}
	}

	return 1;
}

int World::runInitialScripts() {
	for (Character *character = static_cast<Character *>(_characters._first); character; character = static_cast<Character *>(character->_next)) {
		if (character == _mainCharacter) {
			Vec3 position;

			character->_entity->getVector(&position, 0);
			position._y = 206.1889f;
			character->_entity->setVector(&position, 0);
			character->_position = position;
			character->_snapshotPosition = position;
			character->_lastGoodPosition = position;
			character->_tickStartPosition = position;
		}

		if (character->_initializeCode._first) {
			while (character->_initializeCode.run()) {
			}
		}
	}

	_beginTimeCode.run();
	_scene->_entities.beginIterate(0, nullptr);

	for (Entity *entity = _scene->_entities.next(); entity; entity = _scene->_entities.next()) {
		entity->playAnim(0, 1);
	}

	return 1;
}

int World::loadImageData(const char *prefix, char *name) {
	char path[2048];
	GameImage *image;

	snprintf(path, sizeof(path), "%s%s", prefix, name);
	image = static_cast<GameImage *>(_images.find(name));

	if (image) {
		image->release();
	} else {
		image = new GameImage(_engine);
		_images.append(image, name);
	}

	return image->load(path);
}

int World::selectInterface(char *name) {
	NamedNode *image = _images.find(name);

	if (image) {
		_shownFixedImage = static_cast<GameImage *>(image);
	}

	return 1;
}

int World::clearInterfaceSelection() {
	_shownFixedImage = nullptr;

	return 1;
}

int World::loadSceneFile(const char *directory, const char *fileName) {
	char path[2048];

	if (!_scene) {
		return 1;
	}

	if (!_engine->_allInRoot) {
		snprintf(path, sizeof(path), "%s/%s/%s", _engine->_gamePath, _engine->_mainplaceName, directory);
		_engine->_lucifer->setDataRoot(path);
	}

	if (_engine->_verboseParsing) {
		_engine->_debugLog->logError("Dir : %s file: %s", _engine->_lucifer->_api->_paths.getCurrentDirectory(), fileName);
	}

	return _scene->loadData(fileName, (char)_engine->_skipSceneLoad) != 0;
}

int World::createLabialMaterials() {
	E3d::PathTools *paths = &_engine->_lucifer->_api->_paths;
	char script[2048];
	int result = 0;

	_scene->runScript("NoOverride");

	for (int i = 0; i < _labialInfoCount; ++i) {
		LabialInfo *record = &_labialInfo[i];
		char baseName[256];
		char extension[256];
		char stem[256];

		Common::strlcpy(baseName, paths->getFileName(record->fileName), sizeof(baseName));
		Common::strlcpy(extension, paths->getExtension(record->fileName), sizeof(extension));
		Common::strlcpy(stem, paths->replaceExtension(baseName, nullptr), sizeof(stem));

		int32 length = strlen(stem);
		int32 index = length - 1;

		while (index >= 0 && stem[index] == '0') {
			--index;
		}

		if (index < 0) {
			warning("World::createLabialMaterials(): the texture name '%s' has no characters but zeros", stem);
			index = 0;
		}

		stem[index] = 0;
		Common::strlcpy(baseName, paths->replaceExtension(stem, extension), sizeof(baseName));
		snprintf(script, sizeof(script), "material %s { texture %s {  subtextures %s %d  %d %d  %d %d }   } ", record->materialName, baseName, record->fileName, record->params[0], record->params[1], record->params[2], record->params[3], record->params[4]);
		result = _scene->runScript(script);
	}

	return result;
}

int World::bindInterfaceSpans() {
	char name[256];

	for (int i = 0; i < _labialInfoCount; ++i) {
		LabialInfo *record = &_labialInfo[i];
		Character *character = static_cast<Character *>(_characters.find(record->characterName));

		if (!character) {
			continue;
		}

		AnimSet *animSet = static_cast<AnimSet *>(character->_animSets._first);

		if (record->animSetName[0]) {
			animSet = static_cast<AnimSet *>(character->_animSets.find(record->animSetName));
		}

		if (animSet) {
			animSet->_labialInfo = record;
			animSet->_faceLayer = _scene->getLayer(record->materialName, 8, nullptr);

			if (!animSet->_faceLayer) {
				_engine->_debugLog->fatalError("Can't find material %s in subtextures", record->materialName);
			}

			for (int j = 0; j < kSequenceSlots; ++j) {
				if (!character->_faceSequences[j]) {
					int slot = record->sequenceOffset + j;

					if (slot < kSequenceSlots) {
						character->_faceSequences[j] = _defaultLabialSequence[slot];
					} else if (slot < 2 * kSequenceSlots) {
						character->_faceSequences[j] = _defaultMorphSequence[slot - kSequenceSlots];
					} else {
						warning("World::bindInterfaceSpans(): the default sequence index %d is out of range", slot);
					}
				}
			}

			character->_faceSequence = character->_faceSequences[0];
		}
	}

	for (int i = 0; i < _morphInfoCount; ++i) {
		MorphInfo *record = &_morphInfo[i];
		Character *character = static_cast<Character *>(_characters.find(record->characterName));

		if (!character) {
			continue;
		}

		AnimSet *animSet = static_cast<AnimSet *>(character->_animSets.find(record->animSetName));

		if (animSet) {
			record->firstPayload = animSet->_entity->getChildPayload(record->childName);
			record->payloads[0] = record->firstPayload;

			for (int k = 1; k < record->payloadCount && k < kSequenceSlots; ++k) {
				snprintf(name, sizeof(name), "%s%02d", record->childName, k);
				record->payloads[k] = animSet->_entity->getChildPayload(name);
			}

			animSet->_morphInfo = record;

			for (int m = 0; m < kSequenceSlots; ++m) {
				if (!character->_morphSequences[m]) {
					character->_morphSequences[m] = _defaultMorphSequence[m];
				}
			}

			character->_morphSequence = character->_morphSequences[0];
			character->_morphDuration = record->duration;
			character->_morphCountdown = 0;
		}
	}

	_engine->_interfaceSpan->bindPanelSprites();
	_engine->_interfaceSpan->bindIconSprites();

	return 1;
}

Character *World::findCharacter(const char *name) {
	if (name && scumm_stricmp(name, "MainChar") != 0) {
		return static_cast<Character *>(_characters.find(name));
	}

	return _mainCharacter;
}

int World::parseUniversal(const char *text, int fromMemory) {
	DebugLog *debugLog = _engine->_debugLog;
	TextStream stream(_engine->_textContext);
	char token[TextStream::kTokenBufferSize];
	char value[TextStream::kTokenBufferSize];
	char path[2048];
	int32 result;
	bool finished = false;
	bool firstRoom = true;
	bool dynamicSeen = false;
	bool staticSeen = false;

	if (fromMemory) {
		stream.openMemory(text, -1);
	} else {
		if (_engine->_verboseParsing) {
			debugLog->logError("osi:%s filename:%s basepath:%s", _engine->_lucifer->_api->_paths.getCurrentDirectory(), text, _engine->_gamePath);
		}

		if (!stream.open(text)) {
			return debugLog->logError("e3d: Cant open %s script!", text);
		}
	}

	while (!finished) {
		result = stream.getToken(token);

		if (result < 0) {
			break;
		}

		++_engine->_progressCounter;

		if (scumm_stricmp(token, "End.") == 0) {
			finished = true;
		} else if (scumm_stricmp(token, "Begin") == 0) {
		} else if (scumm_stricmp(token, "ShowImage:") == 0) {
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			if (!_showImage) {
				_showImage = new GameImage(_engine);

				if (!_showImage->load(value)) {
					debugLog->logError("Error Loading image %s", value);
				}

				if (_showImage) {
					_engine->_lucifer->beginFrame(0);
					_showImage->blit(0);
					_engine->_lucifer->endFrame();
					_engine->_lucifer->beginFrame(0);
					_showImage->blit(0);
					_engine->_lucifer->endFrame();
				}
			}
		} else if (scumm_stricmp(token, "CDWarningImage:") == 0) {
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			if (!_cdWarningImage) {
				_cdWarningImage = new GameImage(_engine);

				if (!_cdWarningImage->load(value)) {
					debugLog->logError("Error Loading image %s", value);
				}
			}
		} else if (scumm_stricmp(token, "ProgressBar:") == 0) {
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			if (!_progressBarImage) {
				_progressBarImage = new GameImage(_engine);

				if (!_progressBarImage->load(value)) {
					debugLog->logError("Error Loading image %s", value);
				}
			}

			_engine->startProgressBar();
			stream.readInt(&_engine->_progressTotal, 0);
		} else if (scumm_stricmp(token, "DefaultTextTableSpeaker:") == 0) {
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Common::strlcpy(_defaultTextTableSpeaker, value, sizeof(_defaultTextTableSpeaker));
		} else if (scumm_stricmp(token, "TextTable") == 0) {
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			char speaker[256];
			char *speakerName = speaker;

			if (stream.getToken(1, speaker) < 0) {
				speakerName = nullptr;
			}

			if (!_engine->_textTableList.find(value)) {
				TextTable *table = new TextTable(value);

				table->load(&stream, speakerName);
				_engine->_textTableList.append(table, value);
			}
		} else if (scumm_stricmp(token, "FixCameraEnabled") == 0) {
			_engine->_fixCameraEnabled = 1;
		} else if (scumm_stricmp(token, "ShowInfo") == 0) {
			_showInfo = 1;
		} else if (scumm_stricmp(token, "Fps:") == 0) {
			stream.readFloat(&_engine->_gameTick->_ticksPerSecond, 0);
		} else if (scumm_stricmp(token, "image_data") == 0) {
			char prefix[2048];

			stream.getToken(value);

			if (_engine->_allInRoot) {
				prefix[0] = 0;
			} else {
				snprintf(prefix, sizeof(prefix), "%s/%s/%s/", _engine->_gamePath, _engine->_mainplaceName, value);
			}

			while (true) {
				result = stream.getToken(value);
				if (result < 0) {
					debugLog->logError("error nella room: %s", _mainPlaceName);

					break;
				}

				if (scumm_stricmp(value, "}") == 0) {
					break;
				}

				if (scumm_stricmp(value, "{") != 0) {
					loadImageData(prefix, value);
				}
			}
		} else if (scumm_stricmp(token, "ge_MainPlace") == 0) {
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Common::strlcpy(_mainPlaceName, value, sizeof(_mainPlaceName));

			if (!_scene) {
				_scene = new Scene(value, _engine);

				for (uint i = 0; i < ARRAYSIZE(kMaterialScripts); ++i) {
					_scene->runScript(kMaterialScripts[i]);
				}

				_scene->runScript(" prefix ge_ ");

				for (uint i = 0; i < ARRAYSIZE(kSceneCameras); ++i) {
					snprintf(path, sizeof(path), "camera %s_Cam {  FOV %s }", kSceneCameras[i].name, kSceneCameras[i].fieldOfView);
					_scene->runScript(path);
					snprintf(path, sizeof(path), "body %s_Cam {  object camera ge_%s_Cam NULL }", kSceneCameras[i].name, kSceneCameras[i].name);
					_scene->runScript(path);
				}

				setupShadowMaterials();
				snprintf(path, sizeof(path), "%s/pointer", _engine->_gamePath);
				_engine->_lucifer->setDataRoot(path);
				_scene->runScript("bodies_are_relative");
				_scene->runScript("bodies_are_unlocked");

				if (!_scene->loadData("puntator", 0)) {
					return debugLog->logError("Error cant find puntator file");
				}

				ScriptArray *toggleArray = new ScriptArray("ge_toggle", 5);
				ScriptArray *genericArray = new ScriptArray("ge_Array", 10);
				ScriptVariable *escVariable = new ScriptVariable();

				escVariable->set("if_Esc", 0.0f);

				ScriptVariable *menuVariable = new ScriptVariable();

				menuVariable->set("if_MenuIface", 0.0f);

				ScriptVariable *shadowsVariable = new ScriptVariable();

				shadowsVariable->set("if_Shadows", (float)_engine->_shadowsType);

				ScriptVariable *volumeVariable = new ScriptVariable();

				volumeVariable->set("if_MusicVolume", (float)_engine->_musicVolumeSetting);

				ScriptVariable *detailVariable = new ScriptVariable();

				detailVariable->set("if_Shadows_Detail", (float)_engine->_shadowsQuality);

				ScriptVariable *antialiasingVariable = new ScriptVariable();

				antialiasingVariable->set("if_Antialiasing", (float)_engine->_antialiasSetting);
				_arrays.append(toggleArray, nullptr);
				_arrays.append(genericArray, nullptr);
				_variables.append(escVariable, nullptr);
				_variables.append(menuVariable, nullptr);
				_variables.append(shadowsVariable, nullptr);
				_variables.append(volumeVariable, nullptr);
				_variables.append(detailVariable, nullptr);
				_variables.append(antialiasingVariable, nullptr);
				_engine->_ifMenuIfaceVariable = static_cast<ScriptVariable *>(_variables.find("if_MenuIface"));
				_engine->_ifEscVariable = static_cast<ScriptVariable *>(_variables.find("if_Esc"));
			}
		} else if (scumm_stricmp(token, "ge_Character") == 0) {
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Character *character;

			if (scumm_stricmp(value, "MainChar") != 0) {
				character = static_cast<Character *>(_characters.find(value));
			} else {
				character = _mainCharacter;

				if (!character) {
					warning("World::parseUniversal(): ge_Character MainChar before the main character exists");

					return 0;
				}

				Common::strlcpy(value, _mainCharacter->_name, sizeof(value));
			}

			if (character) {
				if (!character->parse(this, &stream, value, 0, 0)) {
					return 0;
				}
			} else {
				character = new Character();

				if (!character->parse(this, &stream, value, 1, 0)) {
					return 0;
				}
			}
		} else if (scumm_stricmp(token, "ge_Polygon") == 0) {
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			if (!_polygons.find(value)) {
				Polygon *polygon = new Polygon(_engine, value);

				if (!polygon->parse(&stream)) {
					return 0;
				}

				_polygons.append(polygon, nullptr);
			}
		} else if (scumm_stricmp(token, "ge_Vector") == 0 || scumm_stricmp(token, "ge_Shape") == 0) {
			++_engine->_progressCounter;
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			if (!_shapes.find(value)) {
				Shape *shape = new Shape(_engine, value);

				if (!shape->parse(&stream, 0)) {
					return 0;
				}

				_shapes.append(shape, nullptr);

				if (shape->_type == Shape::kTypePortal) {
					Shape::createReversedPortal(shape);
				}
			}
		} else if (scumm_stricmp(token, "StartPlace:") == 0) {
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Common::strlcpy(_startPlaceName, value, sizeof(_startPlaceName));

			if (stream.getToken(1, value) > 0) {
				_startPlaceShape = static_cast<Shape *>(_shapes.find(value));

				if (!_startPlaceShape) {
					return debugLog->logError("ge_Shape StartPlace %s non trovato!!!", value);
				}

				Common::strlcpy(_startPlaceEntityName, value, sizeof(_startPlaceEntityName));
			}
		} else if (scumm_stricmp(token, "Move_Rec:") == 0) {
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Common::strlcpy(_engine->_moveRecFileName, value, sizeof(_engine->_moveRecFileName));
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Common::strlcpy(_engine->_moveRecCharacterName, value, sizeof(_engine->_moveRecCharacterName));
		} else if (scumm_stricmp(token, "engine3d:") == 0) {
			if (_scene) {
				result = stream.getToken(value);
				if (result < 0) {
					return debugLog->logError("Errore nel parsing %d", result);
				}

				_scene->runScript(value);
			}
		} else if (scumm_stricmp(token, "LabialParams:") == 0) {
			for (int i = 0; i < 5; ++i) {
				stream.readInt(&_labialParams[i], 0);
			}
		} else if (scumm_stricmp(token, "LabialInfo:") == 0 || scumm_stricmp(token, "LabialInfoAnimSet:") == 0 || scumm_stricmp(token, "LabialInfo_min:") == 0) {
			bool withAnimSet = scumm_stricmp(token, "LabialInfoAnimSet:") == 0;
			bool minimal = scumm_stricmp(token, "LabialInfo_min:") == 0;
			LabialInfo scratch;
			LabialInfo *record = &scratch;

			if (_labialInfoCount < kMaxLabialInfo) {
				record = &_labialInfo[_labialInfoCount];
			} else {
				warning("World::parseUniversal(): more than %d labial records", (int)kMaxLabialInfo);
			}

			++_labialInfoCount;
			memset((void *)record, 0, sizeof(LabialInfo));
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Common::strlcpy(record->characterName, value, sizeof(record->characterName));

			if (withAnimSet) {
				result = stream.getToken(value);
				if (result < 0) {
					return debugLog->logError("Errore nel parsing %d", result);
				}

				Common::strlcpy(record->animSetName, value, sizeof(record->animSetName));
			}

			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Common::strlcpy(record->materialName, value, sizeof(record->materialName));
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Common::strlcpy(record->fileName, value, sizeof(record->fileName));

			if (minimal) {
				record->params[0] = _labialParams[0] / 2;
			} else {
				record->params[0] = _labialParams[0];
			}

			record->params[1] = _labialParams[1];
			record->params[2] = _labialParams[2];
			record->params[3] = _labialParams[3];
			record->params[4] = _labialParams[4];
			record->sequenceOffset = minimal ? 3 : 0;
		} else if (scumm_stricmp(token, "MorphInfo:") == 0 || scumm_stricmp(token, "MorphInfo_CutSceneOnly:") == 0) {
			bool cutSceneOnly = scumm_stricmp(token, "MorphInfo_CutSceneOnly:") == 0;
			MorphInfo scratch;
			MorphInfo *record = &scratch;

			if (_morphInfoCount < kMaxMorphInfo) {
				record = &_morphInfo[_morphInfoCount];
			} else {
				warning("World::parseUniversal(): more than %d morph records", (int)kMaxMorphInfo);
			}

			++_morphInfoCount;
			memset((void *)record, 0, sizeof(MorphInfo));
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Common::strlcpy(record->characterName, value, sizeof(record->characterName));
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Common::strlcpy(record->animSetName, value, sizeof(record->animSetName));
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Common::strlcpy(record->childName, value, sizeof(record->childName));
			stream.readInt(&record->payloadCount, 0);
			stream.readInt(&record->duration, 0);
			record->cutSceneOnly = cutSceneOnly ? 1 : 0;
		} else if (scumm_stricmp(token, "SpeechPanel:") == 0) {
			_engine->_interfaceSpan->parsePanel(&stream);
		} else if (scumm_stricmp(token, "SpeechIcon:") == 0) {
			_engine->_interfaceSpan->parseIcon(&stream);
		} else if (scumm_stricmp(token, "initialize") == 0) {
			if (_scene) {
				loadSceneFile("../mpx/extras", "layers.mat");
				createLabialMaterials();
				_engine->_interfaceSpan->createPanelSprites();
				_engine->_interfaceSpan->createIconSprites();

				if (!_scene->load()) {
					debugLog->fatalError("Error Initializing Scripts");
				}

				_engine->_cutList->afterLoad(this);

				for (Shape *shape = static_cast<Shape *>(_shapes._first); shape; shape = static_cast<Shape *>(shape->_next)) {
					if (shape->_type == Shape::kTypeEntity && !_scene->findEntity(shape->_name)) {
						_scene->runScript("Bodies_are_relative Bodies_are_unlocked");

						BodyHandle *body = _scene->cloneBody("Pietro", shape->_name);

						if (!body) {
							return debugLog->logError("Error Duplicating lgeom %s from Pietro", shape->_name);
						}

						body->addToScene();

						Entity *entity = body->getEntity();

						entity->setVector(&shape->_pointA, 0);
						entity->playAnim(0, 0);
					}
				}

				_firstPersonCamera = _scene->findEntity("ge_FirstPerson_Cam");
				_spotCamera = _scene->findEntity("ge_Spot_Cam");
				_navigatorCamera = _scene->findEntity("ge_Navigator_Cam");
				_aroundCamera = _scene->findEntity("ge_Around_Cam");
				_topCamera = _scene->findEntity("ge_Top_Cam");
				_flyCamera = _scene->findEntity("ge_Fly_Cam");
				_dialogCameraEntity = _scene->findEntity("ge_Dialog_Cam");
			}
		} else if (scumm_stricmp(token, "sample_data") == 0) {
			char directory[2048];

			memset(directory, 0, sizeof(directory));
			stream.getToken(directory);

			while (true) {
				result = stream.getToken(value);
				if (result < 0) {
					debugLog->logError("error nella room: %s", _mainPlaceName);

					break;
				}

				if (scumm_stricmp(value, "}") == 0) {
					break;
				}

				if (scumm_stricmp(value, "{") != 0) {
					_engine->_audioManager->loadSample(value, directory, 0);
				}
			}
		} else if (scumm_stricmp(token, "static_data") == 0) {
			if (_scene) {
				_scene->runScript("bodies_are_absolute");

				if (_engine->_verboseParsing) {
					debugLog->logError("000");
				}

				_scene->runScript("bodies_are_locked");

				if (_engine->_verboseParsing) {
					debugLog->logError("111");
				}

				while (true) {
					result = stream.getToken(value);
					if (result < 0) {
						debugLog->logError("error nella room: %s", _mainPlaceName);

						break;
					}

					if (scumm_stricmp(value, "}") == 0) {
						break;
					}

					if (scumm_stricmp(value, "{") != 0) {
						if (_engine->_verboseParsing) {
							debugLog->logError("file: %s", value);
						}

						if (!_scene->loadData(value, (char)_engine->_skipSceneLoad)) {
							return 0;
						}
					}
				}

				staticSeen = true;

				if (dynamicSeen) {
					if (!_scene->load()) {
						return 0;
					}
				}
			}
		} else if (scumm_stricmp(token, "dinamic_data") == 0) {
			if (_scene) {
				_scene->runScript("bodies_are_relative");
				_scene->runScript("bodies_are_unlocked");

				while (true) {
					result = stream.getToken(value);
					if (result < 0) {
						debugLog->logError("error nella room: %s", _mainPlaceName);

						break;
					}

					if (scumm_stricmp(value, "}") == 0) {
						break;
					}

					if (scumm_stricmp(value, "{") != 0 && !_scene->loadData(value, (char)_engine->_skipSceneLoad)) {
						return 0;
					}
				}

				dynamicSeen = true;

				if (staticSeen) {
					if (!_scene->load()) {
						return 0;
					}
				}
			}
		} else if (scumm_stricmp(token, "setpath:") == 0) {
			stream.getToken(value);
			_engine->_lucifer->setDataRoot(value);
		} else if (scumm_stricmp(token, "message:") == 0) {
			stream.getToken(value);
			debugLog->showMessage("%s", value);
		} else if (scumm_stricmp(token, "data") == 0) {
			if (_scene) {
				stream.getToken(value);

				if (!_engine->_allInRoot) {
					snprintf(path, sizeof(path), "%s/%s/%s", _engine->_gamePath, _engine->_mainplaceName, value);
					_engine->_lucifer->setDataRoot(path);
				}

				while (true) {
					result = stream.getToken(value);
					if (result < 0) {
						debugLog->logError("error nella room: %s", _mainPlaceName);

						break;
					}

					if (scumm_stricmp(value, "}") == 0) {
						break;
					}

					if (scumm_stricmp(value, "{") != 0) {
						if (_engine->_verboseParsing) {
							debugLog->logError("Dir : %s file: %s", _engine->_lucifer->_api->_paths.getCurrentDirectory(), value);
						}

						if (!_scene->loadData(value, (char)_engine->_skipSceneLoad)) {
							return 0;
						}
					}
				}
			}
		} else if (scumm_stricmp(token, "Shape") == 0 || scumm_stricmp(token, "GScript") == 0) {
			if (_scene) {
				stream.getToken(value);

				if (!_engine->_allInRoot) {
					snprintf(path, sizeof(path), "%s/%s/%s", _engine->_gamePath, _engine->_mainplaceName, value);
					_engine->_lucifer->setDataRoot(path);
					_engine->_lucifer->changeDirectory(path);
				}

				while (true) {
					result = stream.getToken(value);
					if (result < 0) {
						debugLog->logError("error in scene: %s", _mainPlaceName);

						break;
					}

					if (scumm_stricmp(value, "}") == 0) {
						break;
					}

					if (scumm_stricmp(value, "{") != 0 && !parseUniversal(value, 0)) {
						debugLog->fatalError("Error loading script file %s", value);
					}
				}
			}
		} else if (scumm_stricmp(token, "DefaultLabialSequence:") == 0) {
			int index = 0;

			stream.readInt(&index, 0);
			stream.getToken(value);

			if (index < 0 || index >= kSequenceSlots) {
				warning("World::parseUniversal(): the default labial sequence index %d is out of range", index);
			} else {
				_defaultLabialSequence[index] = static_cast<GenericArray *>(_genericArrays.find(value));
			}
		} else if (scumm_stricmp(token, "DefaultMorphSequence:") == 0) {
			int index = 0;

			stream.readInt(&index, 0);
			stream.getToken(value);

			if (index < 0 || index >= kSequenceSlots) {
				warning("World::parseUniversal(): the default morph sequence index %d is out of range", index);
			} else {
				_defaultMorphSequence[index] = static_cast<GenericArray *>(_genericArrays.find(value));
			}
		} else if (scumm_stricmp(token, "OverrideSubObject:") == 0) {
			int index = 0;
			OverrideSubObject scratch;
			OverrideSubObject *record = &scratch;

			stream.readInt(&index, 0);

			if (index < 0 || index >= kMaxOverrides) {
				warning("World::parseUniversal(): the override index %d is out of range", index);
			} else {
				record = &_overrideSubObjects[index];
			}

			for (int i = 0; i < 6; ++i) {
				stream.getToken(value);
				Common::strlcpy(record->names[i], value, sizeof(record->names[i]));
			}
		} else if (scumm_stricmp(token, "GenericArray") == 0) {
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			GenericArray *array = static_cast<GenericArray *>(_genericArrays.find(value));

			if (!array) {
				array = new GenericArray(value);
				_genericArrays.append(array, nullptr);
			}

			array->_count = 0;

			while (true) {
				result = stream.getToken(value);
				if (result < 0) {
					debugLog->logError("error in scene: %s", _mainPlaceName);

					break;
				}

				if (scumm_stricmp(value, "}") == 0) {
					break;
				}

				if (scumm_stricmp(value, "{") != 0) {
					if (array->_count >= GenericArray::kMaxValues) {
						warning("World::parseUniversal(): the generic array %s has too many values", array->_name);
					} else {
						array->_values[array->_count++] = atoi(value);
					}
				}
			}

			array->_values[array->_count < GenericArray::kMaxValues ? array->_count : GenericArray::kMaxValues - 1] = -1;
		} else if (scumm_stricmp(token, "Script") == 0) {
			if (_scene) {
				stream.getToken(value);

				if (!_engine->_allInRoot) {
					snprintf(path, sizeof(path), "%s/%s/%s", _engine->_gamePath, _engine->_mainplaceName, value);
					_engine->_lucifer->setDataRoot(path);
					_engine->_lucifer->changeDirectory(path);
				}

				while (true) {
					result = stream.getToken(value);
					if (result < 0) {
						debugLog->logError("error in scene: %s", _mainPlaceName);

						break;
					}

					if (scumm_stricmp(value, "}") == 0) {
						break;
					}

					if (scumm_stricmp(value, "{") != 0) {
						char scriptFile[256];

						Common::strlcpy(scriptFile, value, sizeof(scriptFile));
						Common::strlcat(scriptFile, _engine->_scriptExtension, sizeof(scriptFile));

						if (!parseUniversal(scriptFile, 0)) {
							debugLog->fatalError("Error loading script file %s", scriptFile);
						}
					}
				}
			}
		} else if (scumm_stricmp(token, "shortcut:") == 0) {
			int index = 0;

			stream.readInt(&index, 0);

			if (index < 0 || index >= kShortcutCount) {
				warning("World::parseUniversal(): the shortcut index %d is out of range", index);
				index = 0;
			}

			_shortcutCode[index].clear();

			if (!_shortcutCode[index].compile(&stream, this, nullptr, "end", 3)) {
				return debugLog->logError("Error Compiling Code");
			}

			if (!index) {
				_shortcutCode[0].clear();
			}
		} else if (scumm_stricmp(token, "cutscenes") == 0) {
			if (_scene) {
				char directory[2048];
				char cutPath[2048];

				memset(directory, 0, sizeof(directory));

				if (stream.getToken(1, value) < 0) {
					Common::strlcpy(value, "videos", sizeof(value));
				}

				if (!_engine->_allInRoot) {
					snprintf(directory, sizeof(directory), "%s/%s/%s", _engine->_gamePath, _engine->_mainplaceName, value);
					_engine->_lucifer->setDataRoot(directory);
					_engine->_lucifer->changeDirectory(directory);
				}

				while (true) {
					result = stream.getToken(value);
					if (result < 0) {
						debugLog->logError("error nella room: %s", _mainPlaceName);

						break;
					}

					if (scumm_stricmp(value, "}") == 0) {
						break;
					}

					if (scumm_stricmp(value, "{") != 0) {
						if (_engine->_verboseParsing) {
							debugLog->logError("Dir : %s file: %s", _engine->_lucifer->_api->_paths.getCurrentDirectory(), value);
						}

						char *cutFile = _engine->_lucifer->_api->_paths.replaceExtension(value, _engine->_scriptExtension);

						snprintf(cutPath, sizeof(cutPath), "%s/%s", directory, cutFile);
						_textTable.addLine(cutPath);
						_engine->_cutList->loadFile(this, cutFile, 0, 1);
					}
				}
			}
		} else if (scumm_stricmp(token, "pil_data") == 0) {
			if (_scene) {
				_scene->runScript("bodies_are_absolute");
				_scene->runScript("bodies_are_locked");

				while (true) {
					result = stream.getToken(value);
					if (result < 0) {
						debugLog->logError("error nella room: %s", _mainPlaceName);

						break;
					}

					if (scumm_stricmp(value, "}") == 0) {
						break;
					}

					if (scumm_stricmp(value, "{") != 0) {
						if (_engine->_verboseParsing) {
							debugLog->logError("file: %s", value);
						}

						if (!_scene->loadData(value, 0)) {
							return 0;
						}
					}
				}
			}
		} else if (scumm_stricmp(token, "portal_range:") == 0) {
			stream.readFloat(&_portalRange, 0);
			_portalRange = _engine->metersToUnits(_portalRange);
		} else if (scumm_stricmp(token, "room") == 0) {
			++_engine->_progressCounter;

			if (firstRoom) {
				if (!_engine->_speechTracingOnlyCutScene) {
					_engine->_speech->trace("\n// Hints per room for Main Character\n");
				}

				firstRoom = false;
			}

			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Room *room = static_cast<Room *>(_rooms.find(value));

			if (!room) {
				room = new Room(_engine, value);
				_rooms.append(room, nullptr);
			}

			if (!room->parse(this, &stream)) {
				return 0;
			}
		} else if (scumm_stricmp(token, "candlefx_on_lights:") == 0) {
			if (_scene) {
				result = stream.getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s", _mainPlaceName);
				}

				_candleLightSet = _scene->newEntitySet(1, value, "createdset", 0, 0);
				_engine->_crtRandom.seed(0xC88EE);

				if (_candleLightSet && _candleLightSet->_liveCount) {
					_candleLightSet->beginIterate(0, nullptr);
					_candleLightRecords = new CandleFxRecord[_candleLightSet->_liveCount];

					CandleFxRecord *record = _candleLightRecords;

					for (Entity *entity = _candleLightSet->next(); entity; entity = _candleLightSet->next()) {
						entity->playAnim(0, 1);
						record->mode = 0;
						entity->getVector(&record->lightColor, 2);
						entity->getVector(&record->position, 0);
						entity->setFrameCallbacks(2, updateCandleFx, record);
						++record;
					}
				}
			}
		} else if (scumm_stricmp(token, "candlefx_on_sprites:") == 0) {
			if (_scene) {
				result = stream.getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s", _mainPlaceName);
				}

				_candleSpriteSet = _scene->newEntitySet(1, value, "createdset", 0, 0);
				_engine->_crtRandom.seed(0x7EABC5);

				if (_candleSpriteSet && _candleSpriteSet->_liveCount) {
					_candleSpriteSet->beginIterate(0, nullptr);
					_candleSpriteRecords = new CandleFxRecord[_candleSpriteSet->_liveCount];

					CandleFxRecord *record = _candleSpriteRecords;

					for (Entity *entity = _candleSpriteSet->next(); entity; entity = _candleSpriteSet->next()) {
						entity->playAnim(0, 1);
						record->mode = 1;
						entity->getVector(&record->position, 0);
						entity->setFrameCallbacks(2, updateCandleFx, record);
						++record;
					}
				}
			}
		} else if (scumm_stricmp(token, "SavedStateEntities:") == 0) {
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("error nella scena");
			}

			if (!_scene) {
				warning("World::parseUniversal(): SavedStateEntities: before ge_MainPlace");
			} else {
				_savedStateEntities = _scene->newEntitySet(1, value, "createdset", 0, 0);
			}
		} else if (scumm_stricmp(token, "AutoDemoTime:") == 0) {
			float seconds;

			stream.readFloat(&seconds, 0);
			_attractTimeout = (int)(int64)(seconds * _engine->_gameTick->_ticksPerSecond);
		} else if (scumm_stricmp(token, "ShdMaxIntensity:") == 0) {
			stream.readFloat(&_shadowMaxIntensity, 0);
		} else if (scumm_stricmp(token, "ShdMinIntensity:") == 0) {
			stream.readFloat(&_shadowMinIntensity, 0);
		} else if (scumm_stricmp(token, "startup:") == 0) {
			_startupCode.clear();

			if (!_startupCode.compile(&stream, this, nullptr, "end", 3)) {
				return debugLog->logError("Error Compiling Code");
			}

			_startupCode.run();
		} else if (scumm_stricmp(token, "runtime:") == 0) {
			_runtimeCode.clear();

			if (!_runtimeCode.compile(&stream, this, nullptr, "end", 3)) {
				return debugLog->logError("Error Compiling Code");
			}
		} else if (scumm_stricmp(token, "begintime:") == 0) {
			_beginTimeCode.clear();

			if (!_beginTimeCode.compile(&stream, this, nullptr, "end", 3)) {
				return debugLog->logError("Error Compiling Code");
			}
		} else if (scumm_stricmp(token, "ge_MenuInterface") == 0) {
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			_menuInterface = new MenuInterface(value, _engine);

			if (!_menuInterface->parse(this, nullptr, &stream)) {
				return 0;
			}
		} else {
			_engine->_audioManager->parseKeyword(&stream, token);
		}
	}

	_roomHintText[0] = 0;
	_lastHintText[0] = 0;
	stream.close();

	return 1;
}

void World::updateCandleFx(Entity *entity, void *userData, int frame, int frameCount) {
	CandleFxRecord *record = static_cast<CandleFxRecord *>(userData);
	E3d::CrtRandom *random = &g_engine->_crtRandom;
	Vec3 jitter(1.0f, 1.0f, 1.0f);

	if (record->mode == 0) {
		Vec3 scaled;
		Vec3 moved;

		entity->getVector(&record->position, 0);
		jitter._x = (float)random->next() / 32767.0f - 0.5f;
		jitter._y = (float)random->next() / 32767.0f - 0.5f;
		jitter._z = (float)random->next() / 32767.0f - 0.5f;
		Vec3::scale(&scaled, &jitter, 15.0f);
		jitter = scaled;
		Vec3::add(&moved, &jitter, &record->position);
		entity->setVector(&moved, 0);
	} else if (record->mode == 1) {
		Vec3 scaled;

		jitter._x = (float)random->next() / 32767.0f - 0.5f;
		jitter._y = (float)random->next() / 32767.0f - 0.5f;
		jitter._z = (float)random->next() / 32767.0f - 0.5f;
		Vec3::scale(&scaled, &jitter, 12.0f);
		jitter = scaled;

		float scaleZ = (float)((double)(float)((double)jitter._z * 0.4) + 1.0);
		float scaleY = (float)((double)(float)((double)jitter._y * 0.015) + 1.0);
		float scaleX = (float)((double)(float)((double)jitter._x * 0.013) + 1.0);

		entity->setPosition(scaleX, scaleY, scaleZ);
	}
}

} // End of namespace ZeroComico
