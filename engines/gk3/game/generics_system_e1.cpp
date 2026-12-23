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

#include "common/config-manager.h"
#include "common/debug.h"
#include "common/file.h"
#include "common/fs.h"
#include "common/system.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/point.h"
#include "gk3/config/config_dup_check.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/dev/report_scope.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/binocs_layer.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_controller.h"
#include "gk3/game/game_state.h"
#include "gk3/game/generic_waiter_action.h"
#include "gk3/game/generics.h"
#include "gk3/game/layer_opener.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/graphics/blit_fx.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/interface/app.h"
#include "gk3/interface/counted_progress_screen.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/time_block_layer.h"
#include "gk3/interface/wait_cursor.h"
#include "gk3/persist/game_saver.h"
#include "gk3/reg_exp.h"
#include "gk3/resources/barn_file_mgr.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/file_view_holder.h"

namespace Gk3 {

int Generics::addPath(const char *pathName) {
	g_engine->addSearchDirectory(pathName, 1);
	return 0;
}

int Generics::doesSidneyFileExist(int *result, const char *fileName) {
	*result = 0;
	SidneyMgr *sidney = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));
	if (!sidney) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::doesSidneyFileExist(): SidneyMgr does not exist");

		return 1;
	}

	*result = sidney->hasFileByName(fileName);
	return 0;
}

int Generics::dumpBuildInfo() {
	if (!Gk3Engine::isDeveloperMode())
		return 0;

	ReportScope scope(__FILE__, __LINE__, 7, nullptr);
	scope.print("%s [%s]\nConfigured as %s, compiled on %s at %s\n** This is an UNOPTIMIZED development build **\n", getBuildDescription().c_str(), ConfMan.getActiveDomainName().c_str(), "Development-Release", "Oct 28 1999", "02:05:23");
	return 0;
}

Common::String Generics::getBuildDescription() {
	if (Gk3Engine::isDeveloperMode())
		return "Gabriel Knight 3 v1.0.142 (Release)";

	return "Gabriel Knight 3 v1.0.000 (Release)";
}

int Generics::dumpDriverInfo() {
	if (!Gk3Engine::isDeveloperMode())
		return 0;

	ReportScope scope(__FILE__, __LINE__, 7, nullptr);
	scope.print("%s\n", g_engine->getRendererName().c_str());
	return 0;
}

int Generics::dumpLayerStack() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);
	scope.print("Dumping layer info...\n");
	scope.indent();
	g_engine->getApp()->getInterfaceMgr()->dumpLayerInfo(&scope);
	return 0;
}

int Generics::edit(const char *fileName) {
	char buffer[260];
	const char *path = fileName;

	if (g_engine->getFileMgr()->findResourcePath(fileName, buffer, 260))
		path = buffer;

	if (path && *path) {
		if (Common::FSNode(Common::Path(path)).exists()) {
			if (Gk3Engine::isDeveloperMode())
				debug("Editing file '%s'...", path);

			if (g_system->openUrl(path))
				return 0;
		} else if (Gk3Engine::isDeveloperMode()) {
			warning("Generics::edit(): unable to find file '%s'", path);
		}
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Generics::edit(): can't find file '%s' - may be part of a packed file", path);
	}

	return 1;
}

