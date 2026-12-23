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
#include "gk3/interface/list_item.h"
#include "gk3/sidney/anagram_window.h"
#include "gk3/sidney/auto_input_dialog.h"
#include "gk3/sidney/sidney_circle.h"
#include "gk3/sidney/sidney_file.h"
#include "gk3/sidney/sidney_grid.h"
#include "gk3/sidney/sidney_hexagram.h"
#include "gk3/sidney/sidney_list_box.h"
#include "gk3/sidney/sidney_list_box_data.h"
#include "gk3/sidney/sidney_main_screen.h"
#include "gk3/sidney/sidney_map_screen.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/sidney_square.h"
#include "gk3/sidney/sidney_the_site.h"

namespace Gk3 {

void SidneyMapScreen::onNotifyTarget(int code) {
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
	Point messagePosition(-1, -1);

	_sidneyText->setSection("Analyze Screen");

	if (code >= 5000 && code < 5999) {
		if (!_gridDialog) {
			warning("SidneyMapScreen::onNotifyTarget(): no grid dialog");
			return;
		}

		_gridDialog->hide();
		removeChild(_gridDialog);
		delete _gridDialog;
		_gridDialog = nullptr;

		if (code - 5000 < 2) {
			if (code == 5000) {
				_newGrid = new SidneyGrid();
				_newGrid->setCenter(684, 684);
				_newGrid->setSize(1368);
			} else if (code == 5001) {
				if (flagMgr->isFlagSet(110)) {
					_newGrid = new SidneyGrid();
					_newGrid->setCenter(676, 672);
					_newGrid->setSize(972);
					_newGrid->setRotation(22);
					_newGrid->setLocked(1);
				} else {
					_sidneyMgr->queueMsg("02OD32ZNF1", nullptr, 1, true, true);
				}
			}

			if (_newGrid) {
				if (!_gridSize) {
					const Point &origin = _sidneyMgr->getOrigin();
					Rect rect(origin.x + 50, origin.y + 50, origin.x + 250, origin.y + 350);

					_gridSize = new SidneyListBox(&rect);
					_gridSize->init(static_cast<GNotifyTarget *>(this), true, _sidneyText->getString("GridList", "").c_str(), 0, this);
					_gridSize->setListBoxId(6000);
					_gridSize->addTextItem(_sidneyText->getString("Grid2", "").c_str(), nullptr, 0);
					_gridSize->addTextItem(_sidneyText->getString("Grid4", "").c_str(), nullptr, 0);
					_gridSize->addTextItem(_sidneyText->getString("Grid8", "").c_str(), nullptr, 0);
					_gridSize->addTextItem(_sidneyText->getString("Grid12", "").c_str(), nullptr, 0);
					_gridSize->addTextItem(_sidneyText->getString("Grid16", "").c_str(), nullptr, 0);
					_gridSize->addTextItem(_sidneyText->getString("GridCancel", "").c_str(), nullptr, 0);
					addChildFirst(_gridSize, true);
				}

				_gridSize->setVisible(true);
			}
		}
	}

	if (code >= 6000 && code < 6999) {
		if (!_gridSize || !_newGrid) {
			warning("SidneyMapScreen::onNotifyTarget(): no grid size dialog or no new grid");
			return;
		}

		_gridSize->hide();
		removeChild(_gridSize);
		delete _gridSize;
		_gridSize = nullptr;

		switch (code) {
		case 6000:
			_newGrid->setDivisions(2);
			break;

		case 6001:
			_newGrid->setDivisions(4);
			break;

		case 6002:
			_newGrid->setDivisions(8);

			if (_newGrid->isLocked()) {
				ParentControl *screen = _sidneyMgr->getScreen(0);
				Notify notify(static_cast<GNotifyTarget *>(static_cast<SidneyMainScreen *>(screen))->getHandle(), 9999);

				if (!g_engine->getApp()->getDialogueMgr()->findLine("02OCL2ZJL1"))
					_sidneyMgr->queueMsg("02OCL2ZJL1", &notify, 1, true, true);

				SidneyMgr::setZodiacFlag(96);
				SidneyMgr::setZodiacFlag(97);
				flagMgr->setFlag(111, true);
				g_engine->getApp()->getScoreMgr()->increaseScore(251);
			}

			break;

		case 6003:
			_newGrid->setDivisions(12);
			break;

		case 6004:
			_newGrid->setDivisions(16);
			break;

		case 6005:
			delete _newGrid;
			_newGrid = nullptr;
			break;

		default:
			break;
		}

		if (_newGrid) {
			_mainMap.addPrimitive(_newGrid);

			if (_newGrid->isLocked()) {
				if (code != 6002) {
					_newGrid->setLocked(0);
					_sidneyMgr->queueMsg("02OD32ZGW1", nullptr, 1, true, true);
				}
			} else {
				_sidneyMgr->queueMsg("02O0I27GT1", nullptr, 1, true, true);
			}

			_newGrid = nullptr;
		}
	}

	if (code >= 3000 && code < 3999) {
		ListItem *selected = _fileList ? _fileList->getSelectedItem() : nullptr;

		if (!selected) {
			warning("SidneyMapScreen::onNotifyTarget(): no selected file list item");
			return;
		}

		SidneyFile *file = static_cast<SidneyListBoxData *>(selected->getExtraData())->getFile();

		if (file->getFileType()) {
			_fileList->hide();
			showFile(file);
		}
	}

	if (code >= 4000 && code < 4999) {
		ListItem *selected = _shapeList ? _shapeList->getSelectedItem() : nullptr;

		if (!selected) {
			warning("SidneyMapScreen::onNotifyTarget(): no selected shape list item");
			return;
		}

		int shapeId = selected->getId();

		if (shapeId == 45) {
			if (flagMgr->isFlagSet(106)) {
				if (!flagMgr->isFlagSet(107)) {
					SidneyCircle *circle = new SidneyCircle();

					circle->setCircle(600, 600, 200);
					_mainMap.addPrimitive(circle);

					if (!_mainMap.findPrimitive(7, 0))
						_sidneyMgr->showMessageBox(_sidneyText->getString("CirclePointsNote", ""), 1, true, &messagePosition);
				} else {
					_sidneyMgr->queueMsg("02O0I27731", nullptr, 1, true, true);
				}
			} else {
				_sidneyMgr->queueMsg("02O0I27NG1", nullptr, 1, true, true);
			}
		} else if (shapeId == 46) {
			if (flagMgr->isFlagSet(107)) {
				if (!flagMgr->isFlagSet(108)) {
					SidneySquare *square = new SidneySquare();

					square->setSquare(600, 600, 400, 400);
					_mainMap.addPrimitive(square);
				} else {
					_sidneyMgr->queueMsg("02O0I27731", nullptr, 1, true, true);
				}
			} else {
				_sidneyMgr->queueMsg("02O0I27NG1", nullptr, 1, true, true);
			}
		} else if (shapeId == 47) {
			if (flagMgr->getGlobalIntVar(8) >= 8) {
				if (!flagMgr->isFlagSet(113)) {
					_sidneyMgr->queueMsg("02O1K2ZIM1", nullptr, 1, true, true);
				} else if (!flagMgr->isFlagSet(114)) {
					SidneyHexagram *hexagram = new SidneyHexagram();

					hexagram->setHexagram(600, 600, 100);
					_mainMap.addPrimitive(hexagram);
				} else {
					_sidneyMgr->queueMsg("02O0I27731", nullptr, 1, true, true);
				}
			} else {
				_sidneyMgr->queueMsg("02O0I27NG1", nullptr, 1, true, true);
			}
		} else if (shapeId == 48) {
			_sidneyMgr->queueMsg("02O0I27NG1", nullptr, 1, true, true);
		}

		_shapeList->hide();
	}

	if (code <= 14) {
		if (code != 14) {
			switch (code) {
			case 1:
				if (_fileList) {
					if (_fileList->isVisible())
						break;

					_fileList->clear(300);
					_fileList->addFileItems(_sidneyMgr->getRootFile(), 0);

					if (!_fileList->isVisible())
						_fileList->setVisible(true);
				} else {
					const Point &origin = _sidneyMgr->getOrigin();
					Rect rect(origin.x + 50, origin.y + 50, origin.x + 250, origin.y + 350);

					_fileList = new SidneyListBox(&rect);
					_fileList->init(static_cast<GNotifyTarget *>(this), true, _sidneyText->getString("FileList", "").c_str(), 0, nullptr);
					_fileList->setListBoxId(3000);
					_fileList->addFileItems(_sidneyMgr->getRootFile(), 0);
					_fileList->setVisible(true);
					addChildFirst(_fileList, true);
					_sidneyMgr->playEmptyFilelistDialog();
				}

				_mapState = 1;
				break;

			case 2:
				analyzeFile();
				break;

			case 3:
				extractParch1();
				break;

			case 4:
				translateFile();
				break;

			case 5:
				openAnagramWindow();
				break;

			case 6:
				extractParch2Step1();
				break;

			case 7:
				startGeometryAnalysis();
				break;

			case 8:
				startParchment2Zoom();
				break;

			case 9:
				startZoomAnalysis();
				break;

			case 10: {
				if (_shapeList) {
					if (_shapeList->isVisible())
						break;

					_shapeList->clear(300);
				} else {
					const Point &origin = _sidneyMgr->getOrigin();
					Rect rect(origin.x + 50, origin.y + 50, origin.x + 250, origin.y + 350);

					_shapeList = new SidneyListBox(&rect);
					_shapeList->init(static_cast<GNotifyTarget *>(this), true, _sidneyText->getString("ShapeList", "").c_str(), 0, nullptr);
					_shapeList->setListBoxId(4000);
					addChildFirst(_shapeList, true);
				}

				SidneyFile *shapeDir = _sidneyMgr->getShapeDir();

				for (uint32 index = 0; index < shapeDir->getChildCount(); index++) {
					int fileType = shapeDir->getChild(index)->getFileType();

					if (fileType == 45)
						_shapeList->addSpriteItem("Circle", 45);
					else if (fileType == 46)
						_shapeList->addSpriteItem("Rectangle", 46);
					else if (fileType == 47)
						_shapeList->addSpriteItem("Hexagram", 47);
					else if (fileType == 48)
						_shapeList->addSpriteItem("Triangle", 48);
				}

				_shapeList->setVisible(true);
				_mapState = 2;
				_mainMap.setSelectedPrimitive(nullptr);
				break;
			}

			case 11: {
				SidneyPrimitive *selected = _mainMap.getSelectedPrimitive();

				if (!selected) {
					_sidneyMgr->showMessageBox(_sidneyText->getString("NoShapeNote", ""), 1, true, &messagePosition);
					break;
				}

				if (selected->isSquare() && flagMgr->isFlagSet(108)) {
					_sidneyMgr->queueMsg("02O0I27LN1", nullptr, 1, true, true);
					break;
				}

				_mainMap.removePrimitive(selected);
				delete selected;
				_mainMap.setSelectedPrimitive(nullptr);
				_sidneyMgr->showMessageBox(_sidneyText->getString("ShapeErasedNote", ""), 1, true, &messagePosition);
				_mainMap.clearCollisionSprite();
				_scrollMap.clearCollisionSprite();
				_mainMap.invalidate();
				_scrollMap.invalidate();
				break;
			}

			case 12:
				if (flagMgr->egoHasItem(72) && flagMgr->egoHasItem(18)) {
					_mapState = 4;
					setStatusText(_sidneyText->getString("EnterPointsNote", ""), 5000);
					_mainMap.setSelectedPrimitive(nullptr);
					return;
				}

				_sidneyMgr->queueMsg("02O8O2ZPI1", nullptr, 1, true, true);
				break;

			case 13:
				_mapState = 0;
				removeUnlockedPoints();
				removeUnlockedLines();
				_mainMap.setSelectedPrimitive(nullptr);
				break;

			default:
				break;
			}
		} else if (flagMgr->isFlagSet(111)) {
			_sidneyMgr->queueMsg("02O0I27731", nullptr, 1, true, true);
			_mainMap.setSelectedPrimitive(nullptr);
		} else if (!_mainMap.findPrimitiveByType(0)) {
			if (!_gridDialog) {
				const Point &origin = _sidneyMgr->getOrigin();
				Rect rect(origin.x + 50, origin.y + 50, origin.x + 250, origin.y + 350);

				_gridDialog = new SidneyListBox(&rect);
				_gridDialog->init(static_cast<GNotifyTarget *>(this), true, _sidneyText->getString("GridList", "").c_str(), 0, this);
				_gridDialog->setListBoxId(5000);
				_gridDialog->addTextItem(_sidneyText->getString("GridFillScreen", "").c_str(), nullptr, 0);
				_gridDialog->addTextItem(_sidneyText->getString("GridFillShape", "").c_str(), nullptr, 0);
				_gridDialog->addTextItem(_sidneyText->getString("GridCancel", "").c_str(), nullptr, 0);
				addChildFirst(_gridDialog, true);
			}

			_gridDialog->setVisible(true);
			_mainMap.setSelectedPrimitive(nullptr);
		} else {
			_sidneyMgr->showMessageBox(_sidneyText->getString("GridDispNote", ""), 1, true, &messagePosition);
		}
	} else if (code > 30) {
		if (code == 31) {
			showParchmentLanguage(2);
		} else if (code == 50) {
			if (_anagramParser) {
				removeChild(_anagramParser);
				delete _anagramParser;
				_anagramParser = nullptr;
			} else {
				warning("SidneyMapScreen::onNotifyTarget(): no anagram window");
			}
		} else if (code == 51) {
			g_engine->getApp()->getGenerics()->playSoundTrack("MidTimeBlockChange");
		} else if (code == 52) {
			_sidneyMgr->pushSidneyLock();
			_inputDialog = new AutoInputDialog();

			Common::String okButton = _sidneyText->getString("OKButton", "");
			Common::String prompt = _sidneyText->getString("SiteTextPrompt", "");
			Common::String title = _sidneyText->getString("SiteTextTitle", "");

			_inputDialog->setTexts(title.c_str(), prompt.c_str(), okButton.c_str());
			_inputDialog->layout();
			_inputDialog->setSidneyMgr(_sidneyMgr);
			_sidneyMgr->addChildFirst(_inputDialog, true);
			_inputDialog->setInputFullText(_sidneyText->getString("SiteText", "").c_str());

			Notify notify(getHandle(), 53);

			_inputDialog->setNotify(&notify);
			_inputDialog->setVisible(true);
			_inputDialog->startAutoType();
		} else if (code == 53) {
			if (!_mainMap.findPrimitiveByType(6)) {
				SidneyTheSite *site = new SidneyTheSite();

				site->setPosition(812, 332);
				site->setLocked(1);
				_mainMap.addPrimitive(site);
			}

			_sidneyMgr->removeChild(_inputDialog);
			delete _inputDialog;
			_inputDialog = nullptr;
		}
	} else if (code == 30) {
		showParchmentLanguage(1);
	} else if (code == 15) {
		if (flagMgr->isFlagSet(111)) {
			_sidneyMgr->queueMsg("02OD32Z931", nullptr, 1, true, true);
		} else {
			_newGrid = static_cast<SidneyGrid *>(_mainMap.findPrimitiveByType(0));

			if (_newGrid) {
				_mainMap.removePrimitive(_newGrid);
				delete _newGrid;
				_newGrid = nullptr;
				_mainMap.clearCollisionSprite();
				_scrollMap.clearCollisionSprite();
				_mainMap.invalidate();
				_scrollMap.invalidate();
			} else {
				_sidneyMgr->showMessageBox(_sidneyText->getString("NoGridEraseNote", ""), 1, true, &messagePosition);
			}
		}
	} else if (code == 25) {
		showVerse();
	} else if (code == 26) {
		extractParch2Step2();
	} else if (code == 27) {
		extractParch2Step3();
	} else if (code == 28) {
		extractParch2Step4();
	} else if (code == 29) {
		showParchmentLanguage(0);
	}

	_mapText.setText("");
	_mapText.invalidate();
}

} // End of namespace Gk3
