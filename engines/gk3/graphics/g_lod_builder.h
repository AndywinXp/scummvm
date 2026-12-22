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

#ifndef GK3_GRAPHICS_G_LOD_BUILDER_H
#define GK3_GRAPHICS_G_LOD_BUILDER_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/base/vec3.h"
#include "gk3/graphics/plane.h"

namespace Gk3 {

struct GLodFace;
struct GLodVertex;

class GQuadric {
public:
	GQuadric();
	GQuadric(float a, float b, float c, float d, float weightValue);

	GQuadric &operator+=(const GQuadric &other);
	GQuadric &operator*=(float scale);
	float evaluate(float x, float y, float z) const;

	static GQuadric sum(const GQuadric &first, const GQuadric &second);

	float q[10];
	float weight;
};

struct GLodVertex {
	GLodVertex() : boundary(false) {
		pos.x = 0.0f;
		pos.y = 0.0f;
		pos.z = 0.0f;
	}

	Vec3 pos;
	GQuadric quadric;
	bool boundary;
	Common::Array<GLodFace *> faces;
};

struct GLodFace {
	GLodFace *next;
	GLodFace *prev;
	GLodVertex *v[3];
	Plane plane;
};

struct GLodEdge {
	void computeCost();

	GLodVertex *v1;
	GLodVertex *v2;
	float cost;
};

struct GLodEdgeNode {
	GLodEdgeNode *next;
	GLodEdgeNode *prev;
	GLodEdge edge;
};

class GLodBuilder {
public:
	GLodBuilder(const Vec3 *vertices, int32 vertexCount, const uint16 *faces, int32 faceCount);
	~GLodBuilder();

	void initQuadrics();
	void buildEdges();
	bool hasEdge(const GLodVertex *first, const GLodVertex *second) const;
	bool collapseEdge(GLodEdgeNode *edge);
	void collapseEdgesBelow(float maxCost, Common::Array<uint32> *morphPairs);

	int32 getFaceCount() const { return _faceCount; }
	const GLodFace *getFaceHead() const { return _faceHead; }
	int32 getVertexIndex(const GLodVertex *vertex) const;

private:
	static void addEdgeConstraint(GLodVertex *first, GLodVertex *second);

	Common::Array<GLodVertex> _vertices;
	GLodFace *_faceHead;
	int32 _faceCount;
	GLodEdgeNode *_edgeHead;
	int32 _edgeCount;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_G_LOD_BUILDER_H
