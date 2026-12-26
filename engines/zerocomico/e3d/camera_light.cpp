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
	_properties.clear(false);
}

void Light::destroyMembers() {
	_properties.clear(false);
	_excludedMeshes.clear();
	_view._properties.clear(false);
}

Camera::Camera() {
	_api = nullptr;
	_name[0] = 0;
	_tag = 0;
	_nextLink = nullptr;
	_prevLink = nullptr;
	_source._z = 0.0f;
	_source._y = 0.0f;
	_source._x = 0.0f;
	_target._z = 0.0f;
	_target._y = 0.0f;
	_target._x = 0.0f;
	_aspect = 0.0f;
	_focalAspect = 0.0f;
	_focal = 0.0f;
	_fogColor._b = 0.0f;
	_fogColor._g = 0.0f;
	_fogColor._r = 0.0f;
	_flags = 0;
	_target._z = 1.0f;
	_roll = 0.0f;
	_fov = 48.0f;
	buildViewMatrix(&_source._x, &_target._x, 0.0f);
	setProjection(0.0f, 0.0f, 0.0f, 0.0f);
	_farDepth = 1.0f;
	_invFarDepth = 1.0f;
	_fogStart = 100.0f;
	_fogEnd = 1000.0f;
	_fogColor._r = 0.2f;
	_fogColor._g = 0.2f;
	_fogColor._b = 0.2f;
	_userData = nullptr;
	_rangesFar = -1.0f;
}

void *Camera::loadPayload(Scene *scene, void *payload) {
	const uint8 *data = static_cast<const uint8 *>(payload);
	const uint8 *cursor = nullptr;

	_source._x = READ_LE_FLOAT32(data);
	_source._y = READ_LE_FLOAT32(data + 4);
	_source._z = READ_LE_FLOAT32(data + 8);
	_target._x = READ_LE_FLOAT32(data + 12);
	_target._y = READ_LE_FLOAT32(data + 16);
	_target._z = READ_LE_FLOAT32(data + 20);
	_roll = READ_LE_FLOAT32(data + 24);
	_fov = READ_LE_FLOAT32(data + 28);

	if (READ_LE_UINT32(data + 32) == 0xF0F01234u) {
		_fogStart = READ_LE_FLOAT32(data + 36);
		_fogEnd = READ_LE_FLOAT32(data + 40);
		cursor = data + 44;
	} else {
		cursor = data + 32;
	}

	float rollRadians = static_cast<float>(static_cast<double>(static_cast<float>(_roll * 3.141592653589793)) * 0.005555555555555556);

	buildViewMatrix(&_source._x, &_target._x, rollRadians);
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
			if (tokenizer->readFloat(&_source._x, 0)) {
				if (tokenizer->readFloat(&_source._y, 0))
					tokenizer->readFloat(&_source._z, 0);
			}
		} else if (scumm_stricmp(word, "Target") == 0) {
			if (tokenizer->readFloat(&_target._x, 0) && tokenizer->readFloat(&_target._y, 0))
				tokenizer->readFloat(&_target._z, 0);
		} else if (scumm_stricmp(word, "FOV") == 0) {
			tokenizer->readFloat(&_fov, 0);
		} else if (scumm_stricmp(word, "Roll") == 0) {
			tokenizer->readFloat(&_roll, 0);
		} else if (scumm_stricmp(word, "Aspect") == 0) {
			tokenizer->readFloat(&_focal, 0);
			tokenizer->readFloat(&_focalAspect, 0);
		} else if (scumm_stricmp(word, "Ranges") == 0) {
			tokenizer->readFloat(&_fogStart, 0);
			tokenizer->readFloat(&_fogEnd, 0);
		} else if (scumm_stricmp(word, "linear_fog") == 0) {
			if (tokenizer->readFloat(&_fogColor._r, 0)) {
				if (tokenizer->readFloat(&_fogColor._g, 0)) {
					if (tokenizer->readFloat(&_fogColor._b, 0)) {
						float *channels[3] = { &_fogColor._r, &_fogColor._g, &_fogColor._b };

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

						colorVector._x = _fogColor._r;
						colorVector._y = _fogColor._g;
						colorVector._z = _fogColor._b;
						colorVector.scale(&scaled, 0.0039215689f);
						_fogColor._r = scaled._x;
						_fogColor._g = scaled._y;
						_fogColor._b = scaled._z;
					}
				}
			}

			_flags |= 0x200;
		} else if (scumm_stricmp(word, "geometric_dcue") == 0) {
			_flags |= 0x400;
		} else if (scumm_stricmp(word, "userdata:") == 0) {
			tokenizer->readTypedValues(&_userData, 0);
		}
	}

	return 1;
}

