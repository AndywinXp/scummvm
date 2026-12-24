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
#include "gk3/base/geometry_types.h"
#include "gk3/dev/gizmos.h"
#include "gk3/dev/primitive_system.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/collision.h"
#include "gk3/game/scene.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/geometry_support.h"
#include "gk3/graphics/model_x.h"
#include "gk3/graphics/sprite.h"
#include "gk3/interface/menu.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

WalkerBoundaryGizmo::WalkerBoundaryGizmo() : Gizmo(getDefaultName(), 2), GNotifyTarget(), _primitive(nullptr), _walkerBoundary(nullptr), _useOriginalBoundary(false) {
	ClassInfo::registerObject("WalkerBoundaryGizmo", this);

	init(getDefaultName());
}

WalkerBoundaryGizmo::WalkerBoundaryGizmo(int dynamicCtor) : Gizmo(false), GNotifyTarget(dynamicCtor), _primitive(nullptr), _walkerBoundary(nullptr), _useOriginalBoundary(false) {
	ClassInfo::registerObject("WalkerBoundaryGizmo", this);
}

WalkerBoundaryGizmo::~WalkerBoundaryGizmo() {
	ClassInfo::unregisterObject("WalkerBoundaryGizmo", this);

	_sprite.release();
}

ClassInfo *WalkerBoundaryGizmo::initClassInfo() {
	static const char *const parents[] = {"Gizmo", "GNotifyTarget"};

	return new ClassInfo("WalkerBoundaryGizmo", 1, 156, 500, reinterpret_cast<CreateInstanceFunction>(&WalkerBoundaryGizmo::createInstance), reinterpret_cast<PersistCallbackFunction>(&WalkerBoundaryGizmo::serializeFieldsCallback), nullptr, 2, parents);
}

void *WalkerBoundaryGizmo::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "WalkerBoundaryGizmo", kInstanceKindHeap);
}

void WalkerBoundaryGizmo::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

WalkerBoundaryGizmo *WalkerBoundaryGizmo::createInstance() {
	return new WalkerBoundaryGizmo(0);
}

void WalkerBoundaryGizmo::serializeFieldsCallback(WalkerBoundaryGizmo *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void WalkerBoundaryGizmo::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	persist->persistInstanceReference("mPrimitive", (void **)&_primitive, ClassInfo::findByName("Subject"));
	persist->persistInstanceReference("mWalkerBoundary", (void **)&_walkerBoundary, ClassInfo::findByName("Collision"));
	Persist::persistBool(persist, "mUseOriginalBoundary", &_useOriginalBoundary, &defaultFalse);
	_sprite.persist(persist, "mSprite");
}

const char *WalkerBoundaryGizmo::getDefaultName() {
	return "Walker Boundary";
}

Menu *WalkerBoundaryGizmo::createMenu(const MenuSpec *spec, Primitive *primitive) {
	Point origin(0, 0);
	Menu *menu = new Menu(&origin, spec, nullptr, true);

	if (_useOriginalBoundary)
		menu->addNotifyItem("Use current boundary map", GNotifyTarget::getHandle(), 1, -1);
	else
		menu->addNotifyItem("Use original BMP", GNotifyTarget::getHandle(), 0, -1);

	return menu;
}

void WalkerBoundaryGizmo::onNotifyTarget(int code) {
	if (code == 0) {
		if (_useOriginalBoundary)
			return;

		_useOriginalBoundary = true;
		updateSprite();
	} else if (code == 1 && _useOriginalBoundary) {
		_useOriginalBoundary = false;
		updateSprite();
	}
}

void WalkerBoundaryGizmo::onDataSubjectChanged(Subject *subject) {
	updateSprite();
}