bool Generics::extractResource(const char *resourceName, const char *outputDir) {
	bool result = false;
	Common::Path directory(outputDir);
	Common::Path outputPath = directory.appendComponent(resourceName);
	Common::String fileText = outputPath.toString();
	if (fileText.size() > 4 && fileText.hasSuffixIgnoreCase(".bmp")) {
		Common::String spriteName = resourceName;
		spriteName.erase(spriteName.size() - 4);
		int sprite = g_engine->getSpriteHandle(spriteName.c_str(), 0, 0);
		if (sprite) {
			result = g_engine->saveSpriteToFile(sprite, fileText.c_str(), 0) != 0;
		} else if (Gk3Engine::isDeveloperMode()) {
			warning("Generics::extractResource(): unable to find resource '%s'", resourceName);
		}

		return result;
	}

	FileMgr *fileMgr = g_engine->getFileMgr();
	int handleSlot = 0;
	int fileHandle = *fileMgr->open(&handleSlot, resourceName, 1);
	if (!fileHandle) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::extractResource(): unable to find resource '%s'", resourceName);

		return result;
	}

	int32 size = fileMgr->getFileSize(fileHandle);
	if (size <= 0) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::extractResource(): resource '%s' is 0 length", resourceName);
	} else {
		FileViewHolder view;
		view.createView(fileHandle, 0, -1);

		if (view.getViewHandle()) {
			Common::DumpFile output;

			if (output.open(outputPath)) {
				if (Gk3Engine::isDeveloperMode())
					debug("Extracting resource '%s' to directory '%s'...", resourceName, outputDir);

				const void *data = fileMgr->getViewPointer(view.getViewHandle(), nullptr);
				g_engine->pulseBlinkyLight(2, 1);
				output.write(data, size);
				result = true;
			} else if (Gk3Engine::isDeveloperMode()) {
				warning("Generics::extractResource(): unable to create file '%s' of size %d in directory '%s'", resourceName, size, outputDir);
			}

			view.release();
		} else if (Gk3Engine::isDeveloperMode()) {
			warning("Generics::extractResource(): unable to map resource '%s'", resourceName);
		}
	}

	fileMgr->close(fileHandle);
	return result;
}

bool Generics::extractResources(const Common::Array<Common::String> &names, const char *outputDir) {
	CountedProgressScreen progress;
	progress.setTotal((int32)names.size());

	for (uint32 i = 0; i < names.size(); i++) {
		if (!extractResource(names[i].c_str(), outputDir))
			return false;

		progress.advance(1);
	}

	return true;
}

int Generics::extract(const char *fileSpec, const char *outputPath) {
	int status = 0;
	Common::String spec = fileSpec;

	if (!*fileSpec) {
		extractResourceDir("");
		spec = "!!!Readme.txt";
	}

	Common::String directory = outputPath;
	spec.toUppercase();

	if (!directory.empty()) {
		if (directory.lastChar() == '\\')
			directory.deleteLastChar();
	} else {
		directory = Gk3Engine::findWritableDirectory(false);
	}

	if (!spec.empty() && spec[0] == '{' && spec.lastChar() == '}') {
		spec = spec.substr(1, spec.size() - 2);
		RegExp regExp(10);
		if (regExp.compile(spec.c_str())) {
			Common::Array<Common::String> names;
			g_engine->getBarnFileMgr()->collectResourceNames(&names, &regExp);

			if (!names.empty()) {
				if (!extractResources(names, directory.c_str()))
					status = 1;
			} else {
				if (Gk3Engine::isDeveloperMode())
					warning("Generics::extract(): regex '%s' returned no matches", spec.c_str());

				status = 1;
			}
		} else {
			if (Gk3Engine::isDeveloperMode())
				warning("Generics::extract(): invalid regex: '%s'", spec.c_str());

			status = 1;
		}
	} else if (spec[0] == '@') {
		spec.deleteChar(0);
		Common::FSNode listNode{Common::Path(spec)};
		Common::SeekableReadStream *list = listNode.createReadStream();
		if (list) {
			Common::Array<Common::String> names;

			while (!list->eos()) {
				Common::String line = list->readLine();
				if (list->err() || (list->eos() && line.empty()))
					break;

				names.push_back(line);
			}

			if (!names.empty()) {
				if (!extractResources(names, directory.c_str()))
					status = 1;
			} else {
				if (Gk3Engine::isDeveloperMode())
					warning("Generics::extract(): file '%s' has nothing in it", spec.c_str());

				status = 1;
			}

			delete list;
		} else {
			if (Gk3Engine::isDeveloperMode())
				warning("Generics::extract(): unable to open listing file '%s'", spec.c_str());

			status = 1;
		}
	} else if (!extractResource(spec.c_str(), directory.c_str())) {
		status = 1;
	}

	return status;
}

