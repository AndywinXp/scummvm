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

#include "zerocomico/zerocomico.h"
#include "graphics/framelimiter.h"
#include "zerocomico/detection.h"
#include "zerocomico/console.h"
#include "common/scummsys.h"
#include "common/archive.h"
#include "common/config-manager.h"
#include "common/debug-channels.h"
#include "common/events.h"
#include "common/list.h"
#include "common/path.h"
#include "common/stream.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "engines/util.h"
#include "graphics/pixelformat.h"
#include "image/bmp.h"

namespace ZeroComico {

static const char *const kExeName = "Zero Comico.exe";
static const uint32 kStartLogoBitmapId = 103;
static const int kGameDirDepth = 5;
static const int kScreenWidth = 640;
static const int kScreenHeight = 480;

ZeroComicoEngine *g_engine;

ZeroComicoEngine::ZeroComicoEngine(OSystem *syst, const ADGameDescription *gameDesc) : Engine(syst),
	_gameDescription(gameDesc), _randomSource("ZeroComico") {
	g_engine = this;
}

ZeroComicoEngine::~ZeroComicoEngine() {
	delete _screen;
}

uint32 ZeroComicoEngine::getFeatures() const {
	return _gameDescription->flags;
}

Common::String ZeroComicoEngine::getGameId() const {
	return _gameDescription->gameId;
}

Common::FSNode ZeroComicoEngine::findChild(const Common::FSNode &parent, const Common::String &name, bool wantDirectory) {
	Common::FSList children;
	if (!parent.isDirectory() || !parent.getChildren(children, Common::FSNode::kListAll))
		return Common::FSNode();

	for (uint32 i = 0; i < children.size(); i++) {
		if (children[i].isDirectory() == wantDirectory && children[i].getName().equalsIgnoreCase(name))
			return children[i];
	}

	return Common::FSNode();
}

bool ZeroComicoEngine::findGameDirectory(const Common::FSNode &baseDir) {
	static const char *const installedPath[] = { "program files", "Medusa Games", "Zero Comico" };
	const int componentCount = ARRAYSIZE(installedPath);

	for (int first = componentCount; first >= 0; first--) {
		Common::FSNode dir = baseDir;

		for (int i = first; i < componentCount; i++)
			dir = findChild(dir, installedPath[i], true);

		if (findChild(dir, kExeName, false).exists()) {
			_gameDir = dir;
			return true;
		}
	}

	return false;
}

void ZeroComicoEngine::addSearchDirectories(const Common::FSNode &baseDir) {
	SearchMan.addDirectory(_gameDir, 0, kGameDirDepth);

	Common::FSNode discMovies = findChild(baseDir, "Data", true);
	if (discMovies.isDirectory())
		SearchMan.add("zerocomico-disc-data", new Common::FSDirectory(Common::Path("Data"), discMovies, 1), 0, true);

	if (!ConfMan.hasKey("extrapath"))
		return;

	Common::FSNode extraDir(ConfMan.getPath("extrapath"));
	Common::FSNode extraMovies = extraDir;

	if (extraDir.isDirectory() && !extraDir.getName().equalsIgnoreCase("Data"))
		extraMovies = findChild(extraDir, "Data", true);

	if (extraMovies.isDirectory())
		SearchMan.add("zerocomico-extra-data", new Common::FSDirectory(Common::Path("Data"), extraMovies, 1), 0, true);
}

Graphics::Surface *ZeroComicoEngine::loadStartLogo() {
	Common::SeekableReadStream *stream = _exeResources.getResource(Common::kWinBitmap, kStartLogoBitmapId);
	if (!stream) {
		warning("ZeroComicoEngine::loadStartLogo(): bitmap resource %u not found in %s", kStartLogoBitmapId, kExeName);
		return nullptr;
	}

	Image::BitmapDecoder decoder;
	bool decoded = decoder.loadStream(*stream);
	delete stream;

	if (!decoded || !decoder.getSurface()) {
		warning("ZeroComicoEngine::loadStartLogo(): cannot decode bitmap resource %u", kStartLogoBitmapId);
		return nullptr;
	}

	return decoder.getSurface()->convertTo(_system->getScreenFormat());
}

Common::Error ZeroComicoEngine::run() {
	const Common::FSNode baseDir(ConfMan.getPath("path"));

	if (!findGameDirectory(baseDir))
		return Common::Error(Common::kNoGameDataFoundError, kExeName);

	addSearchDirectories(baseDir);

	if (!_exeResources.loadFromEXE(Common::Path(kExeName)))
		return Common::Error(Common::kReadingFailed, kExeName);

	Common::List<Graphics::PixelFormat> formats;
	formats.push_back(Graphics::PixelFormat::createFormatBGRA32());
	formats.push_back(Graphics::PixelFormat::createFormatRGBA32());
	initGraphics(kScreenWidth, kScreenHeight, formats);

	if (_system->getScreenFormat().bytesPerPixel != 4)
		return Common::kUnsupportedColorMode;

	_screen = new Graphics::Screen(kScreenWidth, kScreenHeight, _system->getScreenFormat());

	setDebugger(new Console());

	int saveSlot = ConfMan.getInt("save_slot");
	if (saveSlot != -1)
		(void)loadGameState(saveSlot);

	// TMPTEST start: logo on a black screen
	Graphics::Surface *logo = loadStartLogo();
	if (!logo)
		return Common::Error(Common::kReadingFailed, kExeName);

	_screen->clear(_screen->format.RGBToColor(0, 0, 0));
	_screen->blitFrom(*logo, Common::Point((_screen->w - logo->w) / 2, (_screen->h - logo->h) / 2));
	logo->free();
	delete logo;
	_screen->makeAllDirty();
	// TMPTEST end

	Common::Event event;
	Graphics::FrameLimiter limiter(g_system, 60);

	while (!shouldQuit()) {
		while (g_system->getEventManager()->pollEvent(event)) {
			if (event.type == Common::EVENT_KEYDOWN && event.kbd.keycode == Common::KEYCODE_ESCAPE) // TMPTEST
				quitGame(); // TMPTEST
		}

		limiter.delayBeforeSwap();
		_screen->update();
		limiter.startFrame();
	}

	return Common::kNoError;
}

Common::Error ZeroComicoEngine::syncGame(Common::Serializer &s) {
	// The Serializer has methods isLoading() and isSaving()
	// if you need to specific steps; for example setting
	// an array size after reading it's length, whereas
	// for saving it would write the existing array's length
	int dummy = 0;
	s.syncAsUint32LE(dummy);

	return Common::kNoError;
}

} // End of namespace ZeroComico
