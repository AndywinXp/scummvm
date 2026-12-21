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
#include "common/array.h"
#include "common/util.h"
#include "common/system.h"
#include "common/error.h"
#include "common/str.h"
#include "engines/engine.h"

#include "gk3/detection.h"
#include "gk3/base/rect.h"

namespace Gk3 {

class App;
class BarnFileMgr;
class ClassInfo;
class FileMgr;
class InterfaceMgr;
class Notify;
class PathFileMgr;
class Persist;
class PersistProgress;
class Point;
class Rect;
class Vec2;
class Vec3;
class Vec4;

enum ExecutableMode {
	kExecutableModeProduction = 1,
	kExecutableModeDebug = 2,
	kExecutableModeRelease = 3
};

class Gk3Engine : public Engine {
private:
	static uint32 parseInteger(const char *text, uint32 base, bool isUnsigned);
	static double parseDouble(const char *text);

	const ADGameDescription *_gameDescription;

	FileMgr *_fileMgr;
	PathFileMgr *_customPathMgr;
	BarnFileMgr *_barnFileMgr;
	PathFileMgr *_defaultPathMgr;

	App *_app = nullptr;

	ClassInfo *_firstClassInfo;
	ClassInfo *_lastClassInfo;
	int32 _classInfoCount;
	int32 _nextClassInfoSerial;

	friend class ClassInfo;

	int _inFatalError;
	int _pauseCount;
	uint32 _win32TimeOffset;
	uint32 _lastLocalUpdateTime;
	int32 _timeOffset;
	int32 _timeFreezeTime;
	uint32 _baseSystemTime;
	double _timeMultiplier;
	Common::Array<Common::Pair<int, int> > _notifyQueue;
	Rect _screenRect;
	uint32 _persistSessionSerialCounter;

	int32 getEngineTime() const;

	void initResourceManagers();
	bool showInvalidPathsError(const Common::String &paths);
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

	static bool hasApp();
	static InterfaceMgr *getInterfaceMgr();
	static bool hasInterfaceMgr();
	int32 getLayerTime();

	bool hasFeature(EngineFeature f) const override {
		return f == kSupportsReturnToLauncher;
	}

	int32 getTime() const;
	uint32 getSystemTime() const;
	void advanceTime(int32 milliseconds);
	void setLastUpdateTime(uint32 updateTime);
	void pauseTime();
	void resumeTime();
	void onTimePaused();
	void onTimeResumed();
	double getTimeMultiplier() const;
	void setTimeMultiplier(double multiplier);

	void postNotify(const Notify *notify);
	void dispatchNotifications();
	void cancelNotify(const Notify *notify);
	void freeNotifyQueue();
	Common::Array<Common::Pair<int, int> > &getNotifyQueue() { return _notifyQueue; }

	void serializeGEngineFields(Persist *persist, int version);
	void serializeGameEngineFields(Persist *persist, int version);

	int32 countSceneResources(Persist *persist);
	void serializeResources(Persist *persist, PersistProgress *progress);
	void broadcastToResources(Persist *persist);

	void errorBox(const Common::String &text);

	static int getExecutableMode();
	static const char *executableModeToString(int mode);
	static bool parseExecutableMode(const char *name, int *mode);
	static int32 getExecutableBuildNumber();
	static const char *getPersistHeaderDelimiterName();
	uint32 nextPersistSessionSerial();
	uint32 getPersistSessionSerial() const { return _persistSessionSerialCounter; }

	const Rect *getScreenRect() const { return &_screenRect; }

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
	static Common::String toString(char value);
	static Common::String toString(uint8 value);
	static Common::String toString(int16 value);
	static Common::String toString(uint16 value);
	static Common::String toString(int32 value);
	static Common::String toString(unsigned long value);
	static Common::String toString(uint32 value);
	static Common::String toString(float value);
	static Common::String toString(double value);
	static Common::String toString(const Vec3 *value);
	static Common::String toString(const Vec2 *value);
	static Common::String toString(const Rect *value);
	static Common::String toString(const Vec4 *value);
	static Common::String toString(const Point *value);
	static Common::String handleToString(uint32 handle);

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
