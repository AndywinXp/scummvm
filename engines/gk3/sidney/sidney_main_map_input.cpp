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
#include "gk3/interface/app.h"
#include "gk3/sidney/sidney_circle.h"
#include "gk3/sidney/sidney_hexagram.h"
#include "gk3/sidney/sidney_main_map.h"
#include "gk3/sidney/sidney_main_screen.h"
#include "gk3/sidney/sidney_map_screen.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/sidney_primitive.h"
#include "gk3/sidney/sidney_scroll_map.h"
#include "gk3/sidney/sidney_square.h"

namespace Gk3 {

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

		if (!primitive || primitive->isLocked() || primitive->getPrimitiveType() == 4 || primitive->getPrimitiveType() == 0) {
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
