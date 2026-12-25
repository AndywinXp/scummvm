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
#include "zerocomico/e3d/camera_light.h"

namespace ZeroComico {
namespace E3d {

void Camera::destroyMembers() {
	properties.clear(false);
}

void Light::destroyMembers() {
	properties.clear(false);
	excludedMeshes.clear();
	view.properties.clear(false);
}

Camera::Camera() {
	api = nullptr;
	name[0] = 0;
	tag = 0;
	nextLink = nullptr;
	prevLink = nullptr;
	source.z = 0.0f;
	source.y = 0.0f;
	source.x = 0.0f;
	target.z = 0.0f;
	target.y = 0.0f;
	target.x = 0.0f;
	aspect = 0.0f;
	focalAspect = 0.0f;
	focal = 0.0f;
	fogColor.b = 0.0f;
	fogColor.g = 0.0f;
	fogColor.r = 0.0f;
	field4C = 0;
	field50 = 0;
	field54 = 0;
	field58 = 0;
	field5C = 0;
	field60 = 0;
	field64 = 0;
	field68 = 0;
	flags = 0;
	target.z = 1.0f;
	roll = 0.0f;
	fov = 48.0f;
	buildViewMatrix(&source.x, &target.x, 0.0f);
	setProjection(0.0f, 0.0f, 0.0f, 0.0f);
	farDepth = 1.0f;
	invFarDepth = 1.0f;
	fogStart = 100.0f;
	fogEnd = 1000.0f;
	fogColor.r = 0.2f;
	fogColor.g = 0.2f;
	fogColor.b = 0.2f;
	userData = nullptr;
	rangesFar = -1.0f;
}

void *Camera::loadPayload(Scene *scene, void *payload) {
	const uint8 *data = static_cast<const uint8 *>(payload);
	const uint8 *cursor = nullptr;

	source.x = READ_LE_FLOAT32(data);
	source.y = READ_LE_FLOAT32(data + 4);
	source.z = READ_LE_FLOAT32(data + 8);
	target.x = READ_LE_FLOAT32(data + 12);
	target.y = READ_LE_FLOAT32(data + 16);
	target.z = READ_LE_FLOAT32(data + 20);
	roll = READ_LE_FLOAT32(data + 24);
	fov = READ_LE_FLOAT32(data + 28);

	if (READ_LE_UINT32(data + 32) == 0xF0F01234u) {
		fogStart = READ_LE_FLOAT32(data + 36);
		fogEnd = READ_LE_FLOAT32(data + 40);
		cursor = data + 44;
	} else {
		cursor = data + 32;
	}

	float rollRadians = static_cast<float>(static_cast<double>(static_cast<float>(roll * 3.141592653589793)) * 0.005555555555555556);

	buildViewMatrix(&source.x, &target.x, rollRadians);
	setProjection(0.0f, 0.0f, 0.0f, 0.0f);

	while (READ_LE_UINT32(cursor) != 0xFFFFED00)
		cursor += 4;

	return const_cast<uint8 *>(cursor + 4);
}

int Camera::parse(Scene *scene, Tokenizer *tokenizer) {
	char word[1024];

	while (tokenizer->getToken(0, word) >= 0 && scumm_stricmp(word, "}") != 0) {
		if (scumm_stricmp(word, "{") == 0)
			continue;

		if (scumm_stricmp(word, "Source") == 0) {
			if (tokenizer->readFloat(&source.x, 0)) {
				if (tokenizer->readFloat(&source.y, 0))
					tokenizer->readFloat(&source.z, 0);
			}
		} else if (scumm_stricmp(word, "Target") == 0) {
			if (tokenizer->readFloat(&target.x, 0) && tokenizer->readFloat(&target.y, 0))
				tokenizer->readFloat(&target.z, 0);
		} else if (scumm_stricmp(word, "FOV") == 0) {
			tokenizer->readFloat(&fov, 0);
		} else if (scumm_stricmp(word, "Roll") == 0) {
			tokenizer->readFloat(&roll, 0);
		} else if (scumm_stricmp(word, "Aspect") == 0) {
			tokenizer->readFloat(&focal, 0);
			tokenizer->readFloat(&focalAspect, 0);
		} else if (scumm_stricmp(word, "Ranges") == 0) {
			tokenizer->readFloat(&fogStart, 0);
			tokenizer->readFloat(&fogEnd, 0);
		} else if (scumm_stricmp(word, "linear_fog") == 0) {
			if (tokenizer->readFloat(&fogColor.r, 0)) {
				if (tokenizer->readFloat(&fogColor.g, 0)) {
					if (tokenizer->readFloat(&fogColor.b, 0)) {
						float *channels[3] = { &fogColor.r, &fogColor.g, &fogColor.b };

						for (int i = 0; i < 3; ++i) {
							float value = *channels[i];

							if (!(value >= 0.0f))
								value = 0.0f;

							if (value > 255.0f)
								value = 255.0f;

							*channels[i] = value;
						}

						Vec3 colorVector;
						Vec3 scaled;

						colorVector.x = fogColor.r;
						colorVector.y = fogColor.g;
						colorVector.z = fogColor.b;
						colorVector.scale(&scaled, 0.0039215689f);
						fogColor.r = scaled.x;
						fogColor.g = scaled.y;
						fogColor.b = scaled.z;
					}
				}
			}

			flags |= 0x200;
		} else if (scumm_stricmp(word, "geometric_dcue") == 0) {
			flags |= 0x400;
		} else if (scumm_stricmp(word, "userdata:") == 0) {
			tokenizer->readTypedValues(&userData, 0);
		}
	}

	return 1;
}

int Camera::updateView() {
	float rollRadians = static_cast<float>(static_cast<double>(static_cast<float>(roll * 3.141592653589793)) * 0.005555555555555556);

	buildViewMatrix(&source.x, &target.x, rollRadians);

	return 0;
}

int Camera::setProjection(float width, float height, float fieldOfView, float aspectRatio) {
	float projectionWidth = width;
	float projectionHeight = height;
	float projectionAspect = aspectRatio;

	if (projectionWidth == 0.0f)
		projectionWidth = 320.0f;

	if (projectionHeight == 0.0f)
		projectionHeight = 200.0f;

	if (projectionAspect == 0.0f) {
		if (projectionWidth == 0.0f) {
			warning("Camera::setProjection(): zero projection width");
		} else {
			float scaledHeight = projectionHeight * 640.0f;
			float scaledWidth = projectionWidth * 480.0f;

			projectionAspect = scaledHeight / scaledWidth;
		}
	}

	if (fieldOfView != 0.0f)
		fov = fieldOfView;

	aspect = projectionAspect;

	float halfFov = fov * 0.5f;
	float halfFovPi = static_cast<float>(halfFov * 3.141592653589793);
	float halfFovRadians = static_cast<float>(halfFovPi * 0.005555555555555556);
	double tangent = tan(static_cast<double>(halfFovRadians));

	if (tangent == 0.0) {
		warning("Camera::setProjection(): zero tangent for field of view %f", fov);

		return 0;
	}

	float halfWidth = projectionWidth * 0.5f;
	float focalLength = static_cast<float>(halfWidth / tangent);

	focal = focalLength;
	focalAspect = -(focalLength * projectionAspect);

	return 0;
}

int Camera::applyDepthCue(Mesh *mesh) {
	float *accumulators = mesh->lightAccumulators;
	float *vertex = static_cast<float *>(mesh->projectedVertices[0]);
	float *runStart = vertex;
	int position = 0;

	if (accumulators) {
		uint8 defaultRun = 1;
		uint8 *runLengths = mesh->vertexRunLengths;
		int runStep = 1;
		int runCounter = 0;

		if (!runLengths) {
			runLengths = &defaultRun;
			runStep = 0;
		}

		if (mesh->currentPass == 2)
			return 0;

		float nearDepth = fogStart * invFarDepth;
		float farLimit = fogEnd * invFarDepth;
		float depthScale = 0.0f;

		if (farLimit - nearDepth == 0.0f) {
			warning("Camera::applyDepthCue(): fog start equals fog end");
		} else {
			depthScale = 1.0f / (farLimit - nearDepth);
		}

		if (mesh->normalCount > 0) {
			while (true) {
				if ((*reinterpret_cast<uint8 *>(vertex) & 0x10) == 0) {
					float depthValue = 1.0f / vertex[3];

					if (depthValue < farLimit) {
						if (depthValue > nearDepth) {
							float factor = 1.0f - (depthValue - nearDepth) * depthScale;

							accumulators[0] = factor * accumulators[0];
							accumulators[1] = factor * accumulators[1];
							accumulators[2] = factor * accumulators[2];
						}
					} else {
						accumulators[0] = 0.0f;
						accumulators[1] = 0.0f;
						accumulators[2] = 0.0f;
					}
				}

				if (!runCounter) {
					runCounter = *runLengths;
					runLengths += runStep;
					runStart += 4;
				}

				--runCounter;
				++position;
				accumulators += 4;

				if (position >= mesh->normalCount)
					break;

				vertex = runStart;
			}
		}
	}

	return 1;
}

Vec3 *Camera::unproject(Vec3 *out, int x, int y, int width, int height) {
	float viewAngle = fov;
	Vec3 sourcePoint;
	Vec3 targetPoint;
	Vec3 upVector;
	Vec3 right;
	Vec3 up;
	Vec3 forward;
	Vec3 scratch;
	Vec3 normalized;
	Vec3 scaledUp;
	Vec3 scaledRight;
	Vec3 direction;
	int pixelWidth = width;
	int pixelHeight = height;

	sourcePoint.x = source.x;
	sourcePoint.y = source.y;
	sourcePoint.z = source.z;
	targetPoint.x = target.x;
	targetPoint.y = target.y;
	upVector.x = 0.0f;
	upVector.y = 1.0f;
	upVector.z = 0.0f;
	right.x = right.y = right.z = 0.0f;
	up.x = up.y = up.z = 0.0f;
	forward.x = forward.y = forward.z = 0.0f;
	scaledUp.x = scaledUp.y = scaledUp.z = 0.0f;
	scaledRight.x = scaledRight.y = scaledRight.z = 0.0f;
	direction.x = direction.y = direction.z = 0.0f;
	targetPoint.z = target.z;

	if (pixelWidth <= -1)
		pixelWidth = static_cast<int>(static_cast<int64>(api->windowWidth));

	if (pixelHeight <= -1)
		pixelHeight = static_cast<int>(static_cast<int64>(api->windowHeight));

	float viewHalfAngle = viewAngle * 0.5f;
	float viewRadians = static_cast<float>(viewHalfAngle * 0.0174532925199433);
	double tangent = tan(static_cast<double>(viewRadians));

	if (pixelWidth == 0 || pixelHeight == 0 || tangent == 0.0) {
		warning("Camera::unproject(): invalid viewport size %d x %d", pixelWidth, pixelHeight);

		return out;
	}

	float halfHeight = static_cast<float>(0.5 / tangent);

	Vec3 *difference = targetPoint.sub(&scratch, &sourcePoint);

	forward = *difference->normalizeTo(&normalized);
	right = *upVector.cross(&scratch, &forward);
	up = *forward.cross(&scratch, &right);
	right = *right.normalizeTo(&scratch);
	up = *up.normalizeTo(&scratch);

	float verticalFactor = (static_cast<float>(pixelHeight - 1) - static_cast<float>(y) - static_cast<float>(pixelHeight) * 0.5f) / static_cast<float>(pixelHeight) * halfHeight;

	scaledUp = *up.scale(&scratch, verticalFactor);

	float horizontalFactor = (static_cast<float>(x) - static_cast<float>(pixelWidth) * 0.5f) / static_cast<float>(pixelWidth) * (1.0f / halfHeight);

	scaledRight = *right.scale(&scratch, horizontalFactor);
	direction = *scaledUp.add(&scratch, &scaledRight);
	direction.addAssign(&forward);

	Vec3 *result = direction.normalizeTo(&scratch);

	direction.x = result->x;
	direction.y = result->y;
	direction.z = result->z;
	out->x = direction.x;
	out->y = direction.y;
	out->z = direction.z;

	return out;
}

int Camera::destroy() {
	if (userData) {
		free(userData);
		userData = nullptr;
	}

	ListIterator iterator;

	iterator.list = &properties;
	iterator.valid = false;
	iterator.init(0, nullptr, true, 1);

	void **entry = (iterator.*iterator.nextFunc)();

	iterator.valid = entry != nullptr;

	while (entry) {
		void **value = static_cast<void **>(entry[1]);

		if (value)
			operator delete(entry[1]);

		if (entry != value && (properties.flags & 2) == 0)
			operator delete(entry);

		entry = (iterator.*iterator.nextFunc)();
		iterator.valid = entry != nullptr;
	}

	properties.clear(false);

	return 0;
}

float *Camera::buildViewMatrix(float *eyePosition, float *targetPosition, float rollAngle) {
	Vec3 *eye = reinterpret_cast<Vec3 *>(eyePosition);
	Vec3 *targetPoint = reinterpret_cast<Vec3 *>(targetPosition);
	Vec3 scratch;
	float rowMajorHorizontal[9];
	float rowMajorPitch[9];
	float rowMajorRoll[9];
	Matrix3 combined;

	Vec3 *difference = targetPoint->sub(&scratch, eye);
	Vec3 delta;

	delta.x = difference->x;
	delta.y = difference->y;
	delta.z = difference->z;

	float zz = delta.z * delta.z;
	float xx = delta.x * delta.x;
	float sumSquares = delta.y * delta.y + zz + xx;
	float length = 0.0f;

	if (sumSquares != 0.0f)
		length = static_cast<float>(sqrt(sumSquares));

	float horizontal = static_cast<float>(sqrt(zz + xx));

	if (length == 0.0f)
		length = 0.0001f;

	if (horizontal == 0.0f)
		horizontal = 0.000099999997f;

	rowMajorHorizontal[1] = 0.0f;
	rowMajorHorizontal[3] = 0.0f;
	rowMajorHorizontal[4] = 1.0f;
	rowMajorHorizontal[5] = 0.0f;
	rowMajorHorizontal[7] = 0.0f;
	rowMajorPitch[0] = 1.0f;
	rowMajorPitch[1] = 0.0f;
	rowMajorPitch[2] = 0.0f;
	rowMajorPitch[3] = 0.0f;
	rowMajorPitch[6] = 0.0f;

	float horizontalDirection = delta.x / horizontal;

	rowMajorHorizontal[0] = delta.z / horizontal;
	rowMajorHorizontal[2] = -horizontalDirection;
	rowMajorHorizontal[6] = horizontalDirection;
	rowMajorHorizontal[8] = rowMajorHorizontal[0];

	float horizontalRatio = horizontal / length;
	float verticalRatio = delta.y / length;

	rowMajorPitch[4] = horizontalRatio;
	rowMajorPitch[8] = horizontalRatio;
	rowMajorPitch[5] = -verticalRatio;
	rowMajorPitch[7] = verticalRatio;

	combined.multiply(rowMajorPitch, rowMajorHorizontal);

	double negatedRoll = -rollAngle;
	float negatedRollFloat = static_cast<float>(negatedRoll);

	rowMajorRoll[2] = 0.0f;
	rowMajorRoll[5] = 0.0f;
	rowMajorRoll[6] = 0.0f;
	rowMajorRoll[7] = 0.0f;
	rowMajorRoll[8] = 1.0f;

	double sine = sin(static_cast<double>(negatedRollFloat));

	rowMajorRoll[0] = static_cast<float>(cos(negatedRoll));
	rowMajorRoll[1] = static_cast<float>(sine);
	rowMajorRoll[3] = static_cast<float>(-sine);
	rowMajorRoll[4] = rowMajorRoll[0];

	return viewMatrix.multiply(rowMajorRoll, combined.m);
}

Camera *Camera::clone(Scene *scene, const char *cloneName, Camera *destination) {
	Camera *result = destination;

	if (!result)
		result = scene->createCamera(cloneName);

	result->flags = flags;
	result->source = source;
	result->target = target;
	result->field4C = field4C;
	result->field50 = field50;
	result->field54 = field54;
	result->field58 = field58;
	result->field5C = field5C;
	result->field60 = field60;
	result->field64 = field64;
	result->field68 = field68;
	result->roll = roll;
	result->fov = fov;
	result->viewMatrix = viewMatrix;
	result->focal = focal;
	result->focalAspect = focalAspect;
	result->aspect = aspect;
	result->farDepth = farDepth;
	result->invFarDepth = invFarDepth;
	result->rangesFar = rangesFar;
	result->fogStart = fogStart;
	result->fogEnd = fogEnd;
	result->fogColor = fogColor;
	result->flags |= 2;

	return result;
}

Light *Light::clone(Scene *scene, const char *cloneName, Light *destination) {
	Light *result = destination;

	if (!result)
		result = scene->createLight(cloneName);

	result->flags = flags;
	result->color = color;
	result->multiplier = multiplier;
	result->nearRange = nearRange;
	result->farRange = farRange;
	result->hotspot = hotspot;
	result->falloff = falloff;
	result->factorRangeMin = factorRangeMin;
	result->factorRangeMax = factorRangeMax;
	result->litmapMaterial = litmapMaterial;
	result->litmapMaterialIndex = litmapMaterialIndex;
	result->unk0060[0] = unk0060[0];
	result->unk0060[1] = unk0060[1];
	result->excludedCount = excludedCount;
	result->excludedIds[0] = excludedIds[0];
	result->excludedIds[1] = excludedIds[1];
	result->excludedIds[2] = excludedIds[2];
	result->excludedIds[3] = excludedIds[3];
	result->view = view;
	result->excludedMeshes.copyFrom(&excludedMeshes);
	result->flags |= 0x4000;

	return result;
}

Material *Light::getShadowMapMaterial(Scene *scene) {
	E3dApi *owner = scene->api;
	Material *result = owner->shadowMapMaterial;

	if (!result) {
		Scene::parseFormatted(scene, "material e3d_shadowmap_material { none ShadowMap { size 256 256 bilinear persp } transparency { modulate } }");
		result = scene->findMaterial("e3d_shadowmap_material");
		owner->shadowMapMaterial = result;
	}

	return result;
}

Light::Light() {
	api = nullptr;
	name[0] = 0;
	tag = 0;
	nextLink = nullptr;
	prevLink = nullptr;
	color.b = 0.0f;
	color.g = 0.0f;
	color.r = 0.0f;
	multiplier = 0.0f;
	nearRange = 0.0f;
	farRange = 0.0f;
	hotspot = 0.0f;
	falloff = 0.0f;
	litmapMaterial = nullptr;
	litmapMaterialIndex = 0;
	unk0060[0] = 0;
	unk0060[1] = 0;
	userData = nullptr;
	factorRangeMin = 0.0f;
	excludedCount = 0;
	flags = 0x2000;
	factorRangeMax = 1.0f;
	excludedIds[0] = -1;
	excludedIds[1] = -1;
	excludedIds[2] = -1;
	excludedIds[3] = -1;
}

void *Light::loadPayload(Scene *scene, void *payload) {
	const uint8 *data = static_cast<const uint8 *>(payload);

	getShadowMapMaterial(scene);
	flags = (READ_LE_UINT32(data) & 0xFFFFDFF7) | 0x2000;
	color.r = READ_LE_FLOAT32(data + 4);
	color.g = READ_LE_FLOAT32(data + 8);
	color.b = READ_LE_FLOAT32(data + 12);
	view.source.x = READ_LE_FLOAT32(data + 16);
	view.source.y = READ_LE_FLOAT32(data + 20);
	view.source.z = READ_LE_FLOAT32(data + 24);
	view.target.x = READ_LE_FLOAT32(data + 28);
	view.target.y = READ_LE_FLOAT32(data + 32);
	view.target.z = READ_LE_FLOAT32(data + 36);
	multiplier = READ_LE_FLOAT32(data + 40);
	nearRange = READ_LE_FLOAT32(data + 44);
	farRange = READ_LE_FLOAT32(data + 48);
	hotspot = READ_LE_FLOAT32(data + 52);
	falloff = READ_LE_FLOAT32(data + 56);

	const uint8 *cursor = data + 60;

	if ((flags & 0x100) != 0) {
		int32 excludedTotal = static_cast<int32>(READ_LE_UINT32(cursor));

		cursor += 4;
		excludedMeshes.reset();
		excludedMeshes.reserve(excludedTotal);

		for (int32 i = 0; i < excludedTotal; ++i) {
			char meshName[32];

			memcpy(meshName, cursor, sizeof(meshName));
			cursor += 32;

			for (ObjectNode *node = scene->meshes.head; node; node = node->nextLink) {
				if (scumm_stricmp(meshName, node->name) == 0) {
					excludedMeshes.addUnique(node);

					break;
				}
			}
		}
	}

	view.fov = falloff;

	if (!litmapMaterial) {
		Common::String materialName = Common::String::format("litmap_%s", name);

		litmapMaterial = scene->createMaterial(materialName.c_str());
		scene->addMaterial(litmapMaterial);
	}

	litmapMaterial->flagsB |= 0x200;

	if (!litmapMaterial->texture) {
		Common::String textureName = Common::String::format("*littxt_%s", name);

		litmapMaterial->texture = litmapMaterial->createTexture(textureName.c_str(), nullptr);

		if (!litmapMaterial->texture)
			return nullptr;

		litmapMaterial->flagsD |= 2;
		litmapMaterial->texture->width = 32;
		litmapMaterial->texture->height = 32;
	}

	while (READ_LE_UINT32(cursor) != 0xFFFFED00)
		cursor += 4;

	return const_cast<uint8 *>(cursor + 4);
}

int Light::parse(Scene *scene, Tokenizer *tokenizer) {
	char word[1024];
	char buffer[1024];
	char targetName[1024];
	char sourceName[1024];
	char options[1024];
	int textureWidth = 0;
	int textureHeight = 0;
	int slot = 0;

	getShadowMapMaterial(scene);

	if ((scene->flags & 0x10) != 0) {
		flags = 0;
		excludedCount = 0;
	}

	if (!litmapMaterial) {
		Common::String materialName = Common::String::format("litmap_%s", name);

		litmapMaterial = scene->createMaterial(materialName.c_str());
		scene->addMaterial(litmapMaterial);
	}

	litmapMaterial->flagsB |= 0x200;

	while (tokenizer->getToken(0, word) >= 0 && scumm_stricmp(word, "}") != 0) {
		if (scumm_stricmp(word, "{") == 0)
			continue;

		if (scumm_stricmp(word, "NoAttenuation") == 0) {
			flags &= ~0x10u;
		} else if (scumm_stricmp(word, "Attenuation") == 0) {
			flags |= 0x10;
		} else if (scumm_stricmp(word, "Omni") == 0) {
			flags &= ~1u;
		} else if (scumm_stricmp(word, "SpotLight") == 0) {
			flags |= 1;
		} else if (scumm_stricmp(word, "fake") == 0) {
			flags |= 0x1000;
		} else if (scumm_stricmp(word, "nofake") == 0) {
			flags &= ~0x1000u;
		} else if (scumm_stricmp(word, "ON") == 0) {
			flags &= ~2u;
		} else if (scumm_stricmp(word, "OFF") == 0) {
			flags |= 2;
		} else if (scumm_stricmp(word, "Dinamic") == 0) {
			flags |= 0x80;
		} else if (scumm_stricmp(word, "Static") == 0) {
			flags &= ~0x80u;
		} else if (scumm_stricmp(word, "Source") == 0) {
			if (tokenizer->readFloat(&view.source.x, 0)) {
				if (tokenizer->readFloat(&view.source.y, 0))
					tokenizer->readFloat(&view.source.z, 0);
			}
		} else if (scumm_stricmp(word, "Target") == 0) {
			if (tokenizer->readFloat(&view.target.x, 0) && tokenizer->readFloat(&view.target.y, 0))
				tokenizer->readFloat(&view.target.z, 0);
		} else if (scumm_stricmp(word, "Color") == 0) {
			if (tokenizer->readFloat(&color.r, 0) && tokenizer->readFloat(&color.g, 0)) {
				if (tokenizer->readFloat(&color.b, 0)) {
					float *channels[3] = { &color.r, &color.g, &color.b };

					for (int i = 0; i < 3; ++i) {
						float value = *channels[i];

						if (!(value >= 0.0f))
							value = 0.0f;

						if (value > 1.0f)
							value = 1.0f;

						*channels[i] = value;
					}

					Vec3 colorVector;
					Vec3 scaled;

					colorVector.x = color.r;
					colorVector.y = color.g;
					colorVector.z = color.b;
					colorVector.scale(&scaled, 1.0f);
					color.r = scaled.x;
					color.g = scaled.y;
					color.b = scaled.z;
				}
			}
		} else if (scumm_stricmp(word, "FOV") == 0) {
			tokenizer->readFloat(&view.fov, 0);
			falloff = view.fov;
		} else if (scumm_stricmp(word, "Roll") == 0) {
			tokenizer->readFloat(&view.roll, 0);
		} else if (scumm_stricmp(word, "Multiplier") == 0) {
			tokenizer->readFloat(&multiplier, 0);
		} else if (scumm_stricmp(word, "Ranges") == 0) {
			tokenizer->readFloat(&nearRange, 0);
			tokenizer->readFloat(&farRange, 0);
		} else if (scumm_stricmp(word, "HotSpot") == 0) {
			tokenizer->readFloat(&hotspot, 0);
		} else if (scumm_stricmp(word, "FallOff") == 0) {
			tokenizer->readFloat(&falloff, 0);
			view.fov = falloff;
		} else if (scumm_stricmp(word, "FactorRanges") == 0) {
			tokenizer->readFloat(&factorRangeMin, 0);
			tokenizer->readFloat(&factorRangeMax, 0);
		} else if (scumm_stricmp(word, "Material") == 0) {
			if (!litmapMaterial->readProperties(scene, tokenizer))
				return scene->api->debugLog.error("Error light Material material script");

			litmapMaterial->flagsB |= 0x200;
		} else if (scumm_stricmp(word, "ResetStatus") == 0) {
			litmapMaterial->flagsB &= 0xFE3F;
			flags &= 0xFFFFDFB7;
		} else if (scumm_stricmp(word, "Size") == 0) {
			tokenizer->readInt(&textureWidth, 0);
			tokenizer->readInt(&textureHeight, 0);
		} else if (scumm_stricmp(word, "userdata:") == 0) {
			tokenizer->readTypedValues(&userData, 0);
		} else if (scumm_stricmp(word, "ExcludeByPrefix") == 0) {
			tokenizer->getToken(0, buffer);

			if (excludedCount >= 0 && excludedCount < 4)
				excludedIds[excludedCount] = Scene::namePrefixTag(buffer);
			else
				warning("Light::parse(): exclusion slot %d out of range", excludedCount);

			int newCount = excludedCount + 1;

			excludedCount = newCount;

			if (newCount >= 4)
				excludedCount = newCount - 1;
		} else if (scumm_stricmp(word, "ExcludeByPrefixSlot") == 0) {
			tokenizer->readInt(&slot, 0);
			tokenizer->getToken(0, buffer);

			if (slot >= 0 && slot < excludedCount)
				excludedIds[slot] = Scene::namePrefixTag(buffer);

			if (!excludedCount)
				excludedCount = 1;
		} else if (scumm_stricmp(word, "link") == 0) {
			tokenizer->getToken(0, targetName);
			tokenizer->getToken(0, sourceName);
			tokenizer->getToken(0, options);

			if (!properties.count)
				initProperties();

			if (!PropertyLink::create(scene, &properties, targetName, sourceName, options))
				scene->api->debugLog.error("Error trying to link properties in object %s", name);
		}
	}

	if (!litmapMaterial->texture) {
		Common::String textureName = Common::String::format("*littxt_%s", name);

		litmapMaterial->texture = litmapMaterial->createTexture(textureName.c_str(), nullptr);

		if (!litmapMaterial->texture)
			return scene->api->debugLog.error("Error creating texture in material %s", name);

		litmapMaterial->flagsD |= 2;

		if (textureWidth)
			litmapMaterial->texture->width = textureWidth;
		else
			litmapMaterial->texture->width = 32;

		if (textureHeight) {
			litmapMaterial->texture->height = textureHeight;

			return 1;
		}

		litmapMaterial->texture->height = 32;
	}

	return 1;
}

void Light::maskAccumulator(float *accumulator, int mask) {
	uint32 bits = 0;

	memcpy(&bits, accumulator, sizeof(bits));
	bits &= static_cast<uint32>(mask);
	memcpy(accumulator, &bits, sizeof(bits));
}

int Light::illuminateMeshOmniAttenuated(Mesh *mesh, int mask, Matrix3 *matrix) {
	Vec3 *normals = reinterpret_cast<Vec3 *>(mesh->normals);
	Vec3 *vertices = reinterpret_cast<Vec3 *>(mesh->vertices);
	NormalInfo *normalInfo = static_cast<NormalInfo *>(mesh->normalInfo);
	float *accumulators = mesh->lightAccumulators;
	float *viewNormals = mesh->viewNormals;
	Vec3 scratch;
	Vec3 relative;
	Vec3 localSource;
	Vec3 delta;
	Vec3 lightColor;
	Vec3 distance;
	LightCache cache;

	memset(&cache, 0, sizeof(cache));
	relative.x = relative.y = relative.z = 0.0f;
	localSource.x = localSource.y = localSource.z = 0.0f;
	delta.x = delta.y = delta.z = 0.0f;

	relative = *view.source.sub(&scratch, &mesh->position);
	localSource = *relative.mulMat3TransposedTo(&scratch, &mesh->normalizedRotation);
	cache.init(this, &localSource, nullptr, nullptr);

	bool lit = false;

	if ((mesh->flags & 0x10000) != 0 || (mesh->flags2 & 0x20) != 0) {
		lit = true;
	} else {
		distance = *localSource.sub(&scratch, &mesh->boundCenter);

		if (distance.dot(&distance) < mesh->boundRadiusSquared) {
			lit = true;
		} else {
			Vec3 *corner = &vertices[mesh->vertexCount];

			for (int i = 0; i < 8; ++i) {
				distance = *cache.sourceLocal.sub(&scratch, corner);

				if (distance.dot(&distance) < cache.farSquared) {
					lit = true;

					break;
				}

				++corner;
			}
		}
	}

	if (!lit)
		return 0;

	uint8 defaultRun = 1;
	uint8 *runLengths = mesh->vertexRunLengths;
	int runStep = 1;
	int runCounter = 0;

	if (!runLengths) {
		runLengths = &defaultRun;
		runStep = 0;
	}

	lightColor = *color.scale(&scratch, multiplier);

	if (mesh->normalCount <= 0)
		return 1;

	float *viewNormal = viewNormals + 1;

	for (int i = 0; i < mesh->normalCount; ++i) {
		int currentMask = mask;

		if (!mask && (normalInfo->lightingFlags & 4) != 0) {
			normals->mulMat3Swapped(matrix, reinterpret_cast<Vec3 *>(viewNormal));
			currentMask = 0;
		}

		if ((normalInfo->lightingFlags & 1) != 0) {
			if (!runCounter) {
				delta = *localSource.sub(&scratch, vertices);
				runCounter = *runLengths;
				runLengths += runStep;
				++vertices;
				currentMask = mask;
			}

			--runCounter;
			maskAccumulator(&accumulators[0], currentMask);
			maskAccumulator(&accumulators[1], currentMask);
			maskAccumulator(&accumulators[2], currentMask);

			float squared = static_cast<float>(delta.dot(&delta));

			if (squared < cache.farSquared) {
				float attenuated = 0.0f;
				bool shade = false;

				if (squared <= cache.nearSquared) {
					float length = 1.0f;

					if (squared != 0.0f)
						length = static_cast<float>(sqrt(squared));

					cache.invLengthCache = 1.0f / length;
					attenuated = static_cast<float>(normals->dot(&delta) * cache.invLengthCache);
					shade = true;
				} else {
					float length = static_cast<float>(sqrt(squared));

					cache.invLengthCache = 1.0f / length;

					float lambert = static_cast<float>(normals->dot(&delta) * cache.invLengthCache);

					if (lambert > 0.0f) {
						float rangeFraction = (length - static_cast<float>(cache.nearRange)) * static_cast<float>(cache.invRange);

						attenuated = lambert * (1.0f - rangeFraction);
						shade = true;
					}
				}

				if (shade && attenuated > 0.0f) {
					float value = lightColor.x * attenuated + accumulators[0];

					accumulators[0] = value;

					if (value > 1.0f)
						accumulators[0] = 1.0f;

					value = lightColor.y * attenuated + accumulators[1];
					accumulators[1] = value;

					if (value > 1.0f)
						accumulators[1] = 1.0f;

					value = attenuated * lightColor.z + accumulators[2];
					accumulators[2] = value;

					if (value > 1.0f)
						accumulators[2] = 1.0f;
				}
			}
		}

		viewNormal += 4;
		++normalInfo;
		accumulators += 4;
		++normals;
	}

	return 1;
}

void LightCache::init(Light *light, const Vec3 *sourcePoint, const Vec3 *targetPoint, const Vec3 *directionVector) {
	if (light->nearRange != 0.0f && light->farRange > static_cast<double>(light->nearRange)) {
		float nearValue = light->nearRange;

		nearRange = nearValue;
		nearSquared = nearValue * nearValue;
		farSquared = light->farRange * light->farRange;

		float rangeDelta = light->farRange - nearValue;

		if (rangeDelta == 0.0f) {
			warning("LightCache::init(): empty light range");
			invRange = 0.0;
		} else {
			invRange = 1.0f / rangeDelta;
		}
	}

	if ((light->flags & 1) != 0) {
		float hotRadians = static_cast<float>(light->hotspot * 3.141592653589793);
		float hotDegrees = static_cast<float>(hotRadians * 0.005555555555555556);
		float fallRadians = static_cast<float>(light->falloff * 3.141592653589793);
		float fallDegrees = static_cast<float>(fallRadians * 0.005555555555555556);

		hotHalfAngle = hotDegrees * 0.5f;
		fallHalfAngle = fallDegrees * 0.5f;
		cosHot = cos(hotHalfAngle);
		cosFall = cos(fallHalfAngle);

		float angleDelta = static_cast<float>(fallHalfAngle) - static_cast<float>(hotHalfAngle);

		if (angleDelta <= 0.0f)
			invAngleDelta = 0.0;
		else
			invAngleDelta = 1.0f / angleDelta;
	}

	if (sourcePoint) {
		sourceLocal.x = sourcePoint->x;
		sourceLocal.y = sourcePoint->y;
		sourceLocal.z = sourcePoint->z;
	}

	if (targetPoint) {
		targetLocal.x = targetPoint->x;
		targetLocal.y = targetPoint->y;
		targetLocal.z = targetPoint->z;
	}

	if (directionVector) {
		direction.x = directionVector->x;
		direction.y = directionVector->y;
		direction.z = directionVector->z;
	}
}

int Light::illuminateMeshOmni(Mesh *mesh, int mask, Matrix3 *matrix) {
	Vec3 *normals = reinterpret_cast<Vec3 *>(mesh->normals);
	Vec3 *vertices = reinterpret_cast<Vec3 *>(mesh->vertices);
	NormalInfo *normalInfo = static_cast<NormalInfo *>(mesh->normalInfo);
	float *accumulators = mesh->lightAccumulators;
	float *viewNormals = mesh->viewNormals;
	Vec3 scratch;
	Vec3 relative;
	Vec3 localSource;
	Vec3 delta;
	Vec3 lightColor;
	float farSquared = 0.0f;

	delta.x = delta.y = delta.z = 0.0f;
	relative.x = relative.y = relative.z = 0.0f;
	localSource.x = localSource.y = localSource.z = 0.0f;

	if (nearRange != 0.0f && farRange > static_cast<double>(nearRange))
		farSquared = farRange * farRange;

	relative = *view.source.sub(&scratch, &mesh->position);
	localSource = *relative.mulMat3TransposedTo(&scratch, &mesh->normalizedRotation);

	uint8 defaultRun = 1;
	uint8 *runLengths = mesh->vertexRunLengths;
	int runStep = 1;
	int runCounter = 0;

	if (!runLengths) {
		runLengths = &defaultRun;
		runStep = 0;
	}

	lightColor = *color.scale(&scratch, multiplier);

	if (mesh->normalCount > 0) {
		float *viewNormal = viewNormals + 1;

		for (int i = 0; i < mesh->normalCount; ++i) {
			int currentMask = mask;

			if (!mask && (normalInfo->lightingFlags & 4) != 0)
				normals->mulMat3Swapped(matrix, reinterpret_cast<Vec3 *>(viewNormal));

			if ((normalInfo->lightingFlags & 1) != 0) {
				if (!runCounter) {
					delta = *localSource.sub(&scratch, vertices);
					runCounter = *runLengths;
					++vertices;
					currentMask = mask;
					runLengths += runStep;
				}

				--runCounter;
				maskAccumulator(&accumulators[0], currentMask);
				maskAccumulator(&accumulators[1], currentMask);
				maskAccumulator(&accumulators[2], currentMask);

				float squared = static_cast<float>(delta.dot(&delta));

				if (squared < farSquared) {
					float length = 1.0f;

					if (squared != 0.0f)
						length = static_cast<float>(sqrt(squared));

					float inverseLength = 1.0f / length;
					float lambert = static_cast<float>(normals->dot(&delta) * inverseLength);

					if (lambert > 0.0f) {
						float value = lightColor.x * lambert + accumulators[0];

						accumulators[0] = value;

						if (value > 1.0f)
							accumulators[0] = 1.0f;

						value = lightColor.y * lambert + accumulators[1];
						accumulators[1] = value;

						if (value > 1.0f)
							accumulators[1] = 1.0f;

						value = lambert * lightColor.z + accumulators[2];
						accumulators[2] = value;

						if (value > 1.0f)
							accumulators[2] = 1.0f;
					}
				}
			}

			viewNormal += 4;
			accumulators += 4;
			++normalInfo;
			++normals;
		}
	}

	return 1;
}

int Light::illuminateMeshSpotAttenuated(Mesh *mesh, int mask, Matrix3 *matrix) {
	Vec3 *normals = reinterpret_cast<Vec3 *>(mesh->normals);
	Vec3 *vertices = reinterpret_cast<Vec3 *>(mesh->vertices);
	NormalInfo *normalInfo = static_cast<NormalInfo *>(mesh->normalInfo);
	float *accumulators = mesh->lightAccumulators;
	float *viewNormals = mesh->viewNormals;
	Vec3 scratch;
	Vec3 relative;
	Vec3 localSource;
	Vec3 localTarget;
	Vec3 axis;
	Vec3 delta;
	Vec3 lightColor;
	Vec3 distance;
	LightCache cache;

	memset(&cache, 0, sizeof(cache));
	relative.x = relative.y = relative.z = 0.0f;
	delta.x = delta.y = delta.z = 0.0f;
	localSource.x = localSource.y = localSource.z = 0.0f;
	localTarget.x = localTarget.y = localTarget.z = 0.0f;

	relative = *view.source.sub(&scratch, &mesh->position);
	localSource = *relative.mulMat3TransposedTo(&scratch, &mesh->normalizedRotation);
	relative = *view.target.sub(&scratch, &mesh->position);
	localTarget = *relative.mulMat3TransposedTo(&scratch, &mesh->normalizedRotation);
	axis = *localTarget.sub(&scratch, &localSource);
	axis = *axis.normalizeTo(&scratch);
	cache.init(this, &localSource, &localTarget, &axis);

	bool lit = false;

	if ((mesh->flags & 0x10000) != 0 || (mesh->flags2 & 0x20) != 0) {
		lit = true;
	} else {
		distance = *localSource.sub(&scratch, &mesh->boundCenter);

		if (distance.dot(&distance) < mesh->boundRadiusSquared) {
			lit = true;
		} else {
			Vec3 *corner = &vertices[mesh->vertexCount];

			for (int i = 0; i < 8; ++i) {
				distance = *cache.sourceLocal.sub(&scratch, corner);

				if (distance.dot(&distance) < cache.farSquared) {
					lit = true;

					break;
				}

				++corner;
			}
		}
	}

	if (!lit)
		return 0;

	uint8 defaultRun = 1;
	uint8 *runLengths = mesh->vertexRunLengths;
	int runStep = 1;
	int runCounter = 0;

	if (!runLengths) {
		runLengths = &defaultRun;
		runStep = 0;
	}

	lightColor = *color.scale(&scratch, multiplier);

	if (mesh->normalCount <= 0)
		return 1;

	float *viewNormal = viewNormals + 1;

	for (int i = 0; i < mesh->normalCount; ++i) {
		int currentMask = mask;

		if (!mask && (normalInfo->lightingFlags & 4) != 0)
			normals->mulMat3Swapped(matrix, reinterpret_cast<Vec3 *>(viewNormal));

		if ((normalInfo->lightingFlags & 1) != 0) {
			if (!runCounter) {
				delta = *localSource.sub(&scratch, vertices);
				runCounter = *runLengths;
				++vertices;
				currentMask = mask;
				runLengths += runStep;
			}

			--runCounter;
			maskAccumulator(&accumulators[0], currentMask);
			maskAccumulator(&accumulators[1], currentMask);
			maskAccumulator(&accumulators[2], currentMask);

			float squared = static_cast<float>(delta.dot(&delta));
			float attenuated = 0.0f;

			if (squared < cache.farSquared) {
				if (squared > cache.nearSquared) {
					float length = static_cast<float>(sqrt(squared));

					cache.invLengthCache = 1.0f / length;

					float lambert = static_cast<float>(normals->dot(&delta) * cache.invLengthCache);

					if (lambert > 0.0f) {
						float rangeFraction = (length - static_cast<float>(cache.nearRange)) * static_cast<float>(cache.invRange);

						attenuated = lambert * (1.0f - rangeFraction);
					}
				} else {
					float length = 1.0f;

					if (squared != 0.0f)
						length = static_cast<float>(sqrt(squared));

					cache.invLengthCache = 1.0f / length;
					attenuated = static_cast<float>(normals->dot(&delta) * cache.invLengthCache);
				}
			}

			if (attenuated > 0.0f) {
				float cone = static_cast<float>(-delta.dot(&axis) * cache.invLengthCache);
				float factor = 0.0f;
				bool shade = false;

				if (cone >= cache.cosHot) {
					factor = 1.0f;
					shade = true;
				} else if (cone >= cache.cosFall) {
					float angleOffset = static_cast<float>(acos(static_cast<double>(cone)) - cache.hotHalfAngle);
					float angleFraction = angleOffset * static_cast<float>(cache.invAngleDelta);

					factor = 1.0f - angleFraction;

					if (factor > 0.0f)
						shade = true;
				}

				if (shade) {
					float scaled = factor * attenuated;
					float value = lightColor.x * scaled + accumulators[0];

					accumulators[0] = value;

					if (value > 1.0f)
						accumulators[0] = 1.0f;

					value = lightColor.y * scaled + accumulators[1];
					accumulators[1] = value;

					if (value > 1.0f)
						accumulators[1] = 1.0f;

					value = scaled * lightColor.z + accumulators[2];
					accumulators[2] = value;

					if (value > 1.0f)
						accumulators[2] = 1.0f;
				}
			}
		}

		viewNormal += 4;
		accumulators += 4;
		++normalInfo;
		++normals;
	}

	return 1;
}

int Light::illuminateMeshSpot(Mesh *mesh, int mask, Matrix3 *matrix) {
	Vec3 *normals = reinterpret_cast<Vec3 *>(mesh->normals);
	Vec3 *vertices = reinterpret_cast<Vec3 *>(mesh->vertices);
	NormalInfo *normalInfo = static_cast<NormalInfo *>(mesh->normalInfo);
	float *accumulators = mesh->lightAccumulators;
	float *viewNormals = mesh->viewNormals;
	Vec3 scratch;
	Vec3 relative;
	Vec3 localSource;
	Vec3 localTarget;
	Vec3 axis;
	Vec3 delta;
	Vec3 lightColor;
	LightCache cache;

	memset(&cache, 0, sizeof(cache));
	relative.x = relative.y = relative.z = 0.0f;
	delta.x = delta.y = delta.z = 0.0f;
	localSource.x = localSource.y = localSource.z = 0.0f;
	localTarget.x = localTarget.y = localTarget.z = 0.0f;
	cache.init(this, nullptr, nullptr, nullptr);

	relative = *view.source.sub(&scratch, &mesh->position);
	localSource = *relative.mulMat3TransposedTo(&scratch, &mesh->normalizedRotation);
	relative = *view.target.sub(&scratch, &mesh->position);
	localTarget = *relative.mulMat3TransposedTo(&scratch, &mesh->normalizedRotation);
	axis = *localTarget.sub(&scratch, &localSource);
	axis = *axis.normalizeTo(&scratch);

	uint8 defaultRun = 1;
	uint8 *runLengths = mesh->vertexRunLengths;
	int runStep = 1;
	int runCounter = 0;

	if (!runLengths) {
		runLengths = &defaultRun;
		runStep = 0;
	}

	lightColor = *color.scale(&scratch, multiplier);

	if (mesh->normalCount <= 0)
		return 1;

	float *viewNormal = viewNormals + 1;

	for (int i = 0; i < mesh->normalCount; ++i) {
		int currentMask = mask;

		if (!mask && (normalInfo->lightingFlags & 4) != 0)
			normals->mulMat3Swapped(matrix, reinterpret_cast<Vec3 *>(viewNormal));

		if ((normalInfo->lightingFlags & 1) != 0) {
			if (!runCounter) {
				delta = *localSource.sub(&scratch, vertices);
				runCounter = *runLengths;
				++vertices;
				currentMask = mask;
				runLengths += runStep;
			}

			--runCounter;
			maskAccumulator(&accumulators[0], currentMask);
			maskAccumulator(&accumulators[1], currentMask);
			maskAccumulator(&accumulators[2], currentMask);

			float squared = static_cast<float>(delta.dot(&delta));

			if (squared < cache.farSquared) {
				float length = 1.0f;

				if (squared != 0.0f)
					length = static_cast<float>(sqrt(squared));

				cache.invLengthCache = 1.0f / length;

				float lambert = static_cast<float>(normals->dot(&delta) * cache.invLengthCache);

				if (lambert > 0.0f) {
					float cone = static_cast<float>(-delta.dot(&axis) * cache.invLengthCache);
					float factor = 0.0f;
					bool shade = false;

					if (cone >= cache.cosHot) {
						factor = 1.0f;
						shade = true;
					} else if (cone >= cache.cosFall) {
						float angleOffset = static_cast<float>(acos(static_cast<double>(cone)) - cache.hotHalfAngle);
						float angleFraction = angleOffset * static_cast<float>(cache.invAngleDelta);

						factor = 1.0f - angleFraction;

						if (factor > 0.0f)
							shade = true;
					}

					if (shade) {
						float scaled = factor * lambert;
						float value = lightColor.x * scaled + accumulators[0];

						accumulators[0] = value;

						if (value > 1.0f)
							accumulators[0] = 1.0f;

						value = lightColor.y * scaled + accumulators[1];
						accumulators[1] = value;

						if (value > 1.0f)
							accumulators[1] = 1.0f;

						value = scaled * lightColor.z + accumulators[2];
						accumulators[2] = value;

						if (value > 1.0f)
							accumulators[2] = 1.0f;
					}
				}
			}
		}

		viewNormal += 4;
		normalInfo++;
		accumulators += 4;
		++normals;
	}

	return 1;
}

Light::~Light() {
	if (userData) {
		free(userData);
		userData = nullptr;
	}

	ListIterator iterator;

	iterator.list = &properties;
	iterator.valid = false;
	iterator.init(0, nullptr, true, 1);

	void **entry = (iterator.*iterator.nextFunc)();

	iterator.valid = entry != nullptr;

	while (entry) {
		void **value = static_cast<void **>(entry[1]);

		if (value)
			operator delete(entry[1]);

		if (entry != value && (properties.flags & 2) == 0)
			operator delete(entry);

		entry = (iterator.*iterator.nextFunc)();
		iterator.valid = entry != nullptr;
	}

	properties.clear(false);
}

BodyPart *Camera::createPart(const char *partName, int kind) {
	BodyPart *result = nullptr;

	if (scumm_stricmp(partName, "target") != 0) {
		result = new CameraPart();
		result->kindTag = kTagCamera;
		result->positionPointer = &source.x;
	} else {
		result = new TargetPart();
		result->kindTag = kTagTargetPart;
		result->positionPointer = &target.x;
	}

	result->api = api;
	result->matrixPointer = nullptr;
	result->owner = this;
	result->object = this;
	result->objectName = name;

	return result;
}

BodyPart *Light::createPart(const char *partName, int kind) {
	BodyPart *result = nullptr;

	if (scumm_stricmp(partName, "target") != 0) {
		result = new LightPart();
		result->kindTag = kTagLight;
		result->positionPointer = &view.source.x;
	} else {
		result = new TargetPart();
		result->kindTag = kTagTargetPart;
		result->positionPointer = &view.target.x;
	}

	result->api = api;
	result->matrixPointer = nullptr;
	result->owner = this;
	result->object = this;
	result->objectName = name;

	return result;
}

Property *Light::findProperty(const char *propertyName) {
	if (!properties.count)
		initProperties();

	return static_cast<Property *>(properties.find(propertyName, kListStringNoCase));
}

int Light::initProperties() {
	properties.append(new Property("color", 262156, &color), 0);
	properties.append(new Property("colorR", 131076, &color.r), 0);
	properties.append(new Property("colorG", 131076, &color.g), 0);

	properties.append(new Property("colorB", 131076, &color.b), 0);

	return 0;
}

Property *Camera::findProperty(const char *propertyName) {
	if (!properties.count)
		initProperties();

	return static_cast<Property *>(properties.find(propertyName, kListStringNoCase));
}

void Camera::initProperties() {
}

} // End of namespace E3d
} // End of namespace ZeroComico