void WalkerBoundaryGizmo::init(const char *name) {
	Collision *collision = g_engine->getCurrentScene()->getCollision();
	if (!collision) {
		warning("WalkerBoundaryGizmo::init(): the scene has no collision");
		return;
	}

	_dataSubject = collision;
	_walkerBoundary = collision;
	collision->addObserver(this);
	_useOriginalBoundary = false;
	_sprite.create("WalkerBoundaryGizmo", collision->_mapSize.x, collision->_mapSize.y, 1);
	_primitive = new Primitive(5);
	_primitive->addObserver(this);
	_primitive->setOwner(this);
	_primitive->setVisible(true);
	constrainPrimitiveToFloorMap(_primitive, collision);
	addPrimitive(_primitive);
	updateSprite();
}

void WalkerBoundaryGizmo::updateSprite() {
	getIgnoreChanges().push_back(_primitive);

	GSprite *sprite = g_engine->getSpriteObject(_sprite.getHandle());
	int32 mapPitch = (_walkerBoundary->_mapSize.x + 3) & ~3;
	const uint8 *map = _useOriginalBoundary ? _walkerBoundary->_boundMap : _walkerBoundary->_localBoundMap;
	if (!map) {
		warning("WalkerBoundaryGizmo::updateSprite(): the boundary map is missing");
		getIgnoreChanges().clear();
		return;
	}

	GSurface *surface = sprite->getSurface();
	int32 width = surface->getWidth();
	int32 height = surface->getHeight();
	int32 pitchWords = surface->getPitch() / 2;
	uint16 *bits = (uint16 *)sprite->lockBits();
	uint32 darkColor = surface->packColor(1315860);
	uint16 palette[256];

	for (int i = 0; i < 256; i++) {
		uint32 packed = surface->packColor(_walkerBoundary->_palette[i]);

		palette[i] = (uint16)packed;

		if (!packed)
			palette[i] = (uint16)darkColor;
	}

	for (int32 row = 0; row < height; row++) {
		for (int32 x = 0; x < width; x++)
			bits[x] = palette[map[x]];

		map += mapPitch;
		bits += pitchWords;
	}

	sprite->unlockBits();
	_primitive->setSprite(_sprite.getHandle(), 0, 0);
	getIgnoreChanges().clear();
}

void WalkerBoundaryGizmo::constrainPrimitiveToFloorMap(Primitive *primitive, const Collision *floorMap) {
	GModelX *model = static_cast<GModelX *>(g_engine->getModel(primitive->getModelHandle()));

	model->setFixedLighting();

	Scene *scene = g_engine->getCurrentScene();

	scene->refreshBoundaryBox();

	BoundingBox box = scene->getLastBoundaryBox();
	float minY = box.min.y;
	float maxY = box.max.y;
	float height;

	if (scene->getEgo())
		height = scene->getEgo()->getWalker()->getCurPos()->y + 1.0f;
	else
		height = (box.max.y - box.min.y) * 0.5f;

	BasicConstrainer *constrainer = new BasicConstrainer();
	Vec3 *scale = primitive->getScale();

	constrainer->addPinConstraint(16, floorMap->_worldSize.x);
	constrainer->addPinConstraint(17, 1.0f);
	constrainer->addPinConstraint(18, floorMap->_worldSize.y);
	scale->x = floorMap->_worldSize.x;
	scale->y = 1.0f;
	scale->z = floorMap->_worldSize.y;
	constrainer->addPinConstraintXYZ(8, 0.0f);

	float offsetX = -floorMap->_boundWorldOffset.x;
	float offsetZ = -floorMap->_boundWorldOffset.y;

	constrainer->addPinConstraint(0, offsetX);
	constrainer->addConstraint(1, minY);
	constrainer->addConstraint(5, maxY);
	constrainer->addPinConstraint(2, offsetZ);

	Vec3 *position = primitive->getPosition();

	position->x = offsetX;
	position->y = height;
	position->z = offsetZ;
	primitive->updateTransform(true);
	primitive->setConstrainer(constrainer);
}

} // End of namespace Gk3
