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
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/base/notify.h"
#include "gk3/config/config_file.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/game/score_mgr.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/sidney/sidney_circle.h"
#include "gk3/sidney/sidney_file.h"
#include "gk3/sidney/sidney_grid.h"
#include "gk3/sidney/sidney_hexagram.h"
#include "gk3/sidney/sidney_line.h"
#include "gk3/sidney/sidney_main_map.h"
#include "gk3/sidney/sidney_main_screen.h"
#include "gk3/sidney/sidney_map_screen.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/sidney_point.h"
#include "gk3/sidney/sidney_primitive.h"
#include "gk3/sidney/sidney_scroll_map.h"
#include "gk3/sidney/sidney_serpent.h"
#include "gk3/sidney/sidney_square.h"
#include "gk3/sidney/sidney_the_site.h"

namespace Gk3 {

const Point SidneyMainMap::kSerpentPoint(723, 0);
const Point SidneyMainMap::kFirstLockedPoint(734, 2);
const Point SidneyMainMap::kSecondLockedPoint(875, 206);
const Point SidneyMainMap::kSerpentBodyPoints[5] = {
	Point(766, 66),
	Point(801, 101),
	Point(838, 130),
	Point(876, 162),
	Point(898, 187)
};

SidneyMainMap::SidneyMainMap() : SpriteControl(), GNotifyTarget(), _selectedPrimitive(nullptr), _primitiveIdStart(0), _scrollMap(nullptr), _mapScreen(nullptr), _mouseState(0), _moveOffset(0, 0), _collisionColorsDirty(false) {
	ClassInfo::registerObject("SidneyMainMap", this);
	createSprites();
	_collisionColorsDirty = false;
	_sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));
}

SidneyMainMap::SidneyMainMap(int dynamicCtor) : SpriteControl(dynamicCtor), GNotifyTarget(dynamicCtor), _selectedPrimitive(nullptr), _primitiveIdStart(0), _sidneyMgr(nullptr), _scrollMap(nullptr), _mapScreen(nullptr), _mouseState(0), _moveOffset(0, 0), _collisionColorsDirty(false) {
	ClassInfo::registerObject("SidneyMainMap", this);
}

SidneyMainMap::~SidneyMainMap() {
	ClassInfo::unregisterObject("SidneyMainMap", this);

	for (uint32 index = 0; index < _primitives.size(); index++)
		delete _primitives[index];

	_primitives.clear();
	_spriteColorTest.release();
	_spriteCollision.release();
	_spritePrimitives.release();
}

ClassInfo *SidneyMainMap::initClassInfo() {
	static const char *const parents[] = {"SpriteControl", "GNotifyTarget"};

	return new ClassInfo("SidneyMainMap", 3, 180, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyMainMap::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyMainMap::serializeFieldsCallback), nullptr, 2, parents);
}

void *SidneyMainMap::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyMainMap", kInstanceKindHeap);
}

SidneyMainMap *SidneyMainMap::createInstance() {
	return new SidneyMainMap(0);
}

void SidneyMainMap::serializeFieldsCallback(SidneyMainMap *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyMainMap::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	persist->persistPointerDeque("mPrimitives", &_primitives, false, "SidneyPrimitive");
	persist->persistInstanceReference("selectedPrimitive", (void **)&_selectedPrimitive, ClassInfo::findByName("SidneyPrimitive"));
	Persist::persistValue(persist, "primitiveIdStart", &_primitiveIdStart, &defaultZero);
	persist->persistInstanceReference("mSidneyMgr", (void **)&_sidneyMgr, ClassInfo::findByName("SidneyMgr"));
	persist->persistInstanceReference("pScrollMap", (void **)&_scrollMap, ClassInfo::findByName("SidneyScrollMap"));
	persist->persistInstanceReference("pMapScreen", (void **)&_mapScreen, ClassInfo::findByName("SidneyMapScreen"));
	Persist::persistValue(persist, "mouseState", &_mouseState, &defaultZero);
	Persist::persistPointWithDefault(persist, "mMoveOffset", &_moveOffset.x);

	if (!persist->isSaving())
		createSprites();
}

