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

#ifndef ZEROCOMICO_E3D_MESH_H
#define ZEROCOMICO_E3D_MESH_H

#include "common/scummsys.h"

#include "zerocomico/e3d/math.h"
#include "zerocomico/e3d/scene.h"
#include "zerocomico/e3d/tokenizer.h"

namespace ZeroComico {
namespace E3d {

class Camera;
class BodyPart;
class MeshPart;
class Property;

struct MeshGroup {
	char materialName[32] = {};
	int materialIndex = 0;
	int firstIndexOffset = 0;
	int faceCount = 0;
};

struct NormalInfo {
	uint16 lightingFlags = 0;
	uint16 padding = 0;
	float inverseShareCount = 0.0f;
};

struct TriangleSortRecord {
	uint16 depthKey = 0;
	uint16 materialIndex = 0;
	uint32 indexOffset = 0;
	Mesh *mesh = nullptr;
};

class Mesh : public ObjectNode {
public:
	uint32 _flags;
	uint32 _lightingFlags;
	int _litMask = 0;
	int _meshId;
	uint32 _flags2;
	uint32 _passFlags[3];
	int _currentPass;
	int _status;
	char _subPrefix[16];
	BodyPart *_boundPart;
	int32 _vertexCount;
	int32 _faceCount;
	int32 _normalCount = 0;
	float *_vertices;
	float *_normals;
	float *_faceNormals;
	void *_normalInfo;
	uint8 *_vertexRunLengths;
	uint16 *_faceVertexIndices;
	uint8 *_faceFlags;
	uint16 *_faceNormalIndices;
	float *_faceUvs;
	void *_triangleSortRecords;
	uint8 *_outcodes;
	int32 _groupCount;
	void *_groups;
	void *_projectedVertices[3];
	void *_currentProjectedVertices;
	float *_viewNormals;
	float *_lightAccumulators;
	Matrix3 _rotation;
	Vec3 _position;
	Vec3 _scale;
	Vec3 _pivot;
	Vec3 _loadedOffset;
	Vec3 _scaledCenter;
	Vec3 _boundCenter;
	float _boundRadius = 0.0f;
	float _boundRadiusSquared = 0.0f;
	Vec3 _maxZ;
	Vec3 _minZ;
	Vec3 _midZ;
	Matrix3 _workMatrix;
	Vec3 _workTranslation;
	Matrix3 _normalizedRotation;
	Vec3 _projectedMin;
	Vec3 _projectedMax;
	void *_attachment;
	Mesh *_morphPartnerA;
	Mesh *_morphPartnerB;
	double _morphWeight = 0.0;
	float *_backupVertices;
	List _properties;
	char **_userData;

	Mesh();
	~Mesh() override;

	virtual uint32 transformVertices(Scene *scene, Camera *camera);
	virtual int allocate(int newVertexCount, int newFaceCount, int newGroupCount);

	int reset();
	bool setBlend(Mesh *partnerA, Mesh *partnerB, double weight);
	bool applyBlend();
	int clearFlags(uint32 mask);
	uint32 *setFlags(uint32 mask);
	char *loadPayload(Scene *scene, void *payload);
	int computeBounds();
	int allocateNormalBuffers(int newVertexCount, int newNormalCount);
	int buildNormalInfo(Scene *scene);
	int computeNormals();
	int prepare(Scene *scene);
	void resetLightAccumulators();
	void updateTransform(Scene *scene, Camera *camera);
	double projectBounds(Camera *camera);
	int collectSortedTriangles(int *count, void *records);
	int readProperties(Scene *scene, Tokenizer *tokenizer);
	int computeFaceNormals();
	Mesh *clone(Scene *scene, const char *cloneName, char *prefix, Mesh *target);
	MeshPart *createPart(int kind, void *owner);
	static uint16 *makeBoundingBox(float *boxVertices, uint16 *boxIndices, float *minimum, float *maximum, int16 vertexBase);
	Property *findProperty(const char *propertyName);
	void *initProperties();
};

class MeshSprite {
public:
	Mesh *_mesh = nullptr;
	float _width = 0.0f;
	float _height = 0.0f;
	float _sizeAspectValues[5] = {};
	int _useUvRect = 0;
	float _uvRect[4] = {};

	int create(Mesh *source);
	double update(Scene *scene, Camera *camera);
};

class SkinBone {
public:
	char _name[32] = {};
	int _tag = 0;
	SkinBone *_prev = nullptr;
	SkinBone *_next = nullptr;
	Mesh *_bone = nullptr;
	Mesh *_flesh = nullptr;
	float *_weights = nullptr;

	void freeWeights();
	bool allocateWeights(int32 count);
	int applyToFlesh(Scene *scene, Camera *camera);
};

class Skin {
public:
	Mesh *_flesh = nullptr;
	float *_normalsCopy = nullptr;
	int32 _boneCount = 0;
	SkinBone *_bones = nullptr;
	SkinBone *_lastBone = nullptr;
	void *_owner = nullptr;

	double deform(Scene *scene, Camera *camera);
	uint32 updateNormals(Scene *scene, Camera *camera);
};

} // End of namespace E3d
} // End of namespace ZeroComico

#endif
