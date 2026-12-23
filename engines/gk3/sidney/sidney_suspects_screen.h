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

#ifndef GK3_SIDNEY_SIDNEY_SUSPECTS_SCREEN_H
#define GK3_SIDNEY_SIDNEY_SUSPECTS_SCREEN_H

#include "gk3/base/g_notify_target.h"
#include "gk3/base/timer.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/sprite_control.h"
#include "gk3/interface/text_control.h"
#include "gk3/sidney/match_window.h"
#include "gk3/sidney/sidney_menu.h"
#include "gk3/sidney/sidney_menu_name.h"
#include "gk3/sidney/sidney_window.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class LinkWindow;
class Persist;
class SidneyFile;
class SidneyListBox;
class SidneyMgr;

class SidneySuspectsScreen : public ParentControl, public GNotifyTarget {
public:
	static const int32 kProfileCount = 10;
	static const int32 kFileTypeCount = 38;

	SidneySuspectsScreen();
	explicit SidneySuspectsScreen(int dynamicCtor);
	~SidneySuspectsScreen() override;

	void draw(int surface, const RectList *clip) override;
	void onNotifyTarget(int code) override;

	void onScreenShown();
	ConfigFile *getConfigFile() const { return _sidneyText; }
	void showProfile(int profile);
	void linkCurrentFile();
	void unlinkCurrentFile();
	void startMatch();
	int findProfileByFingerprintType(int fileType);
	void beginMatchAnalysis();
	void playMatchScan();
	void showNextMatchCandidate();
	void finishMatch();
	void setCurrentFile(SidneyFile *file);
	void showFileList();
	bool hasLinkedFingerprint();
	bool profileHasLinkOfType(int profile, int fileType);
	void disableMenu3Item(int index);

	bool isFileTypeLinked(int fileType) const;
	void setFileTypeLinked(int fileType, bool linked);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneySuspectsScreen *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static SidneySuspectsScreen *createInstance();
	static ClassInfo *initClassInfo();

private:
	SidneyWindow _fileViewWindow;
	MatchWindow _matchWindow;
	Timer _matchTimer;
	SidneyMenu _menu1;
	SidneyMenuName _menuName1;
	SidneyMenu _menu2;
	SidneyMenuName _menuName2;
	SidneyMenu _menu3;
	SidneyMenuName _menuName3;
	SpriteControl _menuBarControl;
	SpriteControl _backgroundControl;
	TextControl _screenNameText;
	SpriteControl _topAngleControl;
	SpriteControl _topStripControl;
	GAutoSprite _menuBarSprite;
	GAutoSprite _topMenuBarSprite;
	int _curProfile;
	LinkWindow *_profiles[kProfileCount];
	SidneyFile *_curFile;
	bool _linksList[kFileTypeCount];
	bool _match;
	int _matchProfile;
	int _matchProfileIndex;
	bool _lsrPrint;
	SidneyMgr *_sidneyMgr;
	ConfigFile *_sidneyText;
	SidneyListBox *_fileList;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_SUSPECTS_SCREEN_H