void SidneyMainMap::createSprites() {
	_spritePrimitives.create("sidney_map_primitives", 342, 342, 0);
	g_engine->getSpriteObject(_spritePrimitives.getHandle())->getSurface()->setTransparent(1);
	g_engine->getSpriteObject(_spritePrimitives.getHandle())->getSurface()->setColorKey(0);
	g_engine->getSpriteObject(_spritePrimitives.getHandle())->setVisible(false);
	_spriteCollision.create("sidney_map_collision", 342, 342, 0);
	g_engine->getSpriteObject(_spriteCollision.getHandle())->getSurface()->setTransparent(1);
	g_engine->getSpriteObject(_spriteCollision.getHandle())->getSurface()->setColorKey(0);
	g_engine->getSpriteObject(_spriteCollision.getHandle())->setVisible(false);
	_spriteColorTest.create("sidney_map_colortest", 3, 3, 0);
	g_engine->getSpriteObject(_spriteColorTest.getHandle())->getSurface()->setTransparent(1);
	g_engine->getSpriteObject(_spriteColorTest.getHandle())->getSurface()->setColorKey(0);
	g_engine->getSpriteObject(_spriteColorTest.getHandle())->setVisible(false);
	_collisionColorsDirty = true;
}

void SidneyMainMap::releaseResources() {
	if (_spritePrimitives.getHandle()) {
		_spritePrimitives.assign(0);
		_spriteCollision.assign(0);
		_spriteColorTest.assign(0);
	}

	if (_sprite)
		g_engine->unloadSpriteIfUnused(_sprite);
}

StdDeque<SidneyPrimitive *> SidneyMainMap::getPrimitives() {
	return _primitives;
}

uint32 SidneyMainMap::allocateCollisionColor() {
	uint32 previousColor = 0;

	if (_primitives.size())
		previousColor = _primitives[_primitives.size() - 1]->getCollisionColor();

	return getNextCollisionColor(previousColor);
}

uint32 SidneyMainMap::getNextCollisionColor(uint32 previousColor) {
	return (previousColor + 1) & 0xFFFF;
}

void SidneyMainMap::setMapScreen(SidneyMapScreen *mapScreen) {
	_mapScreen = mapScreen;
}

void SidneyMainMap::setScrollMap(SidneyScrollMap *scrollMap) {
	_scrollMap = scrollMap;
}

void SidneyMainMap::onNotifyTarget(int code) {
}

void SidneyMainMap::update(uint32 now) {
}

void SidneyMainMap::addPrimitive(SidneyPrimitive *primitive) {
	primitive->setCollisionColor(allocateCollisionColor());
	_primitives.push_back(primitive);
	invalidate();
	_scrollMap->invalidate();
}

void SidneyMainMap::removePrimitive(SidneyPrimitive *primitive) {
	for (uint32 index = 0; index < _primitives.size(); index++) {
		if (_primitives[index] == primitive) {
			_primitives.remove_at(index);
			break;
		}
	}

	_collisionColorsDirty = true;
}

SidneyPrimitive *SidneyMainMap::getSelectedPrimitive() {
	return _selectedPrimitive;
}

void SidneyMainMap::setSelectedPrimitive(SidneyPrimitive *primitive) {
	_selectedPrimitive = primitive;
	invalidate();
	_scrollMap->invalidate();
}

void SidneyMainMap::assignCollisionColors() {
	uint32 previousColor = 0;

	for (uint32 index = 0; index < _primitives.size(); index++) {
		previousColor = getNextCollisionColor(previousColor);
		_primitives[index]->setCollisionColor(previousColor);
	}

	invalidate();
	_scrollMap->invalidate();
}

uint32 SidneyMainMap::getSpritePixel(const GAutoSprite *sprite, int32 x, int32 y) {
	if (!sprite->getHandle())
		return 0;

	GSurface *surface = g_engine->getSpriteObject(sprite->getHandle())->getSurface();

	if (x < 0 || y < 0 || x >= surface->getWidth() || y >= surface->getHeight())
		return 0;

	uint16 *bits = (uint16 *)surface->lock(1);

	if (!bits) {
		warning("SidneyMainMap::getSpritePixel(): the surface has no pixels");
		return 0;
	}

	uint16 pixel = bits[x + y * (surface->getPitch() >> 1)];

	surface->unlock();
	return pixel;
}

