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

#ifndef GK3_DEV_PRIMITIVE_SYSTEM_H
#define GK3_DEV_PRIMITIVE_SYSTEM_H

#include "common/array.h"
#include "common/list.h"
#include "common/scummsys.h"
#include "common/str.h"
#include "common/util.h"

#include "gk3/base/geometry_types.h"
#include "gk3/base/math_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/graphics/auto_resources.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/specs.h"

namespace Gk3 {

class ClassInfo;
class Constrainer;
class Menu;
class MenuSpec;
class ModelDirtyCollector;
class ModelRectRecorder;
class Persist;
class Point;
class Primitive;

class PrimitiveOwner {
public:
	PrimitiveOwner();
	explicit PrimitiveOwner(int dynamicCtor);

	virtual Menu *createMenu(const MenuSpec *spec, Primitive *primitive) = 0;
	virtual Common::String describe(Primitive *primitive) = 0;
	virtual Common::String getName() = 0;

	static ClassInfo *initClassInfo();

protected:
	~PrimitiveOwner();
};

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

class PrimitiveMgr : public ParentControl, public GNotifyTarget {
public:
	PrimitiveMgr();
	explicit PrimitiveMgr(int dynamicCtor);
	~PrimitiveMgr() override;

	void addPrimitive(Primitive *primitive, bool owned);
	void removePrimitive(Primitive *primitive);
	void selectAll();
	void deselectAll();
	void invertSelection();
	void setAllVisible(bool visible);
	Primitive *findPrimitiveAt(const Point *point, Vec3 *hit);
	void addModelsToViewport(ModelDirtyCollector *collector);
	void removeModelsFromViewport(ModelRectRecorder *recorder);
	bool getModelHandles(Common::Array<int> *handles);
	bool getSelectedPrimitives(Common::Array<Primitive *> *primitives);
	PrimitiveOwner *getOwnerAt(const Point *point, Primitive **primitive);
	bool hasSelection();
	void updateToolTipAndCursor();
	void closeContextMenu();

	void setVisible(bool visible) override;
	void onNotifyTarget(int code) override;
	void onDisable(int value) override;
	void update(uint32 now) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onRightClick(const Point *point, int buttons) override;
	int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) override;
	int onLeftDown(const Point *point) override;
	int onLeftUp(const Point *point) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	virtual int updateHover(const Point *point, int buttons);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(PrimitiveMgr *object, Persist *persist, int version);
	static PrimitiveMgr *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	typedef Common::List<Common::Pair<Primitive *, bool> > PrimitiveList;

	static bool isMoveDragModifiers(int flags);
	static void setSelection(Primitive *primitive, int mode);
	static void addUniqueOwner(Common::Array<PrimitiveOwner *> *owners, Primitive *primitive);

	PrimitiveList _primitives;
	Primitive *_hovered;
	Primitive *_dragTarget;
	Vec3 _dragOffset;
	Menu *_contextMenu;
	Primitive *_lastHit;
	LockedDragUtil _lockedDragUtil;
};

} // End of namespace Gk3

#endif // GK3_DEV_PRIMITIVE_SYSTEM_H
