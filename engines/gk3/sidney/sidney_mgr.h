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

#ifndef GK3_SIDNEY_SIDNEY_MGR_H
#define GK3_SIDNEY_SIDNEY_MGR_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/base/notify.h"
#include "gk3/game/std_deque.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/sprite_control.h"
#include "gk3/interface/text_control.h"
#include "gk3/sidney/sidney_button.h"
#include "gk3/sidney/sidney_message_box.h"
#include "gk3/sidney/sidney_msg.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class GAutoSprite;
class Persist;
class SidneyFile;
class StateLock;

class SidneyMgr : public Layer, public GNotifyTarget {
public:
	static const int32 kAreaWidth = 640;
	static const int32 kAreaHeight = 480;
	static const int32 kScreenCount = 8;

	enum ScreenId {
		kScreenMain = 0,
		kScreenSearch = 1,
		kScreenMap = 2,
		kScreenTranslate = 3,
		kScreenMakeId = 4,
		kScreenSuspects = 5,
		kScreenUnused = 6,
		kScreenEMail = 7
	};

	SidneyMgr();
	explicit SidneyMgr(int dynamicCtor);
	~SidneyMgr() override;

	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;
	void onLayerOpening(Layer *layer, Layer *other) override;
	void onLayerActivated(Layer *layer, Layer *other) override;
	void onLayerDeactivated(Layer *layer, Layer *other) override;
	void onNotifyTarget(int code) override;

	void layoutForScreenSize();
	void setupScreenHeader(ParentControl *screen, SpriteControl *stretchControl, TextControl *titleText, const char *title, SpriteControl *topAngleControl, SpriteControl *topStripControl, GAutoSprite *stretchSprite, GAutoSprite *stripSprite, void *menuNames, int32 menuCount, int32 firstMenuX);
	void buildHeaderSprites(Control *titleText, GAutoSprite *stretchSprite, GAutoSprite *stripSprite);
	void createStripSurface(GAutoSprite *sprite, const char *spriteName, int32 width);
	void tileSprite(GAutoSprite *sprite, const char *spriteName, int32 count);
	void createScreen(int screen);
	void showScreen(int screen);
	ParentControl *getScreen(int screen);
	void translateFile(SidneyFile *file);
	void showFileOnMapScreen(SidneyFile *file);
	void showFileOnSuspectsScreen(SidneyFile *file);
	bool queueMsg(const char *me, const Notify *notify, int32 lines, bool fidget, bool allowEasySkip);
	SidneyFile *getOrCreateFile(int id);
	SidneyFile *getRootFile();
	SidneyFile *getEMailFolder();
	bool hasUnreadEMail();
	void hideNewEMailText();
	bool hasFileByName(const char *name);
	bool hasFile(int id);
	bool isEMailRead(int fileId);
	void pushSidneyLock();
	void popSidneyLock();
	void goHome();
	void playEmptyFilelistDialog();
	void showMessageBox(Common::String text, int style, bool buttonVisible, const Point *position);
	void hideMessageBox();
	void showHint();

	static bool isFileAnalyzed(int bit);
	static void setZodiacFlag(int flag);

	const Point &getOrigin() const { return _origin; }
	int getCurrentScreen() const { return _currentScreen; }
	ConfigFile *getSidneyText() const { return _sidneyText; }
	const Common::String &getLocalizeFile() const { return _localizeFile; }
	SidneyFile *getShapeDir() const { return _shapeDir; }
	SidneyMessageBox *getMessageBox() { return &_messageBox; }
	SidneyButton *getHomeButton() { return &_homeButton; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyMgr *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static SidneyMgr *createInstance();
	static ClassInfo *initClassInfo();

private:
	Common::String _localizeFile;
	int _currentScreen;
	Point _origin;
	ParentControl *_screens[kScreenCount];
	StateLock *_sidneyLock;
	StdDeque<SidneyMsg> _msgs;
	SidneyButton _homeButton;
	SpriteControl _backgroundTop;
	SpriteControl _backgroundBottom;
	SpriteControl _backgroundLeft;
	SpriteControl _backgroundRight;
	SpriteControl _backgroundLama;
	SidneyFile *_fileList;
	SidneyFile *_imageDir;
	SidneyFile *_audioDir;
	SidneyFile *_textDir;
	SidneyFile *_printDir;
	SidneyFile *_licenseDir;
	SidneyFile *_shapeDir;
	SidneyFile *_emailFiles;
	TextControl _newEMailText;
	ConfigFile *_sidneyText;
	SidneyMessageBox _messageBox;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_MGR_H