SidneyPrimitive *SidneyMainMap::getPrimitiveAt(const Point *point) {
	uint32 pixel = getSpritePixel(&_spriteCollision, point->x - _rect.left, point->y - _rect.top);

	if (!pixel)
		return nullptr;

	for (uint32 index = 0; index < _primitives.size(); index++) {
		if (_primitives[index]->getCollisionColor() == pixel)
			return _primitives[index];
	}

	return nullptr;
}

SidneyPrimitive *SidneyMainMap::findPrimitiveByType(int type) {
	for (uint32 index = 0; index < _primitives.size(); index++) {
		if (_primitives[index]->getPrimitiveType() == type)
			return _primitives[index];
	}

	return nullptr;
}

SidneyPrimitive *SidneyMainMap::findPrimitive(int type, int locked) {
	for (uint32 index = 0; index < _primitives.size(); index++) {
		if (_primitives[index]->getPrimitiveType() == type && _primitives[index]->isLocked() == locked)
			return _primitives[index];
	}

	return nullptr;
}

SidneyPrimitive *SidneyMainMap::findPointNear(int type, int locked, const Point *point) {
	for (uint32 index = 0; index < _primitives.size(); index++) {
		SidneyPrimitive *primitive = _primitives[index];

		if (primitive->getPrimitiveType() == type && primitive->isLocked() == locked && type == 7) {
			Point position;

			primitive->getPosition(&position);

			if (SidneyPrimitive::pointDistance(point, &position) < 30)
				return primitive;
		}
	}

	return nullptr;
}

SidneyPrimitive *SidneyMainMap::findAnyPointNear(int type, const Point *point) {
	for (uint32 index = 0; index < _primitives.size(); index++) {
		SidneyPrimitive *primitive = _primitives[index];

		if (primitive->getPrimitiveType() == type && type == 7) {
			Point position;

			primitive->getPosition(&position);

			if (SidneyPrimitive::pointDistance(point, &position) < 30)
				return primitive;
		}
	}

	return nullptr;
}

int32 SidneyMainMap::findPointsNear(int type, int locked, int32 count, const Point *points, SidneyPrimitive **found, bool snap) {
	int32 result = 0;

	for (int32 index = 0; index < count; index++) {
		SidneyPrimitive *primitive = findPointNear(type, locked, points);

		*found = primitive;

		if (primitive) {
			if (snap)
				primitive->setPosition(points);

			result++;
			found++;
		}

		points++;
	}

	return result;
}

void SidneyMainMap::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	if (!_spritePrimitives.getHandle())
		createSprites();

	SpriteControl::draw(surface, clip);

	if (_collisionColorsDirty)
		assignCollisionColors();

	g_engine->fillSpriteRectFactor(_spritePrimitives.getHandle(), 0, nullptr, 1.0f);

	for (uint32 index = 0; index < _primitives.size(); index++) {
		if (_primitives[index]->getPrimitiveType() == SidneyPrimitive::kTypeSerpent) {
			_primitives[index]->setOrigin(0, 0);
			_primitives[index]->setScale(4);
			static_cast<SidneySerpent *>(_primitives[index])->drawSprite(&_spritePrimitives);
		}

		if (_primitives[index]->getPrimitiveType() == SidneyPrimitive::kTypeTheSite) {
			_primitives[index]->setOrigin(0, 0);
			_primitives[index]->setScale(4);
			static_cast<SidneyTheSite *>(_primitives[index])->drawSprites(&_spritePrimitives);
		}
	}

	GSurface *primitivesSurface = g_engine->getSpriteObject(_spritePrimitives.getHandle())->getSurface();
	int type = 0;

	do {
		if (type == 5 || type == 6)
			type++;

		for (uint32 index = 0; index < _primitives.size(); index++) {
			if (type == _primitives[index]->getPrimitiveType()) {
				_primitives[index]->setOrigin(0, 0);
				_primitives[index]->setScale(4);
				_primitives[index]->draw(primitivesSurface, 0, _primitives[index] == getSelectedPrimitive());
			}
		}

		type++;
	} while (type < 8);

	clearCollisionSprite();

	GSurface *collisionSurface = g_engine->getSpriteObject(_spriteCollision.getHandle())->getSurface();

	for (uint32 index = 0; index < _primitives.size(); index++) {
		_primitives[index]->setOrigin(0, 0);
		_primitives[index]->setScale(4);
		_primitives[index]->draw(collisionSurface, 1, 0);
	}

	Point position(_sidneyMgr->getOrigin().x + 289, _sidneyMgr->getOrigin().y + 84);

	g_engine->blitSpriteClipped(g_engine->getPrimarySprite(), _spritePrimitives.getHandle(), &position, nullptr, clip, nullptr);
}

