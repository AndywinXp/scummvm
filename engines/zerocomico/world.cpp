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
#include "zerocomico/audio_film.h"
#include "zerocomico/character.h"
#include "zerocomico/cutscene.h"
#include "zerocomico/e3d/api.h"
#include "zerocomico/engine_state.h"
#include "zerocomico/interface.h"
#include "zerocomico/text_stream.h"
#include "zerocomico/token_reader.h"
#include "zerocomico/world.h"
#include "zerocomico/zerocomico.h"

namespace ZeroComico {

namespace {

const double kWalkEpsilon = 0.001;
const double kPi = 3.141592653589793;
const float kFloatPi = 3.14159265f;
const int kCameraFieldOfView = 1111490560;
const char kDoorSetPattern[] = "*s1_2* *d1_2* *d15_2* *d2_2* *d22_3* *d2_25*";
const char *const kDoorAnimNames[4] = { "tira", "spinge", "spinge", "tira" };
const char *const kDoorOpenerSuffixes[4] = { "t", "s", "s", "t" };
const char kDoorBackLetters[4] = { 'r', 'f', 'l', 'b' };
const char kSingleDoorAlias[] = "s1_2a";
const int kLightsOnTopCount = 40;
const int kEntityKindLight = 2;
const int kDebugLineColor = 16711680;
const int kStatusMessageColor = 16776960;

const char *const kMaterialScripts[] = {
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

const struct {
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

const int kShadowModeTable[] = {
	0, 0, 65793, 1, 65794, 1, 65795, 1, 257, 1, 258, 1, 259, 1, 66049, 1, 66049, 2, 66049, 3, 66050, 1, 66050, 2, 66050, 3,
	66051, 1, 66051, 2, 66051, 3, 513, 1, 513, 2, 513, 3, 514, 1, 514, 2, 514, 3, 515, 1, 515, 2, 515, 3, 515, 3, -1, -1
};

} // End of anonymous namespace

Polygon::Polygon(const char *polygonName) : points(nullptr), pointCount(0) {
	setName(polygonName);
}

Polygon::~Polygon() {
	delete[] points;
}

int Polygon::parse(TextStream *stream) {
	char token[256];

	++g_engine->progressCounter;
	stream->readInt(&pointCount, 0);

	if (pointCount < 0) {
		warning("Polygon::parse(): negative point count %d in polygon %s", pointCount, name);
		pointCount = 0;
	}

	points = new Vec3[pointCount];

	int32 result = stream->getToken(token);

	if (result < 0) {
		return g_engine->debugLog->logError("Errore nel parsing %d", result);
	}

	for (int32 i = 0; i < pointCount; ++i) {
		stream->readFloat(&points[i].x, 0);
		stream->readFloat(&points[i].y, 0);
		stream->readFloat(&points[i].z, 0);
	}

	result = stream->getToken(token);

	if (result < 0) {
		return g_engine->debugLog->logError("Errore nel parsing %d", result);
	}

	return 1;
}

int Polygon::containsXZ(float x, float y, float z) {
	bool inside = false;
	int32 previous = pointCount - 1;

	for (int32 i = 0; i < pointCount; ++i) {
		if (((double)points[i].z <= (double)z && (double)z < (double)points[previous].z) || ((double)points[previous].z <= (double)z && (double)z < (double)points[i].z)) {
			if (((double)points[previous].x - (double)points[i].x) * ((double)z - (double)points[i].z) / ((double)points[previous].z - (double)points[i].z) + (double)points[i].x > (double)x) {
				inside = !inside;
			}
		}

		previous = i;
	}

	return inside;
}

Shape::Shape(const char *shapeName) : type(kTypePosition), unk48(0) {
	setName(shapeName);
	memset(unk4C, 0, sizeof(unk4C));
}

int Shape::parse(void *source, int fromMemory) {
	TextStream memoryStream(g_engine->textContext);
	TextStream *stream = &memoryStream;
	char token[1028];
	bool finished = false;

	if (fromMemory) {
		stream->openMemory(static_cast<const char *>(source), -1);
	} else {
		stream = static_cast<TextStream *>(source);
	}

	while (!finished && stream->getToken(token) >= 0) {
		++g_engine->progressCounter;

		if (scumm_stricmp(token, "Position") == 0) {
			type = kTypePosition;
		} else if (scumm_stricmp(token, "Portal") == 0) {
			type = kTypePortal;
		} else if (scumm_stricmp(token, "Range") == 0) {
			type = kTypeRange;
		} else if (scumm_stricmp(token, "Entity") == 0) {
			type = kTypeEntity;
		} else if (scumm_stricmp(token, "}") == 0) {
			finished = true;
		} else if (scumm_stricmp(token, "{") != 0) {
			if (scumm_stricmp(token, "A:") == 0) {
				stream->readFloat(&a.x, 0);
				stream->readFloat(&a.y, 0);
				stream->readFloat(&a.z, 0);
			} else if (scumm_stricmp(token, "B:") == 0) {
				stream->readFloat(&b.x, 0);
				stream->readFloat(&b.y, 0);
				stream->readFloat(&b.z, 0);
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
	const char *source = shape->name;
	int32 length = 0;

	while (*source && *source != '_') {
		firstPart[length++] = *source++;
	}

	firstPart[length] = 0;

	if (*source) {
		++source;
	}

	length = 0;

	while (*source && *source != '_') {
		secondPart[length++] = *source++;
	}

	if (*source) {
		++source;
	}

	secondPart[length] = 0;
	Common::strlcpy(rest, source, sizeof(rest));
	snprintf(reversedName, sizeof(reversedName), "%s_%s_%s", secondPart, firstPart, rest);

	if (g_engine->world.shapes.find(reversedName)) {
		return nullptr;
	}

	Shape *reversed = new Shape(reversedName);

	reversed->a = shape->b;
	reversed->b = shape->a;
	reversed->type = kTypePortal;
	g_engine->world.shapes.append(reversed, nullptr);

	return reversed;
}

RoomShape::RoomShape() {
}

RoomShape::~RoomShape() {
}

void RoomShape::clear() {
	outline.clear();

	for (Polygon2List::iterator hole = holes.begin(); hole != holes.end(); ++hole) {
		hole->clear();
	}

	holes.clear();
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

	if (Polygon2::readText(stream, &shape->outline)) {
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

		shape->holes.push_back(hole);
	}

	WordReader::readWord(stream, word, sizeof(word));

	if (strcmp(word, "scene_end") != 0) {
		shape->clear();
	}

	return stream;
}

BspNode::BspNode(int edgeIndex) : edge(edgeIndex), indices(nullptr), indexCount(0), region(-1), front(nullptr), back(nullptr), parent(nullptr) {
}

BspNode::~BspNode() {
	delete[] indices;
	delete front;
	delete back;
}

int BspNode::appendIndex(int index) {
	int *grown = new int[indexCount + 1];

	if (indices) {
		memcpy(grown, indices, indexCount * sizeof(int));
		delete[] indices;
	}

	indices = grown;
	indices[indexCount] = index;

	return indexCount++;
}

void BspNode::freeIndexList() {
	if (indices) {
		delete[] indices;
		indices = nullptr;
		indexCount = 0;
	}
}

BspEdge::BspEdge() : first(-1), second(-1), third(0), fourth(-1) {
}

BspPolygon::BspPolygon() {
	reset();
}

BspPolygon::~BspPolygon() {
	if (indices) {
		delete[] indices;
		indices = nullptr;
		indexCount = 0;
	}
}

void BspPolygon::reset() {
	id = -1;
	indices = nullptr;
	indexCount = 0;
}

BspGeometry::BspGeometry() : points(nullptr), pointCount(0), edges(nullptr), edgeCount(0), polygons(nullptr), polygonCount(0) {
}

void BspGeometry::freeArrays() {
	if (points) {
		delete[] points;
		points = nullptr;
		pointCount = 0;
	}

	if (edges) {
		delete[] edges;
		edges = nullptr;
		edgeCount = 0;
	}

	if (polygons) {
		delete[] polygons;
		polygons = nullptr;
		polygonCount = 0;
	}
}

void BspGeometry::destroy() {
	freeArrays();
}

BspNodeRef::BspNodeRef(BspNode *source) : node(source) {
}

BspNodeRef *BspNodeRef::copyFrom(BspNodeRef *other) {
	node = other->node;

	return this;
}

int BspNodeRef::getEdge() {
	if (node) {
		return node->edge;
	}

	return -1;
}

int BspNodeRef::getIndices(int **indices) {
	if (node) {
		if (indices) {
			*indices = node->indices;
		}

		return node->indexCount;
	}

	if (indices) {
		*indices = nullptr;
	}

	return -1;
}

BspNodeRef *BspNodeRef::getFront(BspNodeRef *result) {
	if (node && node->front) {
		result->node = node->front;
	} else {
		result->node = nullptr;
	}

	return result;
}

BspNodeRef *BspNodeRef::getBack(BspNodeRef *result) {
	if (node && node->back) {
		result->node = node->back;
	} else {
		result->node = nullptr;
	}

	return result;
}

int BspNodeRef::isNull() {
	return node == nullptr;
}

int BspNodeRef::isNotNull() {
	return node != nullptr;
}

void *BspNodeRef::setToParent(Bsp *bsp) {
	node = bsp->root;

	return this;
}

int BspNodeRef::getRegion() {
	if (node) {
		return node->region;
	}

	return -1;
}

void *BspNodeRef::moveToFront() {
	if (node) {
		node = node->front;
	}

	return this;
}

void *BspNodeRef::moveToBack() {
	if (node) {
		node = node->back;
	}

	return this;
}

Bsp::Bsp() : root(nullptr) {
	outline.clear();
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

	if (edgeIndex < 0 || edgeIndex >= edgeCount) {
		warning("Bsp::pointStateAtNode(): edge index %d is out of range", edgeIndex);

		return 0;
	}

	Segment2 edge(&points[edges[edgeIndex].first], &points[edges[edgeIndex].second]);

	edge.computeNormal();

	int side = edge.classifyPoint(point, epsilon);

	front.copyFrom(self.getFront(&scratch));

	if (side == 1) {
		if (front.isNull()) {
			return 1;
		}

		return pointStateAtNode(front.node, point, epsilon);
	}

	back.copyFrom(self.getBack(&scratch));

	if (side) {
		Segment2 toStart(&edge.start, point);
		Segment2 toEnd(&edge.end, point);
		double reach = edge.length() + epsilon;

		if (toStart.length() > reach || toEnd.length() > reach) {
			int *indexList;
			int indexTotal = self.getIndices(&indexList);

			for (int i = 0; i < indexTotal; ++i) {
				int polygonEdge = indexList[i];

				if (polygonEdge < 0 || polygonEdge >= edgeCount) {
					warning("Bsp::pointStateAtNode(): edge index %d is out of range", polygonEdge);

					continue;
				}

				Segment2 candidate(&points[edges[polygonEdge].first], &points[edges[polygonEdge].second]);
				double candidateReach = candidate.length() + epsilon;
				Segment2 candidateToStart(&candidate.start, point);
				Segment2 candidateToEnd(&candidate.end, point);

				if (candidateToStart.length() <= candidateReach && candidateToEnd.length() <= candidateReach) {
					return 2;
				}
			}

			int frontState = 1;

			if (!front.isNull()) {
				frontState = pointStateAtNode(front.node, point, epsilon);
			}

			int backState = 0;

			if (!back.isNull()) {
				backState = pointStateAtNode(back.node, point, epsilon);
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

	return pointStateAtNode(back.node, point, epsilon);
}

Segment2 *Bsp::copyLastWallEdge(Segment2 *result) {
	double *wall = g_engine->lastWallEdge;

	result->start.x = wall[0];
	result->start.y = wall[1];
	result->end.x = wall[2];
	result->end.y = wall[3];
	result->normal = Point2();

	return result;
}

void Bsp::setLastWallEdge(float firstX, float firstY, float secondX, float secondY) {
	double *wall = g_engine->lastWallEdge;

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

	if (edgeIndex < 0 || edgeIndex >= edgeCount) {
		warning("Bsp::classifySegmentAtNode(): edge index %d is out of range", edgeIndex);

		return 0;
	}

	Segment2 edge(&points[edges[edgeIndex].first], &points[edges[edgeIndex].second]);

	edge.computeNormal();

	int side = edge.classifySegment(segment, epsilon);

	front.copyFrom(self.getFront(&scratch));
	back.copyFrom(self.getBack(&scratch));

	if (side == 0) {
		if (back.isNull()) {
			return 0;
		}

		return classifySegmentAtNode(back.node, segment, epsilon);
	}

	if (side == 1) {
		if (front.isNull()) {
			return 1;
		}

		return classifySegmentAtNode(front.node, segment, epsilon);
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
			frontPart.start = segment->start;
			frontPart.end = split;
			backPart.start = split;
			backPart.end = segment->end;
		} else {
			frontPart.start = split;
			frontPart.end = segment->end;
			backPart.start = segment->start;
			backPart.end = split;
		}

		int frontState = 1;

		if (front.isNotNull()) {
			frontState = classifySegmentAtNode(front.node, &frontPart, epsilon);
		}

		int backState = 0;

		if (back.isNotNull()) {
			backState = classifySegmentAtNode(back.node, &backPart, epsilon);
		}

		if (frontState == backState) {
			return frontState;
		}

		if (frontState == 1 || backState == 1 || frontState == 2 || backState == 2) {
			double *wall = g_engine->lastWallEdge;

			if (wall[0] == 0.0 && wall[1] == 0.0 && wall[2] == 0.0 && wall[3] == 0.0) {
				wall[0] = edge.start.x;
				wall[1] = edge.start.y;
				wall[2] = edge.end.x;
				wall[3] = edge.end.y;
			}

			return 2;
		}

		return 0;
	}

	int frontState = 1;

	if (!front.isNull()) {
		frontState = classifySegmentAtNode(front.node, segment, epsilon);
	}

	int backState = 0;

	if (!back.isNull()) {
		backState = classifySegmentAtNode(back.node, segment, epsilon);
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
	outline.clear();
	freeArrays();

	if (root) {
		delete root;
		root = nullptr;
	}
}

int Bsp::containsPoint(Point2 *point, double epsilon) {
	BspNodeRef ref;

	ref.setToParent(this);

	return pointStateAtNode(ref.node, point, epsilon);
}

int Bsp::classify(Segment2 *segment, double epsilon) {
	BspNodeRef ref;

	ref.setToParent(this);

	return classifySegmentAtNode(ref.node, segment, epsilon);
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

			if (edgeIndex < 0 || edgeIndex >= edgeCount) {
				warning("Bsp::findRegion(): edge index %d is out of range", edgeIndex);

				return -1;
			}

			Segment2 edge(&points[edges[edgeIndex].first], &points[edges[edgeIndex].second]);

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
	RoomShape::readText(stream, &bsp->outline);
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

	WordReader::readInt(stream, &bsp->pointCount);
	bsp->points = new Point2[bsp->pointCount];

	for (int32 i = 0; i < bsp->pointCount; ++i) {
		WordReader::readDouble(stream, &bsp->points[i].x);
		WordReader::readDouble(stream, &bsp->points[i].y);
	}

	WordReader::readWord(stream, word, sizeof(word));

	if (strcmp(word, "bsp_edges") != 0) {
		bsp->clear();

		return stream;
	}

	WordReader::readInt(stream, &bsp->edgeCount);
	bsp->edges = new BspEdge[bsp->edgeCount];

	for (int32 i = 0; i < bsp->edgeCount; ++i) {
		WordReader::readInt(stream, &bsp->edges[i].first);
		WordReader::readInt(stream, &bsp->edges[i].second);
		WordReader::readInt(stream, &bsp->edges[i].third);
		WordReader::readInt(stream, &bsp->edges[i].fourth);
	}

	WordReader::readWord(stream, word, sizeof(word));

	if (strcmp(word, "bsp_polygons") != 0) {
		bsp->clear();

		return stream;
	}

	WordReader::readInt(stream, &bsp->polygonCount);
	bsp->polygons = new BspPolygon[bsp->polygonCount];

	for (int32 i = 0; i < bsp->polygonCount; ++i) {
		BspPolygon *polygon = &bsp->polygons[i];

		WordReader::readInt(stream, &polygon->id);
		WordReader::readInt(stream, &polygon->indexCount);
		polygon->indices = new int[polygon->indexCount];

		for (int32 j = 0; j < polygon->indexCount; ++j) {
			WordReader::readInt(stream, &polygon->indices[j]);
		}
	}

	WordReader::readWord(stream, word, sizeof(word));

	if (strcmp(word, "bsp_tree") == 0) {
		bsp->root = loadNode(stream);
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

	WordReader::readInt(stream, &node->region);
	WordReader::readInt(stream, &value);

	while (value != -1) {
		if (stream->eos()) {
			warning("Bsp::loadNode(): unexpected end of data");

			break;
		}

		node->appendIndex(value);
		WordReader::readInt(stream, &value);
	}

	node->front = loadNode(stream);

	if (node->front) {
		node->front->parent = node;
	}

	node->back = loadNode(stream);

	if (node->back) {
		node->back->parent = node;
	}

	node->parent = nullptr;

	return node;
}

int Bsp::isInsideOrOn(Segment2 *segment) {
	int state = classify(segment, kWalkEpsilon);

	return state == 1 || state == 2;
}

VisibleNode::VisibleNode() : node(0), fraction(0.0) {
}

PathNode::PathNode() : cost(-1.0), parent(-1), closed(0), heuristic(-1.0), total(0.0) {
}

PathNode::~PathNode() {
}

RegionNodes::RegionNodes() : indices(nullptr), indexCount(0), visible(nullptr), visibleCount(0) {
}

RegionNodes::~RegionNodes() {
	delete[] indices;
	delete[] visible;
}

PathGraph::PathGraph() : nodes(nullptr), nodeCount(0), support(nullptr), supportCount(0) {
}

PathGraph::~PathGraph() {
	clear();
}

void PathGraph::nearestWallHit(WalkMap *walkMap, Segment2 segment, float limit) {
	RoomShape *shape = walkMap->getOutline();
	Point2List::iterator current = shape->outline.begin();
	Point2List::iterator next = current;

	if (current != shape->outline.end()) {
		++next;
	}

	while (current != shape->outline.end()) {
		if (next == shape->outline.end()) {
			next = shape->outline.begin();
		}

		Segment2 edge(&*current, &*next);

		edge.computeNormal();

		int kind = segment.classifySegment(&edge, kWalkEpsilon);

		if (kind == 2) {
			int unusedParallel;
			double alongSegment = segment.intersectParam(&edge, &unusedParallel, nullptr, kWalkEpsilon);

			if (alongSegment >= 0.0 && alongSegment <= 1.0) {
				if (edge.isFront(&segment.start, kWalkEpsilon)) {
					float alongEdge = (float)edge.intersectParam(&segment, &unusedParallel, nullptr, kWalkEpsilon);
					Point2 hit;

					edge.pointAt(&hit, alongEdge);

					float distance = (float)((hit.x - segment.start.x) * (hit.x - segment.start.x) + (hit.y - segment.start.y) * (hit.y - segment.start.y));

					if ((double)distance < (double)limit) {
						Bsp::setLastWallEdge((float)segment.end.x, (float)segment.end.y, (float)segment.start.x, (float)segment.start.y);
						limit = distance;
					}
				}
			}
		}

		++current;
		++next;
	}

	for (Polygon2List::iterator hole = shape->holes.begin(); hole != shape->holes.end(); ++hole) {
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
				int unusedParallel;
				double alongSegment = segment.intersectParam(&edge, &unusedParallel, nullptr, kWalkEpsilon);

				if (alongSegment >= 0.0 && alongSegment <= 1.0) {
					if (edge.isFront(&segment.start, kWalkEpsilon)) {
						float alongEdge = (float)edge.intersectParam(&segment, &unusedParallel, nullptr, kWalkEpsilon);
						Point2 hit;

						edge.pointAt(&hit, alongEdge);

						float distance = (float)((hit.x - segment.start.x) * (hit.x - segment.start.x) + (hit.y - segment.start.y) * (hit.y - segment.start.y));

						if ((double)distance < (double)limit) {
							Bsp::setLastWallEdge((float)segment.end.x, (float)segment.end.y, (float)segment.start.x, (float)segment.start.y);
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
	return &bsp.outline;
}

int PathGraph::containsPoint(WalkMap *map, Vec3 point) {
	Point2 position(point.x, point.z);

	return map->bsp.containsPoint(&position, kWalkEpsilon) == 0;
}

void PathGraph::clear() {
	bsp.clear();

	if (nodes) {
		delete[] nodes;
		nodes = nullptr;
		nodeCount = 0;
	}

	if (support) {
		delete[] support;
		support = nullptr;
		supportCount = 0;
	}
}

double PathGraph::heuristic(int first, int second) {
	Segment2 line(&nodes[first].position, &nodes[second].position);

	return line.length();
}

int PathGraph::initSearch(int start, int goal) {
	int result = 0;

	for (int i = 0; i < nodeCount; ++i) {
		PathNode *node = &nodes[i];

		if (i == start) {
			node->cost = 0.0;
		} else {
			node->cost = 10000000.0;
		}

		node->heuristic = heuristic(i, goal);
		node->total = node->cost + node->heuristic;
		node->parent = -1;
		node->closed = 0;
		result = i + 1;
	}

	return result;
}

int PathGraph::pickOpenNode() {
	int best = -1;
	double bestTotal = 0.0;

	for (int i = 0; i < nodeCount; ++i) {
		if (!nodes[i].closed && (best < 0 || nodes[i].total < bestTotal)) {
			bestTotal = nodes[i].total;
			best = i;
		}
	}

	return best;
}

void PathGraph::relax(int from, int to) {
	PathEdgeList::iterator edge = nodes[from].edges.begin();

	while (edge != nodes[from].edges.end() && edge->target != to) {
		++edge;
	}

	if (edge != nodes[from].edges.end()) {
		double candidate = nodes[from].cost + edge->cost;

		if (nodes[to].cost > candidate) {
			nodes[to].cost = candidate;
			nodes[to].total = nodes[to].heuristic + nodes[to].cost;
			nodes[to].parent = from;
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

		nodes[result].closed = 1;

		for (PathEdgeList::iterator edge = nodes[result].edges.begin(); edge != nodes[result].edges.end(); ++edge) {
			relax(result, edge->target);
		}
	}

	return result;
}

int PathGraph::buildPath(int start, int goal, Point2List *result) {
	int last = 0;
	int index = nodes[goal].parent;

	while (index != start) {
		if (index < 0) {
			warning("PathGraph::buildPath(): the goal is not connected to the start");

			break;
		}

		result->push_front(nodes[index].position);
		last = nodes[index].parent;
		index = last;
	}

	return last;
}

int PathGraph::clipToOutline(Segment2 *segment) {
	RoomShape *shape = getOutline();
	Point2List::iterator current = shape->outline.begin();
	Point2List::iterator next = current;
	double largest = -1.0;

	if (current != shape->outline.end()) {
		++next;
	}

	while (current != shape->outline.end()) {
		if (next == shape->outline.end()) {
			next = shape->outline.begin();
		}

		Segment2 edge(&*current, &*next);
		int kind = segment->classifySegment(&edge, kWalkEpsilon);

		if (kind == 2) {
			int unusedParallel;

			edge.computeNormal();

			double along = segment->intersectParam(&edge, &unusedParallel, nullptr, kWalkEpsilon);

			if (along > 0.0 && along < 1.0 && along > largest) {
				largest = along;
			}
		}

		++current;
		++next;
	}

	for (Polygon2List::iterator hole = shape->holes.begin(); hole != shape->holes.end(); ++hole) {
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
				int unusedParallel;

				edge.computeNormal();

				double along = segment->intersectParam(&edge, &unusedParallel, nullptr, kWalkEpsilon);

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
	segment->end = clipped;
	segment->computeNormal();

	return 0;
}

Point2List *PathGraph::findPath(Point2 *from, Point2 *to, void *flag) {
	if (!nodes) {
		return nullptr;
	}

	Point2List *path = new Point2List();

	if (bsp.containsPoint(from, kWalkEpsilon) == 1) {
		return path;
	}

	Segment2 line(from, to);

	line.computeNormal();

	Point2 target = *to;

	if (bsp.containsPoint(to, kWalkEpsilon) == 1) {
		clipToOutline(&line);
		target = line.end;
	}

	if (bsp.isInsideOrOn(&line)) {
		int fromNode = nodeCount - 2;
		int toNode = nodeCount - 1;

		nodes[fromNode].position = *from;
		nodes[toNode].position = target;

		int region = bsp.findRegion(from, kWalkEpsilon);

		if (region < 0 || region >= supportCount) {
			warning("PathGraph::findPath(): region %d is out of range", region);
		} else {
			RegionNodes *fromRegion = &support[region];

			for (int i = 0; i < fromRegion->indexCount; ++i) {
				PathEdge edge;
				Segment2 toNodePosition(from, &nodes[fromRegion->indices[i]].position);

				edge.target = fromRegion->indices[i];
				edge.cost = toNodePosition.length();
				nodes[fromNode].edges.push_back(edge);
			}

			for (int i = 0; i < fromRegion->visibleCount; ++i) {
				VisibleNode *visible = &fromRegion->visible[i];
				Segment2 toVisible(from, &nodes[visible->node].position);

				toVisible.computeNormal();

				if (!bsp.isInsideOrOn(&toVisible)) {
					PathEdge edge;

					edge.target = visible->node;
					edge.cost = toVisible.length();
					nodes[fromNode].edges.push_back(edge);
				}
			}
		}

		region = bsp.findRegion(&target, kWalkEpsilon);

		if (region < 0 || region >= supportCount) {
			warning("PathGraph::findPath(): region %d is out of range", region);
		} else {
			RegionNodes *toRegion = &support[region];

			for (int i = 0; i < toRegion->indexCount; ++i) {
				PathEdge edge;
				Segment2 toNodePosition(&target, &nodes[toRegion->indices[i]].position);
				int other = toRegion->indices[i];

				edge.target = other;
				edge.cost = toNodePosition.length();
				nodes[toNode].edges.push_back(edge);
				edge.target = toNode;
				nodes[other].edges.push_front(edge);
			}

			for (int i = 0; i < toRegion->visibleCount; ++i) {
				VisibleNode *visible = &toRegion->visible[i];
				Segment2 toVisible(&target, &nodes[visible->node].position);

				toVisible.computeNormal();

				if (!bsp.isInsideOrOn(&toVisible)) {
					PathEdge edge;

					edge.target = visible->node;
					edge.cost = toVisible.length();
					nodes[toNode].edges.push_back(edge);
					edge.target = toNode;
					nodes[visible->node].edges.push_front(edge);
				}
			}
		}

		search(fromNode, toNode);
		path->push_front(target);
		buildPath(fromNode, toNode, path);
		path->push_front(*from);

		for (PathEdgeList::iterator edge = nodes[toNode].edges.begin(); edge != nodes[toNode].edges.end(); ++edge) {
			nodes[edge->target].edges.pop_front();
		}

		nodes[toNode].edges.clear();
		nodes[fromNode].edges.clear();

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
	Bsp::load(stream, &graph->bsp);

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
		graph->nodeCount = count + 2;
		graph->nodes = new PathNode[graph->nodeCount];

		for (int i = 0; i < graph->nodeCount - 2; ++i) {
			PathEdge edge;

			edge.target = 0;
			edge.cost = 0.0;
			WordReader::readDouble(stream, &graph->nodes[i].position.x);
			WordReader::readDouble(stream, &graph->nodes[i].position.y);
			WordReader::readInt(stream, &edge.target);

			while (edge.target != -1) {
				if (stream->eos()) {
					warning("PathGraph::load(): unexpected end of data");

					break;
				}

				WordReader::readDouble(stream, &edge.cost);
				graph->nodes[i].edges.push_back(edge);
				WordReader::readInt(stream, &edge.target);
			}
		}
	}

	WordReader::readWord(stream, word, sizeof(word));

	if (strcmp(word, "support") != 0) {
		graph->clear();

		return stream;
	}

	WordReader::readInt(stream, &graph->supportCount);

	if (graph->supportCount > 0) {
		graph->support = new RegionNodes[graph->supportCount];

		for (int i = 0; i < graph->supportCount; ++i) {
			RegionNodes *region = &graph->support[i];

			WordReader::readInt(stream, &region->indexCount);
			region->indices = new int[region->indexCount];

			for (int j = 0; j < region->indexCount; ++j) {
				WordReader::readInt(stream, &region->indices[j]);
			}

			WordReader::readInt(stream, &region->visibleCount);
			region->visible = new VisibleNode[region->visibleCount];

			for (int j = 0; j < region->visibleCount; ++j) {
				WordReader::readInt(stream, &region->visible[j].node);
				WordReader::readDouble(stream, &region->visible[j].fraction);
			}
		}
	}

	WordReader::readWord(stream, word, sizeof(word));

	if (strcmp(word, "pathfinding_end") != 0) {
		graph->clear();
	}

	return stream;
}

SpotCamera::SpotCamera() : unk00(0), unk34(0), unk38(0), unk1828(0), unk1838(0), unk183C(0) {
	memset(unkA8, 0, sizeof(unkA8));
	memset(unk00B8, 0, sizeof(unk00B8));
}

int SpotCamera::loadMap(const char *fileName, float x, float y, float z) {
	pathGraph.clear();

	Common::SeekableReadStream *stream = g_engine->openTextFile(fileName);

	if (stream) {
		PathGraph::load(stream, &pathGraph);
		delete stream;
	}

	setPositions(x, y, z);
	unk34 = 0;
	unk38 = 1;
	unk182C.y = y;
	unk1838 = 0;
	unk1828 = 0;
	unk183C = 1;

	return 0;
}

int SpotCamera::setPositions(float x, float y, float z) {
	unk04 = Vec3(x, y, z);
	unk10 = Vec3(x, y, z);
	unk1C = Vec3(x, y, z);
	unk182C.y = y;

	return 0;
}

Vec3 *SpotCamera::computeClippedMove(Vec3 *result, float endX, float endY, float endZ, float startX, float startY, float startZ) {
	Point2 start(startX, startZ);
	Point2 end(endX, endZ);
	Segment2 move(&start, &end);

	Room::clipToOutlineNearest(&pathGraph, &move);

	Vec3 clipped;

	clipped.x = (float)move.end.x;
	clipped.z = (float)move.end.y;
	clipped.y = unk04.y;
	*result = clipped;

	return result;
}

CandleFxRecord::CandleFxRecord() : mode(0) {
}

Portal::Portal(const char *portalName) : set(nullptr), targetRoom(nullptr), crossed(0), unk78(0) {
	memset(targetRoomName, 0, sizeof(targetRoomName));
	memset(shapeName, 0, sizeof(shapeName));
	setName(portalName);
}

Portal::~Portal() {
	if (set) {
		set->clear();
		delete set;
		set = nullptr;
	}
}

int Portal::isVisibleFrom(float eyeX, float eyeY, float eyeZ, float targetX, float targetY, float targetZ, float fieldOfView) {
	Vec3 eye(eyeX, eyeY, eyeZ);
	Vec3 target(targetX, targetY, targetZ);
	Vec3 toA;
	Vec3 toB;
	Vec3 toTarget;

	Vec3::subtract(&toA, &pointA, &eye);
	Vec3::subtract(&toB, &pointB, &eye);
	Vec3::subtract(&toTarget, &target, &eye);
	toA.y = 0.0f;
	toB.y = 0.0f;
	toTarget.y = 0.0f;
	Vec3::normalize(&toA, &toA);
	Vec3::normalize(&toB, &toB);
	Vec3::normalize(&toTarget, &toTarget);

	float angleA = Vec3::dot(&toTarget, &toA);
	float angleB = Vec3::dot(&toTarget, &toB);

	if ((double)angleA >= 1.0 || (double)angleA <= -1.0 || (double)angleB >= 1.0 || (double)angleB <= -1.0) {
		return 0;
	}

	angleA = (float)acos((double)angleA);
	angleB = (float)acos((double)angleB);

	double halfView = (double)fieldOfView / 2.0 * kPi / 180.0;

	if (halfView >= (double)angleA || halfView >= (double)angleB) {
		return 1;
	}

	Vec3 crossA;
	Vec3 crossB;

	Vec3::cross(&crossA, &toTarget, &toA);
	Vec3::cross(&crossB, &toTarget, &toB);

	return ((double)crossA.y >= 0.0 || (double)crossB.y >= 0.0) && ((double)crossA.y < 0.0 || (double)crossB.y < 0.0) && (double)angleA + (double)angleB <= 3.4;
}

Door::Door(const char *doorName) : entitiesA(nullptr), entitiesB(nullptr) {
	setName(doorName);
	text[0] = 0;
}

Door::~Door() {
	if (entitiesA) {
		entitiesA->clear();
		delete entitiesA;
		entitiesA = nullptr;
	}

	if (entitiesB) {
		entitiesB->clear();
		delete entitiesB;
		entitiesB = nullptr;
	}
}

void Door::createDoorSet() {
	DoorSequenceState *state = &g_engine->doorSequence;

	if (state->createdSet) {
		return;
	}

	state->createdSet = g_engine->world.scene->newEntitySet(1, kDoorSetPattern, "createdset", 0, 0);

	if (!state->createdSet) {
		warning("Door::createDoorSet(): the scene has no door entities");

		return;
	}

	state->createdSet->beginIterate(0, nullptr);

	for (Entity *entity = state->createdSet->next(); entity; entity = state->createdSet->next()) {
		if (!entity->animTable) {
			entity->animTable = entity->buildAnimTable(nullptr, nullptr, 0);
		}
	}
}

void Door::destroyDoorSet() {
	DoorSequenceState *state = &g_engine->doorSequence;

	if (state->createdSet) {
		state->createdSet->clear();
		delete state->createdSet;
		state->createdSet = nullptr;
	}
}

void Door::alignDoorOpen(void *userData, float *parentMatrix, float *parentPosition, float *matrix, float *position, int time, int frames) {
	DoorHook *hook = static_cast<DoorHook *>(userData);
	DoorParameters *parameters = &g_engine->doorSequence.parameters;
	Vec3 doorPosition;
	Vec3 toSensor;
	Vec3 direction;
	Vec3 sensorPosition(position[0], position[1], position[2]);
	Matrix3 rotation;
	Matrix3 combined;

	hook->entity->getVector(&doorPosition, 0);
	Vec3::subtract(&toSensor, &sensorPosition, &doorPosition);
	toSensor.y = 0.0f;
	Vec3::normalize(&direction, &toSensor);

	float angle = (float)acos((double)direction.x * (double)parameters->ddx[hook->side] + (double)direction.z * (double)parameters->ddz[hook->side]);

	angle = (float)((double)angle + (double)parameters->dda[hook->side]);

	float turn = (float)((double)angle * (double)parameters->dds01[hook->side]);

	rotation.fromEuler(0.0f, turn, 0.0f);
	combined.multiply(&rotation, &hook->entity->animTable->startMatrix);
	hook->target->setMatrix(3, &combined);
}

void Door::alignDoorSwing(void *userData, float *parentMatrix, float *parentPosition, float *matrix, float *position, int time, int frames) {
	DoorHook *hook = static_cast<DoorHook *>(userData);
	DoorParameters *parameters = &g_engine->doorSequence.parameters;
	Vec3 doorPosition;
	Vec3 toSensor;
	Vec3 direction;
	Vec3 sensorPosition(position[0], position[1], position[2]);
	Matrix3 rotation;
	Matrix3 combined;

	hook->entity->getVector(&doorPosition, 0);
	Vec3::subtract(&toSensor, &sensorPosition, &doorPosition);
	toSensor.y = 0.0f;
	Vec3::normalize(&direction, &toSensor);

	float angle = (float)acos((double)direction.x * (double)parameters->ddx[hook->side] + (double)direction.z * (double)parameters->ddz[hook->side]);

	angle = (float)((double)angle + (double)parameters->ddaa[hook->side]);
	angle = (float)((double)angle + (double)parameters->dda[hook->side]);

	float turn = (float)((double)angle * (double)parameters->dds02[hook->side]);

	rotation.fromEuler(0.0f, turn, 0.0f);
	combined.multiply(&rotation, &hook->entity->animTable->startMatrix);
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
	DoorSequenceState *sequence = &engine->doorSequence;
	DebugLog *debugLog = engine->debugLog;
	Room *room = instr->args[1].getRoom();
	Entity *opener = instr->args[0].getEntity();
	World *world = instr->world;
	Character *character = world ? world->findCharacter(nullptr) : nullptr;
	ScriptCode *script = instr->script;
	const char *entityName = nullptr;
	const char *backdoorBase = nullptr;
	Vec3 offset;
	Vec3 openerPosition;
	Vec3 target;

	if (!character || !opener || !room) {
		warning("Door::runOpenDoor(): the command has no main character, door entity or room");

		return instr->next;
	}

	engine->cutRunningThisTick = 1;
	engine->busyThisTick = 1;
	createDoorSet();

	if (!sequence->createdSet) {
		return instr->next;
	}

	switch (sequence->state) {
	case 0: {
		engine->doorSequenceRunning = 1;
		sequence->entity1 = nullptr;
		sequence->entity2 = nullptr;
		sequence->timeFrozen = 1;
		engine->lucifer->setTimeScale(0.0f);
		world->setShadowType(0, 0);
		character->pushing = 0;
		room->soundSet.activate();

		char *baseName = NamedNode::nameAfterPrefix(opener->getName());

		sequence->baseNameLength = strlen(baseName);

		if (sequence->baseNameLength < 3) {
			warning("Door::runOpenDoor(): door entity name '%s' is too short", baseName);

			return instr->next;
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

		script->lastEntity = character->entity;
		Common::strlcpy(sequence->name, baseName, sizeof(sequence->name));
		sequence->name[sequence->baseNameLength - 3] = 0;
		sequence->animSet = character->animSet;

		AnimSet *walkAnimSet = static_cast<AnimSet *>(character->animSets.find("walk"));

		if (walkAnimSet && walkAnimSet != character->animSet) {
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
		script->lastEntity = sequence->positionEntity;

		if (world->currentCameraMode != 3) {
			engine->scriptEngine->savedCameraMode = world->currentCameraMode;
		}

		world->currentCameraEntity = sequence->positionEntity;
		world->scene->setCamera(sequence->positionEntity, kCameraFieldOfView);
		world->updateCamera(character, 3);
		world->scene->show(sequence->positionEntity, 1);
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
			doorRecord = &sequence->entity1->animTable[sequence->entity1->findAnimIndex(kDoorAnimNames[sequence->side])];
			positionRecord = &sequence->positionEntity->animTable[sequence->positionEntity->findAnimIndex(kDoorAnimNames[sequence->side])];
			offset.x = positionRecord->startPosition.x - doorRecord->startPosition.x;
			offset.z = positionRecord->startPosition.z - doorRecord->startPosition.z;
			offset.y = 0.0f;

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
			doorRecord = &sequence->entity1->animTable[sequence->entity1->findAnimIndex(kDoorAnimNames[sequence->side])];
			world->scene->show(sequence->entity1, 1);
			opener->getVector(&openerPosition, 0);
			Vec3::add(&target, &openerPosition, &offset);
			target.y = character->position.y + character->combatVector.y;
			sequence->positionEntity->setVector(&target, 0);

			if (crossing) {
				snprintf(sequence->backdoorNameBuffer, sizeof(sequence->backdoorNameBuffer), "%s", NamedNode::nameAfterPrefix(opener->getName()));
				sequence->backdoorNameBuffer[sequence->baseNameLength - 3] = kDoorBackLetters[sequence->side];

				char backdoorName[256];

				snprintf(backdoorName, sizeof(backdoorName), "%s%s", room->prefix, sequence->backdoorNameBuffer);
				sequence->backdoorA = world->scene->findEntity(backdoorName);

				if (!sequence->backdoorA) {
					debugLog->showMessage("OPENDOOR: Singola, Manca la backdoor %s per la porta %s", backdoorName, opener->getName());

					return instr->next;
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
			firstRecord = &sequence->entity1->animTable[sequence->entity1->findAnimIndex(kDoorAnimNames[sequence->side])];
			snprintf(sequence->backdoorNameBuffer, sizeof(sequence->backdoorNameBuffer), "d_%sdoor2", sequence->name);
			sequence->entity2 = sequence->createdSet->find(sequence->backdoorNameBuffer);
			secondRecord = &sequence->entity2->animTable[sequence->entity2->findAnimIndex(kDoorAnimNames[sequence->side])];
			positionRecord = &sequence->positionEntity->animTable[sequence->positionEntity->findAnimIndex(kDoorAnimNames[sequence->side])];
			offset.x = (float)((double)positionRecord->startPosition.x - ((double)firstRecord->startPosition.x + (double)secondRecord->startPosition.x) * 0.5);
			offset.z = (float)((double)positionRecord->startPosition.z - ((double)firstRecord->startPosition.z + (double)secondRecord->startPosition.z) * 0.5);
			offset.y = 0.0f;
			world->scene->show(sequence->entity1, 1);
			world->scene->show(sequence->entity2, 1);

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

				return instr->next;
			}

			int partnerNumber = atoi(sequence->backdoorNameBuffer + nameLength - 2);

			sequence->backdoorNameBuffer[nameLength - 2] = 0;
			snprintf(partnerName, sizeof(partnerName), "%s%02d", sequence->backdoorNameBuffer, ++partnerNumber);

			Entity *partner = world->scene->findEntity(partnerName);

			if (!partner) {
				warning("Door::runOpenDoor(): the partner entity '%s' does not exist", partnerName);

				return instr->next;
			}

			if (crossing) {
				snprintf(sequence->backdoorNameBuffer, sizeof(sequence->backdoorNameBuffer), "%s", NamedNode::nameAfterPrefix(opener->getName()));
				sequence->backdoorNameBuffer[sequence->baseNameLength - 3] = kDoorBackLetters[sequence->side];
				snprintf(backdoorName, sizeof(backdoorName), "%s%s", room->prefix, sequence->backdoorNameBuffer);
				sequence->backdoorA = world->scene->findEntity(backdoorName);

				if (!sequence->backdoorA) {
					debugLog->showMessage("OPENDOOR: Doopia 01, Manca la backdoor01 %s per la porta %s", backdoorName, opener->getName());

					return instr->next;
				}

				sequence->backdoorA->setVisibility(4, 1);
				snprintf(sequence->backdoorNameBuffer, sizeof(sequence->backdoorNameBuffer), "%s", NamedNode::nameAfterPrefix(partner->getName()));
				sequence->backdoorNameBuffer[sequence->baseNameLength - 3] = kDoorBackLetters[sequence->side];
				snprintf(backdoorName, sizeof(backdoorName), "%s%s", room->prefix, sequence->backdoorNameBuffer);
				sequence->backdoorB = world->scene->findEntity(backdoorName);

				if (!sequence->backdoorB) {
					debugLog->showMessage("OPENDOOR: Doopia 02, Manca la backdoor02 %s per la porta %s", backdoorName, partner->getName());

					return instr->next;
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
			target.y = character->position.y + character->combatVector.y;
			sequence->positionEntity->setVector(&target, 0);
			sequence->entity1->playAnimByName(kDoorAnimNames[sequence->side], 0);
			sequence->entity2->playAnimByName(kDoorAnimNames[sequence->side], 0);
			sequence->entity1->setVisibility(4, 1);
			sequence->entity2->setVisibility(4, 1);
		}

		character->entity->setVector(&target, 0);
		character->entity->rotate(3, 0.0f, sequence->parameters.changeAngle[sequence->side], 0.0f, 0.0f);
		snprintf(sequence->backdoorNameBuffer, sizeof(sequence->backdoorNameBuffer), "%s%s", backdoorBase, kDoorOpenerSuffixes[sequence->side]);
		character->entity->playAnimByName(sequence->backdoorNameBuffer, 0);
		snprintf(sequence->backdoorNameBuffer, sizeof(sequence->backdoorNameBuffer), "snd_%s%s.mp3", sequence->name, kDoorOpenerSuffixes[sequence->side]);

		Sound *sample = engine->audioManager->loadSample(sequence->backdoorNameBuffer, "sound/doors", 0);

		if (sample) {
			sample->play(0, 8);
			sample->setVolume(60.0f);
		}

		sequence->positionEntity->playAnimByName(kDoorAnimNames[sequence->side], 0);
		sequence->state = 3;

		return instr;
	}

	case 1:
		if (script->lastEntity->getAnimStatus() != 2) {
			sequence->state = 2;
		}

		return instr;

	case 3:
		if (sequence->timeFrozen) {
			sequence->timeFrozen = 0;
			engine->lucifer->setTimeScale(engine->gameTick->ticksPerSecond);
		}

		if (script->lastEntity->getAnimStatus() == 2) {
			engine->cutRunningThisTick = 1;
			engine->busyThisTick = 1;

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
		world->currentCameraMode = engine->scriptEngine->savedCameraMode;
		character->setAnimSet(sequence->animSet);
		world->setShadowType(engine->shadowsType, engine->shadowsQuality);
		engine->doorSequenceRunning = 0;

		return instr->next;

	default:
		return instr->next;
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
	Point2List::iterator current = shape->outline.begin();
	Point2List::iterator next = current;
	double smallest = 2.0;

	if (current != shape->outline.end()) {
		++next;
	}

	segment->computeNormal();

	while (current != shape->outline.end()) {
		if (next == shape->outline.end()) {
			next = shape->outline.begin();
		}

		Segment2 edge(&*current, &*next);
		int kind = segment->classifySegment(&edge, kWalkEpsilon);

		if (kind == 2) {
			int unusedParallel;

			edge.computeNormal();

			double along = segment->intersectParam(&edge, &unusedParallel, nullptr, kWalkEpsilon);

			if (along > 0.0 && along < 1.0 && along < smallest) {
				smallest = along;
			}
		}

		if (kind == 3) {
			segment->end = segment->start;
			segment->computeNormal();
		}

		++current;
		++next;
	}

	for (Polygon2List::iterator hole = shape->holes.begin(); hole != shape->holes.end(); ++hole) {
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
				int unusedParallel;

				edge.computeNormal();

				double along = segment->intersectParam(&edge, &unusedParallel, nullptr, kWalkEpsilon);

				if (along > 0.0 && along < 1.0 && along < smallest) {
					smallest = along;
				}
			}

			if (kind == 3) {
				segment->end = segment->start;
				segment->computeNormal();
			}

			++current;
			++next;
		}
	}

	if (smallest >= 0.0 && smallest <= 1.0) {
		Point2 clipped;

		segment->pointAt(&clipped, smallest);
		segment->end = clipped;
		segment->computeNormal();
	}
}

GameObject::GameObject(const char *objectName) : entity(nullptr), entity2(nullptr), flags(kFlagExaminable | kFlagEnabled), takeKind(0), operateRange(0.0f), polygon(nullptr), rangeShape(nullptr), nextActive(nullptr), owner(nullptr), unk1EC(0), examineAnim(-1), state(0), unk234(0) {
	flagsInitial = flags;
	setName(objectName);
	range = g_engine->metersToUnits(1.5f);
	size = Vec3(1.0f, 1.0f, 1.0f);
	fighterAux = FighterAux::create(this);
	memset(unk01FC, 0, sizeof(unk01FC));
	memset(roomScope, 0, sizeof(roomScope));
}

GameObject::~GameObject() {
	delete fighterAux;
	examineText.freeLines();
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

	TextStream memoryStream(g_engine->textContext);
	TextStream *stream = &memoryStream;
	char token[TextStream::kTokenBufferSize];
	char value[TextStream::kTokenBufferSize];
	DebugLog *debugLog = g_engine->debugLog;
	bool finished = false;

	g_engine->progressCounter += 2;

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

		if (scumm_stricmp(token, "{") == 0 || (fighterAux && fighterAux->returnZeroStub2(token))) {
			continue;
		}

		bool isFlag = false;

		for (uint i = 0; i < ARRAYSIZE(flagKeywords); ++i) {
			if (scumm_stricmp(token, flagKeywords[i].keyword) == 0) {
				isFlag = true;
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("Errore nel parsing %d", result);
				}

				if (scumm_stricmp(value, "FALSE") != 0 && scumm_stricmp(value, "0") != 0) {
					flags |= flagKeywords[i].mask;
				} else {
					flags &= ~flagKeywords[i].mask;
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
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Entity *found = g_engine->world.scene->findEntity(value);

			if (!found) {
				return debugLog->logError("Can't create entity %s for object %s in character %s", value, name, character->name);
			}

			entity = found;
		} else if (scumm_stricmp(token, "polygon:") == 0) {
			result = stream->getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			polygon = static_cast<Polygon *>(g_engine->world.polygons.find(value));

			if (!polygon) {
				return debugLog->logError("Cant find definition of the polygon %s for object %s in character %s", value, name, character->name);
			}
		} else if (scumm_stricmp(token, "range:") == 0) {
			float meters;

			stream->readFloat(&meters, 0);
			range = g_engine->metersToUnits(meters);
		} else if (scumm_stricmp(token, "oprange:") == 0) {
			float meters;

			stream->readFloat(&meters, 0);
			operateRange = g_engine->metersToUnits(meters);
		} else if (scumm_stricmp(token, "rangeshape:") == 0) {
			result = stream->getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			rangeShape = static_cast<Shape *>(g_engine->world.shapes.find(value));

			if (!rangeShape) {
				return debugLog->logError("Cant find definition of the range %s for object %s in character %s", value, name, character->name);
			}

			if (rangeShape->type != Shape::kTypeRange) {
				return debugLog->logError("Shape %s for object %s in character %s was found but is not a range", value, name, character->name);
			}
		} else if (scumm_stricmp(token, "examine_text:") == 0) {
			examineText.reset();
			snprintf(examineText.name, sizeof(examineText.name), "Examine_%s", name);

			if (!examineText.load(stream, character->name)) {
				return 0;
			}
		} else if (scumm_stricmp(token, "add_examine_text:") == 0) {
			snprintf(examineText.name, sizeof(examineText.name), "Examine_%s", name);

			if (!examineText.load(stream, character->name)) {
				return 0;
			}
		} else if (scumm_stricmp(token, "examine_anim:") == 0) {
			result = stream->getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			if (character->entity) {
				examineAnim = character->entity->findAnimIndex(value);

				if (examineAnim < 0) {
					return debugLog->logError("Cant enum anim %s in character %s", value, token);
				}
			}
		} else if (scumm_stricmp(token, "examine:") == 0) {
			examineCode.clear();

			if (!examineCode.compile(stream, &g_engine->world, character, "end", 2)) {
				return debugLog->logError("Error Compiling Code");
			}
		} else if (scumm_stricmp(token, "operate:") == 0) {
			operateCode.clear();

			if (!operateCode.compile(stream, &g_engine->world, character, "end", 2)) {
				return debugLog->logError("Error Compiling Code");
			}
		} else if (scumm_stricmp(token, "in:") == 0) {
			inCode.clear();

			if (!inCode.compile(stream, &g_engine->world, character, "end", 2)) {
				return debugLog->logError("Error Compiling Code");
			}
		} else if (scumm_stricmp(token, "out:") == 0) {
			outCode.clear();

			if (!outCode.compile(stream, &g_engine->world, character, "end", 2)) {
				return debugLog->logError("Error Compiling Code");
			}
		} else if (scumm_stricmp(token, "run:") == 0) {
			runCode.clear();

			if (!runCode.compile(stream, &g_engine->world, character, "end", 2)) {
				return debugLog->logError("Error Compiling Code");
			}
		} else if (scumm_stricmp(token, "size:") == 0) {
			float extent;

			stream->readFloat(&extent, 0);
			size = Vec3(extent, extent, extent);
		} else if (scumm_stricmp(token, "take_low") == 0) {
			takeKind = kTakeLow;
		} else if (scumm_stricmp(token, "take_mid") == 0) {
			takeKind = kTakeMid;
		} else if (scumm_stricmp(token, "take_high") == 0) {
			takeKind = kTakeHigh;
		} else if (scumm_stricmp(token, "take_none") == 0) {
			takeKind = kTakeNone;
		} else if (scumm_stricmp(token, "RoomScope:") == 0) {
			result = stream->getToken(value);
			if (result < 0) {
				return debugLog->logError("error nell' oggetto: %s in roomscope", name);
			}

			Common::strlcpy(roomScope, value, sizeof(roomScope));
		}
	}

	if (!fromMemory) {
		flagsInitial = flags;
	}

	if (examineAnim < 0) {
		examineAnim = character->slots->animIndex[0];
	}

	if (!entity && !polygon && !rangeShape) {
		Entity *found = g_engine->world.scene->findEntity(name);

		if (!found) {
			debugLog->showMessage("Can't create entity %s for object %s in character %s", name, name, character->name);

			return 0;
		}

		entity = found;
	}

	if (entity) {
		if (!TextStream::matchesAnyPatternNoCase(g_engine->textContext, kDoorSetPattern, entity->getName())) {
			char *baseName = NamedNode::nameAfterPrefix(entity->getName());

			if (*baseName == 's' || *baseName == 'S') {
				if (g_engine->verboseParsing) {
					debugLog->logError("[%s] This Entity is a Single Door!", entity->getName());
				}
			} else {
				char doorName[256];
				char partnerName[256];

				Common::strlcpy(doorName, entity->getName(), sizeof(doorName));

				int32 length = strlen(doorName);

				if (length < 2) {
					warning("GameObject::parse(): door entity name '%s' is too short", doorName);
				} else {
					int number = atoi(doorName + length - 2);

					doorName[length - 2] = 0;
					snprintf(partnerName, sizeof(partnerName), "%s%02d", doorName, ++number);
					entity2 = g_engine->world.scene->findEntity(partnerName);
				}

				if (g_engine->verboseParsing) {
					debugLog->logError("[%s] This Entity is a Double Door!", entity->getName());
				}
			}

			flags |= kFlagDoor;
		}
	}

	return 1;
}

void GameObject::centerRadius(Vec3 *center, float *radius) {
	if (rangeShape) {
		*center = rangeShape->a;
		*radius = Vec3::distance(&rangeShape->b, &rangeShape->a);
	} else {
		entity->getVector(center, 0);
		*radius = range;

		if ((flags & kFlagDoor) != 0) {
			if (entity2) {
				Vec3 secondPosition;
				Vec3 firstPosition;
				Vec3 sum;
				Vec3 half;

				entity2->getVector(&secondPosition, 8);
				entity->getVector(&firstPosition, 8);
				Vec3::add(&sum, &secondPosition, &firstPosition);
				Vec3::scale(&half, &sum, 0.5f);
				*center = half;
			} else {
				entity->getVector(center, 8);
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

	TextStream stream(g_engine->textContext);
	char token[TextStream::kTokenBufferSize];
	int matched = 0;

	stream.openMemory(keywords, -1);

	while (stream.getToken(token) >= 0) {
		bool known = false;

		for (uint i = 0; i < ARRAYSIZE(testKeywords) && !known; ++i) {
			if (scumm_stricmp(token, testKeywords[i].keyword) == 0) {
				matched |= (int)(flags & testKeywords[i].mask);
				known = true;
			}
		}

		for (uint i = 0; i < ARRAYSIZE(notKeywords) && !known; ++i) {
			if (scumm_stricmp(token, notKeywords[i].keyword) == 0) {
				matched |= (flags & notKeywords[i].mask) == 0;
				known = true;
			}
		}
	}

	return matched;
}

int GameObject::setInside(int inside) {
	if (inside != -1) {
		if (inside) {
			flags |= kFlagInside;
		} else {
			flags &= ~kFlagInside;
		}
	}

	return flags & kFlagInside;
}

int GameObject::testPoint(float x, float y, float z) {
	if (polygon) {
		if (polygon->containsXZ(x, y, z)) {
			return setInside(1);
		}

		return setInside(0);
	}

	Vec3 center;
	Vec3 point(x, y, z);
	float reach = 0.0f;
	bool inside = false;

	if (entity || rangeShape) {
		if (rangeShape) {
			center = rangeShape->a;
			reach = Vec3::distance(&rangeShape->b, &rangeShape->a);
		} else {
			entity->getVector(&center, 0);
			reach = range;
		}

		center.y = y;
		inside = (double)Vec3::distance(&center, &point) < (double)reach;
	}

	if (inside) {
		return setInside(1);
	}

	return setInside(0);
}

Room::Room(const char *roomName) : flags(0), backgroundSet(nullptr), objectSet(nullptr), cameraEntity(nullptr), spotCameraEntity(nullptr), dynamicLightSet(nullptr), mapCount(0), currentMap(nullptr) {
	setName(roomName);
	hint[0] = 0;
	prefix[0] = 0;
	cameraMapName[0] = 0;
	memset(mapNames, 0, sizeof(mapNames));
}

void Room::release() {
	Portal *following;

	for (Portal *portal = static_cast<Portal *>(portals.first); portal; portal = following) {
		following = static_cast<Portal *>(portal->next);
		delete portal;
	}

	portals.clear();

	if (backgroundSet) {
		backgroundSet->clear();
		delete backgroundSet;
		backgroundSet = nullptr;
	}

	if (objectSet) {
		objectSet->clear();
		delete objectSet;
		objectSet = nullptr;
	}

	if (dynamicLightSet) {
		dynamicLightSet->clear();
		delete dynamicLightSet;
		dynamicLightSet = nullptr;
	}

	soundSet.clear();
}

int Room::parse(World *world, TextStream *stream) {
	char token[TextStream::kTokenBufferSize];
	char value[TextStream::kTokenBufferSize];
	DebugLog *debugLog = g_engine->debugLog;
	bool finished = false;

	if (world->spotCamera) {
		spotCameraEntity = world->spotCamera;
	}

	if (!g_engine->allInRoot) {
		g_engine->lucifer->changeDirectory(g_engine->gamePath);
	}

	Common::strlcpy(hint, world->roomHintText, sizeof(hint));

	while (!finished && stream->getToken(token) >= 0) {
		++g_engine->progressCounter;

		if (scumm_stricmp(token, "}") == 0) {
			finished = true;
		} else if (scumm_stricmp(token, "{") != 0) {
			int32 result;

			if (scumm_stricmp(token, "hint:") == 0) {
				stream->getToken(value);
				stream->getToken(token);
				Common::strlcpy(hint, token, sizeof(hint));

				if (!g_engine->speechTracingOnlyCutScene) {
					g_engine->speech->registerText(value, hint);
				}

				Common::strlcpy(world->roomHintText, hint, sizeof(world->roomHintText));
			} else if (scumm_stricmp(token, "nohint") == 0) {
				hint[0] = 0;
				world->roomHintText[0] = 0;
			} else if (scumm_stricmp(token, "Prefix:") == 0) {
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s in back", name);
				}

				Common::strlcpy(prefix, value, sizeof(prefix));
			} else if (scumm_stricmp(token, "backgrd:") == 0) {
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s in back", name);
				}

				backgroundSet = world->scene->newEntitySet(1, value, "createdset", 0, 0);

				if (backgroundSet) {
					g_engine->progressCounter += 6 * backgroundSet->liveCount;
				} else {
					warning("Room::parse(): room %s has no entities for the set '%s'", name, value);
				}
			} else if (scumm_stricmp(token, "door:") == 0) {
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s door", name);
				}

				Door *door = new Door(value);

				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s change", name);
				}

				door->entitiesA = world->scene->newEntitySet(1, value, "createdset", 0, 0);
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s", name);
				}

				Common::strlcpy(door->text, value, sizeof(door->text));
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s", name);
				}

				door->entitiesB = world->scene->newEntitySet(1, value, "createdset", 0, 0);
				world->doors.append(door, nullptr);
			} else if (scumm_stricmp(token, "portal:") == 0) {
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s portal", name);
				}

				debugLog->logError("Portal %s", value);

				Portal *portal = static_cast<Portal *>(portals.find(value));
				bool created = false;

				if (!portal) {
					portal = new Portal(value);
					created = true;
				}

				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s portal", name);
				}

				Common::strlcpy(portal->targetRoomName, value, sizeof(portal->targetRoomName));
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("Errore nel parsing %d", result);
				}

				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s portal", name);
				}

				portal->set = world->scene->newEntitySet(1, value, "createdset", 0, 0);

				if (portal->set) {
					g_engine->progressCounter += 2 * portal->set->liveCount;
				} else {
					warning("Room::parse(): portal %s has no entities for the set '%s'", portal->name, value);
				}

				if (created) {
					portals.append(portal, nullptr);
				} else {
					warning("Room::parse(): portal %s is defined twice in room %s", portal->name, name);
				}

				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("Errore nel parsing %d", result);
				}

				Common::strlcpy(portal->shapeName, value, sizeof(portal->shapeName));
			} else if (scumm_stricmp(token, "objects:") == 0) {
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s", name);
				}

				objectSet = world->scene->newEntitySet(1, value, "createdset", 0, 0);
			} else if (scumm_stricmp(token, "map:") == 0) {
				if (mapCount >= kMaxMaps) {
					debugLog->showMessage("Too many maps in room %s (Max %d maps for room, other maps were discarded)!", name, kMaxMaps);
				} else {
					result = stream->getToken(value);
					if (result < 0) {
						return debugLog->logError("error nella room: %s", name);
					}

					Common::strlcpy(mapNames[mapCount], value, sizeof(mapNames[mapCount]));
					++mapCount;
				}
			} else if (scumm_stricmp(token, "cameramap:") == 0) {
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s", name);
				}

				Common::strlcpy(cameraMapName, value, sizeof(cameraMapName));
			} else if (scumm_stricmp(token, "camera:") == 0) {
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s", name);
				}

				cameraEntity = world->scene->findEntity(value);

				if (!cameraEntity) {
					return debugLog->logError("error nella room: %s, manca la camera %s", name, value);
				}

				world->scene->setCameraByName(value, kCameraFieldOfView);
			} else if (scumm_stricmp(token, "code:") == 0) {
				code.clear();

				if (!code.compile(stream, world, nullptr, "end", 3)) {
					return debugLog->logError("Error Compiling Code");
				}
			} else if (scumm_stricmp(token, "DinamicLights:") == 0) {
				result = stream->getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s, nella definizione dinamic lights", name);
				}

				dynamicLightSet = world->scene->newEntitySet(1, value, "createdset", 0, 0);
			} else {
				soundSet.parseKeyword(this, world, stream, token);
			}
		}
	}

	return finishLoad() ? 1 : 0;
}

int Room::finishLoad() {
	char path[512];

	for (int i = 0; i < kMaxMaps; ++i) {
		if (mapNames[i][0] && scumm_stricmp(mapNames[i], " ") != 0) {
			if (g_engine->allInRoot) {
				Common::strlcpy(path, mapNames[i], sizeof(path));
			} else {
				snprintf(path, sizeof(path), "%s/%s/gameplay/%s", g_engine->gamePath, g_engine->mainplaceName, mapNames[i]);
			}

			maps[i].clear();

			Common::SeekableReadStream *stream = g_engine->openTextFile(path);

			if (!stream) {
				return g_engine->debugLog->logError("Cant open %s%s", g_engine->gamePath, path);
			}

			PathGraph::load(stream, &maps[i]);
			delete stream;
		}
	}

	currentMap = maps;

	if (cameraMapName[0] && scumm_stricmp(cameraMapName, " ") != 0) {
		if (g_engine->allInRoot) {
			Common::strlcpy(path, cameraMapName, sizeof(path));
		} else {
			snprintf(path, sizeof(path), "%s/%s/gameplay/%s", g_engine->gamePath, g_engine->mainplaceName, cameraMapName);
		}

		if (spotCamera.loadMap(path, 0.0f, 0.0f, 0.0f)) {
			return g_engine->debugLog->logError("SpotCamTest: error during initialization");
		}
	}

	for (Portal *portal = static_cast<Portal *>(portals.first); portal; portal = static_cast<Portal *>(portal->next)) {
		Shape *shape = static_cast<Shape *>(g_engine->world.shapes.find(portal->shapeName));

		if (!shape) {
			return g_engine->debugLog->logError("Cant Find Shape %s", portal->shapeName);
		}

		if (shape->type != Shape::kTypePortal) {
			return g_engine->debugLog->logError("Non trovo il portale %s", portal->shapeName);
		}

		portal->pointA = Vec3(shape->a.x, 0.0f, shape->a.z);
		portal->pointB = Vec3(shape->b.x, 0.0f, shape->b.z);
	}

	if (objectSet) {
		objectSet->beginIterate(0, nullptr);

		for (Entity *entity = objectSet->next(); entity; entity = objectSet->next()) {
			if (!entity->animTable) {
				entity->animTable = entity->buildAnimTable(nullptr, nullptr, 0);
			}

			entity->setVector(&entity->animTable->startPosition, 0);
			entity->setMatrix(3, &entity->animTable->startMatrix);
			entity->playAnim(0, 0);
		}
	}

	return 1;
}

World::World() : scene(nullptr), labialInfoCount(0), morphInfoCount(0), mainCharacter(nullptr), currentRoom(nullptr), candleLightSet(nullptr), candleSpriteSet(nullptr), savedStateEntities(nullptr), unk2400(nullptr), unk2404(nullptr), specialEntitySet(nullptr), startPlaceShape(nullptr), currentCameraMode(-1), currentCameraModeArg(0), currentCameraEntity(nullptr), cameraModeBeforeDialog(0), firstPersonCamera(nullptr), spotCamera(nullptr), navigatorCamera(nullptr), aroundCamera(nullptr), topCamera(nullptr), flyCamera(nullptr), dialogCameraEntity(nullptr), pendingCameraBody(nullptr), otherEntities(nullptr), fightArbiter(nullptr), attractTimeout(0), shadowMaxIntensity(1.0f), shadowMinIntensity(0.0f), portalRange(0.0f), showInfo(0), shownFixedImage(nullptr), mpCodePending(0), cutPlayPending(0), navigatorSpeed(0.0f), aroundDistance(0.0f), navigatorStep(0.0f), navigatorYaw(0.0f), navigatorPitch(0.0f), dialogCameraFirst(nullptr), dialogCameraSecond(nullptr), showImage(nullptr), cdWarningImage(nullptr), progressBarImage(nullptr), menuInterface(nullptr), cameraChangedFlag(0), disableChangeOfWeapon(0), disableCollision(0), appliedShadowQuality(0), appliedShadowType(0), appliedShadowFlags(0), appliedMaxShadows(0), shadowTableCount(0), lightsOnTopArg5(0), lightsOnTopArg6(0), navigatorCameraMoveA(0.0f), navigatorCameraMoveB(0.0f), navigatorCameraMoveC(0.0f), aroundCameraMoveA(0.0f), aroundCameraMoveB(0.0f), aroundCameraYawDegrees(0.0f), aroundCameraRadialInput(0.0f), firstPersonPitchOffset(0.0f), spotCameraPitch(0.0f), candleLightRecords(nullptr), candleSpriteRecords(nullptr) {
	static const int kShortcutScanCodes[kShortcutCount] = { 44, 45, 46, 47, 50 };
	static const int kLabialDefaults[5] = { 8, 256, 256, 2, 2 };

	mainPlaceName[0] = 0;
	sceneName[0] = 0;
	startPlaceName[0] = 0;
	startPlaceEntityName[0] = 0;
	cutPlayName[0] = 0;
	roomHintText[0] = 0;
	lastHintText[0] = 0;
	debugLine1[0] = 0;
	debugLine2[0] = 0;
	debugLine3[0] = 0;
	Common::strlcpy(defaultTextTableSpeaker, "Barbara", sizeof(defaultTextTableSpeaker));
	memset(defaultLabialSequence, 0, sizeof(defaultLabialSequence));
	memset(defaultMorphSequence, 0, sizeof(defaultMorphSequence));
	memset(labialInfo, 0, sizeof(labialInfo));
	memset(morphInfo, 0, sizeof(morphInfo));
	memset(overrideSubObjects, 0, sizeof(overrideSubObjects));
	memset(shortcutKeyDown, 0, sizeof(shortcutKeyDown));

	for (int i = 0; i < kShortcutCount; ++i) {
		shortcutKeys[i] = kShortcutScanCodes[i];
	}

	for (int i = 0; i < 5; ++i) {
		labialParams[i] = kLabialDefaults[i];
	}
}

int World::setupShadowMaterials() {
	int result = 0;
	char script[256];

	scene->makeCurrent(0);
	appliedShadowType = 0;
	appliedShadowQuality = 0;
	scene->runScript("material ge_ShadowMapMaterial_LO { none diffuse .5 .5 .5 Texture *ge_shadowmap_LO { size 64 64 bilinear persp } transparency { modulate } shadow_buffer\t}  ", 0);
	scene->runScript("material ge_ShadowMapMaterial_MD { none diffuse .5 .5 .5 Texture *ge_shadowmap_MD { size 128 128 bilinear persp } transparency { modulate } shadow_buffer\t}  ", 0);
	scene->runScript("material ge_ShadowMapMaterial_HI { none diffuse .5 .5 .5 Texture *ge_shadowmap_HI { size 256 256 bilinear persp } transparency { modulate } shadow_buffer\t}  ", 0);
	scene->runScript("ShadowMapMaterial: ge_ShadowMapMaterial_MD", 0);
	scene->runScript("MaxShadowsPerBody: 1 0", 0);
	scene->runScript("light ge_LightOnTop {  fake falloff 35.0 OFF }", 0);
	result = scene->runScript("body ge_LightOnTop  {  object light ge_LightOnTop NULL }", 0);

	for (int i = 0; i < kLightsOnTopCount; ++i) {
		snprintf(script, sizeof(script), "light ge_LightOnTop_%02d {  fake falloff 35.0 OFF } ", i);
		scene->runScript(script, 0);
		snprintf(script, sizeof(script), "body ge_LightOnTop_%02d  {  object light ge_LightOnTop_%02d NULL }", i, i);
		result = scene->runScript(script, 0);
	}

	return result;
}

int World::setShadowQuality(int flags, int maxShadows) {
	return applyShadowQuality(flags, maxShadows, &appliedShadowType, &appliedShadowQuality);
}

int World::reapplyShadowQuality() {
	int previousFlags;
	int previousMaxShadows;

	return applyShadowQuality(appliedShadowType, appliedShadowQuality, &previousFlags, &previousMaxShadows);
}

int World::applyShadowQuality(int flags, int maxShadows, int *previousFlags, int *previousMaxShadows) {
	char script[1024];
	int characterIndex = 0;

	*previousFlags = appliedShadowFlags;
	*previousMaxShadows = appliedMaxShadows;

	switch (flags & 0xFF) {
	case 1:
		scene->runScript("ShadowMapMaterial: ge_ShadowMapMaterial_LO", 0);
		break;

	case 2:
		scene->runScript("ShadowMapMaterial: ge_ShadowMapMaterial_MD", 0);
		break;

	case 3:
		scene->runScript("ShadowMapMaterial: ge_ShadowMapMaterial_HI", 0);
		break;

	default:
		break;
	}

	snprintf(script, sizeof(script), "MaxShadowsPerBody: %d %d", maxShadows, (flags & 0xFF00) != 0x100);
	scene->runScript(script, 0);

	if (!maxShadows) {
		scene->runScript("ShadowMapMaterial: questo_mat_non_esiste", 0);
	}

	for (Character *character = static_cast<Character *>(characters.first); character; character = static_cast<Character *>(character->next)) {
		if (!character->entity) {
			continue;
		}

		if (!character->controlType) {
			Entity *lightOnTop = scene->findEntity("ge_LightOnTop");

			for (AnimSet *animSet = static_cast<AnimSet *>(character->animSets.first); animSet; animSet = static_cast<AnimSet *>(animSet->next)) {
				Entity *body = animSet->entity;

				if (body) {
					body->setFlag(0x30000, character->flags & 8);
					body->setFlag(0x40000, 0);
					body->setFlag(0x3000000, character->flags & 8);
					character->flags |= 8;

					if (!lightOnTop) {
						warning("World::applyShadowQuality(): the scene has no ge_LightOnTop entity");
					} else if ((flags & 0xFF00) == 0x100) {
						lightOnTop->setFlag(0x20000, 1);
						character->lightOnTop = lightOnTop;
					} else {
						character->lightOnTop = nullptr;
						lightOnTop->setFlag(0x20000, 0);
					}
				}
			}
		}

		if (character->controlType == 2) {
			char name[256];
			Entity *lightOnTop;
			int enable;

			snprintf(name, sizeof(name), "ge_LightOnTop_%02d", characterIndex);
			lightOnTop = scene->findEntity(name);

			if (lightOnTop) {
				lightOnTop->setFlag(0x20000, 0);
			}

			if ((flags & 0xFF0000) == 0x10000) {
				lightOnTop = nullptr;
				enable = 0;
				character->flags &= ~8u;
			} else {
				enable = 1;
				character->flags |= 8;
			}

			for (AnimSet *animSet = static_cast<AnimSet *>(character->animSets.first); animSet; animSet = static_cast<AnimSet *>(animSet->next)) {
				Entity *body = animSet->entity;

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
								character->lightOnTop = lightOnTop;
							}

							continue;
						}

						character->lightOnTop = nullptr;

						if (lightOnTop) {
							lightOnTop->setFlag(0x20000, 0);
						}
					}
				}
			}
		}

		++characterIndex;
	}

	appliedShadowFlags = flags;
	appliedMaxShadows = maxShadows;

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

	shadowTableCount = 0;

	for (int i = 0; kShadowModeTable[2 * i] != -1; ++i) {
		++shadowTableCount;
	}

	scene->runScript("Set_PerBodyShadowMapping_MeshAttributes", 0);
	setShadowType(g_engine->shadowsType, g_engine->shadowsQuality);
	result = scene->runScript("Prepare_PerBodyShadowMapping_System", 0);

	return result;
}

void World::updateLightsOnTop(Room *room, Vec3 cameraPosition, int unused5, int unused6) {
	for (Character *character = static_cast<Character *>(characters.first); character; character = static_cast<Character *>(character->next)) {
		if ((character->flags & 4) != 0 && (character->flags & 8) != 0) {
			if (character->lightOnTop) {
				Entity *lightOnTop = character->lightOnTop;
				Vec3 offset;
				Vec3 position;
				float offsetZ = g_engine->metersToUnits(-0.69999999f);
				float offsetY = g_engine->metersToUnits(4.0f);
				float offsetX = -g_engine->metersToUnits(-0.80000001f);

				offset = Vec3(offsetX, offsetY, offsetZ);
				character->entity->getVector(&position, 0);
				lightOnTop->setVector(&position, 1);
				position.addAssign(&offset);
				lightOnTop->setVector(&position, 0);
				lightOnTop->setFlag(0x20000, 1);
			}
		} else if (character->lightOnTop) {
			character->lightOnTop->setFlag(0x20000, 0);
		}
	}
}

int World::addPortalLightsToRoomSets() {
	for (Room *room = static_cast<Room *>(rooms.first); room; room = static_cast<Room *>(room->next)) {
		for (Portal *portal = static_cast<Portal *>(room->portals.first); portal; portal = static_cast<Portal *>(portal->next)) {
			if (!portal->set) {
				warning("World::addPortalLightsToRoomSets(): portal %s of room %s has no entity set", portal->name, room->name);

				continue;
			}

			portal->set->beginIterate(0, nullptr);

			for (Entity *entity = portal->set->next(); entity; entity = portal->set->next()) {
				if (entity->kind == kEntityKindLight) {
					if (!room->backgroundSet) {
						warning("World::addPortalLightsToRoomSets(): room %s has no background set", room->name);

						continue;
					}

					room->backgroundSet->add(entity);
				}
			}
		}
	}

	return 1;
}

int World::clearAnimSetEntityFlags() {
	char pattern[256];

	if (scene->entities.liveCount) {
		for (Character *character = static_cast<Character *>(characters.first); character; character = static_cast<Character *>(character->next)) {
			for (AnimSet *animSet = static_cast<AnimSet *>(character->animSets.first); animSet; animSet = static_cast<AnimSet *>(animSet->next)) {
				const char *prefix = NamedNode::namePrefix(animSet->entity->getName());

				snprintf(pattern, sizeof(pattern), "%s*", prefix);

				EntitySet *set = scene->newEntitySet(1, pattern, "createdset", 0, 0);

				if (set && set->liveCount) {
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
	if (g_engine->audioSystemOpen) {
		for (Character *character = static_cast<Character *>(characters.first); character; character = static_cast<Character *>(character->next)) {
			character->stopSay();
		}
	}
}

int World::clear() {
	ZeroComicoEngine *engine = g_engine;
	NamedNode *next;

	textTable.freeLines();
	disableCollision = 0;
	navigatorSpeed = 50.0f;
	aroundDistance = 50.0f;
	navigatorStep = 0.5f;
	navigatorYaw = 0.0f;
	navigatorPitch = 0.0f;
	engine->creditsLineIndex = 0;
	engine->creditsHold = 0;
	engine->creditsFrameCount = 0;
	shownFixedImage = nullptr;
	startPlaceName[0] = 0;
	startPlaceEntityName[0] = 0;
	cutPlayName[0] = 0;
	startPlaceShape = nullptr;
	scene = nullptr;
	currentCameraMode = -1;
	mainCharacter = nullptr;
	engine->unk0 = 0xFFFFFF;
	sceneName[0] = 0;
	savedStateEntities = nullptr;
	unk2400 = nullptr;
	mpCodePending = 1;
	cutPlayPending = 0;
	dialogCameraFirst = nullptr;
	dialogCameraSecond = nullptr;

	if (fightArbiter) {
		delete fightArbiter;
		fightArbiter = nullptr;
	}

	fightArbiter = FightArbiter::create(this);
	shadowMaxIntensity = 1.0f;
	shadowMinIntensity = 0.0f;

	if (otherEntities) {
		delete otherEntities;
	}

	otherEntities = nullptr;
	portalRange = engine->metersToUnits(1.0f);
	pendingCameraBody = nullptr;
	showInfo = 0;
	unk2404 = nullptr;
	currentCameraEntity = nullptr;
	pendingCameraBody = nullptr;
	firstPersonCamera = nullptr;
	spotCamera = nullptr;
	navigatorCamera = nullptr;
	aroundCamera = nullptr;
	topCamera = nullptr;
	flyCamera = nullptr;
	dialogCameraEntity = nullptr;

	if (menuInterface) {
		menuInterface->startUpCode.clear();
		menuInterface->menuCode.clear();
		delete menuInterface;
		menuInterface = nullptr;
	}

	labialInfoCount = 0;
	memset(labialInfo, 0, sizeof(labialInfo));
	memset(defaultLabialSequence, 0, sizeof(defaultLabialSequence));
	morphInfoCount = 0;
	memset(morphInfo, 0, sizeof(morphInfo));
	memset(defaultMorphSequence, 0, sizeof(defaultMorphSequence));
	memset(overrideSubObjects, 0, sizeof(overrideSubObjects));

	for (NamedNode *node = genericArrays.first; node; node = next) {
		next = node->next;
		delete static_cast<GenericArray *>(node);
	}

	genericArrays.clear();

	for (NamedNode *node = rooms.first; node; node = next) {
		Room *room = static_cast<Room *>(node);

		next = node->next;
		room->release();
		delete room;
	}

	rooms.clear();

	for (NamedNode *node = characters.first; node; node = next) {
		Character *character = static_cast<Character *>(node);

		next = node->next;
		character->destroyOwnedObjects();
		delete character;
	}

	characters.clear();

	for (NamedNode *node = variables.first; node; node = next) {
		next = node->next;
		delete static_cast<ScriptVariable *>(node);
	}

	variables.clear();

	for (NamedNode *node = arrays.first; node; node = next) {
		next = node->next;
		delete static_cast<ScriptArray *>(node);
	}

	arrays.clear();

	for (NamedNode *node = polygons.first; node; node = next) {
		next = node->next;
		delete static_cast<Polygon *>(node);
	}

	polygons.clear();

	for (NamedNode *node = shapes.first; node; node = next) {
		next = node->next;
		delete static_cast<Shape *>(node);
	}

	shapes.clear();

	for (NamedNode *node = doors.first; node; node = next) {
		next = node->next;
		delete static_cast<Door *>(node);
	}

	doors.clear();

	for (NamedNode *node = images.first; node; node = next) {
		GameImage *image = static_cast<GameImage *>(node);

		next = node->next;
		image->release();
		delete image;
	}

	images.clear();

	if (candleLightSet) {
		candleLightSet->clear();
		delete candleLightSet;
		candleLightSet = nullptr;
	}

	if (candleSpriteSet) {
		candleSpriteSet->clear();
		delete candleSpriteSet;
		candleSpriteSet = nullptr;
	}

	delete[] candleLightRecords;
	candleLightRecords = nullptr;
	delete[] candleSpriteRecords;
	candleSpriteRecords = nullptr;

	if (savedStateEntities) {
		savedStateEntities->clear();
		delete savedStateEntities;
		savedStateEntities = nullptr;
	}

	if (unk2400) {
		unk2400->clear();
		delete unk2400;
		unk2400 = nullptr;
	}

	if (unk2404) {
		unk2404->clear();
		delete unk2404;
		unk2404 = nullptr;
	}

	if (otherEntities) {
		otherEntities->clear();
		delete otherEntities;
		otherEntities = nullptr;
	}

	if (specialEntitySet) {
		specialEntitySet->clear();
		delete specialEntitySet;
		specialEntitySet = nullptr;
	}

	startupCode.clear();
	runtimeCode.clear();
	beginTimeCode.clear();
	cutPlayCode.clear();

	for (int i = 0; i < kShortcutCount; ++i) {
		shortcutCode[i].clear();
	}

	if (progressBarImage) {
		delete progressBarImage;
		progressBarImage = nullptr;
	}

	if (showImage) {
		delete showImage;
		showImage = nullptr;
	}

	if (cdWarningImage) {
		delete cdWarningImage;
		cdWarningImage = nullptr;
	}

	cameraChangedFlag = 1;
	disableChangeOfWeapon = 0;
	cameraModeBeforeDialog = 0;

	return 0;
}

Room *World::findRoom(const char *name) {
	return static_cast<Room *>(rooms.find(name));
}

int World::enterRoomByName(const char *name, int showOnly) {
	Room *room = findRoom(name);

	return enterRoom(room, showOnly);
}

int World::enterRoom(Room *room, int showOnly) {
	ZeroComicoEngine *engine = g_engine;

	if (!room) {
		warning("World::enterRoom(): the room does not exist");

		return 0;
	}

	engine->lucifer->setTimeScale(0.0f);

	if (!showOnly) {
		scene->resetTransient();
	}

	engine->interfaceSpan->showPanelSprites(0);
	engine->interfaceSpan->showIconSprites(0);

	if (specialEntitySet && specialEntitySet->liveCount) {
		scene->showSet(specialEntitySet);
	}

	scene->showSet(room->backgroundSet);
	scene->showSet(room->objectSet);

	if (otherEntities && otherEntities->liveCount) {
		otherEntities->beginIterate(0, nullptr);

		for (Entity *entity = otherEntities->next(); entity; entity = otherEntities->next()) {
			scene->show(entity, 1);
		}
	}

	for (Character *character = static_cast<Character *>(characters.first); character; character = static_cast<Character *>(character->next)) {
		character->inMainRoomZone = 0;

		if (character->room == room && (character->flags & 4) != 0) {
			scene->show(character->entity, 1);
		}
	}

	if (showOnly) {
		engine->lucifer->setTimeScale(engine->gameTick->ticksPerSecond);

		return 1;
	}

	if (pendingCameraBody) {
		currentRoom->cameraEntity = pendingCameraBody;
		pendingCameraBody = nullptr;
	}

	currentRoom = room;

	if (room->spotCameraEntity && (room->flags & Room::kSpotCameraPlaced) == 0) {
		Vec3 position;
		Vec3 raised;

		room->spotCameraEntity->playAnim(0, 0);
		room->spotCameraEntity->getVector(&position, 0);
		raised = position;
		raised.y = engine->metersToUnits(0.1f) + position.y;
		room->spotCamera.setPositions(raised.x, raised.y, raised.z);
		room->flags |= Room::kSpotCameraPlaced;
	}

	cameraChangedFlag = 1;

	if (currentRoom->backgroundSet && currentRoom->backgroundSet->liveCount) {
		EntitySet *background = currentRoom->backgroundSet;

		background->beginIterate(0, nullptr);

		for (Entity *entity = background->next(); entity; entity = background->next()) {
			if (!TokenReader::matchWildcardLower("*_lit_shd*", entity->getName())) {
				entity->setFlag(0x20000, 0);
			}
		}
	}

	engine->audioManager->currentEnvSoundSet = nullptr;
	currentRoom->soundSet.activate();
	pendingCameraBody = room->cameraEntity;
	currentRoom->code.run();
	engine->lucifer->setTimeScale(engine->gameTick->ticksPerSecond);

	return 1;
}

int World::updateNavigatorCamera(int reset) {
	uint8 *keyState = g_engine->keyInput->keyState;
	int result = 0;

	if (reset) {
		navigatorCameraMoveC = 0.0f;
		navigatorCameraMoveB = 0.0f;
		navigatorCameraMoveA = 0.0f;

		return 0;
	}

	if ((keyState[15] & 0x80) != 0) {
		if ((keyState[16] & 0x80) != 0) {
			navigatorCameraMoveA = 1.0f;
		}

		if ((keyState[30] & 0x80) != 0) {
			navigatorCameraMoveA = -1.0f;
		}

		if ((keyState[17] & 0x80) != 0) {
			navigatorCameraMoveB = (float)((double)navigatorCameraMoveB + 1.0);
		}

		if ((keyState[18] & 0x80) != 0) {
			navigatorCameraMoveB = (float)((double)navigatorCameraMoveB - 1.0);
		}

		if ((keyState[34] & 0x80) != 0) {
			navigatorYaw = (float)((double)navigatorSpeed / 10.0 + (double)navigatorYaw);
		}

		if ((keyState[35] & 0x80) != 0) {
			navigatorYaw = (float)((double)navigatorYaw - (double)navigatorSpeed / 10.0);
		}

		if ((keyState[22] & 0x80) != 0) {
			navigatorPitch = (float)((double)navigatorSpeed / 10.0 + (double)navigatorPitch);
		}

		if ((keyState[36] & 0x80) != 0) {
			navigatorPitch = (float)((double)navigatorPitch - (double)navigatorSpeed / 10.0);
		}

		if ((keyState[208] & 0x80) != 0) {
			navigatorPitch = (float)((double)navigatorPitch + 5.0);
		}

		if ((keyState[200] & 0x80) != 0) {
			navigatorPitch = (float)((double)navigatorPitch - 5.0);
		}

		if ((keyState[203] & 0x80) != 0) {
			navigatorYaw = (float)((double)navigatorYaw - 5.0);
		}

		if ((keyState[205] & 0x80) != 0) {
			navigatorYaw = (float)((double)navigatorYaw + 5.0);
		}

		if ((keyState[201] & 0x80) != 0) {
			navigatorSpeed = (float)((double)navigatorSpeed + (double)navigatorStep);
		}

		if ((keyState[209] & 0x80) != 0) {
			navigatorSpeed = (float)((double)navigatorSpeed - (double)navigatorStep);
		}
	}

	int pressedKeys = 0;

	for (int i = 0; i < 256; ++i) {
		if (i != 15) {
			pressedKeys += keyState[i] & 0x80;
		}
	}

	if (!pressedKeys) {
		navigatorCameraMoveA = 0.0f;
		navigatorCameraMoveB = 0.0f;
	}

	if ((double)navigatorPitch > 80.0) {
		navigatorPitch = 80.0f;
	}

	if ((double)navigatorPitch < -80.0) {
		navigatorPitch = -80.0f;
	}

	Vec3 forward(0.0f, 0.0f, -1000.0f);
	Vec3 rotatedForward;
	Matrix3 rotation;
	float yawRadians = (float)((double)navigatorYaw * kPi / 180.0);
	float pitchRadians = (float)((double)navigatorPitch * kPi / 180.0);

	rotation.fromEuler(pitchRadians, yawRadians, 0.0f);
	rotation.transform(&rotatedForward, &forward);
	forward = rotatedForward;

	Vec3 position;
	Vec3 target;
	Vec3 direction;
	Vec3 step;

	navigatorCamera->getVector(&position, 0);
	Vec3::add(&target, &position, &forward);
	navigatorCamera->setVector(&target, 1);
	Vec3::subtract(&direction, &target, &position);
	Vec3::normalize(&step, &direction);

	float distance = navigatorCameraMoveA * navigatorSpeed;

	Vec3::scale(&step, &step, distance);
	position.addAssign(&step);
	target.addAssign(&step);
	Vec3::normalize(&step, &direction);
	distance = -navigatorCameraMoveB * navigatorSpeed;
	Vec3::scale(&step, &step, distance);
	position.addAssign(&step);
	target.addAssign(&step);
	navigatorCamera->setVector(&position, 0);
	navigatorCamera->setVector(&target, 1);
	result = keyState[15] & 0x80;

	if (result) {
		memset(keyState, 0, 256);
	}

	return result;
}

int World::updateAroundCamera(int reset) {
	uint8 *keyState = g_engine->keyInput->keyState;
	float yawInput = 0.0f;
	int result = 0;

	if (reset) {
		aroundCameraMoveB = 0.0f;
		aroundCameraMoveA = 0.0f;

		return 0;
	}

	Vec3 characterPosition;

	mainCharacter->entity->getVector(&characterPosition, 0);
	aroundCamera->setVector(&characterPosition, 1);

	if ((keyState[15] & 0x80) != 0) {
		if ((keyState[16] & 0x80) != 0) {
			aroundCameraMoveA = 1.0f;
		}

		if ((keyState[30] & 0x80) != 0) {
			aroundCameraMoveA = -1.0f;
		}

		if ((keyState[17] & 0x80) != 0) {
			aroundCameraMoveB = (float)((double)aroundCameraMoveB + 1.0);
		}

		if ((keyState[31] & 0x80) != 0) {
			aroundCameraMoveB = (float)((double)aroundCameraMoveB - 1.0);
		}

		if ((keyState[201] & 0x80) != 0) {
			aroundDistance = (float)((double)aroundDistance + 0.2);
		}

		if ((keyState[209] & 0x80) != 0) {
			aroundDistance = (float)((double)aroundDistance - 0.2);
		}

		if ((keyState[19] & 0x80) != 0) {
			Vec3 target;
			Vec3 position;

			aroundCamera->getVector(&target, 1);
			aroundCamera->getVector(&position, 0);
			position.y = target.y;
			aroundCamera->setVector(&position, 0);
			aroundCameraYawDegrees = 0.0f;
			aroundCameraRadialInput = 0.0f;
		}

		if ((keyState[34] & 0x80) != 0) {
			yawInput = (float)((double)aroundDistance / 50.0);
		}

		if ((keyState[35] & 0x80) != 0) {
			yawInput = (float)(-(double)aroundDistance / 50.0);
		}

		if ((keyState[208] & 0x80) != 0) {
			aroundCameraRadialInput = 1.0f;
		}

		if ((keyState[200] & 0x80) != 0) {
			aroundCameraRadialInput = -1.0f;
		}

		if ((keyState[203] & 0x80) != 0) {
			yawInput = (float)((double)aroundDistance / 5.0);
		}

		if ((keyState[205] & 0x80) != 0) {
			yawInput = (float)(-(double)aroundDistance / 5.0);
		}
	}

	if ((keyState[208] & 0x80) == 0 && (keyState[200] & 0x80) == 0 && (keyState[203] & 0x80) == 0 && (keyState[205] & 0x80) == 0) {
		aroundCameraRadialInput = 0.0f;
	}

	int pressedKeys = 0;

	for (int i = 0; i < 256; ++i) {
		if (i != 15) {
			pressedKeys += keyState[i] & 0x80;
		}
	}

	if (!pressedKeys) {
		aroundCameraMoveA = 0.0f;
		aroundCameraMoveB = 0.0f;
	}

	Vec3 up(0.0f, 1.0f, 0.0f);

	aroundCameraYawDegrees = yawInput;

	Vec3 position;
	Vec3 target;
	Vec3 step;
	Vec3 scaled;

	aroundCamera->getVector(&position, 0);
	aroundCamera->getVector(&target, 1);
	Vec3::scale(&scaled, &up, aroundCameraMoveA);
	Vec3::scale(&step, &scaled, aroundDistance);
	position.addAssign(&step);
	Vec3::scale(&scaled, &up, aroundCameraMoveB);
	Vec3::scale(&step, &scaled, aroundDistance);
	target.addAssign(&step);

	Vec3 offset;
	Vec3 rotatedOffset;
	Matrix3 rotation;
	float yawRadians = (float)((double)aroundCameraYawDegrees * kPi / 180.0);

	Vec3::subtract(&offset, &position, &target);
	rotation.fromEuler(0.0f, yawRadians, 0.0f);
	rotation.transform(&rotatedOffset, &offset);
	offset = rotatedOffset;
	Vec3::add(&position, &target, &offset);

	float radial = aroundCameraRadialInput * aroundDistance;
	Vec3 direction;

	Vec3::subtract(&direction, &position, &target);
	Vec3::normalize(&offset, &direction);
	Vec3::scale(&step, &offset, radial);
	position.addAssign(&step);
	aroundCamera->setVector(&position, 0);
	aroundCamera->setVector(&target, 1);
	result = keyState[15] & 0x80;

	if (result) {
		memset(keyState, 0, 256);
	}

	return result;
}

Entity *World::applyCameraMode(int mode) {
	switch (mode) {
	case 0:
		currentCameraEntity = currentRoom->cameraEntity;
		break;

	case 1:
		currentCameraEntity = firstPersonCamera;
		break;

	case 2:
		currentCameraEntity = currentRoom->spotCameraEntity;
		break;

	case 4:
		currentCameraEntity = topCamera;
		break;

	case 5:
		currentCameraEntity = navigatorCamera;
		break;

	case 6:
		currentCameraEntity = aroundCamera;
		break;

	case 7:
		currentCameraEntity = flyCamera;
		break;

	default:
		return currentCameraEntity;
	}

	scene->setCamera(currentCameraEntity, kCameraFieldOfView);

	return currentCameraEntity;
}

int World::updateCamera(Character *character, int mode) {
	ZeroComicoEngine *engine = g_engine;
	uint8 *keyState = engine->keyInput->keyState;
	KeyAction *keyActions = engine->keyInput->actions;
	CameraSystem *cameraSystem = engine->cameraSystem;
	Vec3 eye;
	Vec3 forward;

	mainCharacter = character;

	if (character->animSet && character->animSet->lookAtName[0]) {
		if (!character->animSet->entity->queryState(4)) {
			character->animSet->entity->setChildFlags(character->animSet->lookAtName, 4, 0);
		}

		character->animSet->entity->setChildFlags(character->animSet->lookAtName, 256, 0);
	}

	if (mode < 0) {
		if (currentCameraModeArg == 2) {
			applyCameraMode(currentCameraMode);
			currentCameraModeArg = 3;
		}

		if (currentCameraModeArg == 1) {
			currentCameraModeArg = 2;

			return 1;
		}
	} else {
		if (currentCameraMode != mode) {
			applyCameraMode(mode);
		}

		currentCameraMode = mode;
	}

	switch (currentCameraMode) {
	case 0:
		if (pendingCameraBody) {
			currentCameraEntity = pendingCameraBody;
			currentRoom->cameraEntity = currentCameraEntity;
			pendingCameraBody = nullptr;
		} else {
			currentCameraEntity = currentRoom->cameraEntity;
		}

		if (!engine->fixCameraEnabled) {
			currentCameraEntity->setVector(&character->tickStartPosition, 1);
		}

		break;

	case 1: {
		bool hasLookAt = character->animSet && character->animSet->lookAtName[0];
		Vec3 scaleVector;
		Vec3 scaled;
		Vec3 moved;

		if (hasLookAt) {
			character->entity->getChildVector(character->animSet->lookAtName, &eye);
		} else {
			character->entity->getVector(&eye, 0);
		}

		character->entity->getForwardVector(&forward);
		character->entity->getPosition(&scaleVector);

		if (!hasLookAt) {
			float meters = scaleVector.y * mainCharacter->cameraFactor;
			double units = engine->metersToUnits(meters);

			eye.y = (float)(units + (double)eye.y);
		}

		float distance = engine->metersToUnits(0.125f);

		Vec3::scale(&scaled, &forward, distance);
		Vec3::add(&moved, &eye, &scaled);
		eye = moved;
		firstPersonCamera->setVector(&eye, 0);
		Vec3::scale(&scaled, &forward, 40.0f);
		Vec3::add(&moved, &eye, &scaled);
		eye = moved;

		if ((keyState[keyActions[2].scanCode] & 0x80) != 0) {
			firstPersonPitchOffset = (float)((double)firstPersonPitchOffset + 2.0);

			if ((double)firstPersonPitchOffset > 55.0) {
				firstPersonPitchOffset = 55.0f;
			}
		}

		if ((keyState[keyActions[3].scanCode] & 0x80) != 0) {
			firstPersonPitchOffset = (float)((double)firstPersonPitchOffset - 2.0);

			if ((double)firstPersonPitchOffset < -150.0) {
				firstPersonPitchOffset = -150.0f;
			}
		}

		if ((keyState[keyActions[4].scanCode] & 0x80) != 0) {
			firstPersonPitchOffset = 0.0f;
		}

		eye.y = eye.y + firstPersonPitchOffset;
		firstPersonCamera->setVector(&eye, 1);
		currentCameraEntity = firstPersonCamera;

		if (character->animSet && character->animSet->lookAtName[0]) {
			character->entity->setChildFlags(character->animSet->lookAtName, 4, 1);
			character->entity->setChildFlags(character->animSet->lookAtName, 256, 1);
		}

		break;
	}

	case 2: {
		Vec3 behind;
		Vec3 focus;
		Vec3 unusedForward;
		Vec3 offset;
		Matrix3 orientation;
		Matrix3 pitchRotation;
		Vec3 backward(0.0f, 0.0f, engine->spotCameraDistance);
		Vec3 difference;
		Vec3 scaled;
		Vec3 moved;
		Vec3 outward;
		float height = (float)((double)engine->spotCameraHeight + (double)character->snapshotPosition.y);

		character->entity->getForwardVector(&unusedForward);
		focus = character->lastGoodPosition;
		focus.y = height;
		character->entity->getMatrix(&orientation);

		if ((keyState[keyActions[2].scanCode] & 0x80) != 0) {
			spotCameraPitch = (float)((double)spotCameraPitch + 0.05235987755982988);
		}

		if ((keyState[keyActions[3].scanCode] & 0x80) != 0) {
			spotCameraPitch = (float)((double)spotCameraPitch - 0.05235987755982988);
		}

		if ((keyState[keyActions[4].scanCode] & 0x80) != 0) {
			spotCameraPitch = 0.0f;
		}

		pitchRotation.fromEuler(0.0f, spotCameraPitch, 0.0f);
		orientation.multiply(&orientation, &pitchRotation);
		orientation.transform(&offset, &backward);
		Vec3::add(&behind, &focus, &offset);

		PathGraph *spotMap = &currentRoom->spotCamera.pathGraph;
		RoomShape *outline = spotMap->getOutline();

		if (outline->outline.size()) {
			Vec3 candidate;

			if (PathGraph::containsPoint(spotMap, focus)) {
				currentRoom->spotCamera.computeClippedMove(&candidate, behind.x, behind.y, behind.z, focus.x, focus.y, focus.z);

				Point2 segmentStart(focus.x, focus.z);
				Point2 segmentEnd(behind.x, behind.z);
				Segment2 movement(&segmentStart, &segmentEnd);

				movement.computeNormal();

				for (Portal *portal = static_cast<Portal *>(currentRoom->portals.first); portal; portal = static_cast<Portal *>(portal->next)) {
					Point2 portalStart(portal->pointA.x, portal->pointA.z);
					Point2 portalEnd(portal->pointB.x, portal->pointB.z);
					Segment2 portalLine(&portalStart, &portalEnd);

					portalLine.computeNormal();

					int crossing = movement.classifySegment(&portalLine, kWalkEpsilon);

					if (crossing == 2) {
						int unusedParallel;
						double along = movement.intersectParam(&portalLine, &unusedParallel, nullptr, kWalkEpsilon);

						if (along >= 0.0 && along <= 1.0) {
							Point2 hit;
							Vec3 hitPosition;

							movement.pointAt(&hit, along);
							hitPosition.x = (float)hit.x;
							hitPosition.y = focus.y;
							hitPosition.z = (float)hit.y;

							float hitDistance = Vec3::distance(&focus, &hitPosition);

							if ((double)Vec3::distance(&focus, &candidate) > (double)hitDistance) {
								Room *targetRoom = static_cast<Room *>(rooms.find(portal->targetRoomName));

								if (!targetRoom) {
									warning("World::updateCamera(): portal %s leads to the unknown room %s", portal->name, portal->targetRoomName);
								} else {
									targetRoom->spotCamera.computeClippedMove(&candidate, behind.x, behind.y, behind.z, focus.x, focus.y, focus.z);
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

		focus.y = height;
		behind.y = height;
		Vec3::subtract(&difference, &behind, &focus);

		float ratio = 0.0f;

		if (engine->spotCameraDistance == 0.0f) {
			warning("World::updateCamera(): the spot camera distance is zero");
		} else {
			float length = (float)Vec3::length(&difference);

			ratio = (float)((double)length / (double)engine->spotCameraDistance);
		}

		behind.y = (float)((1.0 - (double)ratio) * (double)engine->spotCameraArg2 + (double)behind.y);
		focus.y = (float)((1.0 - (double)ratio) * (double)engine->spotCameraArg2 / 2.0 + (double)focus.y);

		if (!cameraSystem->spotCameraPreviousValid) {
			cameraSystem->spotCameraPreviousValid = true;
			cameraSystem->spotCameraPreviousPosition = behind;
			cameraSystem->spotCameraDesiredPosition = behind;
		}

		if (cameraChangedFlag) {
			cameraChangedFlag = 0;
		} else if (!cameraSystem->spotCameraPreviousPosition.equals(&behind.x)) {
			Vec3 step;

			cameraSystem->spotCameraDesiredPosition = behind;
			Vec3::subtract(&step, &cameraSystem->spotCameraDesiredPosition, &cameraSystem->spotCameraPreviousPosition);

			if (engine->spotCameraArg5 == 0.0f) {
				warning("World::updateCamera(): the spot camera smoothing divisor is zero");
			} else {
				step.divideAssign(engine->spotCameraArg5);
			}

			Vec3::add(&moved, &cameraSystem->spotCameraPreviousPosition, &step);
			behind = moved;
		}

		cameraSystem->spotCameraPreviousPosition = behind;
		Vec3::subtract(&outward, &focus, &behind);
		outward.y = 0.0f;
		Vec3::normalize(&outward, &outward);
		Vec3::scale(&scaled, &outward, engine->spotCameraArg4);
		Vec3::subtract(&moved, &behind, &scaled);
		behind = moved;
		currentRoom->spotCameraEntity->setVector(&behind, 0);

		float lookAhead = engine->metersToUnits(1.5f);

		Vec3::scale(&scaled, &outward, lookAhead);
		Vec3::add(&moved, &focus, &scaled);
		focus = moved;
		currentRoom->spotCameraEntity->setVector(&focus, 1);
		currentCameraEntity = currentRoom->spotCameraEntity;

		break;
	}

	case 4: {
		Vec3 scaled;
		Vec3 moved;

		character->entity->getVector(&eye, 0);
		character->entity->getForwardVector(&forward);
		eye.y = (float)((double)engine->metersToUnits(engine->topCameraHeight) + (double)eye.y);
		topCamera->setVector(&eye, 0);
		Vec3::scale(&scaled, &forward, 0.0099999998f);
		Vec3::add(&moved, &eye, &scaled);
		eye = moved;

		if ((keyState[201] & 0x80) != 0) {
			engine->topCameraHeight = (float)((double)engine->topCameraHeight + 0.5);
		}

		if ((keyState[209] & 0x80) != 0) {
			engine->topCameraHeight = (float)((double)engine->topCameraHeight - 0.5);
		}

		eye.y = (float)((double)eye.y - 10.0);
		topCamera->setVector(&eye, 1);
		currentCameraEntity = topCamera;

		break;
	}

	case 5:
		updateNavigatorCamera(0);
		currentCameraEntity = navigatorCamera;
		break;

	case 6:
		updateAroundCamera(0);
		currentCameraEntity = aroundCamera;
		break;

	case 7: {
		Vec3 position;
		Vec3 offset(0.0f, 0.0f, 0.0099999998f);
		Vec3 axis(1.0f, 0.0f, 0.0f);
		Vec3 moved;

		position.x = engine->topCameraPosition.x;
		position.z = engine->topCameraPosition.z;
		position.y = engine->metersToUnits(engine->topCameraHeight);
		flyCamera->setVector(&position, 0);
		Vec3::add(&moved, &position, &offset);
		position = moved;

		if ((keyState[201] & 0x80) != 0) {
			engine->topCameraHeight = (float)((double)engine->topCameraHeight + 0.5);
		}

		if ((keyState[209] & 0x80) != 0) {
			engine->topCameraHeight = (float)((double)engine->topCameraHeight - 0.5);
		}

		if ((keyState[72] & 0x80) != 0) {
			engine->topCameraPosition.x = (float)((double)engine->topCameraPosition.x + 5.0);
		}

		if ((keyState[80] & 0x80) != 0) {
			engine->topCameraPosition.x = (float)((double)engine->topCameraPosition.x - 5.0);
		}

		if ((keyState[75] & 0x80) != 0) {
			engine->topCameraPosition.z = (float)((double)engine->topCameraPosition.z + 5.0);
		}

		if ((keyState[77] & 0x80) != 0) {
			engine->topCameraPosition.z = (float)((double)engine->topCameraPosition.z - 5.0);
		}

		position.y = (float)((double)position.y - 10.0);
		flyCamera->rotateByVector(3, &axis, 0.0f);
		flyCamera->setVector(&position, 1);
		currentCameraEntity = flyCamera;

		break;
	}

	default:
		break;
	}

	scene->setCamera(currentCameraEntity, kCameraFieldOfView);

	return 1;
}

int World::runFrameScripts() {
	ZeroComicoEngine *engine = g_engine;
	uint8 *keyState = engine->keyInput->keyState;
	char script[2048];

	for (Character *character = static_cast<Character *>(characters.first); character; character = static_cast<Character *>(character->next)) {
		if (character->currentDialog) {
			engine->creditsHold = 1;
			character->currentDialog = character->runDialog(this);

			if (!character->currentDialog && !character->noCameraReset && dialogCameraFirst) {
				if (cameraModeBeforeDialog) {
					if (cameraModeBeforeDialog == 1) {
						updateCamera(mainCharacter, 1);
					}

					if (cameraModeBeforeDialog == 2) {
						cameraChangedFlag = 1;
						updateCamera(mainCharacter, 2);
					}
				} else {
					if (pendingCameraBody) {
						currentCameraEntity = pendingCameraBody;
						pendingCameraBody = nullptr;
						scene->setCamera(nullptr, kCameraFieldOfView);
					} else {
						currentCameraEntity = currentRoom->cameraEntity;
						scene->setCamera(currentRoom->cameraEntity, kCameraFieldOfView);
					}

					updateCamera(mainCharacter, 0);
				}
			}
		}

		character->say(nullptr, 0, 0, 0);
	}

	engine->debugLog->drawFrameOverlay();

	if (debugLine1[0]) {
		engine->textOverlay->drawText(5.0f, 80.0f, kDebugLineColor, "%s", debugLine1);
	}

	if (debugLine2[0]) {
		engine->textOverlay->drawText(5.0f, 85.0f, kDebugLineColor, "%s", debugLine2);
	}

	if (debugLine3[0]) {
		engine->textOverlay->drawText(5.0f, 90.0f, kDebugLineColor, "%s", debugLine3);
	}

	if (engine->statusMessageFrames) {
		engine->textOverlay->drawText(25.0f, 50.0f, kStatusMessageColor, "%s", engine->statusMessage);
	}

	if (engine->keyInput->consoleActive) {
		engine->console.drawLine();
	}

	if (engine->secondConsoleActive) {
		engine->debugConsole.drawLine();
	}

	if (!mainCharacter->interfaceObject || !mainCharacter->interfaceObject->isOpen) {
		if (mpCodePending && !engine->loadState) {
			if (menuInterface && menuInterface->startUpCode.first) {
				menuInterface->startUpCode.run();
			}

			runtimeCode.run();
			engine->mpCode.clear();

			if (engine->nextMpCodeText[0]) {
				TextStream stream(engine->textContext);

				stream.openMemory(engine->nextMpCodeText, -1);

				if (engine->mpCode.compile(&stream, this, nullptr, "end", 3)) {
					if (engine->scriptEngine->resolvePendingScripts(this)) {
						engine->mpCode.run();
					} else {
						engine->debugLog->showMessage("Error Post Compiling Scripts");
					}
				}
			}

			engine->nextMpCodeText[0] = 0;
			mpCodePending = 0;
		}

		if (engine->loadState == 3) {
			engine->loadState = 0;
			engine->nextMpCodeText[0] = 0;
			mpCodePending = 0;
		}

		if (cutPlayPending && !engine->scriptEngine->executReserved) {
			if (engine->cutList->list.find(cutPlayName)) {
				snprintf(script, sizeof(script), "reserve_execut begin_thread \n play_cut %s \n wait_cut %s\n free_execut \n end_thread \n end", cutPlayName, cutPlayName);
				cutPlayCode.clear();

				TextStream stream(engine->textContext);

				stream.openMemory(script, -1);

				if (cutPlayCode.compile(&stream, this, nullptr, "end", 3)) {
					if (engine->scriptEngine->resolvePendingScripts(this)) {
						cutPlayCode.run();
					} else {
						engine->debugLog->showMessage("Error Post Compiling Scripts");
					}
				}
			}

			cutPlayPending = 0;
		}

		for (int i = 0; i < kShortcutCount; ++i) {
			if (!shortcutKeyDown[i] && (keyState[shortcutKeys[i]] & 0x80) != 0) {
				shortcutCode[i].run();
			}

			shortcutKeyDown[i] = keyState[shortcutKeys[i]] & 0x80;
		}

		if ((!mainCharacter->interfaceObject || !mainCharacter->interfaceObject->isOpen) && (!menuInterface || !menuInterface->isOpen)) {
			engine->scriptEngine->runRenderThreads();
		}
	}

	return 1;
}

int World::runInitialScripts() {
	for (Character *character = static_cast<Character *>(characters.first); character; character = static_cast<Character *>(character->next)) {
		if (character == mainCharacter) {
			Vec3 position;

			character->entity->getVector(&position, 0);
			position.y = 206.1889f;
			character->entity->setVector(&position, 0);
			character->position = position;
			character->snapshotPosition = position;
			character->lastGoodPosition = position;
			character->tickStartPosition = position;
		}

		if (character->initializeCode.first) {
			while (character->initializeCode.run()) {
			}
		}
	}

	beginTimeCode.run();
	scene->entities.beginIterate(0, nullptr);

	for (Entity *entity = scene->entities.next(); entity; entity = scene->entities.next()) {
		entity->playAnim(0, 1);
	}

	return 1;
}

int World::loadImageData(const char *prefix, char *name) {
	char path[2048];
	GameImage *image;

	snprintf(path, sizeof(path), "%s%s", prefix, name);
	image = static_cast<GameImage *>(images.find(name));

	if (image) {
		image->release();
	} else {
		image = new GameImage();
		images.append(image, name);
	}

	return image->load(path);
}

int World::selectInterface(char *name) {
	NamedNode *image = images.find(name);

	if (image) {
		shownFixedImage = static_cast<GameImage *>(image);
	}

	return 1;
}

int World::clearInterfaceSelection() {
	shownFixedImage = nullptr;

	return 1;
}

int World::loadSceneFile(const char *directory, const char *fileName) {
	char path[2048];

	if (!scene) {
		return 1;
	}

	if (!g_engine->allInRoot) {
		snprintf(path, sizeof(path), "%s/%s/%s", g_engine->gamePath, g_engine->mainplaceName, directory);
		g_engine->lucifer->setDataRoot(path);
	}

	if (g_engine->verboseParsing) {
		g_engine->debugLog->logError("Dir : %s file: %s", g_engine->lucifer->api->paths.getCurrentDirectory(), fileName);
	}

	return scene->loadData(fileName, (char)g_engine->skipSceneLoad) != 0;
}

int World::createLabialMaterials() {
	E3d::PathTools *paths = &g_engine->lucifer->api->paths;
	char script[2048];
	int result = 0;

	scene->runScript("NoOverride", 0);

	for (int i = 0; i < labialInfoCount; ++i) {
		LabialInfo *record = &labialInfo[i];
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
		result = scene->runScript(script, 0);
	}

	return result;
}

int World::bindInterfaceSpans() {
	ZeroComicoEngine *engine = g_engine;
	char name[256];

	for (int i = 0; i < labialInfoCount; ++i) {
		LabialInfo *record = &labialInfo[i];
		Character *character = static_cast<Character *>(characters.find(record->characterName));

		if (!character) {
			continue;
		}

		AnimSet *animSet = static_cast<AnimSet *>(character->animSets.first);

		if (record->animSetName[0]) {
			animSet = static_cast<AnimSet *>(character->animSets.find(record->animSetName));
		}

		if (animSet) {
			animSet->labialInfo = record;
			animSet->faceLayer = scene->getLayer(record->materialName, 8, nullptr);

			if (!animSet->faceLayer) {
				engine->debugLog->fatalError("Can't find material %s in subtextures", record->materialName);
			}

			for (int j = 0; j < kSequenceSlots; ++j) {
				if (!character->faceSequences[j]) {
					int slot = record->sequenceOffset + j;

					if (slot < kSequenceSlots) {
						character->faceSequences[j] = defaultLabialSequence[slot];
					} else if (slot < 2 * kSequenceSlots) {
						character->faceSequences[j] = defaultMorphSequence[slot - kSequenceSlots];
					} else {
						warning("World::bindInterfaceSpans(): the default sequence index %d is out of range", slot);
					}
				}
			}

			character->faceSequence = character->faceSequences[0];
		}
	}

	for (int i = 0; i < morphInfoCount; ++i) {
		MorphInfo *record = &morphInfo[i];
		Character *character = static_cast<Character *>(characters.find(record->characterName));

		if (!character) {
			continue;
		}

		AnimSet *animSet = static_cast<AnimSet *>(character->animSets.find(record->animSetName));

		if (animSet) {
			record->firstPayload = animSet->entity->getChildPayload(record->childName);
			record->payloads[0] = record->firstPayload;

			for (int k = 1; k < record->payloadCount && k < kSequenceSlots; ++k) {
				snprintf(name, sizeof(name), "%s%02d", record->childName, k);
				record->payloads[k] = animSet->entity->getChildPayload(name);
			}

			animSet->morphInfo = record;

			for (int m = 0; m < kSequenceSlots; ++m) {
				if (!character->morphSequences[m]) {
					character->morphSequences[m] = defaultMorphSequence[m];
				}
			}

			character->morphSequence = character->morphSequences[0];
			character->morphDuration = record->duration;
			character->morphCountdown = 0;
		}
	}

	engine->interfaceSpan->bindPanelSprites();
	engine->interfaceSpan->bindIconSprites();

	return 1;
}

Character *World::findCharacter(const char *name) {
	if (name && scumm_stricmp(name, "MainChar") != 0) {
		return static_cast<Character *>(characters.find(name));
	}

	return mainCharacter;
}

int World::parseUniversal(const char *text, int fromMemory) {
	ZeroComicoEngine *engine = g_engine;
	DebugLog *debugLog = engine->debugLog;
	TextStream stream(engine->textContext);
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
		if (engine->verboseParsing) {
			debugLog->logError("osi:%s filename:%s basepath:%s", engine->lucifer->api->paths.getCurrentDirectory(), text, engine->gamePath);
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

		++engine->progressCounter;

		if (scumm_stricmp(token, "End.") == 0) {
			finished = true;
		} else if (scumm_stricmp(token, "Begin") == 0) {
		} else if (scumm_stricmp(token, "ShowImage:") == 0) {
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			if (!showImage) {
				showImage = new GameImage();

				if (!showImage->load(value)) {
					debugLog->logError("Error Loading image %s", value);
				}

				if (showImage) {
					engine->lucifer->beginFrame(0);
					showImage->blit(0);
					engine->lucifer->endFrame();
					engine->lucifer->beginFrame(0);
					showImage->blit(0);
					engine->lucifer->endFrame();
				}
			}
		} else if (scumm_stricmp(token, "CDWarningImage:") == 0) {
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			if (!cdWarningImage) {
				cdWarningImage = new GameImage();

				if (!cdWarningImage->load(value)) {
					debugLog->logError("Error Loading image %s", value);
				}
			}
		} else if (scumm_stricmp(token, "ProgressBar:") == 0) {
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			if (!progressBarImage) {
				progressBarImage = new GameImage();

				if (!progressBarImage->load(value)) {
					debugLog->logError("Error Loading image %s", value);
				}
			}

			engine->startProgressBar();
			stream.readInt(&engine->progressTotal, 0);
		} else if (scumm_stricmp(token, "DefaultTextTableSpeaker:") == 0) {
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Common::strlcpy(defaultTextTableSpeaker, value, sizeof(defaultTextTableSpeaker));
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

			if (!engine->textTableList.find(value)) {
				TextTable *table = new TextTable(value);

				table->load(&stream, speakerName);
				engine->textTableList.append(table, value);
			}
		} else if (scumm_stricmp(token, "FixCameraEnabled") == 0) {
			engine->fixCameraEnabled = 1;
		} else if (scumm_stricmp(token, "ShowInfo") == 0) {
			showInfo = 1;
		} else if (scumm_stricmp(token, "Fps:") == 0) {
			stream.readFloat(&engine->gameTick->ticksPerSecond, 0);
		} else if (scumm_stricmp(token, "image_data") == 0) {
			char prefix[2048];

			stream.getToken(value);

			if (engine->allInRoot) {
				prefix[0] = 0;
			} else {
				snprintf(prefix, sizeof(prefix), "%s/%s/%s/", engine->gamePath, engine->mainplaceName, value);
			}

			while (true) {
				result = stream.getToken(value);
				if (result < 0) {
					debugLog->logError("error nella room: %s", mainPlaceName);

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

			Common::strlcpy(mainPlaceName, value, sizeof(mainPlaceName));

			if (!scene) {
				scene = new Scene(value);

				for (uint i = 0; i < ARRAYSIZE(kMaterialScripts); ++i) {
					scene->runScript(kMaterialScripts[i], 0);
				}

				scene->runScript(" prefix ge_ ", 0);

				for (uint i = 0; i < ARRAYSIZE(kSceneCameras); ++i) {
					snprintf(path, sizeof(path), "camera %s_Cam {  FOV %s }", kSceneCameras[i].name, kSceneCameras[i].fieldOfView);
					scene->runScript(path, 0);
					snprintf(path, sizeof(path), "body %s_Cam {  object camera ge_%s_Cam NULL }", kSceneCameras[i].name, kSceneCameras[i].name);
					scene->runScript(path, 0);
				}

				setupShadowMaterials();
				snprintf(path, sizeof(path), "%s/pointer", engine->gamePath);
				engine->lucifer->setDataRoot(path);
				scene->runScript("bodies_are_relative", 0);
				scene->runScript("bodies_are_unlocked", 0);

				if (!scene->loadData("puntator", 0)) {
					return debugLog->logError("Error cant find puntator file");
				}

				ScriptArray *toggleArray = new ScriptArray("ge_toggle", 5);
				ScriptArray *genericArray = new ScriptArray("ge_Array", 10);
				ScriptVariable *escVariable = new ScriptVariable();

				escVariable->set("if_Esc", 0.0f);

				ScriptVariable *menuVariable = new ScriptVariable();

				menuVariable->set("if_MenuIface", 0.0f);

				ScriptVariable *shadowsVariable = new ScriptVariable();

				shadowsVariable->set("if_Shadows", (float)engine->shadowsType);

				ScriptVariable *volumeVariable = new ScriptVariable();

				volumeVariable->set("if_MusicVolume", (float)engine->musicVolumeSetting);

				ScriptVariable *detailVariable = new ScriptVariable();

				detailVariable->set("if_Shadows_Detail", (float)engine->shadowsQuality);

				ScriptVariable *antialiasingVariable = new ScriptVariable();

				antialiasingVariable->set("if_Antialiasing", (float)engine->antialiasSetting);
				arrays.append(toggleArray, nullptr);
				arrays.append(genericArray, nullptr);
				variables.append(escVariable, nullptr);
				variables.append(menuVariable, nullptr);
				variables.append(shadowsVariable, nullptr);
				variables.append(volumeVariable, nullptr);
				variables.append(detailVariable, nullptr);
				variables.append(antialiasingVariable, nullptr);
				engine->ifMenuIfaceVariable = static_cast<ScriptVariable *>(variables.find("if_MenuIface"));
				engine->ifEscVariable = static_cast<ScriptVariable *>(variables.find("if_Esc"));
			}
		} else if (scumm_stricmp(token, "ge_Character") == 0) {
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Character *character;

			if (scumm_stricmp(value, "MainChar") != 0) {
				character = static_cast<Character *>(characters.find(value));
			} else {
				character = mainCharacter;

				if (!character) {
					warning("World::parseUniversal(): ge_Character MainChar before the main character exists");

					return 0;
				}

				Common::strlcpy(value, mainCharacter->name, sizeof(value));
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

			if (!polygons.find(value)) {
				Polygon *polygon = new Polygon(value);

				if (!polygon->parse(&stream)) {
					return 0;
				}

				polygons.append(polygon, nullptr);
			}
		} else if (scumm_stricmp(token, "ge_Vector") == 0 || scumm_stricmp(token, "ge_Shape") == 0) {
			++engine->progressCounter;
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			if (!shapes.find(value)) {
				Shape *shape = new Shape(value);

				if (!shape->parse(&stream, 0)) {
					return 0;
				}

				shapes.append(shape, nullptr);

				if (shape->type == Shape::kTypePortal) {
					Shape::createReversedPortal(shape);
				}
			}
		} else if (scumm_stricmp(token, "StartPlace:") == 0) {
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Common::strlcpy(startPlaceName, value, sizeof(startPlaceName));

			if (stream.getToken(1, value) > 0) {
				startPlaceShape = static_cast<Shape *>(shapes.find(value));

				if (!startPlaceShape) {
					return debugLog->logError("ge_Shape StartPlace %s non trovato!!!", value);
				}

				Common::strlcpy(startPlaceEntityName, value, sizeof(startPlaceEntityName));
			}
		} else if (scumm_stricmp(token, "Move_Rec:") == 0) {
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Common::strlcpy(engine->moveRecFileName, value, sizeof(engine->moveRecFileName));
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Common::strlcpy(engine->moveRecCharacterName, value, sizeof(engine->moveRecCharacterName));
		} else if (scumm_stricmp(token, "engine3d:") == 0) {
			if (scene) {
				result = stream.getToken(value);
				if (result < 0) {
					return debugLog->logError("Errore nel parsing %d", result);
				}

				scene->runScript(value, 0);
			}
		} else if (scumm_stricmp(token, "LabialParams:") == 0) {
			for (int i = 0; i < 5; ++i) {
				stream.readInt(&labialParams[i], 0);
			}
		} else if (scumm_stricmp(token, "LabialInfo:") == 0 || scumm_stricmp(token, "LabialInfoAnimSet:") == 0 || scumm_stricmp(token, "LabialInfo_min:") == 0) {
			bool withAnimSet = scumm_stricmp(token, "LabialInfoAnimSet:") == 0;
			bool minimal = scumm_stricmp(token, "LabialInfo_min:") == 0;
			LabialInfo scratch;
			LabialInfo *record = &scratch;

			if (labialInfoCount < kMaxLabialInfo) {
				record = &labialInfo[labialInfoCount];
			} else {
				warning("World::parseUniversal(): more than %d labial records", (int)kMaxLabialInfo);
			}

			++labialInfoCount;
			memset(record, 0, sizeof(LabialInfo));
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
				record->params[0] = labialParams[0] / 2;
			} else {
				record->params[0] = labialParams[0];
			}

			record->params[1] = labialParams[1];
			record->params[2] = labialParams[2];
			record->params[3] = labialParams[3];
			record->params[4] = labialParams[4];
			record->sequenceOffset = minimal ? 3 : 0;
		} else if (scumm_stricmp(token, "MorphInfo:") == 0 || scumm_stricmp(token, "MorphInfo_CutSceneOnly:") == 0) {
			bool cutSceneOnly = scumm_stricmp(token, "MorphInfo_CutSceneOnly:") == 0;
			MorphInfo scratch;
			MorphInfo *record = &scratch;

			if (morphInfoCount < kMaxMorphInfo) {
				record = &morphInfo[morphInfoCount];
			} else {
				warning("World::parseUniversal(): more than %d morph records", (int)kMaxMorphInfo);
			}

			++morphInfoCount;
			memset(record, 0, sizeof(MorphInfo));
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
			engine->interfaceSpan->parsePanel(&stream);
		} else if (scumm_stricmp(token, "SpeechIcon:") == 0) {
			engine->interfaceSpan->parseIcon(&stream);
		} else if (scumm_stricmp(token, "initialize") == 0) {
			if (scene) {
				loadSceneFile("../mpx/extras", "layers.mat");
				createLabialMaterials();
				engine->interfaceSpan->createPanelSprites();
				engine->interfaceSpan->createIconSprites();

				if (!scene->load(0)) {
					debugLog->fatalError("Error Initializing Scripts");
				}

				engine->cutList->afterLoad(this);

				for (Shape *shape = static_cast<Shape *>(shapes.first); shape; shape = static_cast<Shape *>(shape->next)) {
					if (shape->type == Shape::kTypeEntity && !scene->findEntity(shape->name)) {
						scene->runScript("Bodies_are_relative Bodies_are_unlocked", 0);

						BodyHandle *body = scene->cloneBody("Pietro", shape->name);

						if (!body) {
							return debugLog->logError("Error Duplicating lgeom %s from Pietro", shape->name);
						}

						body->addToScene();

						Entity *entity = body->getEntity();

						entity->setVector(&shape->a, 0);
						entity->playAnim(0, 0);
					}
				}

				firstPersonCamera = scene->findEntity("ge_FirstPerson_Cam");
				spotCamera = scene->findEntity("ge_Spot_Cam");
				navigatorCamera = scene->findEntity("ge_Navigator_Cam");
				aroundCamera = scene->findEntity("ge_Around_Cam");
				topCamera = scene->findEntity("ge_Top_Cam");
				flyCamera = scene->findEntity("ge_Fly_Cam");
				dialogCameraEntity = scene->findEntity("ge_Dialog_Cam");
			}
		} else if (scumm_stricmp(token, "sample_data") == 0) {
			char directory[2048];

			memset(directory, 0, sizeof(directory));
			stream.getToken(directory);

			while (true) {
				result = stream.getToken(value);
				if (result < 0) {
					debugLog->logError("error nella room: %s", mainPlaceName);

					break;
				}

				if (scumm_stricmp(value, "}") == 0) {
					break;
				}

				if (scumm_stricmp(value, "{") != 0) {
					engine->audioManager->loadSample(value, directory, 0);
				}
			}
		} else if (scumm_stricmp(token, "static_data") == 0) {
			if (scene) {
				scene->runScript("bodies_are_absolute", 0);

				if (engine->verboseParsing) {
					debugLog->logError("000");
				}

				scene->runScript("bodies_are_locked", 0);

				if (engine->verboseParsing) {
					debugLog->logError("111");
				}

				while (true) {
					result = stream.getToken(value);
					if (result < 0) {
						debugLog->logError("error nella room: %s", mainPlaceName);

						break;
					}

					if (scumm_stricmp(value, "}") == 0) {
						break;
					}

					if (scumm_stricmp(value, "{") != 0) {
						if (engine->verboseParsing) {
							debugLog->logError("file: %s", value);
						}

						if (!scene->loadData(value, (char)engine->skipSceneLoad)) {
							return 0;
						}
					}
				}

				staticSeen = true;

				if (dynamicSeen) {
					if (!scene->load(0)) {
						return 0;
					}
				}
			}
		} else if (scumm_stricmp(token, "dinamic_data") == 0) {
			if (scene) {
				scene->runScript("bodies_are_relative", 0);
				scene->runScript("bodies_are_unlocked", 0);

				while (true) {
					result = stream.getToken(value);
					if (result < 0) {
						debugLog->logError("error nella room: %s", mainPlaceName);

						break;
					}

					if (scumm_stricmp(value, "}") == 0) {
						break;
					}

					if (scumm_stricmp(value, "{") != 0 && !scene->loadData(value, (char)engine->skipSceneLoad)) {
						return 0;
					}
				}

				dynamicSeen = true;

				if (staticSeen) {
					if (!scene->load(0)) {
						return 0;
					}
				}
			}
		} else if (scumm_stricmp(token, "setpath:") == 0) {
			stream.getToken(value);
			engine->lucifer->setDataRoot(value);
		} else if (scumm_stricmp(token, "message:") == 0) {
			stream.getToken(value);
			debugLog->showMessage("%s", value);
		} else if (scumm_stricmp(token, "data") == 0) {
			if (scene) {
				stream.getToken(value);

				if (!engine->allInRoot) {
					snprintf(path, sizeof(path), "%s/%s/%s", engine->gamePath, engine->mainplaceName, value);
					engine->lucifer->setDataRoot(path);
				}

				while (true) {
					result = stream.getToken(value);
					if (result < 0) {
						debugLog->logError("error nella room: %s", mainPlaceName);

						break;
					}

					if (scumm_stricmp(value, "}") == 0) {
						break;
					}

					if (scumm_stricmp(value, "{") != 0) {
						if (engine->verboseParsing) {
							debugLog->logError("Dir : %s file: %s", engine->lucifer->api->paths.getCurrentDirectory(), value);
						}

						if (!scene->loadData(value, (char)engine->skipSceneLoad)) {
							return 0;
						}
					}
				}
			}
		} else if (scumm_stricmp(token, "Shape") == 0 || scumm_stricmp(token, "GScript") == 0) {
			if (scene) {
				stream.getToken(value);

				if (!engine->allInRoot) {
					snprintf(path, sizeof(path), "%s/%s/%s", engine->gamePath, engine->mainplaceName, value);
					engine->lucifer->setDataRoot(path);
					engine->lucifer->changeDirectory(path);
				}

				while (true) {
					result = stream.getToken(value);
					if (result < 0) {
						debugLog->logError("error in scene: %s", mainPlaceName);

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
				defaultLabialSequence[index] = static_cast<GenericArray *>(genericArrays.find(value));
			}
		} else if (scumm_stricmp(token, "DefaultMorphSequence:") == 0) {
			int index = 0;

			stream.readInt(&index, 0);
			stream.getToken(value);

			if (index < 0 || index >= kSequenceSlots) {
				warning("World::parseUniversal(): the default morph sequence index %d is out of range", index);
			} else {
				defaultMorphSequence[index] = static_cast<GenericArray *>(genericArrays.find(value));
			}
		} else if (scumm_stricmp(token, "OverrideSubObject:") == 0) {
			int index = 0;
			OverrideSubObject scratch;
			OverrideSubObject *record = &scratch;

			stream.readInt(&index, 0);

			if (index < 0 || index >= kMaxOverrides) {
				warning("World::parseUniversal(): the override index %d is out of range", index);
			} else {
				record = &overrideSubObjects[index];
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

			GenericArray *array = static_cast<GenericArray *>(genericArrays.find(value));

			if (!array) {
				array = new GenericArray(value);
				genericArrays.append(array, nullptr);
			}

			array->count = 0;

			while (true) {
				result = stream.getToken(value);
				if (result < 0) {
					debugLog->logError("error in scene: %s", mainPlaceName);

					break;
				}

				if (scumm_stricmp(value, "}") == 0) {
					break;
				}

				if (scumm_stricmp(value, "{") != 0) {
					if (array->count >= GenericArray::kMaxValues) {
						warning("World::parseUniversal(): the generic array %s has too many values", array->name);
					} else {
						array->values[array->count++] = atoi(value);
					}
				}
			}

			array->values[array->count < GenericArray::kMaxValues ? array->count : GenericArray::kMaxValues - 1] = -1;
		} else if (scumm_stricmp(token, "Script") == 0) {
			if (scene) {
				stream.getToken(value);

				if (!engine->allInRoot) {
					snprintf(path, sizeof(path), "%s/%s/%s", engine->gamePath, engine->mainplaceName, value);
					engine->lucifer->setDataRoot(path);
					engine->lucifer->changeDirectory(path);
				}

				while (true) {
					result = stream.getToken(value);
					if (result < 0) {
						debugLog->logError("error in scene: %s", mainPlaceName);

						break;
					}

					if (scumm_stricmp(value, "}") == 0) {
						break;
					}

					if (scumm_stricmp(value, "{") != 0) {
						char scriptFile[256];

						Common::strlcpy(scriptFile, value, sizeof(scriptFile));
						Common::strlcat(scriptFile, engine->scriptExtension, sizeof(scriptFile));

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

			shortcutCode[index].clear();

			if (!shortcutCode[index].compile(&stream, this, nullptr, "end", 3)) {
				return debugLog->logError("Error Compiling Code");
			}

			if (!index) {
				shortcutCode[0].clear();
			}
		} else if (scumm_stricmp(token, "cutscenes") == 0) {
			if (scene) {
				char directory[2048];
				char cutPath[2048];

				memset(directory, 0, sizeof(directory));

				if (stream.getToken(1, value) < 0) {
					Common::strlcpy(value, "videos", sizeof(value));
				}

				if (!engine->allInRoot) {
					snprintf(directory, sizeof(directory), "%s/%s/%s", engine->gamePath, engine->mainplaceName, value);
					engine->lucifer->setDataRoot(directory);
					engine->lucifer->changeDirectory(directory);
				}

				while (true) {
					result = stream.getToken(value);
					if (result < 0) {
						debugLog->logError("error nella room: %s", mainPlaceName);

						break;
					}

					if (scumm_stricmp(value, "}") == 0) {
						break;
					}

					if (scumm_stricmp(value, "{") != 0) {
						if (engine->verboseParsing) {
							debugLog->logError("Dir : %s file: %s", engine->lucifer->api->paths.getCurrentDirectory(), value);
						}

						char *cutFile = engine->lucifer->api->paths.replaceExtension(value, engine->scriptExtension);

						snprintf(cutPath, sizeof(cutPath), "%s/%s", directory, cutFile);
						textTable.addLine(cutPath);
						engine->cutList->loadFile(this, cutFile, 0, 1);
					}
				}
			}
		} else if (scumm_stricmp(token, "pil_data") == 0) {
			if (scene) {
				scene->runScript("bodies_are_absolute", 0);
				scene->runScript("bodies_are_locked", 0);

				while (true) {
					result = stream.getToken(value);
					if (result < 0) {
						debugLog->logError("error nella room: %s", mainPlaceName);

						break;
					}

					if (scumm_stricmp(value, "}") == 0) {
						break;
					}

					if (scumm_stricmp(value, "{") != 0) {
						if (engine->verboseParsing) {
							debugLog->logError("file: %s", value);
						}

						if (!scene->loadData(value, 0)) {
							return 0;
						}
					}
				}
			}
		} else if (scumm_stricmp(token, "portal_range:") == 0) {
			stream.readFloat(&portalRange, 0);
			portalRange = engine->metersToUnits(portalRange);
		} else if (scumm_stricmp(token, "room") == 0) {
			++engine->progressCounter;

			if (firstRoom) {
				if (!engine->speechTracingOnlyCutScene) {
					engine->speech->trace("\n// Hints per room for Main Character\n");
				}

				firstRoom = false;
			}

			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Room *room = static_cast<Room *>(rooms.find(value));

			if (!room) {
				room = new Room(value);
				rooms.append(room, nullptr);
			}

			if (!room->parse(this, &stream)) {
				return 0;
			}
		} else if (scumm_stricmp(token, "candlefx_on_lights:") == 0) {
			if (scene) {
				result = stream.getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s", mainPlaceName);
				}

				candleLightSet = scene->newEntitySet(1, value, "createdset", 0, 0);
				engine->crtRandom.seed(0xC88EE);

				if (candleLightSet && candleLightSet->liveCount) {
					candleLightSet->beginIterate(0, nullptr);
					candleLightRecords = new CandleFxRecord[candleLightSet->liveCount];

					CandleFxRecord *record = candleLightRecords;

					for (Entity *entity = candleLightSet->next(); entity; entity = candleLightSet->next()) {
						entity->playAnim(0, 1);
						record->mode = 0;
						entity->getVector(&record->unk10, 2);
						entity->getVector(&record->position, 0);
						entity->setFrameCallbacks(2, updateCandleFx, record);
						++record;
					}
				}
			}
		} else if (scumm_stricmp(token, "candlefx_on_sprites:") == 0) {
			if (scene) {
				result = stream.getToken(value);
				if (result < 0) {
					return debugLog->logError("error nella room: %s", mainPlaceName);
				}

				candleSpriteSet = scene->newEntitySet(1, value, "createdset", 0, 0);
				engine->crtRandom.seed(0x7EABC5);

				if (candleSpriteSet && candleSpriteSet->liveCount) {
					candleSpriteSet->beginIterate(0, nullptr);
					candleSpriteRecords = new CandleFxRecord[candleSpriteSet->liveCount];

					CandleFxRecord *record = candleSpriteRecords;

					for (Entity *entity = candleSpriteSet->next(); entity; entity = candleSpriteSet->next()) {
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

			if (!scene) {
				warning("World::parseUniversal(): SavedStateEntities: before ge_MainPlace");
			} else {
				savedStateEntities = scene->newEntitySet(1, value, "createdset", 0, 0);
			}
		} else if (scumm_stricmp(token, "AutoDemoTime:") == 0) {
			float seconds;

			stream.readFloat(&seconds, 0);
			attractTimeout = (int)(int64)((double)seconds * (double)engine->gameTick->ticksPerSecond);
		} else if (scumm_stricmp(token, "ShdMaxIntensity:") == 0) {
			stream.readFloat(&shadowMaxIntensity, 0);
		} else if (scumm_stricmp(token, "ShdMinIntensity:") == 0) {
			stream.readFloat(&shadowMinIntensity, 0);
		} else if (scumm_stricmp(token, "startup:") == 0) {
			startupCode.clear();

			if (!startupCode.compile(&stream, this, nullptr, "end", 3)) {
				return debugLog->logError("Error Compiling Code");
			}

			startupCode.run();
		} else if (scumm_stricmp(token, "runtime:") == 0) {
			runtimeCode.clear();

			if (!runtimeCode.compile(&stream, this, nullptr, "end", 3)) {
				return debugLog->logError("Error Compiling Code");
			}
		} else if (scumm_stricmp(token, "begintime:") == 0) {
			beginTimeCode.clear();

			if (!beginTimeCode.compile(&stream, this, nullptr, "end", 3)) {
				return debugLog->logError("Error Compiling Code");
			}
		} else if (scumm_stricmp(token, "ge_MenuInterface") == 0) {
			result = stream.getToken(value);
			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			menuInterface = new MenuInterface(value);

			if (!menuInterface->parse(this, nullptr, &stream)) {
				return 0;
			}
		} else {
			engine->audioManager->parseKeyword(&stream, token);
		}
	}

	roomHintText[0] = 0;
	lastHintText[0] = 0;
	stream.close();

	return 1;
}

void World::updateCandleFx(Entity *entity, void *userData, int frame, int frameCount) {
	CandleFxRecord *record = static_cast<CandleFxRecord *>(userData);
	E3d::CrtRandom *random = &g_engine->crtRandom;
	Vec3 jitter(1.0f, 1.0f, 1.0f);

	if (record->mode == 0) {
		Vec3 scaled;
		Vec3 moved;

		entity->getVector(&record->position, 0);
		jitter.x = (float)((double)random->next() / 32767.0 - 0.5);
		jitter.y = (float)((double)random->next() / 32767.0 - 0.5);
		jitter.z = (float)((double)random->next() / 32767.0 - 0.5);
		Vec3::scale(&scaled, &jitter, 15.0f);
		jitter = scaled;
		Vec3::add(&moved, &jitter, &record->position);
		entity->setVector(&moved, 0);
	} else if (record->mode == 1) {
		Vec3 scaled;

		jitter.x = (float)((double)random->next() / 32767.0 - 0.5);
		jitter.y = (float)((double)random->next() / 32767.0 - 0.5);
		jitter.z = (float)((double)random->next() / 32767.0 - 0.5);
		Vec3::scale(&scaled, &jitter, 12.0f);
		jitter = scaled;

		float scaleZ = (float)((double)jitter.z * 0.4 + 1.0);
		float scaleY = (float)((double)jitter.y * 0.015 + 1.0);
		float scaleX = (float)((double)jitter.x * 0.013 + 1.0);

		entity->setPosition(scaleX, scaleY, scaleZ, 0);
	}
}

} // End of namespace ZeroComico
