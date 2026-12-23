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
#include "gk3/game/score_mgr.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/sidney/anagram_window.h"
#include "gk3/sidney/sidney_file.h"
#include "gk3/sidney/sidney_map_screen.h"
#include "gk3/sidney/sidney_mgr.h"

namespace Gk3 {

static const char *const kFilePreviewSpriteNames[38] = {
	nullptr,
	"Abbeprnt",
	"Buchprnt",
	"madprnt",
	"estprnt",
	"lhoprnt",
	"Montprnt",
	"wilkesprnt",
	"MoselyPrint_",
	"larprnt",
	"VitprntWilkesname",
	"wilkwbuchprnt",
	"Manu1Print_",
	"Manu2Print_",
	"Manu3Print_",
	"Manu4Print",
	"Manu5Print",
	"Manu6Print",
	"lsrprintgrace_",
	"lsrprintestelle_",
	"map",
	"Parch1_",
	"Parch2_",
	"poutomb",
	"tempstant",
	"Stastp",
	"Symbolnote",
	"Sumnote",
	"abbetape",
	"buchtape",
	"sidfile_",
	"sidfile_",
	"sidfile_",
	"BucLicPlate",
	"EmlLicPlate",
	"LahoEstLic",
	"MosLicPlate",
	"WilLicPlate"
};

void SidneyMapScreen::showFile(SidneyFile *file) {
	_curFile = file;

	int fileType = file->getFileType();

	_sidneyMgr->hideMessageBox();

	if (fileType != 20)
		hideMaps();

	if (_anagramParser) {
		removeChild(_anagramParser);
		delete _anagramParser;
		_anagramParser = nullptr;
	}

	_analyseWindow.hideIfVisible();

	if (_previewWindow.isVisible())
		_previewWindow.hide();

	if (_markerWindow.isVisible())
		_markerWindow.hide();

	_analyzeButton.setActive(true);
	_menuName2.showDisabled();
	_menuName3.showDisabled();
	_menuName4.showDisabled();

	if (fileType < 1 || fileType > 37) {
		warning("SidneyMapScreen::showFile(): file type %d has no preview sprite", fileType);
		return;
	}

	if (!SidneyMgr::isFileAnalyzed(fileType)) {
		Common::String spriteName = Common::String(kFilePreviewSpriteNames[fileType]) + "9";

		_previewWindow.setTitle(file->getFileName().c_str());
		_previewWindow.setTitleAlignment(8);
		_previewWindow.setBitmap(g_engine->getSprite(spriteName.c_str(), 0, 0));

		if (!_previewWindow.isVisible())
			_previewWindow.setVisible(true);

		return;
	}

	bool showPreview = false;

	if (fileType <= 23) {
		if (fileType != 23) {
			if (fileType == 20) {
				_menuName2.showDisabled();
				_menuName4.showEnabled();
				_menuName3.showEnabled();
				_menu3.disableButton(1);
				_menu3.disableButton(2);
				_menu3.disableButton(3);

				if (_sidneyMgr->getShapeDir()->getChildCount()) {
					_menu3.enableButton(4);
					_menu3.enableButton(5);
				} else {
					_menu3.disableButton(4);
					_menu3.disableButton(5);
				}

				showMaps();
				return;
			}

			if (fileType == 21) {
				_analyseWindow.setSubjectSprite("Parchment1_Base");

				if (!_analyseWindow.isVisible())
					_analyseWindow.setVisible(true);

				_menuName2.showEnabled();
				_menu2.enableButton(1);
				_menu2.disableButton(2);
				_menu2.disableButton(3);
				_menu2.disableButton(4);
				_menuName3.showEnabled();
				_menu3.enableButton(1);
				_menu3.disableButton(2);
				_menu3.disableButton(3);
				_menu3.disableButton(4);
				_menu3.disableButton(5);
				return;
			}

			if (fileType == 22) {
				_analyseWindow.setSubjectSprite("Parchment2_Base");
				_analyseWindow.setVisible(true);
				_menuName2.showEnabled();
				_menu2.disableButton(1);
				_menu2.disableButton(2);
				_menu2.disableButton(3);
				_menu2.enableButton(4);
				_menuName3.showEnabled();
				_menu3.enableButton(1);
				_menu3.enableButton(2);
				_menu3.disableButton(3);
				_menu3.disableButton(4);
				_menu3.disableButton(5);
				return;
			}

			showPreview = true;
		} else {
			_analyseWindow.setSubjectSprite("Poussin");

			if (!_analyseWindow.isVisible())
				_analyseWindow.setVisible(true);

			_menuName3.showEnabled();
			_menu3.enableButton(1);
			_menu3.disableButton(2);
			_menu3.enableButton(3);
			_menu3.disableButton(4);
			_menu3.disableButton(5);
			return;
		}
	} else if (fileType == 25) {
		_analyseWindow.setSubjectSprite("Teniers");

		if (!_analyseWindow.isVisible())
			_analyseWindow.setVisible(true);

		_menuName3.showEnabled();
		_menu3.enableButton(1);
		_menu3.disableButton(2);
		_menu3.enableButton(3);
		_menu3.disableButton(4);
		_menu3.disableButton(5);
		return;
	} else if (fileType <= 26) {
		showPreview = true;
	} else if (fileType > 29) {
		if (fileType == 30) {
			_menuName2.showEnabled();
			_menu2.disableButton(1);
			_menu2.enableButton(2);
			_menu2.enableButton(3);
			_menu2.disableButton(4);
			_menuName3.showDisabled();
			_menuName4.showDisabled();
			_markerWindow.setBodySize(300, 70);
			_markerWindow.setTitle(file->getFileName().c_str());

			if (g_engine->getApp()->getFlagMgr()->isFlagSet(118))
				_markerWindow.setText(_sidneyText->getString("ArcadiaText", "").c_str());
			else
				_markerWindow.setText(_sidneyText->getString("ArcadiaText2", "").c_str());

			int32 markerWidth = _markerWindow.getRect().right - _markerWindow.getRect().left;
			int32 markerHeight = _markerWindow.getRect().bottom - _markerWindow.getRect().top;
			Point markerPosition(_sidneyMgr->getOrigin().x + (SidneyMgr::kAreaWidth - markerWidth) / 2, (SidneyMgr::kAreaHeight - markerHeight) / 2 + _sidneyMgr->getOrigin().y - 15);

			_markerWindow.moveTo(&markerPosition);

			if (!_markerWindow.isVisible())
				_markerWindow.setVisible(true);

			return;
		}

		showPreview = true;
	} else {
		_menuName2.showEnabled();
		_menu2.disableButton(1);
		_menu2.enableButton(2);
		_menu2.disableButton(3);
		_menu2.disableButton(4);
		_menuName3.showDisabled();
		_menuName4.showDisabled();
		showPreview = true;
	}

	if (showPreview) {
		Common::String spriteName = Common::String(kFilePreviewSpriteNames[fileType]) + "9";

		_previewWindow.setTitle(file->getFileName().c_str());
		_previewWindow.setTitleAlignment(8);
		_previewWindow.setBitmap(g_engine->getSprite(spriteName.c_str(), 0, 0));

		if (!_previewWindow.isVisible())
			_previewWindow.setVisible(true);
	}
}

void SidneyMapScreen::analyzeFile() {
	int fileType = _curFile->getFileType();
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
	uint32 analyzedBit = 1u << (fileType & 31);
	bool alreadyAnalyzed = (analyzedBit & (uint32)flagMgr->getGlobalIntVar(11)) != 0;
	Point messagePosition(-1, -1);

	flagMgr->setGlobalIntVar(11, (int)(analyzedBit | (uint32)flagMgr->getGlobalIntVar(11)));

	if (fileType <= 24) {
		if (fileType == 24) {
			_sidneyMgr->showMessageBox(_sidneyText->getString("AnalyzeTemp", ""), 1, true, &messagePosition);
			return;
		}

		if (fileType > 21) {
			if (fileType != 22) {
				if (_previewWindow.isVisible())
					_previewWindow.hide();

				_analyseWindow.setSubjectSprite("Poussin");

				if (!_analyseWindow.isVisible())
					_analyseWindow.setVisible(true);

				_analyseWindow.hideOverlay();
				_sidneyMgr->showMessageBox(_sidneyText->getString("AnalyzePous", ""), 0, true, &messagePosition);
				_menuName3.showEnabled();
				_menu3.enableButton(1);
				_menu3.disableButton(2);
				_menu3.enableButton(3);
				_menu3.disableButton(4);
				_menu3.disableButton(5);
				return;
			}

			if (_previewWindow.isVisible())
				_previewWindow.hide();

			_analyseWindow.setSubjectSprite("Parchment2_Base");

			if (!_analyseWindow.isVisible())
				_analyseWindow.setVisible(true);

			_analyseWindow.hideOverlay();
			_sidneyMgr->showMessageBox(_sidneyText->getString("AnalyzeParch2", ""), 0, true, &messagePosition);
			_menuName4.showDisabled();
			_menuName2.showEnabled();
			_menu2.disableButton(1);
			_menu2.disableButton(2);
			_menu2.disableButton(3);
			_menu2.enableButton(4);
			_menuName3.showEnabled();
			_menu3.enableButton(1);
			_menu3.enableButton(2);
			_menu3.disableButton(3);
			_menu3.disableButton(4);
			_menu3.disableButton(5);
			return;
		}

		if (fileType != 21) {
			if (fileType <= 0)
				return;

			if (fileType <= 11) {
				_sidneyMgr->showMessageBox(_sidneyText->getString("AnalyzeKPrint", ""), 1, true, &messagePosition);
				return;
			}

			if (fileType > 19) {
				_menuName2.showDisabled();
				_menuName4.showEnabled();
				_menuName3.showEnabled();
				_menu3.disableButton(1);
				_menu3.disableButton(2);
				_menu3.disableButton(3);

				if (_sidneyMgr->getShapeDir()->getChildCount()) {
					_menu3.enableButton(4);
					_menu3.enableButton(5);
				} else {
					_menu3.disableButton(4);
					_menu3.disableButton(5);
				}

				if (_previewWindow.isVisible())
					_previewWindow.hide();

				showMaps();
				analyzeMap();
				return;
			}

			_sidneyMgr->showMessageBox(_sidneyText->getString("AnalyzeUPrint", ""), 1, true, &messagePosition);
			return;
		}

		if (_previewWindow.isVisible())
			_previewWindow.hide();

		_analyseWindow.setSubjectSprite("Parchment1_Base");

		if (!_analyseWindow.isVisible())
			_analyseWindow.setVisible(true);

		_analyseWindow.hideOverlay();
		_sidneyMgr->showMessageBox(_sidneyText->getString("AnalyzeParch1", ""), 0, true, &messagePosition);
		_menuName4.showDisabled();
		_menuName2.showEnabled();
		_menu2.enableButton(1);
		_menu2.disableButton(2);
		_menu2.disableButton(3);
		_menu2.disableButton(4);
		_menuName3.showEnabled();
		_menu3.enableButton(1);
		_menu3.disableButton(2);
		_menu3.disableButton(3);
		_menu3.disableButton(4);
		_menu3.disableButton(5);
		return;
	}

	if (fileType > 29) {
		if (fileType != 30) {
			if (fileType <= 32 || fileType > 37)
				return;

			_sidneyMgr->showMessageBox(_sidneyText->getString("AnalyzeLicense", ""), 1, true, &messagePosition);
			return;
		}

		_sidneyMgr->showMessageBox(_sidneyText->getString("ArcadiaAnalysis", ""), 0, true, &messagePosition);

		if (_previewWindow.isVisible())
			_previewWindow.hide();

		_markerWindow.setBodySize(300, 70);
		_markerWindow.setTitle(_curFile->getFileName().c_str());

		if (flagMgr->isFlagSet(118))
			_markerWindow.setText(_sidneyText->getString("ArcadiaText", "").c_str());
		else
			_markerWindow.setText(_sidneyText->getString("ArcadiaText2", "").c_str());

		int32 markerWidth = _markerWindow.getRect().right - _markerWindow.getRect().left;
		int32 markerHeight = _markerWindow.getRect().bottom - _markerWindow.getRect().top;
		Point markerPosition(_sidneyMgr->getOrigin().x + (SidneyMgr::kAreaWidth - markerWidth) / 2, (SidneyMgr::kAreaHeight - markerHeight) / 2 + _sidneyMgr->getOrigin().y - 15);

		_markerWindow.moveTo(&markerPosition);

		if (!_markerWindow.isVisible())
			_markerWindow.setVisible(true);

		_menuName2.showEnabled();
		_menu2.disableButton(1);
		_menu2.enableButton(2);
		_menu2.enableButton(3);
		_menu2.disableButton(4);
		return;
	}

	if (fileType >= 28) {
		_sidneyMgr->showMessageBox(_sidneyText->getString("AnalyzeTape", ""), 1, true, &messagePosition);
		_menuName2.showEnabled();
		_menu2.disableButton(1);
		_menu2.enableButton(2);
		_menu2.disableButton(3);
		_menu2.disableButton(4);
		return;
	}

	if (fileType != 25) {
		if (fileType == 26) {
			_sidneyMgr->showMessageBox(_sidneyText->getString("AnalyzeHermNote", ""), 1, true, &messagePosition);
			g_engine->getApp()->getScoreMgr()->increaseScore(234);
			return;
		}

		_sidneyMgr->showMessageBox(_sidneyText->getString("AnalyzeSUM", ""), 1, true, &messagePosition);
		_menuName2.showEnabled();
		_menu2.disableButton(1);
		_menu2.enableButton(2);
		_menu2.disableButton(3);
		_menu2.disableButton(4);
		return;
	}

	if (_previewWindow.isVisible())
		_previewWindow.hide();

	_analyseWindow.setSubjectSprite("Teniers");

	if (!_analyseWindow.isVisible())
		_analyseWindow.setVisible(true);

	_analyseWindow.hideOverlay();
	_sidneyMgr->showMessageBox(_sidneyText->getString("AnalyzePous", ""), 0, true, &messagePosition);
	_menuName3.showEnabled();
	_menu3.enableButton(1);
	_menu3.disableButton(2);
	_menu3.enableButton(3);
	_menu3.disableButton(4);
	_menu3.disableButton(5);

	if (!alreadyAnalyzed) {
		_sidneyMgr->queueMsg("02o3h2zq32", nullptr, 1, true, true);
		flagMgr->setFlagTrue(125);
	}
}

void SidneyMapScreen::openAnagramWindow() {
	if (g_engine->getApp()->getStageMgr()->getCurrentTime() >= 14) {
		if (!_anagramParser) {
			if (_markerWindow.isVisible())
				_markerWindow.hide();

			_anagramParser = new AnagramWindow();
			_anagramParser->setParent(this);
			_anagramParser->setSidneyMgr(_sidneyMgr);
			_anagramParser->setConfigFile(_sidneyText);

			Point position(_sidneyMgr->getOrigin().x + (SidneyMgr::kAreaWidth - 600) / 2, (SidneyMgr::kAreaHeight - 319) / 2 + _sidneyMgr->getOrigin().y + 15);

			_anagramParser->setup();
			_anagramParser->moveTo(&position);
			_anagramParser->setVisible(true);
			addChildBefore(&_previewWindow, _anagramParser, true);
		}
	} else {
		_sidneyMgr->queueMsg("02o3h2z951", nullptr, 1, true, true);
	}
}

void SidneyMapScreen::addShapeFiles() {
	SidneyFile *shapeDir = _sidneyMgr->getShapeDir();
	int fileType = _curFile->getFileType();

	if (fileType == 21) {
		if (shapeDir->findFileById(48))
			return;

		SidneyFile *file = new SidneyFile(48);

		file->setFileName(_sidneyText->getString("ShapeTriangle", ""));
		shapeDir->addChild(file);
	} else if (fileType == 22) {
		if (!shapeDir->findFileById(45)) {
			SidneyFile *file = new SidneyFile(45);

			file->setFileName(_sidneyText->getString("ShapeCircle", ""));
			shapeDir->addChild(file);
		}

		if (!shapeDir->findFileById(46)) {
			SidneyFile *file = new SidneyFile(46);

			file->setFileName(_sidneyText->getString("ShapeSquare", ""));
			shapeDir->addChild(file);
		}
	} else if (fileType == 23) {
		g_engine->getApp()->getFlagMgr()->setFlagTrue(128);

		if (!shapeDir->findFileById(47)) {
			SidneyFile *file = new SidneyFile(47);

			file->setFileName(_sidneyText->getString("ShapeHexagram", ""));
			shapeDir->addChild(file);
		}
	}
}

} // End of namespace Gk3