int Generics::extractResourceDir(const char *outputFileName) {
	Common::String name = outputFileName;
	if (name.empty())
		name = "gk3.log";

	Common::Path outputPath;

	if (name.findFirstOf("\\:") == Common::String::npos)
		outputPath = Common::Path(Gk3Engine::findWritableDirectory(true)).appendComponent(name);
	else
		outputPath = Common::Path(name);

	Common::DumpFile output;

	if (!output.open(outputPath)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::extractResourceDir(): unable to create file '%s' for resource dir", outputPath.toString().c_str());

		return 1;
	}

	RegExp regExp(10);
	regExp.compile(".");

	Common::Array<Common::String> names;
	g_engine->getBarnFileMgr()->collectResourceNames(&names, &regExp);
	Gk3Engine::sortStringsNoCase(&names);

	int status = 0;

	for (uint32 i = 0; i < names.size(); i++) {
		g_engine->pulseBlinkyLight(0, (int)names[i].size());

		if (output.write(names[i].c_str(), names[i].size()) != names[i].size()) {
			status = 1;
			break;
		}

		g_engine->pulseBlinkyLight(0, 2);

		if (output.write("\r\n", 2) != 2) {
			status = 1;
			break;
		}
	}

	return status;
}

int Generics::forceQuitGame() {
	g_engine->getApp()->requestClose(true, false);
	return 0;
}

int Generics::fullReset() {
	WaitCursor waitCursor;

	rescanPaths();

	if (Gk3Engine::hasFlagMgr())
		resetGameData();

	unloadAll();
	refreshScreen();

	if (g_engine->getCurrentScene())
		reEnter(nullptr);

	return 0;
}

int Generics::fullScanPaths() {
	g_engine->indexAllPaths();
	return 0;
}

int Generics::initMainGame() {
	g_engine->getApp()->initMainManagers();
	return 0;
}

int Generics::loadGame(const char *fileName) {
	g_engine->postLoadGame(fileName);
	return 0;
}

int Generics::needDiscResources(int discNum) {
	g_engine->setCurrentDisc(discNum, 0);
	return 0;
}

int Generics::open(const char *fileName) {
	char buffer[260];
	const char *path = fileName;

	if (g_engine->getFileMgr()->findResourcePath(fileName, buffer, 260))
		path = buffer;

	if (Gk3Engine::isDeveloperMode())
		debug("Opening file '%s'...", path);

	if (g_system->openUrl(path))
		return 0;

	return 1;
}

int Generics::quitGame() {
	g_engine->getApp()->requestClose(false, false);
	return 0;
}

int Generics::refreshScreen() {
	g_engine->invalidateScreen();
	return 0;
}

int Generics::rescanPaths() {
	g_engine->resetPathMgrs();
	return 0;
}

int Generics::restartGK3() {
	g_engine->postRestartMessage();
	return 0;
}

int Generics::saveGame(const char *fileName, const char *description) {
	return saveGameCommon(fileName, description, false);
}

int Generics::saveGameCommon(const char *fileName, const char *description, bool binary) {
	int status = 1;
	bool idle = g_engine->getApp()->getGameState()->isIdleState();
	int timeBlockOverride = 0;
	TimeBlockLayer *timeBlockLayer = static_cast<TimeBlockLayer *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(17, true));
	if (timeBlockLayer->isOpen())
		timeBlockOverride = timeBlockLayer->getExitTime();

	if (idle) {
		if (g_engine->saveGame(fileName, description, binary, timeBlockOverride))
			return 0;
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Generics::saveGameCommon(): cannot save game unless system is idling. Wait for action to complete");
	}

	return status;
}

int Generics::saveGameBinary(const char *fileName, const char *description) {
	return saveGameCommon(fileName, description, true);
}

int Generics::saveGameText(const char *fileName, const char *description) {
	return saveGameCommon(fileName, description, false);
}

int Generics::screenShot(int frontBuffer) {
	int status = 1;
	Common::String path = Gk3Engine::makeScreenShotPath();
	if (!path.empty()) {
		status = screenShotX(frontBuffer, path.c_str());
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Generics::screenShot(): max tries value reached for screen shot - delete some of those");
	}

	return status;
}

