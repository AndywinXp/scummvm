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

#ifndef GK3_DEV_PRIMITIVE_H
#define GK3_DEV_PRIMITIVE_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"
#include "common/util.h"

#include "gk3/base/point.h"
#include "gk3/base/rect.h"
#include "gk3/base/subject.h"
#include "gk3/base/vec3.h"
#include "gk3/graphics/g_auto_texture.h"

namespace Gk3 {

class Constrainer;
class PrimitiveOwner;

class Primitive : public Subject {
public:
	explicit Primitive(int type);
	~Primitive() override;

	Common::String getModelName();
	Vec3 getCenter();
	void setPrimaryColors(int normal, int selected, float hoverBrightness, bool refresh, bool force);
	void setSecondaryColors(int normal, int selected, float hoverBrightness, bool refresh, bool force);
	void applyTexture(int texture, uint8 textureFlag, int unused);
	void setSprite(int handle, uint8 textureFlag, int unused);
	void setConstrainer(Constrainer *constrainer);
	bool applyConstrainer();
	void setVisible(bool visible);
	const Rect *getScreenRect();
	void updateTransform(bool notify);
	void refreshColors();
	void applyColors(int normal, int selected, float hoverBrightness, const Common::Array<Common::Pair<int, int> > *refs);
	void setUVScale(float u, float v);
	void setRotation(const Vec3 *angles, bool update, bool notify);
	bool pickPoint(const Point *screenPoint, Vec3 *hit);

	int getModelHandle() const { return _modelHandle; }
	Vec3 *getPosition() { return &_position; }
	Vec3 *getRotation() { return &_rotation; }
	Vec3 *getScale() { return &_scale; }
	PrimitiveOwner *getOwner() const { return _owner; }
	void setOwner(PrimitiveOwner *owner) { _owner = owner; }
	bool isSelected() const { return _selected; }
	void setSelected(bool selected) { _selected = selected; }
	bool isHovered() const { return _hovered; }
	void setHovered(bool hovered) { _hovered = hovered; }

private:
	static uint32 nextPowerOfTwo(uint32 value);

	Common::Array<Common::Pair<int, int> > _selfColorRefs;
	Common::Array<Common::Pair<int, int> > _secondaryColorRefs;
	Common::Array<Common::Pair<int, int> > _texturedFaceRefs;
	Common::Array<Common::Array<int> > _faceVertexFlags;
	int _colorNormal;
	int _colorSelected;
	int _secondaryColorNormal;
	int _secondaryColorSelected;
	float _hoverBrightness;
	float _secondaryHoverBrightness;
	int _modelHandle;
	GAutoTexture _textureHandle;
	Vec3 _position;
	Vec3 _rotation;
	Vec3 _scale;
	PrimitiveOwner *_owner;
	bool _selected;
	bool _hovered;
	Constrainer *_constrainer;
};

} // End of namespace Gk3

#endif // GK3_DEV_PRIMITIVE_H
