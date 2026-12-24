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

#ifndef GK3_DEV_DEBUG_MGR_H
#define GK3_DEV_DEBUG_MGR_H

#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/interface/control.h"
#include "gk3/interface/sprite_control.h"

namespace Gk3 {

class ClassInfo;
class Console;
class Persist;

class DebugMgr : public Control, public GNotifyTarget {
public:
	enum {
		kFlagCount = 34,
		kFlagConsoleAutoHelp = 2,
		kFlagConsoleAutoPopup = 3,
		kFlagFastQuitGame = 15,
		kLastFlag = 32,
		kConsoleKeyIndex = 11
	};

	DebugMgr();
	explicit DebugMgr(int dynamicCtor);
	~DebugMgr() override;

	void initialize();
	bool getFlag(int flag) const;
	void setFlag(int flag, bool value);
	void clearFlag(int flag);
	void setConsoleVisible(bool visible, int arg);
	void hideConsole(int arg);
	bool isConsoleVisible() const;
	void toggleConsole(int arg);
	void printToConsole(const char *text);
	void clearConsole();
	void clearConsoleBuffer();
	void insertConsoleText(const char *text);
	int getConsoleCaretPos();
	void setConsoleCaretPos(int position);
	void insertIntoConsole(const char *text);
	bool addAlias(const char *name, const char *command);
	void removeAlias(const char *name);
	void addTemplate(const char *name, const char *text, bool flag);
	void removeTemplate(const char *name);
	bool bindDebugKey(char key, const char *command);
	void unbindDebugKey(char key);
	void setKeyWaiting(bool waiting);
	Console *ensureConsole();
	Console *getConsole();
	Console *openConsole();
	void placeKeyWaitIndicator();

	void dispatchEvent(const RefPtr<InterfaceEvent> &event) override;
	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;
	void onDisable(int value) override;
	void onEvent(int id) override;
	int pollKeys() override;
	int onKeyDown(int key, int modifiers) override;
	int onKeyUp(int key, int modifiers) override;
	int onChar(int key, int modifiers) override;
	void onNotifyTarget(int code) override;

	static bool getDebugFlagForPersist(int flag);
	static void setDebugFlagForPersist(int flag, bool value);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(DebugMgr *object, Persist *persist, int version);
	static DebugMgr *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	typedef bool (*FlagGetter)(int flag);
	typedef void (*FlagSetter)(int flag, bool value);

	static bool persistDebugFlag(Persist *persist, const char *name, int *value, const int *defaultValue);
	static void persistFlagRange(Persist *persist, int first, int last, const char *name, const char *flagKey, const char *setKey, FlagGetter getter, FlagSetter setter);

	Console *_console;
	bool _creatingConsole;
	SpriteControl _cain;
	bool _keyWaiting;
	bool _keyUsed;
	Common::StableMap<int32, Common::String> _keyBindings;
	bool _flags[kFlagCount];
};

inline bool DebugMgr::getFlag(int flag) const {
	if (flag < -1 || flag > kLastFlag) {
		warning("DebugMgr::getFlag(): flag %d out of range", flag);
		return false;
	}

	return _flags[flag + 1];
}

} // End of namespace Gk3

#endif // GK3_DEV_DEBUG_MGR_H
