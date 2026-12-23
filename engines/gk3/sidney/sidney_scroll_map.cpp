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
#include "gk3/config/config_file.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/game/score_mgr.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/game/std_deque.h"
#include "gk3/graphics/blit_fx.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_main_map.h"
#include "gk3/sidney/sidney_map_screen.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/sidney_point.h"
#include "gk3/sidney/sidney_primitive.h"
#include "gk3/sidney/sidney_scroll_map.h"
#include "gk3/sidney/sidney_serpent.h"
#include "gk3/sidney/sidney_the_site.h"

namespace Gk3 {

SidneyScrollMap::SidneyScrollMap() : _mainMap(nullptr), _mapScreen(nullptr), _sidneyMgr(nullptr), _scrollX(0), _scrollY(64), _width(271), _height(324) {
	createSprites();
	_sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));
}

SidneyScrollMap::SidneyScrollMap(int dynamicCtor) : SpriteControl(dynamicCtor), GNotifyTarget(dynamicCtor), _mainMap(nullptr), _mapScreen(nullptr), _sidneyMgr(nullptr), _scrollX(0), _scrollY(0), _width(0), _height(0) {
}

SidneyScrollMap::~SidneyScrollMap() {
	_collisionSprite.release();
	_scrollSprite.release();
}

SidneyScrollMap *SidneyScrollMap::createInstance() {
	return new SidneyScrollMap(0);
}

void SidneyScrollMap::serializeFieldsCallback(SidneyScrollMap *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyScrollMap::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;

	persist->persistInstanceReference("pMainMap", (void **)&_mainMap, ClassInfo::findByName("SidneyMainMap"));
	persist->persistInstanceReference("pMapScreen", (void **)&_mapScreen, ClassInfo::findByName("SidneyMapScreen"));
	persist->persistInstanceReference("mSidneyMgr", (void **)&_sidneyMgr, ClassInfo::findByName("SidneyMgr"));
	Persist::persistValue(persist, "scrollX", &_scrollX, &defaultZeroInt);
	Persist::persistValue(persist, "scrollY", &_scrollY, &defaultZeroInt);
	Persist::persistValue(persist, "width", &_width, &defaultZeroInt);
	Persist::persistValue(persist, "height", &_height, &defaultZeroInt);

	if (!persist->isSaving())
		createSprites();
}

void SidneyScrollMap::createSprites() {
	_scrollSprite.create("sidney_scrollmap", 271, 324, 0);
	g_engine->getSpriteObject(_scrollSprite.getHandle())->getSurface()->setTransparent(1);
	g_engine->getSpriteObject(_scrollSprite.getHandle())->getSurface()->setColorKey(0);
	g_engine->getSpriteObject(_scrollSprite.getHandle())->setVisible(false);
	_collisionSprite.create("sidney_collisionmap", 271, 324, 0);
	g_engine->getSpriteObject(_collisionSprite.getHandle())->getSurface()->setTransparent(1);
	g_engine->getSpriteObject(_collisionSprite.getHandle())->getSurface()->setColorKey(0);
	g_engine->getSpriteObject(_collisionSprite.getHandle())->setVisible(false);
}

void SidneyScrollMap::releaseResources() {
	if (_scrollSprite.getHandle()) {
		_scrollSprite.assign(0);
		_collisionSprite.assign(0);
	}

	if (_sprite)
		g_engine->unloadSpriteIfUnused(_sprite);
}

void SidneyScrollMap::setMainMap(SidneyMainMap *mainMap) {
	_mainMap = mainMap;
}

void SidneyScrollMap::setMapScreen(SidneyMapScreen *mapScreen) {
	_mapScreen = mapScreen;
}

void SidneyScrollMap::scrollTo(int32 x, int32 y) {
	_scrollX = x;
	_scrollY = y;

	if (x < 0)
		_scrollX = 0;

	if (y < 0)
		_scrollY = 0;

	if (_scrollX > 1368 - _width)
		_scrollX = 1368 - _width;

	if (_scrollY > 1368 - _height)
		_scrollY = 1368 - _height;

	invalidate();

	if (!_mainMap) {
		warning("SidneyScrollMap::scrollTo(): there is no main map");
		return;
	}

	_mainMap->invalidate();
}

void SidneyScrollMap::onNotifyTarget(int code) {
}

int SidneyScrollMap::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	return 0;
}