void SidneyMainMap::clearCollisionSprite() {
	g_engine->fillSpriteRectFactor(_spriteCollision.getHandle(), 0, nullptr, 1.0f);
}

void SidneyMainMap::addLockedPoint(const Point *point) {
	if (!findAnyPointNear(7, point)) {
		SidneyPoint *primitive = new SidneyPoint();

		primitive->setPoint(point->x, point->y);
		primitive->setLocked(1);
		addPrimitive(primitive);
	}
}

void SidneyMainMap::addLockedLine(const Point *start, const Point *end) {
	for (uint32 index = 0; index < _primitives.size(); index++) {
		if (_primitives[index]->getPrimitiveType() == 4) {
			SidneyLine *line = static_cast<SidneyLine *>(_primitives[index]);

			if (line->getStartX() == start->x && line->getStartY() == start->y && line->getEndX() == end->x && line->getEndY() == end->y)
				return;
		}
	}

	SidneyLine *line = new SidneyLine();

	line->setEndPoints(start, end);
	line->setLocked(1);
	addPrimitive(line);
}

void SidneyMainMap::restorePrimitives(int progress) {
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
	ConfigFile *sidneyText = _sidneyMgr->getSidneyText();

	if (progress > 7) {
		Common::String imageDirName = sidneyText->getString("ImageDir", "");
		SidneyFile *imageDir = _sidneyMgr->getRootFile()->findFileByName(imageDirName.c_str());

		sidneyText->setSection("AddData Screen");

		if (!imageDir) {
			warning("SidneyMainMap::restorePrimitives(): the image folder does not exist");
		} else {
			if (!imageDir->findFileById(20)) {
				SidneyFile *file = _sidneyMgr->getOrCreateFile(20);

				file->setFileName(sidneyText->getString("ScanItem20", ""));
			}

			if (!imageDir->findFileById(21)) {
				SidneyFile *file = _sidneyMgr->getOrCreateFile(21);

				file->setFileName(sidneyText->getString("ScanItem21", ""));
			}

			if (!imageDir->findFileById(22)) {
				SidneyFile *file = _sidneyMgr->getOrCreateFile(22);

				file->setFileName(sidneyText->getString("ScanItem22", ""));
			}
		}

		sidneyText->setSection("Analyze Screen");
	}

	if (progress > 10) {
		Point start;
		Point end;

		end = Point(267, 415);
		addLockedPoint(&end);
		end = Point(652, 307);
		addLockedPoint(&end);
		start = Point(267, 415);
		end = Point(1336, 120);
		addLockedLine(&start, &end);
		flagMgr->setFlag(106, true);
		end = Point(808, 200);
		addLockedPoint(&end);
		end = Point(896, 238);
		addLockedPoint(&end);
		start = Point(808, 200);
		end = Point(896, 238);
		addLockedLine(&start, &end);
		flagMgr->setFlag(109, true);
		end = Point(403, 273);
		addLockedPoint(&end);
		end = Point(300, 982);
		addLockedPoint(&end);
		end = Point(990, 1042);
		addLockedPoint(&end);

		if (!findPrimitiveByType(2)) {
			SidneyCircle *circle = new SidneyCircle();

			circle->setCircle(676, 672, 485);
			circle->setLocked(1);
			addPrimitive(circle);
		}

		flagMgr->setFlag(107, true);

		if (!findPrimitiveByType(1)) {
			SidneySquare *square = new SidneySquare();

			square->setPosition(676, 672);
			square->setLocked(1);
			square->setSize(972, 972);
			square->setRotation(22);
			addPrimitive(square);
		}

		flagMgr->setFlag(108, true);
		flagMgr->setFlag(110, true);

		if (!findPrimitiveByType(0)) {
			SidneyGrid *grid = new SidneyGrid();

			grid->setCenter(676, 672);
			grid->setSize(972);
			grid->setDivisions(8);
			grid->setRotation(22);
			grid->setLocked(1);
			addPrimitive(grid);
		}

		flagMgr->setFlag(111, true);
		SidneyMgr::setZodiacFlag(92);
		SidneyMgr::setZodiacFlag(93);
		SidneyMgr::setZodiacFlag(94);
		SidneyMgr::setZodiacFlag(95);
		SidneyMgr::setZodiacFlag(96);
		SidneyMgr::setZodiacFlag(97);
	}

	if (progress > 12) {
		Point start;
		Point end;

		end = Point(676, 672);
		addLockedPoint(&end);
		end = Point(936, 160);
		addLockedPoint(&end);
		start = Point(676, 672);
		end = Point(936, 160);
		addLockedLine(&start, &end);
		flagMgr->setFlag(112, true);
		start = Point(745, 174);
		end = Point(970, 266);
		addLockedLine(&start, &end);
		start = Point(970, 266);
		end = Point(606, 1168);
		addLockedLine(&start, &end);
		start = Point(606, 1168);
		end = Point(381, 1077);
		addLockedLine(&start, &end);
		start = Point(381, 1077);
		end = Point(745, 174);
		addLockedLine(&start, &end);
		flagMgr->setFlag(113, true);

		if (!findPrimitiveByType(3)) {
			SidneyHexagram *hexagram = new SidneyHexagram();

			hexagram->setLocked(1);
			hexagram->setPosition(676, 672);
			hexagram->setSize(121);
			hexagram->setRotation(27);
			addPrimitive(hexagram);
		}

		flagMgr->setFlag(114, true);
		SidneyMgr::setZodiacFlag(98);
		SidneyMgr::setZodiacFlag(99);
		SidneyMgr::setZodiacFlag(100);
	}

	if (progress > 14) {
		Point start;
		Point end;

		start = Point(654, 399);
		end = Point(880, 491);
		addLockedLine(&start, &end);
		start = Point(470, 852);
		end = Point(696, 944);
		addLockedLine(&start, &end);
		flagMgr->setFlag(115, true);
		end = Point(812, 332);
		addLockedPoint(&end);
		flagMgr->setFlag(116, true);

		if (!findPrimitiveByType(6)) {
			SidneyTheSite *site = new SidneyTheSite();

			site->setPosition(812, 332);
			site->setLocked(1);
			addPrimitive(site);
		}

		if (!findPrimitiveByType(5)) {
			SidneySerpent *serpent = new SidneySerpent();

			serpent->setPosition(&kSerpentPoint);
			serpent->setLocked(1);
			addPrimitive(serpent);
			addLockedPoint(&kFirstLockedPoint);
			addLockedPoint(&kSecondLockedPoint);

			for (int index = 0; index < 5; index++)
				addLockedPoint(&kSerpentBodyPoints[index]);
		}

		flagMgr->setFlag(117, true);
		SidneyMgr::setZodiacFlag(101);
		SidneyMgr::setZodiacFlag(102);
		SidneyMgr::setZodiacFlag(103);
	}
}

