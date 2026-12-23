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
#include "gk3/base/notify.h"
#include "gk3/config/config_file.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/game/score_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/sidney/sidney_line.h"
#include "gk3/sidney/sidney_map_screen.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/sidney_primitive.h"
#include "gk3/sidney/sidney_serpent.h"

namespace Gk3 {

void SidneyMapScreen::analyzeMap() {
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
	DialogueMgr *dialogueMgr = g_engine->getApp()->getDialogueMgr();
	Generics *generics = g_engine->getApp()->getGenerics();
	Point messagePosition(-1, -1);

	_mapState = 3;
	_sidneyText->setSection("Analyze Screen");

	if (!_mainMap.getPrimitiveCount()) {
		_sidneyMgr->showMessageBox(_sidneyText->getString("MapNoPrimitiveNote", ""), 1, true, &messagePosition);
		return;
	}

	_mainMap.setSelectedPrimitive(nullptr);

	Point firstPoint(267, 415);
	Point secondPoint(652, 307);
	SidneyPrimitive *first = _mainMap.findPointNear(7, 0, &firstPoint);

	if (first) {
		SidneyPrimitive *second = _mainMap.findPointNear(7, 0, &secondPoint);

		if (second) {
			_sidneyMgr->showMessageBox(_sidneyText->getString("MapLine1Note", ""), 1, true, &messagePosition);

			SidneyLine *line = new SidneyLine();
			Point lineEnd(1336, 120);

			line->setEndPoints(&firstPoint, &lineEnd);
			line->setLocked(1);
			first->setPosition(&firstPoint);
			first->setLocked(1);
			second->setPosition(&secondPoint);
			second->setLocked(1);
			_mainMap.addPrimitive(line);

			if (!flagMgr->isFlagSet(106) && !dialogueMgr->findLine("02O3H2Z7F3"))
				_sidneyMgr->queueMsg("02O3H2Z7F3", nullptr, 1, true, true);

			SidneyMgr::setZodiacFlag(92);
			flagMgr->setFlag(106, true);
			g_engine->getApp()->getScoreMgr()->increaseScore(235);
			return;
		}
	}

	if (_mainMap.findAnyPointNear(7, &firstPoint)) {
		Point thirdPoint(403, 273);

		if (_mainMap.findPointNear(7, 0, &thirdPoint)) {
			Point fourthPoint(300, 982);

			if (_mainMap.findPointNear(7, 0, &fourthPoint)) {
				Point fifthPoint(990, 1042);

				if (_mainMap.findPointNear(7, 0, &fifthPoint)) {
					_sidneyMgr->showMessageBox(_sidneyText->getString("MapSeveralPossNote", ""), 1, true, &messagePosition);
					return;
				}
			}
		}
	}

	firstPoint = Point(808, 200);
	secondPoint = Point(896, 238);
	first = _mainMap.findPointNear(7, 0, &firstPoint);

	if (first) {
		SidneyPrimitive *second = _mainMap.findPointNear(7, 0, &secondPoint);

		if (second) {
			if (flagMgr->isFlagSet(106) && flagMgr->isFlagSet(107)) {
				_sidneyMgr->showMessageBox(_sidneyText->getString("MapLine2Note", ""), 1, true, &messagePosition);

				SidneyLine *line = new SidneyLine();

				line->setEndPoints(&firstPoint, &secondPoint);
				line->setLocked(1);
				first->setPosition(&firstPoint);
				first->setLocked(1);
				second->setPosition(&secondPoint);
				second->setLocked(1);
				_mainMap.addPrimitive(line);

				if (!flagMgr->isFlagSet(109) && !dialogueMgr->findLine("02O3H2ZQB2"))
					_sidneyMgr->queueMsg("02O3H2ZQB2", nullptr, 1, true, true);

				flagMgr->setFlag(109, true);
				g_engine->getApp()->getScoreMgr()->increaseScore(246);
				return;
			}

			_sidneyMgr->showMessageBox(_sidneyText->getString("MapLineDisallow", ""), 1, true, &messagePosition);
			return;
		}
	}

	firstPoint = Point(676, 672);
	secondPoint = Point(936, 160);
	first = _mainMap.findPointNear(7, 0, &firstPoint);

	if (first) {
		SidneyPrimitive *second = _mainMap.findPointNear(7, 0, &secondPoint);

		if (second) {
			if (flagMgr->isFlagSet(106) && flagMgr->isFlagSet(107)) {
				_sidneyMgr->showMessageBox(_sidneyText->getString("MapLine3Note", ""), 1, true, &messagePosition);

				SidneyLine *line = new SidneyLine();

				line->setEndPoints(&firstPoint, &secondPoint);
				line->setLocked(1);
				first->setPosition(&firstPoint);
				first->setLocked(1);
				second->setPosition(&secondPoint);
				second->setLocked(1);
				_mainMap.addPrimitive(line);

				if (!flagMgr->isFlagSet(112) && !dialogueMgr->findLine("02O3H2ZBY2")) {
					Notify notify(getHandle(), 51);

					if (flagMgr->isFlagSet(59))
						_sidneyMgr->queueMsg("02O3H2ZBY2", &notify, 1, true, true);
					else
						_sidneyMgr->queueMsg("02O3H2ZBY2", nullptr, 1, true, true);
				}

				SidneyMgr::setZodiacFlag(98);
				flagMgr->setFlag(112, true);
				g_engine->getApp()->getScoreMgr()->increaseScore(279);
				return;
			}

			_sidneyMgr->showMessageBox(_sidneyText->getString("MapLineDisallow", ""), 1, true, &messagePosition);
			return;
		}
	}

	if (flagMgr->isFlagSet(111) && !flagMgr->isFlagSet(115)) {
		if (flagMgr->isFlagSet(113) && flagMgr->isFlagSet(146)) {
			bool gridPointFound = false;

			for (int row = 0; row < 9 && !gridPointFound; row++) {
				for (int column = 0; column < 9; column++) {
					if (_mainMap.findPointNear(7, 0, &_gridPoints[row][column])) {
						gridPointFound = true;
						break;
					}
				}
			}

			if (gridPointFound) {
				if (!flagMgr->isFlagSet(114)) {
					_sidneyMgr->queueMsg("0213H2ZR81", nullptr, 1, true, true);
					_mapState = 0;
					removeUnlockedPoints();
					_mainMap.setSelectedPrimitive(nullptr);
					return;
				}

				Point cornerA(654, 399);
				Point cornerB(880, 491);
				Point cornerC(470, 852);
				Point cornerD(696, 944);
				SidneyPrimitive *pointA = _mainMap.findPointNear(7, 0, &cornerA);

				if (pointA) {
					SidneyPrimitive *pointB = _mainMap.findPointNear(7, 0, &cornerB);

					if (pointB) {
						SidneyPrimitive *pointC = _mainMap.findPointNear(7, 0, &cornerC);

						if (pointC) {
							SidneyPrimitive *pointD = _mainMap.findPointNear(7, 0, &cornerD);

							if (pointD) {
								if (flagMgr->isFlagSet(113)) {
									SidneyLine *firstLine = new SidneyLine();

									firstLine->setEndPoints(&cornerA, &cornerB);
									firstLine->setLocked(1);
									_mainMap.addPrimitive(firstLine);

									SidneyLine *secondLine = new SidneyLine();

									secondLine->setEndPoints(&cornerC, &cornerD);
									secondLine->setLocked(1);
									_mainMap.addPrimitive(secondLine);
									pointA->setPosition(&cornerA);
									pointA->setLocked(1);
									pointB->setPosition(&cornerB);
									pointB->setLocked(1);
									pointC->setPosition(&cornerC);
									pointC->setLocked(1);
									pointD->setPosition(&cornerD);
									pointD->setLocked(1);
									removeUnlockedPoints();
									removeUnlockedLines();
									_mainMap.invalidate();
									_scrollMap.invalidate();
									g_engine->getApp()->getScoreMgr()->increaseScore(312);

									if (!flagMgr->isFlagSet(115) && !dialogueMgr->findLine("02O3H2ZR82")) {
										flagMgr->setFlag(115, true);
										_sidneyMgr->queueMsg("02O3H2ZR82", nullptr, 1, true, true);

										Point sitePoint(812, 332);
										SidneyPrimitive *site = _mainMap.findPointNear(7, 0, &sitePoint);

										if (site) {
											Notify notify(getHandle(), 52);

											_sidneyMgr->queueMsg("02O3H2ZR84", &notify, 1, true, true);
											site->setLocked(1);
											site->setPosition(&sitePoint);
											generics->setInvItemStatus("Grace_Coordinate_Paper_1", "NotPlaced");
											generics->setInvItemStatus("Grace_Coordinate_Paper_2", "NotPlaced");
											generics->setInvItemStatus("Grace_Coordinate_Paper_3", "GraceHas");
											flagMgr->setFlag(116, true);
											g_engine->getApp()->getScoreMgr()->increaseScore(313);
											SidneyMgr::setZodiacFlag(101);
										}
									}

									return;
								}
							}
						}
					}
				}
			}
		} else if (!flagMgr->isFlagSet(113)) {
			Point cornerA(745, 174);
			Point cornerB(970, 266);
			Point cornerC(381, 1077);
			Point cornerD(606, 1168);
			SidneyPrimitive *pointA = _mainMap.findPointNear(7, 0, &cornerA);

			if (pointA) {
				SidneyPrimitive *pointB = _mainMap.findPointNear(7, 0, &cornerB);

				if (pointB) {
					SidneyPrimitive *pointC = _mainMap.findPointNear(7, 0, &cornerC);

					if (pointC) {
						SidneyPrimitive *pointD = _mainMap.findPointNear(7, 0, &cornerD);

						if (pointD) {
							_sidneyMgr->showMessageBox(_sidneyText->getString("MapRectNote", ""), 1, true, &messagePosition);

							SidneyLine *firstLine = new SidneyLine();

							firstLine->setEndPoints(&cornerA, &cornerB);
							firstLine->setLocked(1);
							_mainMap.addPrimitive(firstLine);

							SidneyLine *secondLine = new SidneyLine();

							secondLine->setEndPoints(&cornerB, &cornerD);
							secondLine->setLocked(1);
							_mainMap.addPrimitive(secondLine);

							SidneyLine *thirdLine = new SidneyLine();

							thirdLine->setEndPoints(&cornerD, &cornerC);
							thirdLine->setLocked(1);
							_mainMap.addPrimitive(thirdLine);

							SidneyLine *fourthLine = new SidneyLine();

							fourthLine->setEndPoints(&cornerC, &cornerA);
							fourthLine->setLocked(1);
							_mainMap.addPrimitive(fourthLine);
							pointA->setPosition(&cornerA);
							pointA->setLocked(1);
							pointB->setPosition(&cornerB);
							pointB->setLocked(1);
							pointC->setPosition(&cornerC);
							pointC->setLocked(1);
							pointD->setPosition(&cornerD);
							pointD->setLocked(1);
							removeUnlockedPoints();
							removeUnlockedLines();
							_mainMap.invalidate();
							_scrollMap.invalidate();

							if (!flagMgr->isFlagSet(113) && !dialogueMgr->findLine("02O3H2ZKI2"))
								_sidneyMgr->queueMsg("02O3H2ZKI2", nullptr, 1, true, true);

							SidneyMgr::setZodiacFlag(99);
							flagMgr->setFlag(113, true);
							g_engine->getApp()->getScoreMgr()->increaseScore(283);
							return;
						}
					}
				}
			}
		}

		removeUnlockedLines();

		bool linesAdded = false;

		for (int row = 0; row < 9; row++) {
			for (int column = 0; column < 9; column++) {
				Point gridPoint = _gridPoints[row][column];
				SidneyPrimitive *snapped = _mainMap.findPointNear(7, 0, &gridPoint);

				if (!snapped)
					continue;

				snapped->setPosition(&gridPoint);

				for (int nextRow = row + 1; nextRow < 9; nextRow++) {
					Point nextPoint = _gridPoints[nextRow][column];
					SidneyPrimitive *nextSnapped = _mainMap.findPointNear(7, 0, &nextPoint);

					if (nextSnapped) {
						nextSnapped->setPosition(&nextPoint);

						SidneyLine *line = new SidneyLine();

						line->setEndPoints(&gridPoint, &nextPoint);
						_mainMap.addPrimitive(line);
						linesAdded = true;
						break;
					}
				}

				for (int nextColumn = column + 1; nextColumn < 9; nextColumn++) {
					Point nextPoint = _gridPoints[row][nextColumn];
					SidneyPrimitive *nextSnapped = _mainMap.findPointNear(7, 0, &nextPoint);

					if (nextSnapped) {
						nextSnapped->setPosition(&nextPoint);

						SidneyLine *line = new SidneyLine();

						line->setEndPoints(&gridPoint, &nextPoint);
						_mainMap.addPrimitive(line);
						linesAdded = true;
						break;
					}
				}
			}
		}

		if (linesAdded) {
			_sidneyMgr->showMessageBox(_sidneyText->getString("MapGridPointsNote", ""), 1, true, &messagePosition);
			return;
		}
	}

	SidneyPrimitive *found[5];

	for (int index = 0; index < 5; index++)
		found[index] = nullptr;

	SidneyPrimitive *firstSerpent = _mainMap.findPointNear(7, 0, &SidneyMainMap::kFirstLockedPoint);
	SidneyPrimitive *secondSerpent = firstSerpent ? _mainMap.findPointNear(7, 0, &SidneyMainMap::kSecondLockedPoint) : nullptr;
	int32 foundCount = 0;

	if (firstSerpent && secondSerpent)
		foundCount = _mainMap.findPointsNear(7, 0, 5, SidneyMainMap::kSerpentBodyPoints, found, true);

	if (!firstSerpent || !secondSerpent || foundCount <= 0) {
		if (_mainMap.findPrimitive(2, 0))
			_sidneyMgr->showMessageBox(_sidneyText->getString("CirclePointsNote", ""), 1, true, &messagePosition);
		else
			_sidneyMgr->showMessageBox(_sidneyText->getString("MapIndeterminateNote", ""), 1, true, &messagePosition);

		return;
	}

	if (flagMgr->getGlobalIntVar(8) >= 11) {
		_sidneyMgr->showMessageBox(_sidneyText->getString("MapLine4Note", ""), 1, true, &messagePosition);

		SidneySerpent *serpent = new SidneySerpent();

		serpent->setPosition(&SidneyMainMap::kSerpentPoint);
		_mainMap.addPrimitive(serpent);
		serpent->setLocked(1);
		firstSerpent->setPosition(&SidneyMainMap::kFirstLockedPoint);
		firstSerpent->setLocked(1);
		secondSerpent->setPosition(&SidneyMainMap::kSecondLockedPoint);
		secondSerpent->setLocked(1);

		for (int32 index = 0; index < foundCount; index++)
			found[index]->setLocked(1);

		removeUnlockedPoints();
		_mainMap.invalidate();
		_scrollMap.invalidate();

		if (!flagMgr->isFlagSet(117) && !dialogueMgr->findLine("0273H2ZRS2"))
			_sidneyMgr->queueMsg("0273H2ZRS2", nullptr, 1, true, true);

		SidneyMgr::setZodiacFlag(103);
		flagMgr->setFlag(117, true);
		g_engine->getApp()->getScoreMgr()->increaseScore(335);
		return;
	}

	_sidneyMgr->queueMsg("02O0I27NG1", nullptr, 1, true, true);
	_mapState = 0;
	removeUnlockedPoints();
	_mainMap.setSelectedPrimitive(nullptr);
}

} // End of namespace Gk3