int Camera::updateView() {
	float rollRadians = static_cast<float>(static_cast<double>(static_cast<float>(_roll * 3.141592653589793)) * 0.005555555555555556);

	buildViewMatrix(&_source._x, &_target._x, rollRadians);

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
		_fov = fieldOfView;

	_aspect = projectionAspect;

	float halfFov = _fov * 0.5f;
	float halfFovPi = static_cast<float>(halfFov * 3.141592653589793);
	float halfFovRadians = static_cast<float>(halfFovPi * 0.005555555555555556);
	double tangent = tan(static_cast<double>(halfFovRadians));

	if (tangent == 0.0) {
		warning("Camera::setProjection(): zero tangent for field of view %f", _fov);

		return 0;
	}

	float halfWidth = projectionWidth * 0.5f;
	float focalLength = static_cast<float>(halfWidth / tangent);

	_focal = focalLength;
	_focalAspect = -(focalLength * projectionAspect);

	return 0;
}

int Camera::applyDepthCue(Mesh *mesh) {
	float *accumulators = mesh->_lightAccumulators;
	float *vertex = static_cast<float *>(mesh->_projectedVertices[0]);
	float *runStart = vertex;
	int position = 0;

	if (accumulators) {
		uint8 defaultRun = 1;
		uint8 *runLengths = mesh->_vertexRunLengths;
		int runStep = 1;
		int runCounter = 0;

		if (!runLengths) {
			runLengths = &defaultRun;
			runStep = 0;
		}

		if (mesh->_currentPass == 2)
			return 0;

		float nearDepth = _fogStart * _invFarDepth;
		float farLimit = _fogEnd * _invFarDepth;
		float depthScale = 0.0f;

		if (farLimit - nearDepth == 0.0f) {
			warning("Camera::applyDepthCue(): fog start equals fog end");
		} else {
			depthScale = 1.0f / (farLimit - nearDepth);
		}

		if (mesh->_normalCount > 0) {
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

				if (position >= mesh->_normalCount)
					break;

				vertex = runStart;
			}
		}
	}

	return 1;
}

Vec3 *Camera::unproject(Vec3 *out, int x, int y, int width, int height) {
	float viewAngle = _fov;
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

	sourcePoint._x = _source._x;
	sourcePoint._y = _source._y;
	sourcePoint._z = _source._z;
	targetPoint._x = _target._x;
	targetPoint._y = _target._y;
	upVector._x = 0.0f;
	upVector._y = 1.0f;
	upVector._z = 0.0f;
	right._x = right._y = right._z = 0.0f;
	up._x = up._y = up._z = 0.0f;
	forward._x = forward._y = forward._z = 0.0f;
	scaledUp._x = scaledUp._y = scaledUp._z = 0.0f;
	scaledRight._x = scaledRight._y = scaledRight._z = 0.0f;
	direction._x = direction._y = direction._z = 0.0f;
	targetPoint._z = _target._z;

	if (pixelWidth <= -1)
		pixelWidth = static_cast<int>(static_cast<int64>(_api->_windowWidth));

	if (pixelHeight <= -1)
		pixelHeight = static_cast<int>(static_cast<int64>(_api->_windowHeight));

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

	direction._x = result->_x;
	direction._y = result->_y;
	direction._z = result->_z;
	out->_x = direction._x;
	out->_y = direction._y;
	out->_z = direction._z;

	return out;
}

int Camera::destroy() {
	if (_userData) {
		free(_userData);
		_userData = nullptr;
	}

	ListIterator iterator;

	iterator._list = &_properties;
	iterator._valid = false;
	iterator.init(0, nullptr, true, 1);

	void **entry = (iterator.*iterator._nextFunc)();

	iterator._valid = entry != nullptr;

	while (entry) {
		void **value = static_cast<void **>(entry[1]);

		if (value)
			operator delete(entry[1]);

		if (entry != value && (_properties._flags & 2) == 0)
			operator delete(entry);

		entry = (iterator.*iterator._nextFunc)();
		iterator._valid = entry != nullptr;
	}

	_properties.clear(false);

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

	delta._x = difference->_x;
	delta._y = difference->_y;
	delta._z = difference->_z;

	float zz = delta._z * delta._z;
	float xx = delta._x * delta._x;
	float sumSquares = delta._y * delta._y + zz + xx;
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

	float horizontalDirection = delta._x / horizontal;

	rowMajorHorizontal[0] = delta._z / horizontal;
	rowMajorHorizontal[2] = -horizontalDirection;
	rowMajorHorizontal[6] = horizontalDirection;
	rowMajorHorizontal[8] = rowMajorHorizontal[0];

	float horizontalRatio = horizontal / length;
	float verticalRatio = delta._y / length;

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

	return _viewMatrix.multiply(rowMajorRoll, combined._m);
}

Camera *Camera::clone(Scene *scene, const char *cloneName, Camera *destination) {
	Camera *result = destination;

	if (!result)
		result = scene->createCamera(cloneName);

	result->_flags = _flags;
	result->_source = _source;
	result->_target = _target;
	result->_roll = _roll;
	result->_fov = _fov;
	result->_viewMatrix = _viewMatrix;
	result->_focal = _focal;
	result->_focalAspect = _focalAspect;
	result->_aspect = _aspect;
	result->_farDepth = _farDepth;
	result->_invFarDepth = _invFarDepth;
	result->_rangesFar = _rangesFar;
	result->_fogStart = _fogStart;
	result->_fogEnd = _fogEnd;
	result->_fogColor = _fogColor;
	result->_flags |= 2;

	return result;
}