int Generics::screenShotX(int frontBuffer, const char *fileName) {
	int status = 1;

	if (Gk3Engine::isDeveloperMode())
		debug("Saving screen shot to %s...", fileName);

	GAutoSprite sprite;
	sprite.create("ScreenShotX", g_engine->getScreenWidth(), g_engine->getScreenHeight(), 0);

	if ((uint8)frontBuffer) {
		Rect source = *g_engine->getScreenRect();
		Rect shifted;
		source.offsetBy(&shifted, g_engine->getWindowOrigin());
		Point zero(0, 0);
		sprite.blitFrom(g_engine->getSecondarySprite(), &zero, &shifted);
	} else {
		Point zero(0, 0);
		sprite.blitFrom(g_engine->getPrimarySprite(), &zero, nullptr);
	}

	if (!g_engine->getApp()->getDebugMgr()->getFlag(10)) {
		Font *font = g_engine->getFontMgr()->getFont("f_dodgenburn16");
		if (font) {
			TimeDate now;
			g_system->getTimeAndDate(now);

			Common::String text = Common::String::format("%s\nDate: %02d/%02d/%4d, Time: %02d:%02d:%02d, Machine: %s\n%s", getBuildDescription().c_str(), now.tm_mon + 1, now.tm_mday, now.tm_year + 1900, now.tm_hour, now.tm_min, now.tm_sec, Gk3Engine::getComputerName(), g_engine->getRendererName().c_str());

			Point size;
			font->measureString(&size, text.c_str(), -1);

			Point position(2, g_engine->getScreenHeight() - size.y - 2);
			BlitFx fx;
			fx.function = 1;
			fx.srcOpacity = 1.0f;
			fx.dstOpacity = 0.3f;
			fx.alphaChannel = 0;
			fx.padding = 0;
			font->drawString(sprite.getHandle(), &position, 4, text.c_str(), -1, nullptr, &fx);
		}
	}

	GSprite *spriteObject = g_engine->getSpriteObject(sprite.getHandle());
	if (spriteObject->getSurface()->save(fileName, 1, 1))
		status = 0;
	else if (Gk3Engine::isDeveloperMode())
		warning("Generics::screenShotX(): unable to save screen shot file");

	sprite.release();
	return status;
}

int Generics::showBinocs() {
	int status = 1;
	CameraController *topHook = static_cast<CameraController *>(g_engine->getApp()->getCamera()->getTopHook());
	Common::String topName = topHook->getName();
	if (topName.equalsIgnoreCase(BinocsLayer::getClassName())) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::showBinocs(): binoculars interface is already shown");
	} else {
		if (Gk3Engine::isDeveloperMode())
			debug("Showing binoculars interface...");

		_waiter.wait(new LayerOpener(0, 1));
		status = 0;
	}

	return status;
}

int Generics::setDeathLayerShown(int shown) {
	LayerMgr *layerMgr = g_engine->getApp()->getLayerMgr();

	if ((uint8)shown) {
		if (!layerMgr->isTop(19))
			layerMgr->push(19, 0);
	} else if (layerMgr->isTop(19)) {
		layerMgr->popIfTopMode1(19);
	}

	return 0;
}

int Generics::showDrivingInterface() {
	if (g_engine->getApp()->getLayerMgr()->isTop(4)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::showDrivingInterface(): driving interface is already shown");
	} else {
		if (Gk3Engine::isDeveloperMode())
			debug("Showing driving interface...");

		_waiter.wait(new LayerOpener(4, 2));
	}

	return 0;
}

int Generics::showSidney() {
	if (g_engine->getApp()->getLayerMgr()->isTop(16)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::showSidney(): Sidney interface is already shown");
	} else {
		if (Gk3Engine::isDeveloperMode())
			debug("Showing Sidney interface...");

		_waiter.wait(new LayerOpener(16, 1));
	}

	return 0;
}

int Generics::startGame() {
	g_engine->getApp()->getStageMgr()->startNewGame(nullptr);
	return 0;
}

int Generics::titleScreen() {
	g_engine->getApp()->requestClose(true, true);
	return 0;
}

int Generics::finishedScreen() {
	g_engine->getApp()->getLayerMgr()->push(20, 1);
	return 0;
}

int Generics::verifyActions() {
	g_engine->getApp()->getActionMgr()->verifyActions();
	return 0;
}

int Generics::verifyBarns() {
	g_engine->getBarnFileMgr()->verifyAllResources();
	return 0;
}

int Generics::verifySaveGame(const char *fileName) {
	int status = 1;
	Common::String path = GameSaver::makeSaveFilePath(Common::String(fileName));
	ConfigDupCheck check(path.c_str());
	if (check.reportDuplicateKeys())
		status = 0;

	return status;
}

} // End of namespace Gk3
