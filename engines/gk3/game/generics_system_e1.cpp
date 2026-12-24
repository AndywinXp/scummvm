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
#include "gk3/base/notify.h"
#include "gk3/base/point.h"
#include "gk3/config/config_dup_check.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/dev/report_scope.h"
#include "gk3/engine/g_render_options.h"
#include "gk3/events/interface_event.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/binocs_layer.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_controller.h"
#include "gk3/game/game_state.h"
#include "gk3/game/generic_waiter_action.h"
#include "gk3/game/generics.h"
#include "gk3/game/layer_opener.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/sound_track_mgr.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/graphics/blit_fx.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/graphics/hw_renderer/hw_device_info.h"
#include "gk3/host/registry.h"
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
#include "gk3/resources/path_file_mgr.h"
#include "gk3/sound/g_sound_mgr.h"
#include "gk3/sound/sound_resource.h"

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

	if (g_engine->isChineseBuild())
		return "Gabriel Knight 3 v1.0.116 (Rtgboy localization    2000.4)";

	if (g_engine->isPortugueseBuild())
		return "Gabriel Knight 3 v1.0.140 (Release)";

	if (g_engine->isKoreanBuild())
		return "Gabriel Knight 3 v1.0.142 (Release)";

	if (g_engine->isNov1999Build())
		return "Gabriel Knight 3 v1.0 (Release)";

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
		int sprite = g_engine->loadSprite(spriteName.c_str(), 0);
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
		if (g_engine->isChineseBuild())
			return extractResourceDir("");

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
		Common::FSNode listNode{Common::Path(PathFileMgr::resolveCase(spec, nullptr))};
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
	sprite.create("ScreenShotX", g_engine->getRasterWidth(), g_engine->getRasterHeight(), 0);

	GAutoSprite capture;

	if ((uint8)frontBuffer && !g_engine->isUiComposite()) {
		Rect source = *g_engine->getScreenRect();
		Rect shifted;
		source.offsetBy(&shifted, g_engine->getWindowOrigin());
		Point zero(0, 0);
		sprite.blitFrom(g_engine->getSecondarySprite(), &zero, &shifted);
	} else {
		Point zero(0, 0);
		sprite.blitFrom(g_engine->acquireRasterCapture(&capture, (uint8)frontBuffer != 0), &zero, nullptr);
		capture.release();
	}

	if (Gk3Engine::isDeveloperMode() && !g_engine->getDebugManagerFlag(10)) {
		Font *font = g_engine->getFontMgr()->getFont("f_dodgenburn16");
		if (font) {
			TimeDate now;
			g_system->getTimeAndDate(now);

			Common::String text = Common::String::format("%s\nDate: %02d/%02d/%4d, Time: %02d:%02d:%02d, Machine: %s\n%s", getBuildDescription().c_str(), now.tm_mon + 1, now.tm_mday, now.tm_year + 1900, now.tm_hour, now.tm_min, now.tm_sec, Gk3Engine::getComputerName(), g_engine->getRendererName().c_str());

			Point size;
			font->measureString(&size, text.c_str(), -1);

			Point position(2, g_engine->getRasterHeight() - size.y - 2);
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

int Generics::set2xLightingEnabled(int enabled) {
	GRenderOptions *renderOptions = g_engine->getRenderOptions();
	uint32 flags = renderOptions->getFlags();

	if (enabled)
		flags |= 2;
	else
		flags &= ~2u;

	renderOptions->setFlags(flags);
	return 0;
}

int Generics::setIncrementalRenderingEnabled(int enabled) {
	g_engine->setIncrementalRendering(enabled != 0, true);
	return 0;
}

int Generics::getGamma(float *out) {
	*out = g_engine->getRenderOptions()->getGamma();
	return 0;
}

int Generics::getLight2xMax(float *out) {
	*out = g_engine->getRenderOptions()->getMaxLighting2x();
	return 0;
}

int Generics::setGamma(float gamma, bool force, bool storeInRegistry) {
	if (g_engine->isChineseBuild()) {
		force = false;
		storeInRegistry = true;
	}

	if (gamma < 0.5 || gamma > 4.0) {
		if (Gk3Engine::isDeveloperMode())
			warning("Gamma level of %f is out of range. Must be between %f and %f", gamma, 0.5, 4.0);

		return 1;
	}

	if (g_engine->isSoftwareRenderer() || g_engine->hasGammaControl()) {
		g_engine->getRenderOptions()->setGamma(gamma, force);

		if (storeInRegistry)
			g_engine->getRegistry()->setGamma(gamma);

		Gk3Engine::sendEventToInterface(InterfaceEvent::create(1130));
	}

	return 0;
}

int Generics::setLight2xMax(float max) {
	g_engine->getRenderOptions()->setMaxLighting2x(max);
	return 0;
}

int Generics::setMipMapLodBias(float bias) {
	HwDeviceInfo *deviceInfo = g_engine->getHwDeviceInfo();

	if (deviceInfo) {
		deviceInfo->setDefaultTextureStageState(0, kHwStageMipMapLodBias, HwDeviceInfo::floatToDword(bias));
		refreshScreen();
	}

	return 0;
}

int Generics::setAutoSmoothingCallback(GModel *model, void *argument) {
	model->setAutoSmoothing(argument != nullptr);
	return 1;
}

int Generics::setModelAutoSmoothing(uint8 enable) {
	g_engine->forEachModel(setAutoSmoothingCallback, (void *)(uintptr)enable);
	return 0;
}

int Generics::setModelShadeMode(const char *mode) {
	int shadeMode;

	if (Gk3Engine::parseModelShadeMode(mode, &shadeMode)) {
		g_engine->getRenderOptions()->setModelShadeMode(shadeMode);
		return 0;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("Error: invalid model shade mode '%s'", mode);

	return 1;
}

int Generics::setRenderFlat() {
	g_engine->getRenderOptions()->setSceneShadeMode(3);
	g_engine->getRenderOptions()->setModelShadeMode(3);
	return 0;
}

int Generics::setRenderFull() {
	g_engine->getRenderOptions()->setSceneShadeMode(4);
	g_engine->getRenderOptions()->setModelShadeMode(5);
	return 0;
}

int Generics::setRenderShaded() {
	g_engine->getRenderOptions()->setSceneShadeMode(3);
	g_engine->getRenderOptions()->setModelShadeMode(5);
	return 0;
}

int Generics::setRenderWireframe() {
	g_engine->getRenderOptions()->setSceneShadeMode(1);
	g_engine->getRenderOptions()->setModelShadeMode(2);
	return 0;
}

int Generics::setRenderWireframeNoFill() {
	g_engine->getRenderOptions()->setSceneShadeMode(1);
	g_engine->getRenderOptions()->setModelShadeMode(1);
	return 0;
}

int Generics::setSceneShadeMode(const char *mode) {
	int shadeMode;

	if (Gk3Engine::parseSceneShadeMode(mode, &shadeMode)) {
		g_engine->getRenderOptions()->setSceneShadeMode(shadeMode);
		return 0;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("Error: invalid scene shade mode '%s'", mode);

	return 1;
}

int Generics::setShadowTypeNone() {
	g_engine->setShadowType(0, 0);
	return 0;
}

int Generics::setShadowTypeBlobby() {
	int texture = g_engine->loadTexture("shadow", 1, 1, 2);

	g_engine->setShadowType(1, texture);
	return 0;
}

int Generics::setShadowTypeModel() {
	g_engine->setShadowType(2, 0);
	return 0;
}

int Generics::setSurfaceQuality(int quality) {
	if (quality != 0 && quality != 1 && quality != 2) {
		if (Gk3Engine::isDeveloperMode())
			warning("Illegal surface quality: %d", quality);

		return 1;
	}

	if (quality != g_engine->getRenderOptions()->getSurfaceQuality()) {
		g_engine->getRegistry()->setSurfaceQuality(quality);
		g_engine->getRenderOptions()->setSurfaceQuality(quality);

		Scene *scene = g_engine->getCurrentScene();
		if (scene) {
			const StdDeque<Actor *> &actors = scene->getSceneData()->getActors();
			for (uint32 i = 0; i < actors.size(); i++) {
				if (actors[i])
					actors[i]->createFace();
			}
		}
	}

	return 0;
}

int Generics::unloadAll() {
	unloadAllAnimations();
	unloadAllModels();
	unloadAllScenes();
	unloadAllSounds();
	unloadAllSprites();
	unloadAllTextures();
	return 0;
}

int Generics::unloadAllAnimations() {
	g_engine->unloadUnlockedAnims();
	return 0;
}

int Generics::unloadAllModels() {
	g_engine->unloadUnlockedModels();
	return 0;
}

int Generics::unloadAllScenes() {
	g_engine->unloadUnlockedScenes();
	return 0;
}

int Generics::unloadAllSounds() {
	if (g_engine->getSoundMgr())
		SoundResource::purgeUnused();

	return 0;
}

int Generics::unloadAllSprites() {
	g_engine->unloadUnreferencedSprites();
	return 0;
}

int Generics::unloadAllTextures() {
	g_engine->unloadAllTextures();
	return 0;
}

int Generics::unloadAnimation(const char *name) {
	int handle = Gk3Engine::getAnimationHandleByName(name, -1);
	if (handle) {
		g_engine->unloadAnimIfUnlocked(handle);
		return 0;
	}

	return 1;
}

int Generics::unloadModel(const char *name) {
	int handle = Gk3Engine::getModelHandleByName(name);
	if (handle) {
		g_engine->unloadModel(handle);
		return 0;
	}

	return 1;
}

int Generics::unloadScene(const char *name) {
	int handle = Gk3Engine::getSceneHandleByName(name, true);
	if (handle) {
		g_engine->unloadSceneIfUnlocked(handle);
		return 0;
	}

	return 1;
}

int Generics::unloadSound(const char *name) {
	return 0;
}

int Generics::unloadSprite(const char *name) {
	int handle = Gk3Engine::getSpriteHandleByName(name);
	if (handle) {
		g_engine->unloadSpriteIfUnused(handle);
		return 0;
	}

	return 1;
}

int Generics::unloadTexture(const char *name) {
	int handle = Gk3Engine::getTextureHandleByName(name);
	if (handle) {
		g_engine->unloadTexture(handle);
		return 0;
	}

	return 1;
}

int Generics::saveSprite(const char *spriteName, const char *fileName) {
	if (Gk3Engine::isDeveloperMode())
		warning("Saving sprite '%s' to %s...", spriteName, fileName);

	int sprite = g_engine->getSprite(spriteName, 0, 0);
	if (g_engine->saveSpriteToFile(sprite, fileName, 0))
		return 0;

	if (Gk3Engine::isDeveloperMode())
		warning("Unable to save sprite");

	return 1;
}

int Generics::saveTexture(const char *textureName, int surfaceIndex, const char *fileName) {
	int result = 1;
	int handle = g_engine->loadTexture(textureName, 0, 1, 2);
	GTexture *texture = g_engine->getTexture(handle);
	if (!texture) {
		if (Gk3Engine::isDeveloperMode())
			warning("Unable to find/use texture");

		return result;
	}

	if (surfaceIndex == -1) {
		Common::String baseName = fileName;
		uint32 dot = baseName.rfind('.');
		if (dot != Common::String::npos)
			baseName.erase(dot);

		result = 0;
		texture->touch();

		int count = texture->getSurfaceCount();
		for (int i = 0; i < count; i++) {
			Common::String path = Common::String::format("%s_%03d.bmp", baseName.c_str(), i);
			if (!texture->getSurface(i)->save(path.c_str(), 2, 1)) {
				if (Gk3Engine::isDeveloperMode())
					warning("Unable to save texture %s surface %d", textureName, i);

				result = 1;
				break;
			}
		}
	} else {
		texture->touch();

		if (surfaceIndex < 0 || surfaceIndex > texture->getSurfaceCount() - 1) {
			texture->touch();

			if (Gk3Engine::isDeveloperMode())
				warning("Texture surface index of %d is out of range. Max texture index is %d", surfaceIndex, texture->getSurfaceCount() - 1);
		} else {
			if (Gk3Engine::isDeveloperMode())
				warning("Saving texture '%s' surface %d to %s...", textureName, surfaceIndex, fileName);

			if (texture->getSurface(surfaceIndex)->save(fileName, 2, 1))
				return 0;

			if (Gk3Engine::isDeveloperMode())
				warning("Unable to save texture");
		}
	}

	return result;
}

int Generics::setMemoryLimits(int bytesPhysicalMemory, int surfacePercent, int softwareCachePercent) {
	g_engine->setMemoryLimits(bytesPhysicalMemory, surfacePercent, softwareCachePercent);
	return 0;
}

int Generics::dumpLoadedSurfaceObjects() {
	g_engine->dumpLoadedObjects();
	return 0;
}

int Generics::enableSound(const char *soundType, int enable) {
	uint32 mask = Gk3Engine::getSoundTypeByName(soundType);
	if (mask) {
		g_engine->setChannelEnabled(mask, enable != 0);
		return 0;
	}

	return 1;
}

int Generics::getVolume(int *out, const char *soundType) {
	uint32 mask = Gk3Engine::getSoundTypeByName(soundType);
	if (mask) {
		*out = g_engine->getChannelVolume(mask);
		return 0;
	}

	return 1;
}

int Generics::playSound(int preload, const Notify *wait, const char *soundName) {
	if (preload)
		g_engine->getSoundMgr()->preloadSound(1, soundName, 0, false);
	else
		g_engine->getSoundMgr()->playSound2D(1, soundName, 100.0f, false, 10, wait);

	return 0;
}

int Generics::playSoundTrack(const char *soundTrackName) {
	return playSoundTrack(0, soundTrackName);
}

int Generics::playSoundTrack(int preload, const char *soundTrackName) {
	if (preload)
		g_engine->getApp()->getSoundTrackMgr()->preloadTrack(soundTrackName);
	else
		g_engine->getApp()->getSoundTrackMgr()->playTrack(soundTrackName, true);

	return 0;
}

int Generics::setVolume(const char *soundType, int volume) {
	uint32 mask = Gk3Engine::getSoundTypeByName(soundType);
	if (mask) {
		g_engine->setChannelVolume(mask, volume);
		return 0;
	}

	return 1;
}

int Generics::stopSound(const char *soundName) {
	GSoundMgr *soundMgr = g_engine->getSoundMgr();
	int sound = soundMgr->findSoundByName(soundName);
	if (sound)
		soundMgr->stopSound(sound, true);

	return 0;
}

int Generics::stopSoundTrack(const Notify *wait, const char *soundTrackName) {
	Notify notify(wait);

	g_engine->getApp()->getSoundTrackMgr()->stopTrack(soundTrackName, &notify);
	return 0;
}

int Generics::stopAllSounds() {
	g_engine->getSoundMgr()->stopAllSounds(true);
	return 0;
}

int Generics::stopAllSoundTracks() {
	g_engine->getApp()->getSoundTrackMgr()->destroyAllTracks();
	return 0;
}

} // End of namespace Gk3
