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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/matrix4x3.h"
#include "gk3/base/vec2.h"
#include "gk3/base/vector3.h"
#include "gk3/dev/constrainer.h"
#include "gk3/dev/primitive.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_mesh_group.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_model_x.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"

namespace Gk3 {

static const char *const kPrimitiveTypeNames[8] = {
	"3DPoint", "3DAngle", "2DPoint", "2DAngle", "2DRadius", "Rect", "Box", "2D_Line"
};

Primitive::Primitive(int type) : Subject(), _colorNormal(0), _colorSelected(0), _secondaryColorNormal(0), _secondaryColorSelected(0), _hoverBrightness(0.0f), _secondaryHoverBrightness(0.0f), _modelHandle(0), _owner(nullptr), _selected(false), _hovered(false), _constrainer(nullptr) {
	_position.x = 0.0f;
	_position.y = 0.0f;
	_position.z = 0.0f;
	_rotation.x = 0.0f;
	_rotation.y = 0.0f;
	_rotation.z = 0.0f;
	_scale.x = 1.0f;
	_scale.y = 1.0f;
	_scale.z = 1.0f;

	if (type < 0 || type > 7) {
		warning("Primitive::Primitive(): type %d is outside the 8 primitive types", type);
		type = 0;
	}

	const char *typeName = kPrimitiveTypeNames[type];
	int32 *counters = g_engine->getPrimitiveTypeCounters();
	int32 counter = counters[type];

	counters[type] = counter + 1;

	Common::String cloneName = Common::String::format("%s#%d", typeName, counter);
	Common::String sourceName = Common::String::format("%s%s", "Primitive", typeName);
	int sourceModel = g_engine->findOrCreateModel(sourceName.c_str(), -1, 0);

	_modelHandle = g_engine->cloneModel(sourceModel, cloneName.c_str());
	g_engine->lockModel(_modelHandle);

	GModelX *model = static_cast<GModelX *>(g_engine->getModel(_modelHandle));

	model->_dirtyFlags |= 2;
	model->_fixedLighting = true;

	if (model->_ambientRange != 0.3f) {
		model->_ambientRange = 0.3f;
		model->_dirtyFlags |= 2;
	}

	if (model->_swAmbientRange != 0.3f) {
		model->_swAmbientRange = 0.3f;
		model->_dirtyFlags |= 2;
	}

	if ((g_engine->getRenderOptionFlags() & 2) != 0 && g_engine->isSoftwareRenderer()) {
		model->setLightColor(&Vec3::one);
	} else {
		Vec3 halfLight;

		Vector3::multiply(&halfLight.x, &Vec3::one.x, 0.5f);
		model->setLightColor(&halfLight);
	}

	model->touch();

	int32 meshCount = model->_meshCount;
	for (int32 meshIndex = 0; meshIndex < meshCount; meshIndex++) {
		model->touch();

		GMesh *mesh = model->_meshes[meshIndex];
		int32 groupCount = mesh->getGroupCount();
		for (int32 groupIndex = 0; groupIndex < groupCount; groupIndex++) {
			GMeshGroup *group = mesh->getGroup(groupIndex);
			Common::Pair<int, int> ref(meshIndex, groupIndex);

			group->_flags |= 2;

			if (group->_color == 16776960)
				_selfColorRefs.push_back(ref);
			else if (!group->_color)
				_secondaryColorRefs.push_back(ref);

			GTexture *texture = group->_texture;
			if (texture && Gk3Engine::stringsEqualIgnoreCase(texture->getName(), "Primitive")) {
				_texturedFaceRefs.push_back(ref);
				_faceVertexFlags.push_back(Common::Array<int>());

				Common::Array<int> &faceFlags = _faceVertexFlags[_faceVertexFlags.size() - 1];
				uint16 vertexCount = group->_vertexCount;
				for (uint16 vertex = 0; vertex < vertexCount; vertex++) {
					int bits = 0;

					if (fabs(group->_uvs[vertex].x - 1.0) >= 0.000001f) {
						if (fabs(group->_uvs[vertex].x - -1.0) < 0.000001f)
							bits = 1;
					} else {
						bits = 3;
					}

					if (fabs(group->_uvs[vertex].y - 1.0) >= 0.000001f) {
						if (fabs(group->_uvs[vertex].y - -1.0) < 0.000001f)
							bits |= 4;
					} else {
						bits |= 0xC;
					}

					if (bits) {
						int entry = ((uint16)bits << 16) | vertex;

						faceFlags.push_back(entry);
					}
				}
			}
		}
	}

	setPrimaryColors(200, 51200, 1.25f, true, false);
	setSecondaryColors(0, 0xFFFFFF, 1.25f, true, false);
}

Primitive::~Primitive() {
	setVisible(false);
	g_engine->unlockModel(_modelHandle);
	g_engine->getModelTable()->destroy(g_engine->getModel(_modelHandle));
	delete _constrainer;
	_constrainer = nullptr;
	_textureHandle.release();
}

Common::String Primitive::getModelName() {
	return g_engine->getModelName(_modelHandle);
}

Vec3 Primitive::getCenter() {
	BoundingBox *box = g_engine->getModelBoundingBox(_modelHandle);
	Vector3 pair[2];
	float center[3];
	Vec3 result;

	pair[0].x = box->min.x;
	pair[0].y = box->min.y;
	pair[0].z = box->min.z;
	pair[1].x = box->max.x;
	pair[1].y = box->max.y;
	pair[1].z = box->max.z;
	pair[0].midpointOfPair(center);
	result.x = center[0];
	result.y = center[1];
	result.z = center[2];
	return result;
}

void Primitive::setPrimaryColors(int normal, int selected, float hoverBrightness, bool refresh, bool force) {
	if (force || _colorNormal != normal || _colorSelected != selected || _hoverBrightness != hoverBrightness) {
		_colorNormal = normal;
		_colorSelected = selected;
		_hoverBrightness = hoverBrightness;

		if (refresh)
			refreshColors();
	}
}

void Primitive::setSecondaryColors(int normal, int selected, float hoverBrightness, bool refresh, bool force) {
	if (force || _secondaryColorNormal != normal || _secondaryColorSelected != selected || _secondaryHoverBrightness != hoverBrightness) {
		_secondaryColorNormal = normal;
		_secondaryColorSelected = selected;
		_secondaryHoverBrightness = hoverBrightness;

		if (refresh)
			refreshColors();
	}
}

void Primitive::applyTexture(int texture, uint8 textureFlag, int unused) {
	if (texture != _textureHandle.getHandle()) {
		_textureHandle.assign(0);
		setUVScale(1.0f, 1.0f);
	}

	GModel *model = g_engine->getModel(_modelHandle);

	for (uint32 i = 0; i < _texturedFaceRefs.size(); i++)
		model->setGroupTexture(_texturedFaceRefs[i].first, _texturedFaceRefs[i].second, texture);

	GTexture *textureObject = g_engine->getTexture(texture);

	textureObject->touch();

	int surfaceCount = textureObject->getSurfaceCount();
	for (int surface = 0; surface < surfaceCount; surface++)
		textureObject->getSurface(surface)->setTextureFlag(textureFlag);
}

void Primitive::setSprite(int handle, uint8 textureFlag, int unused) {
	const Point *spriteSize = g_engine->getSpriteSize(handle);
	int32 spriteWidth = spriteSize->x;
	int32 spriteHeight = spriteSize->y;
	int32 textureWidth = nextPowerOfTwo(spriteWidth);
	int32 textureHeight = nextPowerOfTwo(spriteHeight);

	_textureHandle.create(textureWidth, textureHeight);

	Point textureSize = g_engine->getTextureSize(_textureHandle.getHandle());

	textureWidth = textureSize.x;
	textureHeight = textureSize.y;

	int32 shiftX = Gk3Engine::highestSetBit(spriteWidth) - Gk3Engine::highestSetBit(textureWidth);
	if (shiftX <= 0)
		shiftX = 0;

	int32 shiftY = Gk3Engine::highestSetBit(spriteHeight) - Gk3Engine::highestSetBit(textureHeight);
	if (shiftY <= 0)
		shiftY = 0;

	int32 scaledHeight = spriteHeight >> shiftY;
	Rect destinationRect(0, textureHeight - scaledHeight, spriteWidth >> shiftX, textureHeight);
	Rect sourceRect(0, 0, spriteWidth, spriteHeight);
	GSurface *spriteSurface = g_engine->getSpriteObject(handle)->getSurface();
	GSurface *textureSurface = g_engine->getTexture(_textureHandle.getHandle())->getSurface(0);

	textureSurface->stretchBlit(spriteSurface, &destinationRect, &sourceRect);

	float u = (float)((double)spriteWidth / (double)textureWidth);
	float v = (float)((double)spriteHeight / (double)textureHeight);

	setUVScale(u, v);
	applyTexture(_textureHandle.getHandle(), textureFlag, unused);
	g_engine->refreshModelTexture(_modelHandle, _textureHandle.getHandle());
}

void Primitive::setConstrainer(Constrainer *constrainer) {
	delete _constrainer;
	_constrainer = constrainer;
}

bool Primitive::applyConstrainer() {
	if (_constrainer)
		return _constrainer->constrain(&_position.x, &_rotation.x, &_scale.x);

	return false;
}

void Primitive::setVisible(bool visible) {
	if (!visible && g_engine->isModelVisible(_modelHandle))
		g_engine->addDirtyRect(getScreenRect());

	g_engine->setModelVisible(_modelHandle, visible);
}

const Rect *Primitive::getScreenRect() {
	if (_modelHandle)
		return static_cast<GModelX *>(g_engine->getModel(_modelHandle))->getDirtyRect(g_engine->getPreviousBuffer());

	return &Rect::zero;
}

void Primitive::updateTransform(bool notify) {
	applyConstrainer();

	Matrix4x3 matrix = Matrix4x3::identity;

	matrix.scale(_scale.x, _scale.y, _scale.z);
	matrix.rotateX(_rotation.x);
	matrix.rotateZ(_rotation.z);
	matrix.rotateY(_rotation.y);
	matrix.translateX = _position.x;
	matrix.translateY = _position.y;
	matrix.translateZ = _position.z;
	g_engine->setModelTransform(_modelHandle, &matrix, -1);

	if (notify)
		notifyObservers();
}

void Primitive::refreshColors() {
	applyColors(_colorNormal, _colorSelected, _hoverBrightness, &_selfColorRefs);
	applyColors(_secondaryColorNormal, _secondaryColorSelected, _secondaryHoverBrightness, &_secondaryColorRefs);
}

void Primitive::applyColors(int normal, int selected, float hoverBrightness, const Common::Array<Common::Pair<int, int> > *refs) {
	uint32 color = _selected ? (uint32)selected : (uint32)normal;

	if (_hovered) {
		int64 red = (int64)((double)(color & 0xFF) * hoverBrightness);
		int64 green = (int64)((double)((color >> 8) & 0xFF) * hoverBrightness);
		int64 blue = (int64)((double)((color >> 16) & 0xFF) * hoverBrightness);

		if (red < 0)
			red = 0;
		else if (red > 255)
			red = 255;

		if (green < 0)
			green = 0;
		else if (green > 255)
			green = 255;

		if (blue < 0)
			blue = 0;
		else if (blue > 255)
			blue = 255;

		color = (uint32)red | ((uint32)green << 8) | ((uint32)blue << 16);
	}

	GModel *model = g_engine->getModel(_modelHandle);

	for (uint32 i = 0; i < refs->size(); i++) {
		model->touch();
		model->_meshes[(*refs)[i].first]->getGroup((*refs)[i].second)->_color = color;
		model->_dirtyFlags |= 2;
	}
}

void Primitive::setUVScale(float u, float v) {
	GModel *model = g_engine->getModel(_modelHandle);

	for (uint32 i = 0; i < _texturedFaceRefs.size(); i++) {
		model->touch();

		GMeshGroup *group = model->_meshes[_texturedFaceRefs[i].first]->getGroup(_texturedFaceRefs[i].second);
		const Common::Array<int> &faceFlags = _faceVertexFlags[i];
		for (uint32 entry = 0; entry < faceFlags.size(); entry++) {
			int bits = (faceFlags[entry] >> 16) & 0xFFFF;
			Vec2 *uv = &group->_uvs[faceFlags[entry] & 0xFFFF];

			if ((bits & 3) == 3)
				uv->x = u;
			else if ((bits & 1) == 1)
				uv->x = -u;

			if ((bits & 0xC) == 0xC)
				uv->y = v;
			else if ((bits & 4) == 4)
				uv->y = -v;
		}

		model->_dirtyFlags |= 2;
	}
}

void Primitive::setRotation(const Vec3 *angles, bool update, bool notify) {
	float normalized[3];

	Vector3::normalizeAngles(normalized, angles->x, angles->y, angles->z);
	_rotation.x = normalized[0];
	_rotation.y = normalized[1];
	_rotation.z = normalized[2];

	if (update)
		updateTransform(notify);
}

bool Primitive::pickPoint(const Point *screenPoint, Vec3 *hit) {
	const Rect *rect = getScreenRect();
	if (rect->left <= screenPoint->x && rect->top <= screenPoint->y && screenPoint->x < rect->right && screenPoint->y < rect->bottom && g_engine->pickModel(&_modelHandle, 1, screenPoint, hit))
		return true;

	return false;
}

uint32 Primitive::nextPowerOfTwo(uint32 value) {
	if (!value)
		return 1;

	if (((value - 1) & value) != 0)
		return 2 << Gk3Engine::highestSetBit(value);

	return value;
}

} // End of namespace Gk3