Light *Light::clone(Scene *scene, const char *cloneName, Light *destination) {
	Light *result = destination;

	if (!result)
		result = scene->createLight(cloneName);

	result->_flags = _flags;
	result->_color = _color;
	result->_multiplier = _multiplier;
	result->_nearRange = _nearRange;
	result->_farRange = _farRange;
	result->_hotspot = _hotspot;
	result->_falloff = _falloff;
	result->_factorRangeMin = _factorRangeMin;
	result->_factorRangeMax = _factorRangeMax;
	result->_litmapMaterial = _litmapMaterial;
	result->_litmapMaterialIndex = _litmapMaterialIndex;
	result->_excludedCount = _excludedCount;
	result->_excludedIds[0] = _excludedIds[0];
	result->_excludedIds[1] = _excludedIds[1];
	result->_excludedIds[2] = _excludedIds[2];
	result->_excludedIds[3] = _excludedIds[3];
	result->_view = _view;
	result->_excludedMeshes.copyFrom(&_excludedMeshes);
	result->_flags |= 0x4000;

	return result;
}

Material *Light::getShadowMapMaterial(Scene *scene) {
	E3dApi *owner = scene->_api;
	Material *result = owner->_shadowMapMaterial;

	if (!result) {
		Scene::parseFormatted(scene, "material e3d_shadowmap_material { none ShadowMap { size 256 256 bilinear persp } transparency { modulate } }");
		result = scene->findMaterial("e3d_shadowmap_material");
		owner->_shadowMapMaterial = result;
	}

	return result;
}

Light::Light() {
	_api = nullptr;
	_name[0] = 0;
	_tag = 0;
	_nextLink = nullptr;
	_prevLink = nullptr;
	_color._b = 0.0f;
	_color._g = 0.0f;
	_color._r = 0.0f;
	_multiplier = 0.0f;
	_nearRange = 0.0f;
	_farRange = 0.0f;
	_hotspot = 0.0f;
	_falloff = 0.0f;
	_litmapMaterial = nullptr;
	_litmapMaterialIndex = 0;
	_userData = nullptr;
	_factorRangeMin = 0.0f;
	_excludedCount = 0;
	_flags = 0x2000;
	_factorRangeMax = 1.0f;
	_excludedIds[0] = -1;
	_excludedIds[1] = -1;
	_excludedIds[2] = -1;
	_excludedIds[3] = -1;
}

