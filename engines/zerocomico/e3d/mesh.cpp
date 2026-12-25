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

#include "common/endian.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "zerocomico/e3d/api.h"
#include "zerocomico/e3d/links.h"
#include "zerocomico/e3d/mesh.h"

namespace ZeroComico {
namespace E3d {

namespace {

int32 readInt32(const uint8 *data) {
	return (int32)READ_LE_UINT32(data);
}

float readFloat32(const uint8 *data) {
	uint32 bits = READ_LE_UINT32(data);
	float value;

	memcpy(&value, &bits, sizeof(value));

	return value;
}

Material *materialAtIndex(ObjectList *materials, int index) {
	if (!materials->count)
		return nullptr;

	int position = index % materials->count;

	if (materials->indexTable)
		return static_cast<Material *>(materials->indexTable[position]);

	ObjectNode *node = materials->head;
	int walked = 0;

	if (!node)
		return nullptr;

	while (position != walked) {
		node = node->nextLink;
		walked++;

		if (!node)
			return nullptr;
	}

	return static_cast<Material *>(node);
}

}

Mesh::Mesh() : properties(false, nullptr) {
	name[0] = 0;
	tag = 0;
	nextLink = nullptr;
	prevLink = nullptr;
	api = nullptr;
	position.set(0.0f, 0.0f, 0.0f);
	scale.set(0.0f, 0.0f, 0.0f);
	pivot.set(0.0f, 0.0f, 0.0f);
	loadedOffset.set(0.0f, 0.0f, 0.0f);
	scaledCenter.set(0.0f, 0.0f, 0.0f);
	boundCenter.set(0.0f, 0.0f, 0.0f);
	workTranslation.set(0.0f, 0.0f, 0.0f);
	projectedMin.set(0.0f, 0.0f, 0.0f);
	projectedMax.set(0.0f, 0.0f, 0.0f);
	reset();
}

int Mesh::reset() {
	status = 0;
	backupVertices = nullptr;
	morphPartnerA = nullptr;
	morphPartnerB = nullptr;
	flags = 0;
	faceCount = 0;
	vertexCount = 0;
	groupCount = 0;
	flags2 = 0;
	groups = nullptr;
	vertices = nullptr;
	normals = nullptr;
	lightAccumulators = nullptr;
	viewNormals = nullptr;
	faceVertexIndices = nullptr;
	outcodes = nullptr;
	faceUvs = nullptr;
	faceFlags = nullptr;
	triangleSortRecords = nullptr;
	normalInfo = nullptr;
	attachment = nullptr;
	userData = nullptr;
	lightingFlags = 0;
	unk0050[0] = 0;
	unk0050[1] = 0;
	currentPass = 0;
	faceNormalIndices = nullptr;
	faceNormals = nullptr;
	currentProjectedVertices = nullptr;
	unk0208 = 0;
	projectedVertices[0] = nullptr;
	projectedVertices[1] = nullptr;
	projectedVertices[2] = nullptr;
	position.set(0.0f, 0.0f, 0.0f);
	workTranslation.set(0.0f, 0.0f, 0.0f);
	pivot.set(0.0f, 0.0f, 0.0f);
	scale.set(1.0f, 1.0f, 1.0f);
	vertexRunLengths = nullptr;
	unk005C = 0;
	passFlags[0] = 0;
	passFlags[1] = 0;
	passFlags[2] = 0;
	meshId = 0;
	subPrefix[0] = 0;
	boundPart = nullptr;

	return 0;
}

bool Mesh::setBlend(Mesh *partnerA, Mesh *partnerB, double weight) {
	morphWeight = weight;
	morphPartnerA = partnerA;
	morphPartnerB = partnerB;

	if (partnerA == this && (weight <= 0.0 || partnerB == this))
		morphPartnerB = nullptr;

	if (!backupVertices) {
		uint32 byteCount = 12 * (vertexCount + 8);

		if (!vertices) {
			warning("Mesh::setBlend(): mesh %s has no vertices", name);

			return false;
		}

		backupVertices = static_cast<float *>(malloc(byteCount));
		if (!backupVertices)
			return false;

		memcpy(backupVertices, vertices, 4 * (byteCount >> 2));
	}

	return true;
}

bool Mesh::applyBlend() {
	if (!morphPartnerA)
		return true;

	if (!morphPartnerB) {
		memcpy(vertices, backupVertices, 12 * (vertexCount + 8));
		morphPartnerA = nullptr;

		return true;
	}

	float *baseVertices = backupVertices;

	if (morphPartnerA != this)
		baseVertices = morphPartnerA->vertices;

	float *otherVertices = backupVertices;

	if (morphPartnerB != this)
		otherVertices = morphPartnerB->vertices;

	if (baseVertices != otherVertices) {
		float inverseWeight = (float)(1.0 - morphWeight);
		float weight = (float)morphWeight;

		for (int i = 0; i < vertexCount + 8; i++) {
			Vec3 baseVertex;
			Vec3 otherVertex;
			Vec3 scaledOther;
			Vec3 scaledBase;
			Vec3 blended;

			baseVertex.set(baseVertices[3 * i], baseVertices[3 * i + 1], baseVertices[3 * i + 2]);
			otherVertex.set(otherVertices[3 * i], otherVertices[3 * i + 1], otherVertices[3 * i + 2]);
			otherVertex.scale(&scaledOther, weight);
			baseVertex.scale(&scaledBase, inverseWeight);
			scaledBase.add(&blended, &scaledOther);
			vertices[3 * i] = blended.x;
			vertices[3 * i + 1] = blended.y;
			vertices[3 * i + 2] = blended.z;
		}

		computeNormals();
		computeBounds();
	}

	return true;
}

int Mesh::clearFlags(uint32 mask) {
	uint32 oldFlags = flags;
	if ((oldFlags & 0x100) != 0 && (mask & 0x100) != 0) {
		vertexCount -= 8;
		faceCount -= 12;
	}

	int result = (int)~mask;

	flags = oldFlags & ~mask;

	if (currentPass < 0 || currentPass > 2) {
		warning("Mesh::clearFlags(): invalid pass %d", currentPass);

		return result;
	}

	passFlags[currentPass] &= ~mask;

	return result;
}

uint32 *Mesh::setFlags(uint32 mask) {
	uint32 oldFlags = flags;
	if ((oldFlags & 0x100) == 0 && (mask & 0x100) != 0) {
		vertexCount += 8;
		faceCount += 12;
	}

	flags = mask | oldFlags;

	if (currentPass < 0 || currentPass > 2) {
		warning("Mesh::setFlags(): invalid pass %d", currentPass);

		return nullptr;
	}

	passFlags[currentPass] |= mask;

	return &passFlags[currentPass];
}

char *Mesh::loadPayload(Scene *scene, void *payload) {
	uint8 *data = static_cast<uint8 *>(payload);
	float matrix[9];

	rotation.setIdentity();
	workMatrix.setIdentity();
	flags |= (uint32)readInt32(data);
	pivot.set(readFloat32(data + 4), readFloat32(data + 8), readFloat32(data + 12));
	position.set(0.0f, 0.0f, 0.0f);
	matrix[0] = readFloat32(data + 16);
	matrix[3] = readFloat32(data + 20);
	matrix[6] = readFloat32(data + 24);
	matrix[1] = readFloat32(data + 28);
	matrix[4] = readFloat32(data + 32);
	matrix[7] = readFloat32(data + 36);
	matrix[2] = readFloat32(data + 40);
	matrix[5] = readFloat32(data + 44);
	matrix[8] = readFloat32(data + 48);
	memcpy(rotation.m, matrix, sizeof(matrix));
	position.set(readFloat32(data + 52), readFloat32(data + 56), readFloat32(data + 60));
	scale.set(readFloat32(data + 64), readFloat32(data + 68), readFloat32(data + 72));

	uint8 *cursor = data + 76;

	if ((int32)flags < 0) {
		flags2 |= 0x80000000;
		flags &= 0x7FFFFFFF;

		SensorSphere *sphere = new SensorSphere();

		sphere->mesh = this;
		sphere->enabled = 1;
		sphere->mode = 0;
		sphere->center.set(0.0f, 0.0f, 0.0f);
		sphere->fileVector.set(0.0f, 0.0f, 0.0f);
		sphere->hitPoint.set(0.0f, 0.0f, 0.0f);
		sphere->centerPointer = nullptr;
		sphere->tickStamp = -1.0f;
		attachment = sphere;
		sphere->fileValue = readFloat32(cursor);
		sphere->radius = readFloat32(data + 80);
		sphere->radiusSquared = sphere->radius * sphere->radius;
		sphere->fileVector.set(readFloat32(data + 84), readFloat32(data + 88), readFloat32(data + 92));
		sphere->center.set(readFloat32(data + 96), readFloat32(data + 100), readFloat32(data + 104));
		cursor = data + 108;
		flags |= 6;
	}

	if ((flags & 0x20000) != 0) {
		faceCount = 0;
		groupCount = 0;

		SkinBone *skinBone = new SkinBone();

		attachment = skinBone;
		skinBone->bone = this;
		Common::strlcpy(skinBone->name, reinterpret_cast<const char *>(cursor), sizeof(skinBone->name));
		vertexCount = readInt32(cursor + 32);
		cursor += 36;
		skinBone->allocateWeights(vertexCount);
		flags |= 1;
	} else {
		if ((flags & 0x10000) != 0) {
			position.set(0.0f, 0.0f, 0.0f);
			rotation.setIdentity();
			workMatrix.setIdentity();
			normalizedRotation.setIdentity();

			Skin *skin = new Skin();

			attachment = skin;
			skin->flesh = this;
			skin->flesh->flags |= 0x80000;
		}

		vertexCount = readInt32(cursor);
		faceCount = readInt32(cursor + 4);
		groupCount = readInt32(cursor + 8);
		cursor += 12;
	}

	if (!allocate(vertexCount, faceCount, groupCount)) {
		warning("Mesh::loadPayload(): cannot allocate mesh %s", name);

		return nullptr;
	}

	if ((flags & 0x10000) == 0) {
		for (int i = 0; i < vertexCount; i++) {
			Vec3 vertex;
			Vec3 shifted;
			Vec3 result;

			vertex.set(readFloat32(cursor), readFloat32(cursor + 4), readFloat32(cursor + 8));
			cursor += 12;
			vertex.add(&shifted, &position);
			shifted.sub(&result, &pivot);
			vertices[3 * i] = result.x;
			vertices[3 * i + 1] = result.y;
			vertices[3 * i + 2] = result.z;
		}
	}

	if ((flags & 0x20000) != 0) {
		SkinBone *skinBone = static_cast<SkinBone *>(attachment);
		uint32 *weightWords = reinterpret_cast<uint32 *>(skinBone->weights);

		for (int i = 0; i < 2 * vertexCount; i++)
			weightWords[i] = READ_LE_UINT32(cursor + 4 * i);

		cursor += 8 * vertexCount;
	}

	loadedOffset.set(readFloat32(cursor), readFloat32(cursor + 4), readFloat32(cursor + 8));
	cursor += 12;

	if ((flags & 0x20000) == 0) {
		for (int i = 0; i < 3 * faceCount; i++)
			faceVertexIndices[i] = READ_LE_UINT16(cursor + 2 * i);

		cursor += 6 * faceCount;

		MeshGroup *groupArray = static_cast<MeshGroup *>(groups);

		for (int i = 0; i < groupCount; i++) {
			Common::strlcpy(groupArray[i].materialName, reinterpret_cast<const char *>(cursor), sizeof(groupArray[i].materialName));
			groupArray[i].firstIndexOffset = 6 * readInt32(cursor + 32);
			groupArray[i].faceCount = readInt32(cursor + 36);
			cursor += 40;
		}

		if ((flags & 0x20) != 0) {
			for (int i = 0; i < 6 * faceCount; i++)
				faceUvs[i] = readFloat32(cursor + 4 * i);

			cursor += 24 * faceCount;
		}
	}

	int32 loadedVertexCount = vertexCount;

	if ((flags & 0x40) != 0) {
		int32 loadedNormalCount = readInt32(cursor);

		normalCount = loadedNormalCount;
		cursor += 4;
		allocateNormalBuffers(loadedVertexCount, loadedNormalCount);

		for (int i = 0; i < 3 * normalCount; i++)
			normals[i] = readFloat32(cursor + 4 * i);

		cursor += 12 * normalCount;
		memcpy(vertexRunLengths, cursor, vertexCount);
		cursor += vertexCount;

		for (int i = 0; i < 3 * faceCount; i++)
			faceNormalIndices[i] = READ_LE_UINT16(cursor + 2 * i);

		cursor += 6 * faceCount;
	} else {
		faceNormalIndices = faceVertexIndices;
		normalCount = loadedVertexCount;
	}

	computeBounds();

	while (readInt32(cursor) != -4864)
		cursor += 4;

	return reinterpret_cast<char *>(cursor + 4);
}

int Mesh::allocate(int newVertexCount, int newFaceCount, int newGroupCount) {
	int result;
	int groupsWanted = newGroupCount;

	vertexCount = newVertexCount;
	faceCount = newFaceCount;
	groupCount = newGroupCount;

	int32 vertexSlots = newVertexCount + 8;
	int32 faceSlots = newFaceCount + 12;

	if (newVertexCount != -8) {
		if (vertices)
			free(vertices);

		vertices = static_cast<float *>(malloc(12 * vertexSlots));
		if (!vertices)
			return 0;

		if (projectedVertices[0])
			free(projectedVertices[0]);

		uint8 *projected = static_cast<uint8 *>(malloc(48 * vertexSlots));
		if (!projected)
			return 0;

		memset(projected, 0, 4 * ((uint32)(48 * vertexSlots) >> 2));

		for (int pass = 0; pass < 3; pass++) {
			projectedVertices[pass] = projected;
			projected += 16 * vertexSlots;
		}

		if ((flags & 0x40) == 0)
			normalCount = vertexCount;
	}

	if (faceSlots) {
		if (faceVertexIndices)
			free(faceVertexIndices);

		faceVertexIndices = static_cast<uint16 *>(malloc(6 * faceSlots));
		if (!faceVertexIndices)
			return 0;

		if ((flags & 0x40) != 0) {
			if (faceNormalIndices)
				free(faceNormalIndices);

			faceNormalIndices = static_cast<uint16 *>(malloc(6 * faceSlots));
			if (!faceNormalIndices)
				return 0;
		} else {
			faceNormalIndices = faceVertexIndices;
		}

		if (outcodes)
			free(outcodes);

		outcodes = static_cast<uint8 *>(malloc(3 * faceSlots));
		if (!outcodes)
			return 0;

		memset(outcodes, 0, 3 * faceSlots);

		if ((flags & 0x20) != 0) {
			if (faceUvs)
				free(faceUvs);

			faceUvs = static_cast<float *>(malloc(24 * faceSlots));
			if (!faceUvs)
				return 0;
		}
	}

	if (!groupsWanted)
		return 1;

	if (groups)
		free(groups);

	groups = malloc(44 * groupsWanted);
	result = groups != nullptr;

	return result;
}

int Mesh::computeBounds() {
	if ((flags & 0x100) != 0)
		clearFlags(256);

	Vec3 minimum;
	Vec3 maximum;

	minimum.set(9.9999999e36f, 9.9999999e36f, 9.9999999e36f);
	maximum.set(-9.9999999e36f, -9.9999999e36f, -9.9999999e36f);

	for (int i = 0; i < vertexCount; i++) {
		Vec3 vertex;
		Vec3 low;
		Vec3 high;

		vertex.set(vertices[3 * i], vertices[3 * i + 1], vertices[3 * i + 2]);
		minimum.min(&low, &vertex);
		minimum = low;
		maximum.max(&high, &vertex);
		maximum = high;
	}

	Vec3 sum;
	Vec3 center;

	maximum.add(&sum, &minimum);
	sum.scale(&center, 0.5f);

	float extentX = maximum.x - minimum.x;
	float extentY = maximum.y - minimum.y;

	boundCenter = center;

	float extentZ = maximum.z - minimum.z;
	float lengthSquared = extentZ * extentZ + extentY * extentY + extentX * extentX;
	float length;

	if (lengthSquared == 0.0f)
		length = 0.0f;
	else
		length = (float)sqrt(lengthSquared);

	float radius = length * 0.5f;

	boundRadius = radius;
	boundRadiusSquared = radius * radius;

	uint16 *indices = makeBoundingBox(&vertices[3 * vertexCount], &faceVertexIndices[3 * faceCount], &minimum.x, &maximum.x, (int16)vertexCount);

	return indices != nullptr;
}

int Mesh::allocateNormalBuffers(int newVertexCount, int newNormalCount) {
	normalCount = newNormalCount;

	int32 slots = newNormalCount + 8;

	if (normalInfo)
		free(normalInfo);

	uint32 infoBytes = 8 * slots;

	normalInfo = malloc(infoBytes);

	if (normals)
		free(normals);

	uint32 normalBytes = 12 * slots;

	normals = static_cast<float *>(malloc(normalBytes));

	if (viewNormals)
		free(viewNormals);

	uint32 viewBytes = 16 * slots;

	viewNormals = static_cast<float *>(malloc(viewBytes));

	if (lightAccumulators)
		free(lightAccumulators);

	lightAccumulators = static_cast<float *>(malloc(16 * slots));

	if ((flags & 0x40) != 0) {
		if (vertexRunLengths)
			free(vertexRunLengths);

		vertexRunLengths = static_cast<uint8 *>(malloc(slots + 8));
		if (!vertexRunLengths)
			return 0;
	}

	if ((flags & 0x10000) != 0)
		static_cast<Skin *>(attachment)->normalsCopy = static_cast<float *>(malloc(12 * slots));

	if (!normalInfo || !normals || !viewNormals || !lightAccumulators)
		return 0;

	for (int i = 0; i < slots; i++) {
		lightAccumulators[4 * i + 3] = 1.0f;
		lightAccumulators[4 * i] = 1.0f;
		lightAccumulators[4 * i + 1] = 1.0f;
		lightAccumulators[4 * i + 2] = 1.0f;
	}

	memset(normalInfo, 0, infoBytes);
	memset(normals, 0, normalBytes);
	memset(viewNormals, 0, viewBytes);

	return 1;
}

int Mesh::buildNormalInfo(Scene *scene) {
	int32 slots = normalCount + 8;

	if ((flags & 0x40) == 0) {
		int allocated = allocateNormalBuffers(vertexCount, normalCount);
		if (!allocated)
			return allocated;
	}

	MeshGroup *groupArray = static_cast<MeshGroup *>(groups);
	ObjectList *materials = &scene->mainRenderInterface->materials;
	NormalInfo *info = static_cast<NormalInfo *>(normalInfo);
	uint16 *faceNormalCursor = faceNormalIndices;

	lightingFlags = 0;

	for (int g = 0; g < groupCount; g++) {
		Material *material = materialAtIndex(materials, groupArray[g].materialIndex);
		if (!material) {
			warning("Mesh::buildNormalInfo(): material %d of mesh %s not found", groupArray[g].materialIndex, name);
			faceNormalCursor += 3 * groupArray[g].faceCount;

			continue;
		}

		for (int i = 0; i < groupArray[g].faceCount; i++) {
			int combined = 0;
			SubMaterial *sub = material->subMaterialHead;
			while (sub) {
				Material *subMaterial = materialAtIndex(materials, sub->index);

				sub = sub->next;

				if (!subMaterial) {
					warning("Mesh::buildNormalInfo(): submaterial of %s not found", material->name);

					continue;
				}

				combined |= subMaterial->flagsA;
			}

			uint16 first = faceNormalCursor[0];
			uint16 second = faceNormalCursor[1];
			uint16 third = faceNormalCursor[2];

			faceNormalCursor += 3;
			info[first].lightingFlags |= (uint16)combined | material->flagsA;
			info[second].lightingFlags |= (uint16)combined | material->flagsA;
			info[third].lightingFlags |= (uint16)combined | material->flagsA;
			lightingFlags |= combined | material->flagsA;
		}
	}

	uint16 *faceNormalIdx = faceNormalIndices;

	for (int j = 0; j < faceCount; j++) {
		uint16 first = faceNormalIdx[0];
		uint16 second = faceNormalIdx[1];
		uint16 third = faceNormalIdx[2];

		faceNormalIdx += 3;
		info[first].inverseShareCount = info[first].inverseShareCount + 1.0;
		info[second].inverseShareCount = info[second].inverseShareCount + 1.0;
		info[third].inverseShareCount = info[third].inverseShareCount + 1.0;
	}

	for (int k = 0; k < slots; k++) {
		if (info[k].inverseShareCount != 0.0)
			info[k].inverseShareCount = 1.0 / info[k].inverseShareCount;
	}

	flags |= 8;

	return 1;
}

int Mesh::computeNormals() {
	uint16 *indices = faceVertexIndices;

	if ((flags & 0x40) != 0)
		return 1;

	if (!normals)
		return 1;

	for (int i = 0; i < vertexCount + 8; i++) {
		normals[3 * i + 2] = 0.0f;
		normals[3 * i + 1] = 0.0f;
		normals[3 * i] = 0.0f;
	}

	for (int face = 0; face < faceCount; face++) {
		int first = 3 * indices[0];
		int second = 3 * indices[1];
		int third = 3 * indices[2];
		float edgeOneX = vertices[second] - vertices[first];
		float edgeTwoX = vertices[third] - vertices[first];
		float edgeOneY = vertices[second + 1] - vertices[first + 1];
		float edgeTwoY = vertices[third + 1] - vertices[first + 1];
		float edgeOneZ = vertices[second + 2] - vertices[first + 2];
		float edgeTwoZ = vertices[third + 2] - vertices[first + 2];
		float normalX = edgeOneZ * edgeTwoY - edgeTwoZ * edgeOneY;
		float normalY = edgeTwoZ * edgeOneX - edgeOneZ * edgeTwoX;
		float normalZ = edgeOneY * edgeTwoX - edgeTwoY * edgeOneX;
		float length = (float)sqrt(normalZ * normalZ + normalY * normalY + normalX * normalX);
		if (length != 0.0f)
			length = 1.0f / length;

		float unitX = length * normalX;
		float unitY = length * normalY;
		float unitZ = normalZ * length;

		indices += 3;
		normals[first] = unitX + normals[first];
		normals[3 * indices[-3] + 1] = unitY + normals[3 * indices[-3] + 1];
		normals[3 * indices[-3] + 2] = unitZ + normals[3 * indices[-3] + 2];
		normals[3 * indices[-2]] = unitX + normals[3 * indices[-2]];
		normals[3 * indices[-2] + 1] = unitY + normals[3 * indices[-2] + 1];
		normals[3 * indices[-2] + 2] = unitZ + normals[3 * indices[-2] + 2];
		normals[3 * indices[-1]] = unitX + normals[3 * indices[-1]];
		normals[3 * indices[-1] + 1] = unitY + normals[3 * indices[-1] + 1];
		normals[3 * indices[-1] + 2] = unitZ + normals[3 * indices[-1] + 2];
	}

	if (!normalInfo) {
		warning("Mesh::computeNormals(): mesh %s has no normal info", name);

		return 1;
	}

	NormalInfo *info = static_cast<NormalInfo *>(normalInfo);

	for (int k = 0; k < vertexCount + 8; k++) {
		normals[3 * k] = info[k].inverseShareCount * normals[3 * k];
		normals[3 * k + 1] = info[k].inverseShareCount * normals[3 * k + 1];
		normals[3 * k + 2] = info[k].inverseShareCount * normals[3 * k + 2];
	}

	return 1;
}

int Mesh::prepare(Scene *scene) {
	ObjectList *materials = &scene->mainRenderInterface->materials;

	if ((flags & 0x80) != 0)
		return 1;

	if ((scene->flags & 8) == 0) {
		Mesh *other = static_cast<Mesh *>(scene->meshes.head);
		while (other) {
			if ((other->flags & 0x20000) != 0) {
				SkinBone *skinBone = static_cast<SkinBone *>(other->attachment);

				skinBone->flesh = scene->findMesh(skinBone->name);
				if (!skinBone->flesh)
					return api->debugLog.error("Can't find Flesh mesh %s", skinBone->name);

				if (!skinBone->flesh->attachment)
					return api->debugLog.showMessage("Bone %s has an invalid Flesh (%s), CHECK the c3d Conversion Project", other->name, skinBone->name);

				Common::strlcpy(skinBone->name, other->name, sizeof(skinBone->name));

				Skin *skin = static_cast<Skin *>(skinBone->flesh->attachment);
				if (skin->bones) {
					skin->lastBone->next = skinBone;
					skinBone->prev = skin->lastBone;
					skinBone->next = nullptr;
					skin->lastBone = skinBone;
					skin->boneCount++;
				} else {
					skin->bones = skinBone;
					skin->lastBone = skinBone;
					skinBone->next = nullptr;
					skinBone->prev = nullptr;
					skin->boneCount = 1;
				}
			}

			other = static_cast<Mesh *>(other->nextLink);
		}

		scene->flags |= 8;
	}

	if ((flags & 0x20000) != 0) {
		flags |= 0x80;

		return 1;
	}

	MeshGroup *groupArray = static_cast<MeshGroup *>(groups);
	uint32 normalFlag = 0;

	for (int g = 0; g < groupCount; g++) {
		if (subPrefix[0]) {
			char cloneName[256];

			Common::strlcpy(cloneName, Scene::makeCloneName(api, groupArray[g].materialName, subPrefix), sizeof(cloneName));

			ObjectNode *candidate = materials->head;
			while (candidate) {
				if (!scumm_stricmp(cloneName, candidate->name)) {
					Common::strlcpy(groupArray[g].materialName, cloneName, sizeof(groupArray[g].materialName));

					break;
				}

				candidate = candidate->nextLink;
			}
		}

		int found = -1;
		Material *material = nullptr;
		ObjectNode *candidate = materials->head;
		int walked = 0;

		while (candidate) {
			if (!scumm_stricmp(groupArray[g].materialName, candidate->name)) {
				found = walked;
				material = static_cast<Material *>(candidate);

				break;
			}

			candidate = candidate->nextLink;
			walked++;
		}

		groupArray[g].materialIndex = found;

		if (found < 0)
			return api->debugLog.error("Error nei mat gruppi non trovo %s nella scena %s", groupArray[g].materialName, scene->name);

		material->flagsB |= 0x10;

		if (material->flagsA)
			normalFlag |= 8;

		if ((material->flagsB & 0x800) != 0)
			normalFlag |= 8;

		SubMaterial *sub = material->subMaterialHead;
		while (sub) {
			Material *subMaterial = materialAtIndex(materials, sub->index);
			if (!subMaterial) {
				warning("Mesh::prepare(): submaterial of %s not found", material->name);
			} else {
				subMaterial->flagsB |= 0x10;

				if (subMaterial->flagsA)
					normalFlag |= 8;
			}

			sub = sub->next;
		}
	}

	if ((((flags & 8) == 0 && (normalFlag & 8) != 0) || (flags & 0x4000) != 0) && !buildNormalInfo(scene))
		return api->debugLog.error("errore nelle normali");

	if ((flags & 0x800) != 0) {
		if (!triangleSortRecords) {
			triangleSortRecords = malloc(faceCount * sizeof(TriangleSortRecord));
			if (!triangleSortRecords)
				return api->debugLog.error("errore allocando per il sorting");
		}

		TriangleSortRecord *records = static_cast<TriangleSortRecord *>(triangleSortRecords);
		int faceIndex = 0;

		for (int g = 0; g < groupCount; g++) {
			int materialIndex = groupArray[g].materialIndex;
			Material *material = materialAtIndex(materials, materialIndex);
			if (!material) {
				warning("Mesh::prepare(): material %d of mesh %s not found", materialIndex, name);

				break;
			}

			material->flagsB |= 0x10;

			for (int i = 0; i < groupArray[g].faceCount; i++) {
				records[faceIndex].depthKey = 0;
				records[faceIndex].materialIndex = materialIndex;
				records[faceIndex].indexOffset = 6 * faceIndex;
				records[faceIndex].mesh = this;
				faceIndex++;
			}
		}
	}

	if ((flags & 0x10000) != 0) {
		Skin *skin = static_cast<Skin *>(attachment);
		SkinBone *firstBone = skin->bones;
		if (!firstBone) {
			warning("Mesh::prepare(): skin %s has no bones", name);

			return api->debugLog.error("Error preparing flesh&bones linking with body struct. %s", name);
		}

		Body *body = static_cast<Body *>(scene->bodies.head);
		if (!body)
			return api->debugLog.error("Error preparing flesh&bones linking with body struct. %s", name);

		bool linked = false;
		while (!linked) {
			const char *boneName = firstBone->bone->name;
			ObjectNode *part = body->parts.head;
			while (part) {
				if (!scumm_stricmp(boneName, part->name)) {
					linked = true;

					break;
				}

				part = part->nextLink;
			}

			if (linked)
				break;

			body = static_cast<Body *>(body->nextLink);
			if (!body)
				return api->debugLog.error("Error preparing flesh&bones linking with body struct. %s", name);
		}

		skin->owner = body;
	}

	flags |= 0x100080;

	return 1;
}

void Mesh::resetLightAccumulators() {
	if (!lightAccumulators)
		return;

	for (int i = 0; i < normalCount; i++) {
		lightAccumulators[4 * i + 2] = 0.0f;
		lightAccumulators[4 * i + 1] = 0.0f;
		lightAccumulators[4 * i] = 0.0f;
	}
}

void Mesh::updateTransform(Scene *scene, Camera *camera) {
	double depth;

	if ((flags & 0x10000) != 0)
		static_cast<Skin *>(attachment)->deform(scene, camera);

	if (currentPass == 2 || !camera) {
		workTranslation = position;
		memcpy(workMatrix.m, rotation.m, sizeof(workMatrix.m));
	} else {
		if ((flags & 0x40000) != 0) {
			depth = static_cast<MeshSprite *>(attachment)->update(scene, camera);
			if (depth > camera->farDepth)
				camera->farDepth = (float)depth;

			return;
		}

		Vec3 delta;

		position.sub(&delta, &camera->source);
		workTranslation = delta;
		workTranslation.mulMat3(&camera->viewMatrix);
		workMatrix.multiply(camera->viewMatrix.m, rotation.m);
		workMatrix.m[0] = camera->focal * workMatrix.m[0];
		workMatrix.m[1] = camera->focal * workMatrix.m[1];
		workMatrix.m[2] = camera->focal * workMatrix.m[2];
		workMatrix.m[3] = camera->focalAspect * workMatrix.m[3];
		workMatrix.m[4] = camera->focalAspect * workMatrix.m[4];
		workMatrix.m[5] = camera->focalAspect * workMatrix.m[5];
		workTranslation.x = workTranslation.x * camera->focal;
		workTranslation.y = workTranslation.y * camera->focalAspect;
	}

	if ((flags & 0x20000) == 0) {
		depth = projectBounds(camera);
		if (camera && depth > camera->farDepth)
			camera->farDepth = (float)depth;
	}
}

double Mesh::projectBounds(Camera *camera) {
	if (!currentProjectedVertices || vertexCount == 0) {
		setFlags(1024);

		return -1.0;
	}

	if (currentPass < 0 || currentPass > 2) {
		warning("Mesh::projectBounds(): invalid pass %d", currentPass);
		setFlags(1024);

		return -1.0;
	}

	float *corners = &vertices[3 * vertexCount];
	int32 cornerOffset = 16 * vertexCount;
	ProjectedVertex *worldCorners = reinterpret_cast<ProjectedVertex *>(static_cast<uint8 *>(projectedVertices[2]) + cornerOffset);
	ProjectedVertex *passCorners = reinterpret_cast<ProjectedVertex *>(static_cast<uint8 *>(projectedVertices[currentPass]) + cornerOffset);
	Vec3 screen;
	float maxDepth = -9.9999999e36f;
	float minDepth = 9.9999999e36f;
	int allOutside = -1;
	int anyOutside = 0;
	bool trackExtent;

	screen.set(0.0f, 0.0f, 0.0f);
	clearFlags(1536);

	if ((flags & 0x2000) != 0 || currentPass == 1) {
		projectedMin.set(9.9999999e36f, 9.9999999e36f, 9.9999999e36f);
		trackExtent = true;
		projectedMax.set(-9.9999999e36f, -9.9999999e36f, -9.9999999e36f);
	} else {
		trackExtent = false;
	}

	for (int i = 0; i < 8; i++) {
		Vec3 corner;
		Vec3 transformed;
		Vec3 viewPoint;
		Vec3 worldPoint;

		corner.set(corners[3 * i], corners[3 * i + 1], corners[3 * i + 2]);
		corner.mulMat3To(&transformed, &workMatrix);
		transformed.add(&viewPoint, &workTranslation);
		passCorners[i].x = viewPoint.x;
		passCorners[i].y = viewPoint.y;
		passCorners[i].w = viewPoint.z;
		corner.mulMat3To(&transformed, &rotation);
		transformed.add(&worldPoint, &position);
		worldCorners[i].x = worldPoint.x;
		worldCorners[i].y = worldPoint.y;
		worldCorners[i].w = worldPoint.z;

		int code = 0;
		float depth = passCorners[i].w;
		if (camera && (camera->flags & 0x400) != 0 && depth >= (double)camera->fogEnd)
			code = 32;

		if (depth > (double)api->currentClipFront) {
			if (depth > (double)maxDepth)
				maxDepth = depth;

			if (depth < (double)minDepth)
				minDepth = depth;

			float inverseDepth = 1.0f / depth;

			screen.z = inverseDepth;
			screen.x = inverseDepth * passCorners[i].x + api->viewport.centerX;
			screen.y = screen.z * passCorners[i].y + api->viewport.centerY;

			if (screen.x < (double)api->viewport.x0) {
				code |= 1;
				screen.x = api->viewport.x0;
			}

			if (screen.x > (double)api->viewport.x1) {
				code |= 2;
				screen.x = api->viewport.x1;
			}

			if (screen.y < (double)api->viewport.y0) {
				code |= 4;
				screen.y = api->viewport.y0;
			}

			if (screen.y > (double)api->viewport.y1) {
				code |= 8;
				screen.y = api->viewport.y1;
			}

			if (trackExtent) {
				Vec3 low;
				Vec3 high;

				projectedMin.min(&low, &screen);
				projectedMin = low;
				projectedMax.max(&high, &screen);
				projectedMax = high;
			}
		} else {
			code |= 0x10;
		}

		anyOutside |= code;
		allOutside &= code;
	}

	(&maxZ.x)[currentPass] = maxDepth;
	(&minZ.x)[currentPass] = minDepth;
	(&midZ.x)[currentPass] = (minDepth + maxDepth) * 0.5f;

	Vec3 cornerSum;
	Vec3 firstWorld;
	Vec3 secondWorld;

	firstWorld.set(worldCorners[3].x, worldCorners[3].y, worldCorners[3].w);
	secondWorld.set(worldCorners[5].x, worldCorners[5].y, worldCorners[5].w);
	firstWorld.add(&cornerSum, &secondWorld);
	cornerSum.scale(&scaledCenter, 0.5f);

	if (currentPass == 2)
		return maxDepth;

	if (allOutside) {
		setFlags(1024);

		return 0.0;
	}

	if ((anyOutside & 0xFFFFFFDF) != 0)
		setFlags(512);

	return maxDepth;
}

uint32 Mesh::transformVertices(Scene *scene, Camera *camera) {
	if ((flags & 0x10000) != 0) {
		static_cast<Skin *>(attachment)->updateNormals(scene, camera);
		flags &= ~0x100000u;
	}

	if ((flags & 0x100000) != 0) {
		computeNormals();
		flags &= ~0x100000u;
	}

	if (currentPass != 2 && (flags & 0x40000) != 0) {
		if (!camera) {
			warning("Mesh::transformVertices(): sprite %s without camera", name);

			return 0;
		}

		memcpy(workMatrix.m, rotation.m, sizeof(workMatrix.m));
		workMatrix.m[0] = camera->focal * workMatrix.m[0];
		workMatrix.m[1] = camera->focal * workMatrix.m[1];
		workMatrix.m[2] = camera->focal * workMatrix.m[2];
		workMatrix.m[3] = camera->focalAspect * workMatrix.m[3];
		workMatrix.m[4] = camera->focalAspect * workMatrix.m[4];
		workMatrix.m[5] = camera->focalAspect * workMatrix.m[5];
		workTranslation.x = workTranslation.x * camera->focal;
		workTranslation.y = workTranslation.y * camera->focalAspect;
	}

	float inverseFar = 1.0f;

	if (camera)
		inverseFar = camera->invFarDepth;

	if (currentPass == 2)
		inverseFar = 1.0f;

	void *projected = currentProjectedVertices;

	if (!vertices)
		return api->debugLog.error("Error! Mesh %s without objvertex", name);

	if (!currentProjectedVertices)
		return api->debugLog.error("Error! Mesh %s without destvertex", name);

	for (int i = 0; i < 9; i++)
		workMatrix.m[i] = inverseFar * workMatrix.m[i];

	workTranslation.x = inverseFar * workTranslation.x;
	workTranslation.y = inverseFar * workTranslation.y;
	workTranslation.z = inverseFar * workTranslation.z;
	rotation.normalizeRows(normalizedRotation.m);

	if (currentPass == 2) {
		Vec3 origin;

		api->vertexTransform.transformVerticesFn(api, workMatrix.m, &workTranslation.x, vertexCount, vertices, projected);
		origin.set(0.0f, 0.0f, 0.0f);

		if (viewNormals)
			api->vertexTransform.transformVerticesFn(api, normalizedRotation.m, &origin.x, normalCount, normals, viewNormals);
	} else if ((flags & 0x200) != 0) {
		api->vertexTransform.projectVerticesClippedFn(api, workMatrix.m, &workTranslation.x, vertexCount + 8, vertices, projected);
	} else {
		api->vertexTransform.projectVerticesFn(api, workMatrix.m, &workTranslation.x, vertexCount + 8, vertices, projected);
	}

	flags &= 0xFFEFFFFF;
	status = 1;

	return flags;
}

int Mesh::collectSortedTriangles(int *count, void *records) {
	uint8 *codes = outcodes;
	ProjectedVertex *projected = static_cast<ProjectedVertex *>(currentProjectedVertices);
	TriangleSortRecord *sortRecords = static_cast<TriangleSortRecord *>(triangleSortRecords);
	uint16 *indices = faceVertexIndices;
	int collected = *count;
	TriangleSortRecord **list = static_cast<TriangleSortRecord **>(records) + collected;

	for (int i = 0; i < faceCount; i++) {
		ProjectedVertex *a = &projected[indices[0]];
		ProjectedVertex *b = &projected[indices[1]];
		ProjectedVertex *c = &projected[indices[2]];
		int combined = c->outcode | b->outcode | a->outcode;
		if ((b->outcode & a->outcode & c->outcode) == 0 && (combined & 0x10) == 0
			&& (b->y - c->y) * (a->x - c->x) - (b->x - c->x) * (a->y - c->y) < 0.0f) {
			*codes = combined;

			float depthSum = c->w + b->w + a->w;
			float divisor = (float)((double)depthSum * 0.3333333);
			int64 key = 0;

			if (divisor == 0.0f)
				warning("Mesh::collectSortedTriangles(): zero depth in mesh %s", name);
			else
				key = (int64)(4095.0f - 4096.0f / divisor);

			sortRecords[i].depthKey = (uint16)(key & 0xFFF);
			*list = &sortRecords[i];
			collected++;
			list++;
		}

		indices += 3;
		codes += 3;
	}

	*count = collected;

	return collected;
}

int MeshSprite::create(Mesh *source) {
	mesh = source;

	if (!source->vertices && !source->allocate(5, 4, 1))
		source->api->debugLog.fatalError("Error creating the meshsprite %s", source->name);

	if (source->vertexCount < 5)
		source->api->debugLog.fatalError("Error creating the sprite %s", source->name);

	source->vertexCount = 5;
	source->faceCount = 4;

	uint16 *indices = mesh->faceVertexIndices;

	if (!source->faceUvs)
		source->faceUvs = static_cast<float *>(malloc(0x78));

	float *uvs = source->faceUvs;

	indices[0] = 1;
	indices[1] = 0;
	indices[2] = 2;
	uvs[0] = 0.001f;
	uvs[4] = 0.99f;
	uvs[1] = 0.001f;
	uvs[5] = 0.001f;
	uvs[2] = 0.5f;
	uvs[3] = 0.5f;
	indices[3] = 2;
	indices[4] = 0;
	indices[5] = 4;
	uvs[6] = 0.99f;
	uvs[7] = 0.001f;
	uvs[8] = 0.5f;
	uvs[10] = 0.99f;
	uvs[9] = 0.5f;
	uvs[11] = 0.99f;
	indices[6] = 4;
	indices[7] = 0;
	indices[8] = 3;
	uvs[12] = 0.99f;
	uvs[13] = 0.99f;
	uvs[16] = 0.001f;
	uvs[14] = 0.5f;
	uvs[15] = 0.5f;
	uvs[17] = 0.99f;
	indices[9] = 3;
	indices[10] = 0;
	indices[11] = 1;
	uvs[20] = 0.5f;
	uvs[21] = 0.5f;
	uvs[18] = 0.001f;
	uvs[22] = 0.001f;
	uvs[19] = 0.99f;
	uvs[23] = 0.001f;
	source->groupCount = 1;

	if (!source->groups)
		source->groups = malloc(0x2C);

	MeshGroup *groupArray = static_cast<MeshGroup *>(source->groups);

	groupArray[0].firstIndexOffset = 0;
	groupArray[0].faceCount = 4;

	int result = source->api->verboseLogging;
	if (result)
		return source->api->debugLog.error("Ok Sprite %s", source->name);

	return result;
}

double MeshSprite::update(Scene *scene, Camera *camera) {
	float halfWidth = width * 0.5f;
	float centerX = 0.0f;
	float centerY = 0.0f;
	float halfHeight = -(height * 0.5f);
	Vec3 delta;

	mesh->clearFlags(1536);

	if (useUvRect) {
		camera->target.sub(&delta, &camera->source);
		mesh->workTranslation.set(0.0f, 0.0f, 0.0f);
		halfWidth = (uvRect[2] - uvRect[0]) * 0.005f;
		centerX = uvRect[0] * 0.01f + halfWidth;
		halfHeight = (uvRect[3] - uvRect[1]) * 0.005f;
		centerY = uvRect[1] * 0.01f + halfHeight;
	} else {
		mesh->position.sub(&delta, &camera->source);
		mesh->workTranslation = delta;
		mesh->workTranslation.mulMat3(&camera->viewMatrix);
	}

	mesh->rotation.setIdentity();
	mesh->rotation.m[0] = mesh->scale.x;
	mesh->rotation.m[4] = mesh->scale.y;

	float *vertices = mesh->vertices;

	vertices[0] = centerX;
	vertices[1] = centerY;
	vertices[2] = 0.0f;

	float left = centerX - halfWidth;
	float top = centerY - halfHeight;

	vertices[3] = left;
	vertices[4] = top;
	vertices[5] = 0.0f;

	float right = centerX + halfWidth;

	vertices[6] = right;
	vertices[7] = top;
	vertices[8] = 0.0f;
	vertices[9] = left;

	float bottom = centerY + halfHeight;

	vertices[10] = bottom;
	vertices[11] = 0.0f;
	vertices[12] = right;
	vertices[13] = bottom;
	vertices[14] = 0.0f;

	double result = mesh->workTranslation.z;
	if (result < 0.0 || ((camera->flags & 0x400) != 0 && result >= camera->fogEnd)) {
		mesh->setFlags(1024);

		return 0.0;
	}

	return result;
}

void SkinBone::freeWeights() {
	if ((bone->flags2 & 1) == 0 && weights) {
		free(weights);
		weights = nullptr;
	}
}

bool SkinBone::allocateWeights(int32 count) {
	if (weights)
		free(weights);

	weights = static_cast<float *>(malloc(8 * count));

	return weights != nullptr;
}

int SkinBone::applyToFlesh(Scene *scene, Camera *camera) {
	bone->workTranslation = bone->position;
	memcpy(bone->workMatrix.m, bone->rotation.m, sizeof(bone->workMatrix.m));
	accumulateBoneVertices(0, bone->workMatrix.m, &bone->workTranslation.x, bone->vertexCount, weights, bone->vertices, flesh->vertices);

	return 0;
}

double Skin::deform(Scene *scene, Camera *camera) {
	memset(flesh->vertices, 0, 12 * flesh->vertexCount);

	for (SkinBone *skinBone = bones; skinBone; skinBone = skinBone->next)
		skinBone->applyToFlesh(scene, camera);

	flesh->computeBounds();
	flesh->position.set(0.0f, 0.0f, 0.0f);
	flesh->rotation.setIdentity();

	return -1.0e37f;
}

uint32 Skin::updateNormals(Scene *scene, Camera *camera) {
	uint32 result = 0;

	if (!camera)
		return result;

	if ((flesh->flags & 0x100000) != 0) {
		result = flesh->computeNormals();

		if (normalsCopy && flesh->normals)
			memcpy(normalsCopy, flesh->normals, 12 * flesh->normalCount);
	}

	if ((flesh->flags & 0x80000) != 0) {
		if (flesh->currentPass != 1)
			return flesh->computeNormals();
	} else {
		Vec3 origin;

		origin.set(0.0f, 0.0f, 0.0f);
		flesh->api->vertexTransform.transformVerticesFn(flesh->api, flesh->normalizedRotation.m, &origin.x, flesh->normalCount, normalsCopy, flesh->normals);

		return 0;
	}

	return result;
}

int Mesh::readProperties(Scene *scene, Tokenizer *tokenizer) {
	char token[1024];

	if ((scene->flags & 0x10) != 0)
		clearFlags(0x10002001);

	while (tokenizer->getToken(0, token) >= 0 && scumm_stricmp(token, "}")) {
		if (!scumm_stricmp(token, "{"))
			continue;

		if (!scumm_stricmp(token, "two_side")) {
			flags |= 0x4000000;
		} else if (!scumm_stricmp(token, "one_side")) {
			flags &= ~0x4000000u;
		} else if (!scumm_stricmp(token, "outer_surface")) {
			flags |= 0x40000000;
		} else if (!scumm_stricmp(token, "normal_surface")) {
			flags &= ~0x40000000u;
		} else if (!scumm_stricmp(token, "pickable")) {
			flags |= 0x2000;
			scene->flags |= 0x8000;
		} else if (!scumm_stricmp(token, "static")) {
			flags |= 0x4000;
			scene->flags |= 0x8000;
		} else if (!scumm_stricmp(token, "dinamic")) {
			flags &= ~0x4000u;
		} else if (!scumm_stricmp(token, "background_level")) {
			flags |= 0x200000;
		} else if (!scumm_stricmp(token, "userdata:")) {
			tokenizer->readTypedValues(&userData, 0);
		} else if (!scumm_stricmp(token, "Material")) {
			if (groups) {
				MeshGroup *groupArray = static_cast<MeshGroup *>(groups);
				char materialToken[1024];

				tokenizer->getToken(0, materialToken);
				Common::strlcpy(groupArray[0].materialName, scene->prefixName(materialToken), sizeof(groupArray[0].materialName));
			}
		} else if (!scumm_stricmp(token, "Position")) {
			if (tokenizer->readFloat(&position.x, 0) && tokenizer->readFloat(&position.y, 0))
				tokenizer->readFloat(&position.z, 0);
		} else if (!scumm_stricmp(token, "no_recalc_normals")) {
			flags &= ~0x80000u;
		} else if (!scumm_stricmp(token, "recalc_normals")) {
			flags |= 0x80000;
		} else if (!scumm_stricmp(token, "hidden")) {
			flags |= 1;
		} else if (!scumm_stricmp(token, "visible")) {
			flags &= ~1u;
		} else if (!scumm_stricmp(token, "fake")) {
			flags |= 0x10000000;
		} else if (!scumm_stricmp(token, "nofake")) {
			flags &= 0xEFFFFFFF;
		} else if ((flags & 0x40000) != 0) {
			MeshSprite *sprite = static_cast<MeshSprite *>(attachment);

			if (!scumm_stricmp(token, "Size")) {
				if (tokenizer->readFloat(&sprite->width, 0) && tokenizer->readFloat(&sprite->height, 0))
					tokenizer->readFloat(&sprite->unk000C[0], 0);
			} else if (!scumm_stricmp(token, "Aspect")) {
				if (tokenizer->readFloat(&sprite->unk000C[1], 0) && tokenizer->readFloat(&sprite->unk000C[2], 0))
					tokenizer->readFloat(&sprite->unk000C[3], 0);
			} else if (!scumm_stricmp(token, "locked")) {
				sprite->useUvRect = 1;
			} else if (!scumm_stricmp(token, "rect")) {
				tokenizer->readFloat(&sprite->uvRect[0], 0);
				tokenizer->readFloat(&sprite->uvRect[1], 0);
				tokenizer->readFloat(&sprite->uvRect[2], 0);
				tokenizer->readFloat(&sprite->uvRect[3], 0);
			}
		}
	}

	if ((!vertexCount || !faceCount) && (flags & 0x60000) == 0)
		api->debugLog.showMessage("Del tuo! la mesh %s esiste solo nel .scn...piallala!!!", name);

	return 1;
}

int Mesh::computeFaceNormals() {
	if (currentPass != 2)
		return 0;

	if ((flags & 0x10000) != 0)
		return 0;

	if (!faceNormals) {
		faceNormals = static_cast<float *>(malloc(12 * (faceCount + 12)));
		if (!faceNormals)
			return 0;
	}

	ProjectedVertex *projected = static_cast<ProjectedVertex *>(currentProjectedVertices);

	for (int i = 0; i < faceCount + 12; i++) {
		uint16 *indices = &faceVertexIndices[3 * i];
		Vec3 pointA;
		Vec3 pointB;
		Vec3 pointC;
		Vec3 edgeAC;
		Vec3 edgeAB;
		Vec3 cross;
		Vec3 unit;

		pointA.set(projected[indices[0]].x, projected[indices[0]].y, projected[indices[0]].w);
		pointB.set(projected[indices[1]].x, projected[indices[1]].y, projected[indices[1]].w);
		pointC.set(projected[indices[2]].x, projected[indices[2]].y, projected[indices[2]].w);
		pointC.sub(&edgeAC, &pointA);
		pointB.sub(&edgeAB, &pointA);
		edgeAB.cross(&cross, &edgeAC);
		cross.normalizeTo(&unit);
		faceNormals[3 * i] = unit.x;
		faceNormals[3 * i + 1] = unit.y;
		faceNormals[3 * i + 2] = unit.z;
	}

	return 1;
}

Mesh::~Mesh() {
	ListIterator iterator;

	iterator.list = &properties;
	iterator.valid = false;
	iterator.init(0, 0, true, 1);

	void **entry = (iterator.*(iterator.nextFunc))();
	for (iterator.valid = entry != nullptr; entry; iterator.valid = entry != nullptr) {
		void *value = entry[1];
		if (value)
			delete static_cast<Property *>(value);

		if (entry != value && (properties.flags & 2) == 0)
			delete static_cast<ListNode *>(static_cast<void *>(entry));

		entry = (iterator.*(iterator.nextFunc))();
	}

	properties.clear(false);

	if ((flags & 0x20000) == 0) {
		if (viewNormals) {
			free(viewNormals);
			viewNormals = nullptr;
		}

		if (lightAccumulators) {
			free(lightAccumulators);
			lightAccumulators = nullptr;
		}

		if (projectedVertices[0]) {
			free(projectedVertices[0]);
			projectedVertices[0] = nullptr;
		}
	}

	if ((flags & 0x10000) != 0) {
		if (vertices) {
			free(vertices);
			vertices = nullptr;
		}

		if (normals) {
			free(normals);
			normals = nullptr;
		}
	}

	if ((flags2 & 1) == 0) {
		if (vertices) {
			free(vertices);
			vertices = nullptr;
		}

		if (projectedVertices[0]) {
			free(projectedVertices[0]);
			projectedVertices[0] = nullptr;
		}

		if (normals) {
			free(normals);
			normals = nullptr;
		}

		if (faceNormals) {
			free(faceNormals);
			faceNormals = nullptr;
		}

		if (normalInfo) {
			free(normalInfo);
			normalInfo = nullptr;
		}

		if (vertexRunLengths) {
			free(vertexRunLengths);
			vertexRunLengths = nullptr;
		}

		if (faceVertexIndices) {
			free(faceVertexIndices);
			faceVertexIndices = nullptr;
		}

		if (faceFlags) {
			free(faceFlags);
			faceFlags = nullptr;
		}

		if ((flags & 0x40) != 0 && faceNormalIndices) {
			free(faceNormalIndices);
			faceNormalIndices = nullptr;
		}

		if (faceUvs) {
			free(faceUvs);
			faceUvs = nullptr;
		}

		if (triangleSortRecords) {
			free(triangleSortRecords);
			triangleSortRecords = nullptr;
		}

		if (outcodes) {
			free(outcodes);
			outcodes = nullptr;
		}

		if (groups) {
			free(groups);
			groups = nullptr;
		}
	}

	if ((flags & 0x20000) != 0) {
		SkinBone *skinBone = static_cast<SkinBone *>(attachment);

		skinBone->freeWeights();
		delete skinBone;
	}

	if ((flags & 0x10000) != 0) {
		Skin *skin = static_cast<Skin *>(attachment);
		if (skin->normalsCopy) {
			free(skin->normalsCopy);
			skin->normalsCopy = nullptr;
		}

		delete skin;
	}

	if ((flags & 0x40000) != 0)
		delete static_cast<MeshSprite *>(attachment);

	if ((flags2 & 0x80000000) != 0)
		delete static_cast<SensorSphere *>(attachment);

	attachment = nullptr;
}

Mesh *Mesh::clone(Scene *scene, const char *cloneName, char *prefix, Mesh *target) {
	char sourceName[256];
	Mesh *result = target;

	Common::strlcpy(sourceName, cloneName, sizeof(sourceName));

	if (!result)
		result = scene->createMesh(sourceName);

	memcpy(&result->flags, &flags, (char *)(&projectedMax + 1) - (char *)&flags);
	result->flags2 |= 1;
	result->unk0208 = unk0208;
	result->flags |= 0x100080;

	if ((flags & 0x20000) != 0) {
		SkinBone *sourceBone = static_cast<SkinBone *>(attachment);
		SkinBone *newBone = new SkinBone();

		result->attachment = newBone;
		newBone->bone = result;
		Common::strlcpy(newBone->name, Scene::makeCloneName(api, sourceBone->flesh->name, prefix), sizeof(newBone->name));
		newBone->weights = sourceBone->weights;

		char *fleshName = Scene::makeCloneName(api, sourceBone->flesh->name, prefix);
		ObjectNode *existing = scene->meshes.head;
		while (existing) {
			if (!scumm_stricmp(fleshName, existing->name))
				break;

			existing = existing->nextLink;
		}

		if (!existing) {
			Mesh *fleshClone = sourceBone->flesh->clone(scene, fleshName, prefix, nullptr);
			if (!fleshClone) {
				warning("Mesh::clone(): cannot clone flesh mesh of %s", name);

				return nullptr;
			}

			strncpy(fleshClone->name, fleshName, 32);

			if (scene->meshes.head) {
				scene->meshes.tail->nextLink = fleshClone;
				fleshClone->prevLink = scene->meshes.tail;
				fleshClone->nextLink = nullptr;
				scene->meshes.count++;
				scene->meshes.tail = fleshClone;
			} else {
				scene->meshes.head = fleshClone;
				scene->meshes.tail = fleshClone;
				fleshClone->nextLink = nullptr;
				fleshClone->prevLink = nullptr;
				scene->meshes.count = 1;
			}
		}

		Common::strlcpy(newBone->name, fleshName, sizeof(newBone->name));
		newBone->flesh = scene->findMesh(fleshName);
		if (!newBone->flesh) {
			api->debugLog.error("IMPOSSIBILE! Can't find Flesh mesh %s cloning %s", newBone->name, name);

			return nullptr;
		}

		Skin *skin = static_cast<Skin *>(newBone->flesh->attachment);
		if (skin->bones) {
			skin->lastBone->next = newBone;
			newBone->prev = skin->lastBone;
			newBone->next = nullptr;
			skin->lastBone = newBone;
			skin->boneCount++;

			return result;
		}

		skin->bones = newBone;
		skin->lastBone = newBone;
		newBone->next = nullptr;
		newBone->prev = nullptr;
		skin->boneCount = 1;

		return result;
	}

	int32 slots = vertexCount + 8;
	uint8 *projected = static_cast<uint8 *>(malloc(48 * slots));
	if (!projected)
		return nullptr;

	memset(projected, 0, 4 * ((uint32)(48 * slots) >> 2));

	for (int pass = 0; pass < 3; pass++) {
		result->projectedVertices[pass] = projected;
		projected += 16 * slots;
	}

	uint32 normalBytes = 16 * (normalCount + 8);

	viewNormals = static_cast<float *>(malloc(normalBytes));
	lightAccumulators = static_cast<float *>(malloc(normalBytes));

	if ((flags & 0x10000) != 0) {
		Skin *skin = new Skin();

		result->attachment = skin;
		skin->flesh = result;
		result->vertices = static_cast<float *>(malloc(12 * (vertexCount + 8)));
		if (!result->vertices)
			return nullptr;

		uint32 copyBytes = 12 * (normalCount + 8);

		skin->normalsCopy = static_cast<float *>(malloc(copyBytes));
		result->normals = static_cast<float *>(malloc(copyBytes));
	}

	if ((flags & 0x40000) != 0) {
		MeshSprite *sprite = new MeshSprite();

		result->attachment = sprite;
		*sprite = *static_cast<MeshSprite *>(attachment);
		sprite->mesh = result;
	}

	if ((flags2 & 0x80000000) != 0) {
		SensorSphere *sphere = new SensorSphere();

		result->attachment = sphere;
		*sphere = *static_cast<SensorSphere *>(attachment);
		sphere->mesh = result;
		sphere->centerPointer = nullptr;
		sphere->tickStamp = 0.0f;
	}

	return result;
}

MeshPart *Mesh::createPart(int kind, void *owner) {
	MeshPart *part = new MeshPart();

	part->api = api;
	part->kindTag = kTagMesh;
	part->matrixPointer = rotation.m;
	part->positionPointer = &position.x;
	part->owner = this;
	part->object = this;
	part->objectName = name;

	if ((flags & 0x10000) != 0)
		static_cast<Skin *>(attachment)->owner = owner;

	return part;
}

uint16 *Mesh::makeBoundingBox(float *boxVertices, uint16 *boxIndices, float *minimum, float *maximum, int16 vertexBase) {
	if (boxVertices) {
		boxVertices[0] = minimum[0];
		boxVertices[1] = maximum[1];
		boxVertices[2] = maximum[2];
		boxVertices[3] = minimum[0];
		boxVertices[4] = maximum[1];
		boxVertices[5] = minimum[2];
		boxVertices[6] = maximum[0];
		boxVertices[7] = maximum[1];
		boxVertices[8] = minimum[2];
		boxVertices[9] = maximum[0];
		boxVertices[10] = maximum[1];
		boxVertices[11] = maximum[2];
		boxVertices[12] = minimum[0];
		boxVertices[13] = minimum[1];
		boxVertices[14] = maximum[2];
		boxVertices[15] = minimum[0];
		boxVertices[16] = minimum[1];
		boxVertices[17] = minimum[2];
		boxVertices[18] = maximum[0];
		boxVertices[19] = minimum[1];
		boxVertices[20] = minimum[2];
		boxVertices[21] = maximum[0];
		boxVertices[22] = minimum[1];
		boxVertices[23] = maximum[2];
	}

	if (!boxIndices)
		return boxIndices;

	static const uint16 boxFaces[36] = {
		0, 1, 2, 0, 2, 3, 4, 6, 5, 4, 7, 6,
		1, 5, 6, 1, 6, 2, 0, 3, 7, 0, 7, 4,
		2, 6, 7, 2, 7, 3, 0, 4, 1, 1, 4, 5
	};

	for (int i = 0; i < 36; i++)
		boxIndices[i] = boxFaces[i] + vertexBase;

	return boxIndices + 38;
}

Property *Mesh::findProperty(const char *propertyName) {
	if (!properties.count)
		initProperties();

	return static_cast<Property *>(properties.find(propertyName, 2));
}

void *Mesh::initProperties() {
	properties.append(new Property("position", 262156, &position.x), 0);
	properties.append(new Property("posX", 131076, &position.x), 0);
	properties.append(new Property("posY", 131076, &position.y), 0);
	properties.append(new Property("posZ", 131076, &position.z), 0);

	return properties.append(new Property("rotation", 327716, rotation.m), 0);
}

} // End of namespace E3d
} // End of namespace ZeroComico