int SidneyMainMap::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	if ((buttons & 1) == 1)
		return 0;

	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
	SidneyPrimitive *under = getPrimitiveAt(point);
	SidneyPrimitive *selected = getSelectedPrimitive();

	if (selected) {
		Point mouse(4 * (point->x - _rect.left), 4 * (point->y - _rect.top));

		if (under) {
			if (selected == under) {
				if (selected->isPoint()) {
					Point position;

					_mouseState = 2;
					selected->getPosition(&position);
					_moveOffset.x = position.x - mouse.x;
					_moveOffset.y = position.y - mouse.y;
					setCursorByName("c_dragmove");
					return 0;
				}

				if (!selected->isSquare() || !flagMgr->isFlagSet(108)) {
					_mouseState = 1;
					setCursorByName("c_dragresized1");
					return 0;
				}
			}
		} else {
			if (!selected->containsPoint(&mouse)) {
				if (!selected->containsPoint(&mouse) && !selected->isCircle() && !selected->isPoint()) {
					_mouseState = 3;
					setCursorByName("c_turnright");
					return 0;
				}
			} else if (!selected->isSquare() || !flagMgr->isFlagSet(108)) {
				Point position;

				_mouseState = 2;
				selected->getPosition(&position);
				_moveOffset.x = position.x - mouse.x;
				_moveOffset.y = position.y - mouse.y;
				setCursorByName("c_dragmove");
				return 0;
			}
		}
	} else if (under && under->isPoint()) {
		ConfigFile *sidneyText = _sidneyMgr->getSidneyText();
		Point position;

		under->getPosition(&position);

		Common::String coordinates = SidneyPrimitive::formatLonLat(&position, sidneyText->getString("MapLatLongText", "").c_str());
		Common::String note = Common::String::format(sidneyText->getString("MapHoverPointNote", "").c_str(), coordinates.c_str());

		_mapScreen->setStatusText(note, 0);
	}

	_mouseState = 0;
	setCursorByName("c_point");
	return 0;
}