void *Light::loadPayload(Scene *scene, void *payload) {
	const uint8 *data = static_cast<const uint8 *>(payload);

	getShadowMapMaterial(scene);
	_flags = (READ_LE_UINT32(data) & 0xFFFFDFF7) | 0x2000;
	_color._r = READ_LE_FLOAT32(data + 4);
	_color._g = READ_LE_FLOAT32(data + 8);
	_color._b = READ_LE_FLOAT32(data + 12);
	_view._source._x = READ_LE_FLOAT32(data + 16);
	_view._source._y = READ_LE_FLOAT32(data + 20);
	_view._source._z = READ_LE_FLOAT32(data + 24);
	_view._target._x = READ_LE_FLOAT32(data + 28);
	_view._target._y = READ_LE_FLOAT32(data + 32);
	_view._target._z = READ_LE_FLOAT32(data + 36);
	_multiplier = READ_LE_FLOAT32(data + 40);
	_nearRange = READ_LE_FLOAT32(data + 44);
	_farRange = READ_LE_FLOAT32(data + 48);
	_hotspot = READ_LE_FLOAT32(data + 52);
	_falloff = READ_LE_FLOAT32(data + 56);

	const uint8 *cursor = data + 60;

	if ((_flags & 0x100) != 0) {
		int32 excludedTotal = static_cast<int32>(READ_LE_UINT32(cursor));

		cursor += 4;
		_excludedMeshes.reset();
		_excludedMeshes.reserve(excludedTotal);

		for (int32 i = 0; i < excludedTotal; ++i) {
			char meshName[32];

			memcpy(meshName, cursor, sizeof(meshName));
			cursor += 32;

			for (ObjectNode *node = scene->_meshes.head; node; node = node->_nextLink) {
				if (scumm_stricmp(meshName, node->_name) == 0) {
					_excludedMeshes.addUnique(node);

					break;
				}
			}
		}
	}

	_view._fov = _falloff;

	if (!_litmapMaterial) {
		Common::String materialName = Common::String::format("litmap_%s", _name);

		_litmapMaterial = scene->createMaterial(materialName.c_str());
		scene->addMaterial(_litmapMaterial);
	}

	_litmapMaterial->_flagsB |= 0x200;

	if (!_litmapMaterial->_texture) {
		Common::String textureName = Common::String::format("*littxt_%s", _name);

		_litmapMaterial->_texture = _litmapMaterial->createTexture(textureName.c_str(), nullptr);

		if (!_litmapMaterial->_texture)
			return nullptr;

		_litmapMaterial->_flagsD |= 2;
		_litmapMaterial->_texture->_width = 32;
		_litmapMaterial->_texture->_height = 32;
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

	if ((scene->_flags & 0x10) != 0) {
		_flags = 0;
		_excludedCount = 0;
	}

	if (!_litmapMaterial) {
		Common::String materialName = Common::String::format("litmap_%s", _name);

		_litmapMaterial = scene->createMaterial(materialName.c_str());
		scene->addMaterial(_litmapMaterial);
	}

	_litmapMaterial->_flagsB |= 0x200;

	while (tokenizer->getToken(0, word) >= 0 && scumm_stricmp(word, "}") != 0) {
		if (scumm_stricmp(word, "{") == 0)
			continue;

		if (scumm_stricmp(word, "NoAttenuation") == 0) {
			_flags &= ~0x10u;
		} else if (scumm_stricmp(word, "Attenuation") == 0) {
			_flags |= 0x10;
		} else if (scumm_stricmp(word, "Omni") == 0) {
			_flags &= ~1u;
		} else if (scumm_stricmp(word, "SpotLight") == 0) {
			_flags |= 1;
		} else if (scumm_stricmp(word, "fake") == 0) {
			_flags |= 0x1000;
		} else if (scumm_stricmp(word, "nofake") == 0) {
			_flags &= ~0x1000u;
		} else if (scumm_stricmp(word, "ON") == 0) {
			_flags &= ~2u;
		} else if (scumm_stricmp(word, "OFF") == 0) {
			_flags |= 2;
		} else if (scumm_stricmp(word, "Dinamic") == 0) {
			_flags |= 0x80;
		} else if (scumm_stricmp(word, "Static") == 0) {
			_flags &= ~0x80u;
		} else if (scumm_stricmp(word, "Source") == 0) {
			if (tokenizer->readFloat(&_view._source._x, 0)) {
				if (tokenizer->readFloat(&_view._source._y, 0))
					tokenizer->readFloat(&_view._source._z, 0);
			}
		} else if (scumm_stricmp(word, "Target") == 0) {
			if (tokenizer->readFloat(&_view._target._x, 0) && tokenizer->readFloat(&_view._target._y, 0))
				tokenizer->readFloat(&_view._target._z, 0);
		} else if (scumm_stricmp(word, "Color") == 0) {
			if (tokenizer->readFloat(&_color._r, 0) && tokenizer->readFloat(&_color._g, 0)) {
				if (tokenizer->readFloat(&_color._b, 0)) {
					float *channels[3] = { &_color._r, &_color._g, &_color._b };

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

					colorVector._x = _color._r;
					colorVector._y = _color._g;
					colorVector._z = _color._b;
					colorVector.scale(&scaled, 1.0f);
					_color._r = scaled._x;
					_color._g = scaled._y;
					_color._b = scaled._z;
				}
			}
		} else if (scumm_stricmp(word, "FOV") == 0) {
			tokenizer->readFloat(&_view._fov, 0);
			_falloff = _view._fov;
		} else if (scumm_stricmp(word, "Roll") == 0) {
			tokenizer->readFloat(&_view._roll, 0);
		} else if (scumm_stricmp(word, "Multiplier") == 0) {
			tokenizer->readFloat(&_multiplier, 0);
		} else if (scumm_stricmp(word, "Ranges") == 0) {
			tokenizer->readFloat(&_nearRange, 0);
			tokenizer->readFloat(&_farRange, 0);
		} else if (scumm_stricmp(word, "HotSpot") == 0) {
			tokenizer->readFloat(&_hotspot, 0);
		} else if (scumm_stricmp(word, "FallOff") == 0) {
			tokenizer->readFloat(&_falloff, 0);
			_view._fov = _falloff;
		} else if (scumm_stricmp(word, "FactorRanges") == 0) {
			tokenizer->readFloat(&_factorRangeMin, 0);
			tokenizer->readFloat(&_factorRangeMax, 0);
		} else if (scumm_stricmp(word, "Material") == 0) {
			if (!_litmapMaterial->readProperties(scene, tokenizer))
				return scene->_api->_debugLog.error("Error light Material material script");

			_litmapMaterial->_flagsB |= 0x200;
		} else if (scumm_stricmp(word, "ResetStatus") == 0) {
			_litmapMaterial->_flagsB &= 0xFE3F;
			_flags &= 0xFFFFDFB7;
		} else if (scumm_stricmp(word, "Size") == 0) {
			tokenizer->readInt(&textureWidth, 0);
			tokenizer->readInt(&textureHeight, 0);
		} else if (scumm_stricmp(word, "userdata:") == 0) {
			tokenizer->readTypedValues(&_userData, 0);
		} else if (scumm_stricmp(word, "ExcludeByPrefix") == 0) {
			tokenizer->getToken(0, buffer);

			if (_excludedCount >= 0 && _excludedCount < 4)
				_excludedIds[_excludedCount] = Scene::namePrefixTag(buffer);
			else
				warning("Light::parse(): exclusion slot %d out of range", _excludedCount);

			int newCount = _excludedCount + 1;

			_excludedCount = newCount;

			if (newCount >= 4)
				_excludedCount = newCount - 1;
		} else if (scumm_stricmp(word, "ExcludeByPrefixSlot") == 0) {
			tokenizer->readInt(&slot, 0);
			tokenizer->getToken(0, buffer);

			if (slot >= 0 && slot < _excludedCount)
				_excludedIds[slot] = Scene::namePrefixTag(buffer);

			if (!_excludedCount)
				_excludedCount = 1;
		} else if (scumm_stricmp(word, "link") == 0) {
			tokenizer->getToken(0, targetName);
			tokenizer->getToken(0, sourceName);
			tokenizer->getToken(0, options);

			if (!_properties._count)
				initProperties();

			if (!PropertyLink::create(scene, &_properties, targetName, sourceName, options))
				scene->_api->_debugLog.error("Error trying to link properties in object %s", _name);
		}
	}

	if (!_litmapMaterial->_texture) {
		Common::String textureName = Common::String::format("*littxt_%s", _name);

		_litmapMaterial->_texture = _litmapMaterial->createTexture(textureName.c_str(), nullptr);

		if (!_litmapMaterial->_texture)
			return scene->_api->_debugLog.error("Error creating texture in material %s", _name);

		_litmapMaterial->_flagsD |= 2;

		if (textureWidth)
			_litmapMaterial->_texture->_width = textureWidth;
		else
			_litmapMaterial->_texture->_width = 32;

		if (textureHeight) {
			_litmapMaterial->_texture->_height = textureHeight;

			return 1;
		}

		_litmapMaterial->_texture->_height = 32;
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
	Vec3 *normals = reinterpret_cast<Vec3 *>(mesh->_normals);
	Vec3 *vertices = reinterpret_cast<Vec3 *>(mesh->_vertices);
	NormalInfo *normalInfo = static_cast<NormalInfo *>(mesh->_normalInfo);
	float *accumulators = mesh->_lightAccumulators;
	float *viewNormals = mesh->_viewNormals;
	Vec3 scratch;
	Vec3 relative;
	Vec3 localSource;
	Vec3 delta;
	Vec3 lightColor;
	Vec3 distance;
	LightCache cache;

	memset((void *)&cache, 0, sizeof(cache));
	relative._x = relative._y = relative._z = 0.0f;
	localSource._x = localSource._y = localSource._z = 0.0f;
	delta._x = delta._y = delta._z = 0.0f;

	relative = *_view._source.sub(&scratch, &mesh->_position);
	localSource = *relative.mulMat3TransposedTo(&scratch, &mesh->_normalizedRotation);
	cache.init(this, &localSource, nullptr, nullptr);

	bool lit = false;

	if ((mesh->_flags & 0x10000) != 0 || (mesh->_flags2 & 0x20) != 0) {
		lit = true;
	} else {
		distance = *localSource.sub(&scratch, &mesh->_boundCenter);

		if (distance.dot(&distance) < mesh->_boundRadiusSquared) {
			lit = true;
		} else {
			Vec3 *corner = &vertices[mesh->_vertexCount];

			for (int i = 0; i < 8; ++i) {
				distance = *cache._sourceLocal.sub(&scratch, corner);

				if (distance.dot(&distance) < cache._farSquared) {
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
	uint8 *runLengths = mesh->_vertexRunLengths;
	int runStep = 1;
	int runCounter = 0;

	if (!runLengths) {
		runLengths = &defaultRun;
		runStep = 0;
	}

	lightColor = *_color.scale(&scratch, _multiplier);

	if (mesh->_normalCount <= 0)
		return 1;

	float *viewNormal = viewNormals + 1;

	for (int i = 0; i < mesh->_normalCount; ++i) {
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

			if (squared < cache._farSquared) {
				float attenuated = 0.0f;
				bool shade = false;

				if (squared <= cache._nearSquared) {
					float length = 1.0f;

					if (squared != 0.0f)
						length = static_cast<float>(sqrt(squared));

					cache._invLengthCache = 1.0f / length;
					attenuated = static_cast<float>(normals->dot(&delta) * cache._invLengthCache);
					shade = true;
				} else {
					float length = static_cast<float>(sqrt(squared));

					cache._invLengthCache = 1.0f / length;

					float lambert = static_cast<float>(normals->dot(&delta) * cache._invLengthCache);

					if (lambert > 0.0f) {
						float rangeFraction = (length - static_cast<float>(cache._nearRange)) * static_cast<float>(cache._invRange);

						attenuated = lambert * (1.0f - rangeFraction);
						shade = true;
					}
				}

				if (shade && attenuated > 0.0f) {
					float value = lightColor._x * attenuated + accumulators[0];

					accumulators[0] = value;

					if (value > 1.0f)
						accumulators[0] = 1.0f;

					value = lightColor._y * attenuated + accumulators[1];
					accumulators[1] = value;

					if (value > 1.0f)
						accumulators[1] = 1.0f;

					value = attenuated * lightColor._z + accumulators[2];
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
	if (light->_nearRange != 0.0f && light->_farRange > static_cast<double>(light->_nearRange)) {
		float nearValue = light->_nearRange;

		_nearRange = nearValue;
		_nearSquared = nearValue * nearValue;
		_farSquared = light->_farRange * light->_farRange;

		float rangeDelta = light->_farRange - nearValue;

		if (rangeDelta == 0.0f) {
			warning("LightCache::init(): empty light range");
			_invRange = 0.0;
		} else {
			_invRange = 1.0f / rangeDelta;
		}
	}

	if ((light->_flags & 1) != 0) {
		float hotRadians = static_cast<float>(light->_hotspot * 3.141592653589793);
		float hotDegrees = static_cast<float>(hotRadians * 0.005555555555555556);
		float fallRadians = static_cast<float>(light->_falloff * 3.141592653589793);
		float fallDegrees = static_cast<float>(fallRadians * 0.005555555555555556);

		_hotHalfAngle = hotDegrees * 0.5f;
		_fallHalfAngle = fallDegrees * 0.5f;
		_cosHot = cos(_hotHalfAngle);
		_cosFall = cos(_fallHalfAngle);

		float angleDelta = static_cast<float>(_fallHalfAngle) - static_cast<float>(_hotHalfAngle);

		if (angleDelta <= 0.0f)
			_invAngleDelta = 0.0;
		else
			_invAngleDelta = 1.0f / angleDelta;
	}

	if (sourcePoint) {
		_sourceLocal._x = sourcePoint->_x;
		_sourceLocal._y = sourcePoint->_y;
		_sourceLocal._z = sourcePoint->_z;
	}

	if (targetPoint) {
		_targetLocal._x = targetPoint->_x;
		_targetLocal._y = targetPoint->_y;
		_targetLocal._z = targetPoint->_z;
	}

	if (directionVector) {
		_direction._x = directionVector->_x;
		_direction._y = directionVector->_y;
		_direction._z = directionVector->_z;
	}
}

int Light::illuminateMeshOmni(Mesh *mesh, int mask, Matrix3 *matrix) {
	Vec3 *normals = reinterpret_cast<Vec3 *>(mesh->_normals);
	Vec3 *vertices = reinterpret_cast<Vec3 *>(mesh->_vertices);
	NormalInfo *normalInfo = static_cast<NormalInfo *>(mesh->_normalInfo);
	float *accumulators = mesh->_lightAccumulators;
	float *viewNormals = mesh->_viewNormals;
	Vec3 scratch;
	Vec3 relative;
	Vec3 localSource;
	Vec3 delta;
	Vec3 lightColor;
	float farSquared = 0.0f;

	delta._x = delta._y = delta._z = 0.0f;
	relative._x = relative._y = relative._z = 0.0f;
	localSource._x = localSource._y = localSource._z = 0.0f;

	if (_nearRange != 0.0f && _farRange > static_cast<double>(_nearRange))
		farSquared = _farRange * _farRange;

	relative = *_view._source.sub(&scratch, &mesh->_position);
	localSource = *relative.mulMat3TransposedTo(&scratch, &mesh->_normalizedRotation);

	uint8 defaultRun = 1;
	uint8 *runLengths = mesh->_vertexRunLengths;
	int runStep = 1;
	int runCounter = 0;

	if (!runLengths) {
		runLengths = &defaultRun;
		runStep = 0;
	}

	lightColor = *_color.scale(&scratch, _multiplier);

	if (mesh->_normalCount > 0) {
		float *viewNormal = viewNormals + 1;

		for (int i = 0; i < mesh->_normalCount; ++i) {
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
						float value = lightColor._x * lambert + accumulators[0];

						accumulators[0] = value;

						if (value > 1.0f)
							accumulators[0] = 1.0f;

						value = lightColor._y * lambert + accumulators[1];
						accumulators[1] = value;

						if (value > 1.0f)
							accumulators[1] = 1.0f;

						value = lambert * lightColor._z + accumulators[2];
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
	Vec3 *normals = reinterpret_cast<Vec3 *>(mesh->_normals);
	Vec3 *vertices = reinterpret_cast<Vec3 *>(mesh->_vertices);
	NormalInfo *normalInfo = static_cast<NormalInfo *>(mesh->_normalInfo);
	float *accumulators = mesh->_lightAccumulators;
	float *viewNormals = mesh->_viewNormals;
	Vec3 scratch;
	Vec3 relative;
	Vec3 localSource;
	Vec3 localTarget;
	Vec3 axis;
	Vec3 delta;
	Vec3 lightColor;
	Vec3 distance;
	LightCache cache;

	memset((void *)&cache, 0, sizeof(cache));
	relative._x = relative._y = relative._z = 0.0f;
	delta._x = delta._y = delta._z = 0.0f;
	localSource._x = localSource._y = localSource._z = 0.0f;
	localTarget._x = localTarget._y = localTarget._z = 0.0f;

	relative = *_view._source.sub(&scratch, &mesh->_position);
	localSource = *relative.mulMat3TransposedTo(&scratch, &mesh->_normalizedRotation);
	relative = *_view._target.sub(&scratch, &mesh->_position);
	localTarget = *relative.mulMat3TransposedTo(&scratch, &mesh->_normalizedRotation);
	axis = *localTarget.sub(&scratch, &localSource);
	axis = *axis.normalizeTo(&scratch);
	cache.init(this, &localSource, &localTarget, &axis);

	bool lit = false;

	if ((mesh->_flags & 0x10000) != 0 || (mesh->_flags2 & 0x20) != 0) {
		lit = true;
	} else {
		distance = *localSource.sub(&scratch, &mesh->_boundCenter);

		if (distance.dot(&distance) < mesh->_boundRadiusSquared) {
			lit = true;
		} else {
			Vec3 *corner = &vertices[mesh->_vertexCount];

			for (int i = 0; i < 8; ++i) {
				distance = *cache._sourceLocal.sub(&scratch, corner);

				if (distance.dot(&distance) < cache._farSquared) {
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
	uint8 *runLengths = mesh->_vertexRunLengths;
	int runStep = 1;
	int runCounter = 0;

	if (!runLengths) {
		runLengths = &defaultRun;
		runStep = 0;
	}

	lightColor = *_color.scale(&scratch, _multiplier);

	if (mesh->_normalCount <= 0)
		return 1;

	float *viewNormal = viewNormals + 1;

	for (int i = 0; i < mesh->_normalCount; ++i) {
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

			if (squared < cache._farSquared) {
				if (squared > cache._nearSquared) {
					float length = static_cast<float>(sqrt(squared));

					cache._invLengthCache = 1.0f / length;

					float lambert = static_cast<float>(normals->dot(&delta) * cache._invLengthCache);

					if (lambert > 0.0f) {
						float rangeFraction = (length - static_cast<float>(cache._nearRange)) * static_cast<float>(cache._invRange);

						attenuated = lambert * (1.0f - rangeFraction);
					}
				} else {
					float length = 1.0f;

					if (squared != 0.0f)
						length = static_cast<float>(sqrt(squared));

					cache._invLengthCache = 1.0f / length;
					attenuated = static_cast<float>(normals->dot(&delta) * cache._invLengthCache);
				}
			}

			if (attenuated > 0.0f) {
				float cone = static_cast<float>(-delta.dot(&axis) * cache._invLengthCache);
				float factor = 0.0f;
				bool shade = false;

				if (cone >= cache._cosHot) {
					factor = 1.0f;
					shade = true;
				} else if (cone >= cache._cosFall) {
					float angleOffset = static_cast<float>(acos(static_cast<double>(cone)) - cache._hotHalfAngle);
					float angleFraction = angleOffset * static_cast<float>(cache._invAngleDelta);

					factor = 1.0f - angleFraction;

					if (factor > 0.0f)
						shade = true;
				}

				if (shade) {
					float scaled = factor * attenuated;
					float value = lightColor._x * scaled + accumulators[0];

					accumulators[0] = value;

					if (value > 1.0f)
						accumulators[0] = 1.0f;

					value = lightColor._y * scaled + accumulators[1];
					accumulators[1] = value;

					if (value > 1.0f)
						accumulators[1] = 1.0f;

					value = scaled * lightColor._z + accumulators[2];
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
	Vec3 *normals = reinterpret_cast<Vec3 *>(mesh->_normals);
	Vec3 *vertices = reinterpret_cast<Vec3 *>(mesh->_vertices);
	NormalInfo *normalInfo = static_cast<NormalInfo *>(mesh->_normalInfo);
	float *accumulators = mesh->_lightAccumulators;
	float *viewNormals = mesh->_viewNormals;
	Vec3 scratch;
	Vec3 relative;
	Vec3 localSource;
	Vec3 localTarget;
	Vec3 axis;
	Vec3 delta;
	Vec3 lightColor;
	LightCache cache;

	memset((void *)&cache, 0, sizeof(cache));
	relative._x = relative._y = relative._z = 0.0f;
	delta._x = delta._y = delta._z = 0.0f;
	localSource._x = localSource._y = localSource._z = 0.0f;
	localTarget._x = localTarget._y = localTarget._z = 0.0f;
	cache.init(this, nullptr, nullptr, nullptr);

	relative = *_view._source.sub(&scratch, &mesh->_position);
	localSource = *relative.mulMat3TransposedTo(&scratch, &mesh->_normalizedRotation);
	relative = *_view._target.sub(&scratch, &mesh->_position);
	localTarget = *relative.mulMat3TransposedTo(&scratch, &mesh->_normalizedRotation);
	axis = *localTarget.sub(&scratch, &localSource);
	axis = *axis.normalizeTo(&scratch);

	uint8 defaultRun = 1;
	uint8 *runLengths = mesh->_vertexRunLengths;
	int runStep = 1;
	int runCounter = 0;

	if (!runLengths) {
		runLengths = &defaultRun;
		runStep = 0;
	}

	lightColor = *_color.scale(&scratch, _multiplier);

	if (mesh->_normalCount <= 0)
		return 1;

	float *viewNormal = viewNormals + 1;

	for (int i = 0; i < mesh->_normalCount; ++i) {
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

			if (squared < cache._farSquared) {
				float length = 1.0f;

				if (squared != 0.0f)
					length = static_cast<float>(sqrt(squared));

				cache._invLengthCache = 1.0f / length;

				float lambert = static_cast<float>(normals->dot(&delta) * cache._invLengthCache);

				if (lambert > 0.0f) {
					float cone = static_cast<float>(-delta.dot(&axis) * cache._invLengthCache);
					float factor = 0.0f;
					bool shade = false;

					if (cone >= cache._cosHot) {
						factor = 1.0f;
						shade = true;
					} else if (cone >= cache._cosFall) {
						float angleOffset = static_cast<float>(acos(static_cast<double>(cone)) - cache._hotHalfAngle);
						float angleFraction = angleOffset * static_cast<float>(cache._invAngleDelta);

						factor = 1.0f - angleFraction;

						if (factor > 0.0f)
							shade = true;
					}

					if (shade) {
						float scaled = factor * lambert;
						float value = lightColor._x * scaled + accumulators[0];

						accumulators[0] = value;

						if (value > 1.0f)
							accumulators[0] = 1.0f;

						value = lightColor._y * scaled + accumulators[1];
						accumulators[1] = value;

						if (value > 1.0f)
							accumulators[1] = 1.0f;

						value = scaled * lightColor._z + accumulators[2];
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
	if (_userData) {
		free(_userData);
		_userData = nullptr;
	}

	ListIterator iterator;

	iterator._list = &_properties;
	iterator._valid = false;
	iterator.init(0, nullptr, true, 1);

	void **entry = (iterator.*iterator._nextFunc)();

	iterator._valid = entry != nullptr;

	while (entry) {
		void **value = static_cast<void **>(entry[1]);

		if (value)
			operator delete(entry[1]);

		if (entry != value && (_properties._flags & 2) == 0)
			operator delete(entry);

		entry = (iterator.*iterator._nextFunc)();
		iterator._valid = entry != nullptr;
	}

	_properties.clear(false);
}

BodyPart *Camera::createPart(const char *partName, int kind) {
	BodyPart *result = nullptr;

	if (scumm_stricmp(partName, "target") != 0) {
		result = new CameraPart();
		result->_kindTag = kTagCamera;
		result->_positionPointer = &_source._x;
	} else {
		result = new TargetPart();
		result->_kindTag = kTagTargetPart;
		result->_positionPointer = &_target._x;
	}

	result->_api = _api;
	result->_matrixPointer = nullptr;
	result->_owner = this;
	result->_object = this;
	result->_objectName = _name;

	return result;
}

BodyPart *Light::createPart(const char *partName, int kind) {
	BodyPart *result = nullptr;

	if (scumm_stricmp(partName, "target") != 0) {
		result = new LightPart();
		result->_kindTag = kTagLight;
		result->_positionPointer = &_view._source._x;
	} else {
		result = new TargetPart();
		result->_kindTag = kTagTargetPart;
		result->_positionPointer = &_view._target._x;
	}

	result->_api = _api;
	result->_matrixPointer = nullptr;
	result->_owner = this;
	result->_object = this;
	result->_objectName = _name;

	return result;
}

Property *Light::findProperty(const char *propertyName) {
	if (!_properties._count)
		initProperties();

	return static_cast<Property *>(_properties.find(propertyName, kListStringNoCase));
}

int Light::initProperties() {
	_properties.append(new Property("color", 262156, &_color), 0);
	_properties.append(new Property("colorR", 131076, &_color._r), 0);
	_properties.append(new Property("colorG", 131076, &_color._g), 0);

	_properties.append(new Property("colorB", 131076, &_color._b), 0);

	return 0;
}

Property *Camera::findProperty(const char *propertyName) {
	if (!_properties._count)
		initProperties();

	return static_cast<Property *>(_properties.find(propertyName, kListStringNoCase));
}

void Camera::initProperties() {
}

} // End of namespace E3d
} // End of namespace ZeroComico