int SidneyScrollMap::onLeftUp(const Point *point) {
	int32 top = _rect.top;
	int32 left = _rect.left;
	Notify notify;

	notify.setTarget(0);
	notify.setCode(0);

	if (point->x <= left || point->x >= left + _width)
		return 0;

	if (point->y <= top || point->y >= top + _height)
		return 0;

	if (!_mapScreen || !_mainMap || !_sidneyMgr) {
		warning("SidneyScrollMap::onLeftUp(): the map links are not set");
		return 0;
	}

	if (_mapScreen->getMapState() != 4)
		return 0;

	StageMgr *stageMgr = g_engine->getApp()->getStageMgr();
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();

	if (stageMgr->getCurrentTime() == 12 && flagMgr->isFlagSet(114)) {
		_sidneyMgr->queueMsg("2G1SV621N1", nullptr, 1, true, true);
		_mapScreen->setMapState(0);
		_mapScreen->removeUnlockedPoints();
		_mainMap->setSelectedPrimitive(nullptr);
		return 1;
	}

	if (stageMgr->getCurrentTime() == 14 && flagMgr->getGlobalIntVar(8) > 11) {
		_sidneyMgr->queueMsg("1072W0LAX1", nullptr, 1, true, true);
		_mapScreen->setMapState(0);
		_mapScreen->removeUnlockedPoints();
		_mainMap->setSelectedPrimitive(nullptr);
		return 1;
	}

	SidneyPoint *primitive = new SidneyPoint();

	primitive->setPoint(point->x + _scrollX - left, point->y + _scrollY - top);
	primitive->setColor(65280);

	Point worldPoint(point->x + _scrollX - left, point->y + _scrollY - top);
	Common::String coordinates = SidneyPrimitive::formatLonLat(&worldPoint, _sidneyMgr->getSidneyText()->getString("MapLatLongText", "").c_str());
	Common::String note = Common::String::format(_sidneyMgr->getSidneyText()->getString("MapEnterPointNote", "").c_str(), coordinates.c_str());

	_mapScreen->setStatusText(note, false);
	_mainMap->addPrimitive(primitive);

	if (flagMgr->isFlagSet(115) && !flagMgr->isFlagSet(116)) {
		Point lockedPoint(812, 332);
		SidneyPrimitive *found = _mainMap->findPointNear(7, false, &lockedPoint);

		if (found) {
			notify.setTarget(static_cast<GNotifyTarget *>(_mapScreen)->getHandle());
			notify.setCode(52);
			_sidneyMgr->queueMsg("02O8O2ZRA1", &notify, 2, true, true);
			found->setLocked(1);

			Point position(812, 332);

			found->setPosition(&position);
			g_engine->getApp()->getGenerics()->setInvItemStatus("Grace_Coordinate_Paper_1", "NotPlaced");
			g_engine->getApp()->getGenerics()->setInvItemStatus("Grace_Coordinate_Paper_2", "NotPlaced");
			g_engine->getApp()->getGenerics()->setInvItemStatus("Grace_Coordinate_Paper_3", "GraceHas");
			SidneyMgr::setZodiacFlag(101);
			flagMgr->setFlag(116, true);
			g_engine->getApp()->getScoreMgr()->increaseScore(313);
		}
	}

	return 1;
}

void SidneyScrollMap::draw(int surface, const RectList *clip) {
	if (!_mainMap) {
		warning("SidneyScrollMap::draw(): there is no main map");
		return;
	}

	StdDeque<SidneyPrimitive *> primitives = _mainMap->getPrimitives();

	if (!_visible)
		return;

	if (!_scrollSprite.getHandle())
		createSprites();

	Point destination(_rect.left, _rect.top);
	Rect source(_scrollX, _scrollY, _scrollX + _width, _scrollY + _height);

	g_engine->blitSpriteClipped(surface, getSpriteHandle(), &destination, &source, clip, nullptr);
	g_engine->fillSpriteRectFactor(_scrollSprite.getHandle(), 0, nullptr, 1.0f);

	for (uint32 i = 0; i < primitives.size(); i++) {
		if (primitives[i]->getPrimitiveType() == SidneyPrimitive::kTypeSerpent) {
			primitives[i]->setOrigin(-_scrollX, -_scrollY);
			primitives[i]->setScale(1);
			static_cast<SidneySerpent *>(primitives[i])->drawSprite(&_scrollSprite);
		}

		if (primitives[i]->getPrimitiveType() == SidneyPrimitive::kTypeTheSite) {
			primitives[i]->setOrigin(-_scrollX, -_scrollY);
			primitives[i]->setScale(1);
			static_cast<SidneyTheSite *>(primitives[i])->drawSprites(&_scrollSprite);
		}
	}

	GSurface *scrollSurface = g_engine->getSpriteObject(_scrollSprite.getHandle())->getSurface();
	int type = 0;

	do {
		if (type == 5 || type == 6)
			type++;

		for (uint32 i = 0; i < primitives.size(); i++) {
			if (type == primitives[i]->getPrimitiveType()) {
				primitives[i]->setOrigin(-_scrollX, -_scrollY);
				primitives[i]->setScale(1);
				primitives[i]->draw(scrollSurface, 0, 0);
			}
		}

		type++;
	} while (type < 8);

	Point position(g_engine->getSidneyOrigin()->x + 9, g_engine->getSidneyOrigin()->y + 84);
	BlitFx fx;

	fx.function = 1;
	fx.srcOpacity = 0.6f;
	fx.dstOpacity = 0.4f;
	fx.alphaChannel = 0;
	fx.padding = 0;
	g_engine->blitSpriteClipped(g_engine->getPrimarySprite(), _scrollSprite.getHandle(), &position, nullptr, clip, &fx);
	clearCollisionSprite();

	GSurface *collisionSurface = g_engine->getSpriteObject(_collisionSprite.getHandle())->getSurface();

	for (uint32 i = 0; i < primitives.size(); i++) {
		primitives[i]->setOrigin(-_scrollX, -_scrollY);
		primitives[i]->setScale(1);
		primitives[i]->draw(collisionSurface, 1, 0);
	}
}

void SidneyScrollMap::clearCollisionSprite() {
	g_engine->fillSpriteRectFactor(_collisionSprite.getHandle(), 0, nullptr, 1.0f);
}

} // End of namespace Gk3