int SidneyMainMap::onDrag(const Point *point, const Point *delta, int buttons) {
	SidneyPrimitive *selected = getSelectedPrimitive();

	if (!selected) {
		_scrollMap->scrollTo(4 * (point->x - _rect.left) - 135, 4 * (point->y - _rect.top) - 162);
		return 0;
	}

	switch (_mouseState) {
	case 2:
		if (!selected->isSquare() || !static_cast<SidneySquare *>(selected)->isPositionLocked()) {
			Point target(_moveOffset.x + 4 * (point->x - _rect.left), _moveOffset.y + 4 * (point->y - _rect.top));

			selected->setPosition(&target);
		}

		invalidate();
		_scrollMap->invalidate();
		break;

	case 3: {
		Point current(4 * (point->x - _rect.left), 4 * (point->y - _rect.top));
		Point previous(current.x - 4 * delta->x, current.y - 4 * delta->y);
		Point center;

		selected->getPosition(&center);
		current.x -= center.x;
		current.y -= center.y;
		previous.x -= center.x;
		previous.y -= center.y;

		int angle = SidneyPrimitive::angleBetweenDirections(&previous, &current);

		if (selected->isSquare()) {
			SidneySquare *square = static_cast<SidneySquare *>(selected);

			angle += square->getRotation();
			SidneyPrimitive::wrapAngle360(&angle);
			square->setRotation(angle);
		} else {
			if (!selected->isHexagram())
				break;

			SidneyHexagram *hexagram = static_cast<SidneyHexagram *>(selected);

			angle += hexagram->getRotation();
			SidneyPrimitive::wrapAngle360(&angle);
			hexagram->setRotation(angle);
		}

		invalidate();
		_scrollMap->invalidate();
		break;
	}

	case 1: {
		Point current(4 * (point->x - _rect.left), 4 * (point->y - _rect.top));
		Point previous(current.x - 4 * delta->x, current.y - 4 * delta->y);
		Point center;

		selected->getPosition(&center);
		current.x -= center.x;
		current.y -= center.y;
		previous.x -= center.x;
		previous.y -= center.y;

		double currentDistance = sqrt((double)(current.y * current.y) + (double)(current.x * current.x));
		double previousDistance = sqrt((double)(previous.y * previous.y) + (double)(previous.x * previous.x));
		double divisor = previousDistance <= 1.0 ? 1.0 : previousDistance;
		double ratio = currentDistance / divisor;

		if (selected->isCircle()) {
			int32 radius = (int32)((double)static_cast<SidneyCircle *>(selected)->getRadius() * ratio);

			if (radius <= 1)
				radius = 1;

			if (radius >= 684)
				radius = 684;

			static_cast<SidneyCircle *>(selected)->setCircle(center.x, center.y, radius);
			invalidate();
			_scrollMap->invalidate();
			break;
		}

		if (selected->isSquare()) {
			SidneySquare *square = static_cast<SidneySquare *>(selected);

			if (square->isSizeLocked())
				break;

			Point squareSize;

			square->getSize(&squareSize);

			int32 size = (int32)((double)squareSize.x * ratio);

			if (size <= 1)
				size = 1;

			if (size >= 1368)
				size = 1368;

			square->setSize(size, size);
			invalidate();
			_scrollMap->invalidate();
			break;
		}

		if (selected->isHexagram()) {
			SidneyHexagram *hexagram = static_cast<SidneyHexagram *>(selected);
			int32 size = (int32)((double)hexagram->getSize() * ratio);

			if (size <= 1)
				size = 1;

			if (size >= 171)
				size = 171;

			hexagram->setSize(size);
			invalidate();
			_scrollMap->invalidate();
		}

		break;
	}

	default:
		_scrollMap->scrollTo(4 * (point->x - _rect.left) - 135, 4 * (point->y - _rect.top) - 162);
		break;
	}

	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
	Generics *generics = g_engine->getApp()->getGenerics();
	DialogueMgr *dialogueMgr = g_engine->getApp()->getDialogueMgr();

	if (!selected->isSquare()) {
		if (selected->isHexagram()) {
			SidneyHexagram *hexagram = static_cast<SidneyHexagram *>(selected);
			int32 size = hexagram->getSize();
			int32 rotation = hexagram->getRotation();
			Point position;
			Point target(676, 672);

			selected->getPosition(&position);

			if (SidneyPrimitive::pointDistance(&position, &target) < 30 && ABS(rotation % 60 - 27) < 5 && ABS(size - 121) < 5) {
				Notify notify;
				const Notify *notifyPointer;
				SidneyMgr *sidneyMgr = _sidneyMgr;

				selected->setLocked(1);
				selected->setPosition(&target);
				hexagram->setSize(121);
				hexagram->setRotation(27);
				setSelectedPrimitive(nullptr);
				invalidate();
				_scrollMap->invalidate();

				if (flagMgr->isFlagSet(86) && flagMgr->getNounVerbCount(529, 41)) {
					ParentControl *screen = sidneyMgr->getScreen(0);

					notify = Notify(static_cast<GNotifyTarget *>(static_cast<SidneyMainScreen *>(screen))->getHandle(), 9999);
					notifyPointer = &notify;
				} else {
					Point messagePosition(-1, -1);

					sidneyMgr->showMessageBox(sidneyMgr->getSidneyText()->getString("MapShapeLockNote", ""), 1, true, &messagePosition);
					notifyPointer = nullptr;
				}

				sidneyMgr->queueMsg("02O1K2ZC73", notifyPointer, 2, true, true);
				SidneyMgr::setZodiacFlag(100);
				flagMgr->setFlag(114, true);
				g_engine->getApp()->getScoreMgr()->increaseScore(287);
				generics->setInvItemStatus("Grace_Coordinate_Paper_1", "NotPlaced");
				generics->setInvItemStatus("Grace_Coordinate_Paper_2", "GraceHas");
				generics->setInvItemStatus("Grace_Coordinate_Paper_3", "NotPlaced");

				while (true) {
					SidneyPrimitive *other = findPrimitive(3, 0);

					if (!other)
						break;

					removePrimitive(other);
					delete other;
				}
			}
		} else if (selected->isCircle()) {
			SidneyCircle *circle = static_cast<SidneyCircle *>(selected);
			Point position;
			Point firstPoint(267, 415);

			selected->getPosition(&position);

			int32 radius = circle->getRadius();

			if (findAnyPointNear(7, &firstPoint)) {
				Point secondPoint(403, 273);
				SidneyPrimitive *second = findPointNear(7, 0, &secondPoint);

				if (second) {
					Point thirdPoint(300, 982);
					SidneyPrimitive *third = findPointNear(7, 0, &thirdPoint);

					if (third) {
						Point fourthPoint(990, 1042);
						SidneyPrimitive *fourth = findPointNear(7, 0, &fourthPoint);

						if (fourth) {
							Point target(676, 672);

							if (SidneyPrimitive::pointDistance(&position, &target) < 30 && ABS(radius - 485) < 40) {
								ConfigFile *sidneyText = _sidneyMgr->getSidneyText();
								Common::String coordinates = SidneyPrimitive::formatLonLat(&target, sidneyText->getString("MapLatLongText", "").c_str());
								Common::String note = Common::String::format(sidneyText->getString("MapCircleConfirmNote", "").c_str(), coordinates.c_str());
								Point messagePosition(-1, -1);

								_sidneyMgr->showMessageBox(note, 1, true, &messagePosition);
								circle->setCircle(target.x, target.y, 485);
								selected->setLocked(1);
								second->setPosition(&secondPoint);
								second->setLocked(1);
								third->setPosition(&thirdPoint);
								third->setLocked(1);
								fourth->setPosition(&fourthPoint);
								fourth->setLocked(1);
								_mapScreen->removeUnlockedPoints();
								setSelectedPrimitive(nullptr);

								if (!dialogueMgr->findLine("02OAG2ZJU2")) {
									Notify notify(static_cast<GNotifyTarget *>(_mapScreen)->getHandle(), 51);

									_sidneyMgr->queueMsg("02OAG2ZJU2", &notify, 2, true, true);
								}

								SidneyMgr::setZodiacFlag(93);
								flagMgr->setFlag(107, true);
								g_engine->getApp()->getScoreMgr()->increaseScore(241);
								generics->setInvItemStatus("Grace_Coordinate_Paper_1", "GraceHas");
								generics->setInvItemStatus("Grace_Coordinate_Paper_2", "NotPlaced");
								generics->setInvItemStatus("Grace_Coordinate_Paper_3", "NotPlaced");

								while (true) {
									SidneyPrimitive *other = findPrimitive(2, 0);

									if (!other)
										break;

									removePrimitive(other);
									delete other;
								}
							}
						}
					}
				}
			}
		}
	} else {
		SidneySquare *square = static_cast<SidneySquare *>(selected);
		Point position;
		Point squareSize;

		selected->getPosition(&position);
		square->getSize(&squareSize);

		int32 sizeDifference = squareSize.x - 972;
		int32 rotation = square->getRotation();

		if (ABS(sizeDifference) < 40) {
			Point target(676, 672);

			if (SidneyPrimitive::pointDistance(&position, &target) < 30) {
				if (flagMgr->isFlagSet(109)) {
					if (rotation > 90)
						rotation -= 90 * (int32)((uint32)(rotation - 1) / 90);

					if (ABS(rotation - 22) < 5) {
						selected->setLocked(1);
						selected->setPosition(&target);
						square->setSize(972, 972);
						square->setRotation(22);
						setSelectedPrimitive(nullptr);
						invalidate();
						_scrollMap->invalidate();

						if (!dialogueMgr->findLine("02O7E2ZQB1")) {
							Notify notify(static_cast<GNotifyTarget *>(_mapScreen)->getHandle(), 51);

							_sidneyMgr->queueMsg("02O7E2ZQB1", &notify, 1, true, true);
						}

						SidneyMgr::setZodiacFlag(95);
						flagMgr->setFlag(110, true);
						g_engine->getApp()->getScoreMgr()->increaseScore(247);
					}
				}

				if (!flagMgr->isFlagSet(108)) {
					if (!dialogueMgr->findLine("02O7E2ZIS1"))
						_sidneyMgr->queueMsg("02O7E2ZIS1", nullptr, 1, true, true);

					selected->setPosition(&target);
					square->setSize(972, 972);
					square->setSizeLocked(1);
					square->setPositionLocked(1);
					SidneyMgr::setZodiacFlag(94);
					flagMgr->setFlag(108, true);
					g_engine->getApp()->getScoreMgr()->increaseScore(245);
					selected->setLocked(1);

					while (true) {
						SidneyPrimitive *other = findPrimitive(1, 0);

						if (!other)
							break;

						removePrimitive(other);
						delete other;
					}

					selected->setLocked(0);
				}
			}
		}
	}

	return 0;
}

int SidneyMainMap::onLeftDown(const Point *point) {
	if (_mapScreen->isSelectModeOn()) {
		SidneyPrimitive *primitive = getPrimitiveAt(point);

		if (primitive) {
			_mapScreen->setSelectModeOn(false);
			_mapScreen->onPrimitivePicked(primitive);
		}
	} else {
		SidneyPrimitive *primitive = getPrimitiveAt(point);

		if (!primitive || primitive->isLocked() || primitive->getPrimitiveType() == 4 || (!g_engine->isChineseBuild() && primitive->getPrimitiveType() == 0)) {
			if (!_mouseState)
				_scrollMap->scrollTo(4 * (point->x - _rect.left) - 135, 4 * (point->y - _rect.top) - 162);
		} else {
			setSelectedPrimitive(primitive);
		}
	}

	return 0;
}

int SidneyMainMap::onRightDown(const Point *point) {
	_mapScreen->setMapState(0);
	setSelectedPrimitive(nullptr);
	_mouseState = 0;
	setCursorByName("c_point");
	return 0;
}

int SidneyMainMap::onLeftClick(const Point *point, int buttons) {
	return 0;
}

} // End of namespace Gk3
