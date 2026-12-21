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

#ifndef GK3_H
#define GK3_H

#include "common/scummsys.h"
#include "common/system.h"
#include "common/error.h"
#include "common/str.h"
#include "engines/engine.h"

#include "gk3/detection.h"

namespace Gk3 {

class BarnFileMgr;
class FileMgr;
class PathFileMgr;
class Point;
class Rect;
class Vec2;
class Vec3;
class Vec4;

class Gk3Engine : public Engine {
private:
	static uint32 parseInteger(const char *text, uint32 base, bool isUnsigned);
	static double parseDouble(const char *text);

	const ADGameDescription *_gameDescription;

	FileMgr *_fileMgr;
	PathFileMgr *_customPathMgr;
	BarnFileMgr *_barnFileMgr;
	PathFileMgr *_defaultPathMgr;

	void initResourceManagers();
	bool showInvalidPathsError(const Common::String &paths);
	void errorBox(const Common::String &text);
protected:
	// Engine APIs
	Common::Error run() override;
public:
	Gk3Engine(OSystem *syst, const ADGameDescription *gameDesc);
	~Gk3Engine() override;

	/**
	 * Returns the game Id
	 */
	Common::String getGameId() const;

	bool hasFeature(EngineFeature f) const override {
		return f == kSupportsReturnToLauncher;
	}

	FileMgr *getFileMgr() const { return _fileMgr; }
	BarnFileMgr *getBarnFileMgr() const { return _barnFileMgr; }

	static void appendToSemicolonList(Common::String *list, const Common::String &item);
	static void prependToSemicolonList(Common::String *list, const Common::String &item);
	static Common::String prependCharToString(char character, const Common::String &text);
	static bool copyStringTruncating(char *destination, const char *source, int32 size, int32 length);
	static bool copyStringToBuffer(char *destination, const Common::String &text, int32 size);
	static bool stringToFourCC(const char *text, uint32 *value, bool exactLength);

	static bool skipPastChar(const char **text, char delimiter);
	static const char *toString(bool value);

	static bool fromString(const char *text, bool *value);
	static bool fromString(const char *text, char *value);
	static bool fromString(const char *text, uint8 *value);
	static bool fromString(const char *text, int16 *value);
	static bool fromString(const char *text, uint16 *value);
	static bool fromString(const char *text, int32 *value);
	static bool fromString(const char *text, unsigned long *value);
	static bool fromString(const char *text, uint32 *value);
	static bool fromString(const char *text, float *value);
	static bool fromString(const char *text, double *value);
	static bool fromString(const char *text, Vec3 *value);
	static bool fromString(const char *text, Vec2 *value);
	static bool fromString(const char *text, Rect *value);
	static bool fromString(const char *text, Vec4 *value);
	static bool fromString(const char *text, Point *value);
};

extern Gk3Engine *g_engine;
#define SHOULD_QUIT ::Gk3::g_engine->shouldQuit()

} // End of namespace Gk3

#endif // GK3_H
