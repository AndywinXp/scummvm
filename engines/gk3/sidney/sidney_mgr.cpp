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
#include "gk3/game/action_mgr.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/game_state.h"
#include "gk3/game/generics.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/game/state_lock.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/interface/app.h"
#include "gk3/interface/caption_mgr.h"
#include "gk3/interface/game_layer.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/rc_bar_popper.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/sidney/sidney_email_file.h"
#include "gk3/sound/g_sound_mgr.h"
#include "gk3/sidney/sidney_email_screen.h"
#include "gk3/sidney/sidney_file.h"
#include "gk3/sidney/sidney_fingerprint_file.h"
#include "gk3/sidney/sidney_main_map.h"
#include "gk3/sidney/sidney_main_screen.h"
#include "gk3/sidney/sidney_make_id_screen.h"
#include "gk3/sidney/sidney_map_screen.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/sidney_msg.h"
#include "gk3/sidney/sidney_search_screen.h"
#include "gk3/sidney/sidney_suspects_screen.h"
#include "gk3/sidney/sidney_translate_screen.h"

namespace Gk3 {

static const int kZodiacFlagTable[13] = { 92, 93, 94, 95, 96, 97, 98, 99, 100, 101, 102, 103, 104 };

SidneyMgr::SidneyMgr() : Layer(g_engine->getScreenRect()), _currentScreen(0), _origin(0, 0), _sidneyLock(nullptr), _fileList(nullptr), _imageDir(nullptr), _audioDir(nullptr), _textDir(nullptr), _printDir(nullptr), _licenseDir(nullptr), _shapeDir(nullptr), _emailFiles(nullptr), _sidneyText(nullptr) {
	ClassInfo::registerObject("SidneyMgr", this);

	for (int32 i = 0; i < kScreenCount; i++)
		_screens[i] = nullptr;

	if (Gk3Engine::isDeveloperMode())
		setLayerName("SidneyLayer");

	int32 screenWidth = g_engine->getScreenSize()->x;
	int32 screenHeight = g_engine->getScreenSize()->y;
	int32 extraWidth = screenWidth - 640;

	if (extraWidth > 0) {
		_origin.x = extraWidth / 2;
		_origin.y = (screenHeight - 480) / 2;
	}

	g_engine->setSidneyOrigin(_origin.x, _origin.y);
	addChildLast(&_backgroundTop, true);
	addChildLast(&_backgroundBottom, true);
	addChildLast(&_backgroundLeft, true);
	addChildLast(&_backgroundRight, true);
	addChildFirst(&_backgroundLama, true);

	Point zero(0, 0);

	if (screenWidth < 1024) {
		if (screenWidth >= 800) {
			_backgroundTop.setSprite(&zero, g_engine->getSprite("s_sid_bkgd800_top_a", 0, 0));
			_backgroundBottom.setSprite(&zero, g_engine->getSprite("s_sid_bkgd800_bottom_a", 0, 0));
			_backgroundLeft.setSprite(&zero, g_engine->getSprite("s_sid_bkgd800_left_a", 0, 0));
			_backgroundRight.setSprite(&zero, g_engine->getSprite("s_sid_bkgd800_right_a", 0, 0));
			_backgroundLama.setSprite(&zero, g_engine->getSprite("s_sid_bkgd800_lama_a", 0, 0));
		}
	} else {
		int handle = g_engine->getSprite("s_sid_bkgd1024_top_a", 0, 0);
		GSprite *spriteObject = g_engine->getSpriteObject(handle);

		spriteObject->touch();

		if (spriteObject->getSurface()->getWidth() != screenWidth) {
			Point size(screenWidth, _origin.y);

			g_engine->resizeSprite(handle, &size, false);
		}

		_backgroundTop.setSprite(&zero, handle);
		handle = g_engine->getSprite("s_sid_bkgd1024_bottom_a", 0, 0);
		spriteObject = g_engine->getSpriteObject(handle);
		spriteObject->touch();

		if (spriteObject->getSurface()->getWidth() != screenWidth) {
			Point size(screenWidth, _origin.y);

			g_engine->resizeSprite(handle, &size, false);
		}

		_backgroundBottom.setSprite(&zero, handle);
		handle = g_engine->getSprite("s_sid_bkgd1024_left_a", 0, 0);
		spriteObject = g_engine->getSpriteObject(handle);
		spriteObject->touch();

		if (spriteObject->getSurface()->getWidth() != _origin.x) {
			Point size(_origin.x, (screenHeight - 480) / 2);

			g_engine->resizeSprite(handle, &size, false);
		}

		_backgroundLeft.setSprite(&zero, handle);
		handle = g_engine->getSprite("s_sid_bkgd1024_right_a", 0, 0);
		spriteObject = g_engine->getSpriteObject(handle);
		spriteObject->touch();

		if (spriteObject->getSurface()->getWidth() != _origin.x) {
			Point size(_origin.x, (screenHeight - 480) / 2);

			g_engine->resizeSprite(handle, &size, false);
		}

		_backgroundRight.setSprite(&zero, handle);
		handle = g_engine->getSprite("s_sid_bkgd800_lama_a", 0, 0);
		spriteObject = g_engine->getSpriteObject(handle);
		spriteObject->touch();

		int32 lamaWidth = screenWidth * spriteObject->getSurface()->getWidth() / 1024;

		spriteObject->touch();

		int32 lamaHeight = screenHeight * spriteObject->getSurface()->getHeight() / 768;
		Point lamaSize(lamaWidth, lamaHeight);

		g_engine->resizeSprite(handle, &lamaSize, false);
		_backgroundLama.setSprite(&zero, handle);
	}

	if (_origin.x > 0) {
		_backgroundTop.setVisible(true);

		Point bottomPosition(0, screenHeight - (_backgroundBottom.getRect().bottom - _backgroundBottom.getRect().top));

		_backgroundBottom.moveTo(&bottomPosition);
		_backgroundBottom.setVisible(true);

		Point leftPosition(0, _origin.y);

		_backgroundLeft.moveTo(&leftPosition);
		_backgroundLeft.setVisible(true);

		Point rightPosition(screenWidth - (_backgroundRight.getRect().right - _backgroundRight.getRect().left), _origin.y);

		_backgroundRight.moveTo(&rightPosition);
		_backgroundRight.setVisible(true);

		Point lamaPosition(_origin.x, _origin.y + 467);

		_backgroundLama.moveTo(&lamaPosition);
		_backgroundLama.setVisible(true);
	}

	_localizeFile = "eSidney";

	Common::String basename = _localizeFile;
	Common::String fileName = basename + ".txt";

	_sidneyText = new ConfigFile(fileName.c_str(), basename.c_str());

	if (!_sidneyText->load(true)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Unable to find/load/read Sidney text file '%s'.", basename.c_str());

		return;
	}

	_sidneyText->setSection("Main Screen");
	_fileList = new SidneyFile(0);
	_fileList->setFileName(_sidneyText->getString("RootDir", ""));
	_imageDir = new SidneyFile(0);
	_imageDir->setFileName(_sidneyText->getString("ImageDir", ""));
	_fileList->addChild(_imageDir);
	_audioDir = new SidneyFile(0);
	_audioDir->setFileName(_sidneyText->getString("AudioDir", ""));
	_fileList->addChild(_audioDir);
	_textDir = new SidneyFile(0);
	_textDir->setFileName(_sidneyText->getString("TextDir", ""));
	_fileList->addChild(_textDir);
	_printDir = new SidneyFile(0);
	_printDir->setFileName(_sidneyText->getString("FingerDir", ""));
	_fileList->addChild(_printDir);
	_licenseDir = new SidneyFile(0);
	_licenseDir->setFileName(_sidneyText->getString("LicenseDir", ""));
	_fileList->addChild(_licenseDir);
	_shapeDir = new SidneyFile(0);
	_shapeDir->setFileName(_sidneyText->getString("ShapeDir", ""));
	_fileList->addChild(_shapeDir);
	_emailFiles = new SidneyFile();

	Common::String emailBasename("eSidneyEMail");
	Common::String emailFileName = emailBasename + ".txt";
	ConfigFile emailText(emailFileName.c_str(), emailBasename.c_str());

	if (!emailText.load(true)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Unable to find/load/read Sidney e-mail text file '%s'.", emailBasename.c_str());

		return;
	}

	emailText.setSection("EMail Files");

	for (int32 i = 1; i <= 6; i++) {
		SidneyEMailFile *emailFile = new SidneyEMailFile(i + 37);
		Common::String key = Common::String::format("EMail%d", (int)i);

		emailFile->setFileName(emailText.getString(key.c_str(), ""));
		emailFile->setAvailable(true);
		_emailFiles->addChild(emailFile);
	}

	_sidneyText->setSection("EMail Screen");
	_newEMailText.setFontByName("sid_pdn_10_grn");
	_newEMailText.setText(_sidneyText->getString("NewEMail", "").c_str());

	Point newEMailPosition(_origin.x + 636 - (_newEMailText.getRect().right - _newEMailText.getRect().left), _origin.y + 3);

	_newEMailText.moveTo(&newEMailPosition);
	_newEMailText.setBlink(true, 500);
	addChildFirst(&_newEMailText, true);
	_sidneyText->setSection("Main Screen");
	addEventHandlerFirst(RCBarPopper::getInstance(), false);

	SidneyButtonSpec spec;

	spec.font = "sid_text_18_ul";
	spec.fontOn = "sid_text_18";
	spec.sideSprite = "s_but18_side";
	spec.middleSprite = "s_but18_stretch";
	spec.sideSpriteOn = "s_but18_side_l";
	spec.middleSpriteOn = "s_but18_stretch_l";
	spec.text = _sidneyText->getString("HomeButton", "");
	spec.clickSound = "-1";
	spec.commandId = 1;
	_homeButton.init(&spec, static_cast<GNotifyTarget *>(this));
	addChildLast(&_homeButton, true);

	Point homePosition(_origin.x - (_homeButton.getRect().right - _homeButton.getRect().left) + 630, _origin.y - (_homeButton.getRect().bottom - _homeButton.getRect().top) + 470);

	_homeButton.moveTo(&homePosition);

	if (_homeButton.isVisible())
		_homeButton.hide();

	addChildFirst(g_engine->getApp()->getLayerMgr()->getCaptionMgr(), false);
	_messageBox.setOwner(this);
	addChildFirst(&_messageBox, true);
	setVisible(true);
}

SidneyMgr::SidneyMgr(int dynamicCtor) : Layer(dynamicCtor), GNotifyTarget(dynamicCtor), _currentScreen(0), _origin(0, 0), _sidneyLock(nullptr), _homeButton(dynamicCtor), _backgroundTop(dynamicCtor), _backgroundBottom(dynamicCtor), _backgroundLeft(dynamicCtor), _backgroundRight(dynamicCtor), _backgroundLama(dynamicCtor), _fileList(nullptr), _imageDir(nullptr), _audioDir(nullptr), _textDir(nullptr), _printDir(nullptr), _licenseDir(nullptr), _shapeDir(nullptr), _emailFiles(nullptr), _newEMailText(dynamicCtor), _sidneyText(nullptr), _messageBox(dynamicCtor) {
	ClassInfo::registerObject("SidneyMgr", this);

	for (int32 i = 0; i < kScreenCount; i++)
		_screens[i] = nullptr;
}

SidneyMgr::~SidneyMgr() {
	ClassInfo::unregisterObject("SidneyMgr", this);

	for (int32 i = 0; i < kScreenCount; i++) {
		if (_screens[i]) {
			if (_currentScreen == i)
				removeChild(_screens[i]);

			delete _screens[i];
		}
	}

	delete _fileList;
	delete _emailFiles;
	_msgs.clear();
	delete _sidneyLock;
	delete _sidneyText;
}

ClassInfo *SidneyMgr::initClassInfo() {
	static const char *const parents[] = {"Layer", "GNotifyTarget"};

	return new ClassInfo("SidneyMgr", 6, 1848, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyMgr::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyMgr::serializeFieldsCallback), nullptr, 2, parents);
}

void *SidneyMgr::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyMgr", kInstanceKindHeap);
}

SidneyMgr *SidneyMgr::createInstance() {
	return new SidneyMgr(0);
}

void SidneyMgr::serializeFieldsCallback(SidneyMgr *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyMgr::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;

	Persist::persistString(persist, "mLocalizeFile", &_localizeFile);
	Persist::persistValue(persist, "currentSidneyScreen", &_currentScreen, &defaultZeroInt);
	Persist::persistPointWithDefault(persist, "mOrigin", &_origin.x);
	persist->persistParentControlPtrArray("sidneyScreens", (void **)_screens, (void **)(_screens + kScreenCount), false);
	Persist::persistOwnedPtr(persist, "mpSidneyLock", &_sidneyLock);
	persist->persistDeque("mMsgs", &_msgs, 1);
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "SidneyMgr");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "SidneyMgr");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "SidneyMgr");
	persist->logMember(this, ClassInfo::findByName("SidneyMgr"), &_backgroundLeft, ClassInfo::findByName("SpriteControl"));
	persist->logMember(this, ClassInfo::findByName("SidneyMgr"), &_backgroundRight, ClassInfo::findByName("SpriteControl"));
	persist->logMember(this, ClassInfo::findByName("SidneyMgr"), &_backgroundLama, ClassInfo::findByName("SpriteControl"));
	persist->persistInstanceReference("fileList", (void **)&_fileList, ClassInfo::findByName("SidneyFile"));
	persist->persistInstanceReference("mpImageDir", (void **)&_imageDir, ClassInfo::findByName("SidneyFile"));
	persist->persistInstanceReference("mpAudioDir", (void **)&_audioDir, ClassInfo::findByName("SidneyFile"));
	persist->persistInstanceReference("mpTextDir", (void **)&_textDir, ClassInfo::findByName("SidneyFile"));
	persist->persistInstanceReference("mpPrintDir", (void **)&_printDir, ClassInfo::findByName("SidneyFile"));
	persist->persistInstanceReference("mpLicenseDir", (void **)&_licenseDir, ClassInfo::findByName("SidneyFile"));
	persist->persistInstanceReference("shapeDir", (void **)&_shapeDir, ClassInfo::findByName("SidneyFile"));
	persist->persistInstanceReference("mpEMailFiles", (void **)&_emailFiles, ClassInfo::findByName("SidneyFile"));
	persist->comment("member: type=%s, owner type=%s", "TextControl", "SidneyMgr");
	persist->persistInstanceReference("mpSidneyText", (void **)&_sidneyText, ClassInfo::findByName("ConfigFile"));
	persist->logMember(this, ClassInfo::findByName("SidneyMgr"), &_messageBox, ClassInfo::findByName("SidneyMessageBox"));

	if (!persist->isSaving())
		g_engine->setSidneyOrigin(_origin.x, _origin.y);
}

void SidneyMgr::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	Layer::onScreenSizeChanged(size, designRect, screenRect);
	layoutForScreenSize();
}

void SidneyMgr::layoutForScreenSize() {
	int32 screenWidth = g_engine->getScreenSize()->x;
	int32 screenHeight = g_engine->getScreenSize()->y;

	_origin.x = 0;
	_origin.y = 0;

	if (screenWidth - 640 > 0) {
		_origin.x = (screenWidth - 640) / 2;
		_origin.y = (screenHeight - 480) / 2;
	}

	g_engine->setSidneyOrigin(_origin.x, _origin.y);

	Point zero(0, 0);

	if (screenWidth < 1024) {
		if (screenWidth >= 800) {
			_backgroundTop.setSprite(&zero, g_engine->getSprite("s_sid_bkgd800_top_a", 0, 0));
			_backgroundBottom.setSprite(&zero, g_engine->getSprite("s_sid_bkgd800_bottom_a", 0, 0));
			_backgroundLeft.setSprite(&zero, g_engine->getSprite("s_sid_bkgd800_left_a", 0, 0));
			_backgroundRight.setSprite(&zero, g_engine->getSprite("s_sid_bkgd800_right_a", 0, 0));
			_backgroundLama.setSprite(&zero, g_engine->getSprite("s_sid_bkgd800_lama_a", 0, 0));
		}
	} else {
		int handle = g_engine->getSprite("s_sid_bkgd1024_top_a", 0, 0);
		GSprite *spriteObject = g_engine->getSpriteObject(handle);

		spriteObject->touch();

		if (spriteObject->getSurface()->getWidth() != screenWidth) {
			Point size(screenWidth, _origin.y);

			g_engine->resizeSprite(handle, &size, false);
		}

		_backgroundTop.setSprite(&zero, handle);
		handle = g_engine->getSprite("s_sid_bkgd1024_bottom_a", 0, 0);
		spriteObject = g_engine->getSpriteObject(handle);
		spriteObject->touch();

		if (spriteObject->getSurface()->getWidth() != screenWidth) {
			Point size(screenWidth, _origin.y);

			g_engine->resizeSprite(handle, &size, false);
		}

		_backgroundBottom.setSprite(&zero, handle);
		handle = g_engine->getSprite("s_sid_bkgd1024_left_a", 0, 0);
		spriteObject = g_engine->getSpriteObject(handle);
		spriteObject->touch();

		if (spriteObject->getSurface()->getWidth() != _origin.x) {
			Point size(_origin.x, (screenHeight - 480) / 2);

			g_engine->resizeSprite(handle, &size, false);
		}

		_backgroundLeft.setSprite(&zero, handle);
		handle = g_engine->getSprite("s_sid_bkgd1024_right_a", 0, 0);
		spriteObject = g_engine->getSpriteObject(handle);
		spriteObject->touch();

		if (spriteObject->getSurface()->getWidth() != _origin.x) {
			Point size(_origin.x, (screenHeight - 480) / 2);

			g_engine->resizeSprite(handle, &size, false);
		}

		_backgroundRight.setSprite(&zero, handle);
	}

	if (_origin.x <= 0) {
		if (_backgroundTop.isVisible())
			_backgroundTop.hide();

		if (_backgroundBottom.isVisible())
			_backgroundBottom.hide();

		if (_backgroundLeft.isVisible())
			_backgroundLeft.hide();

		if (_backgroundRight.isVisible())
			_backgroundRight.hide();
	} else {
		if (!_backgroundTop.isVisible())
			_backgroundTop.setVisible(true);

		Point bottomPosition(0, screenHeight - (_backgroundBottom.getRect().bottom - _backgroundBottom.getRect().top));

		_backgroundBottom.moveTo(&bottomPosition);

		if (!_backgroundBottom.isVisible())
			_backgroundBottom.setVisible(true);

		Point leftPosition(0, _origin.y);

		_backgroundLeft.moveTo(&leftPosition);

		if (!_backgroundLeft.isVisible())
			_backgroundLeft.setVisible(true);

		Point rightPosition(screenWidth - (_backgroundRight.getRect().right - _backgroundRight.getRect().left), _origin.y);

		_backgroundRight.moveTo(&rightPosition);

		if (!_backgroundRight.isVisible())
			_backgroundRight.setVisible(true);

		Point lamaPosition(_origin.x, _origin.y + 467);

		_backgroundLama.moveTo(&lamaPosition);

		if (!_backgroundLama.isVisible())
			_backgroundLama.setVisible(true);
	}

	Point newEMailPosition(636 - (_newEMailText.getRect().right - _newEMailText.getRect().left) + _origin.x, _origin.y + 3);

	_newEMailText.moveTo(&newEMailPosition);

	Point homePosition(_origin.x - (_homeButton.getRect().right - _homeButton.getRect().left) + 630, _origin.y - (_homeButton.getRect().bottom - _homeButton.getRect().top) + 470);

	_homeButton.moveTo(&homePosition);

	for (int32 i = 0; i < kScreenCount; i++) {
		if (_screens[i] && i != kScreenUnused)
			_screens[i]->moveTo(&_origin);
	}
}

void SidneyMgr::setupScreenHeader(ParentControl *screen, SpriteControl *stretchControl, TextControl *titleText, const char *title, SpriteControl *topAngleControl, SpriteControl *topStripControl, GAutoSprite *stretchSprite, GAutoSprite *stripSprite, void *menuNames, int32 menuCount, int32 firstMenuX) {
	titleText->setFontByName("sid_emb_18");
	titleText->setText(title);

	int32 titleWidth = titleText->getRect().right - titleText->getRect().left;
	Point titleSize(titleWidth, titleText->getRect().bottom - titleText->getRect().top - 2);

	titleText->setSize(&titleSize);

	Point titlePosition(635 - titleWidth, 17);

	titleText->setPosition(&titlePosition);
	titleText->setVisible(true);
	screen->addChildLast(titleText, true);

	int angleSprite = g_engine->getSprite("s_bar_topangle_lr", 0, 0);

	g_engine->setSpriteTransparent(angleSprite, 1);

	Point anglePosition(635 - titleWidth - 16, 16);

	topAngleControl->setSprite(&anglePosition, angleSprite);
	topAngleControl->setVisible(true);
	screen->addChildLast(topAngleControl, true);
	createStripSurface(stripSprite, "s_bar_topstrip_lr", 640 - (635 - titleWidth - 16 + 12));

	Point stripPosition(635 - titleWidth - 16 + 12, 16);

	topStripControl->setSprite(&stripPosition, stripSprite->getHandle());
	topStripControl->setVisible(true);
	screen->addChildLast(topStripControl, true);
	createStripSurface(stretchSprite, "s_bar_stretch", 640);

	Point stretchPosition(0, 25);

	stretchControl->setSprite(&stretchPosition, stretchSprite->getHandle());
	stretchControl->setVisible(true);
	screen->addChildLast(stretchControl, true);

	Control **controls = static_cast<Control **>(menuNames);
	int32 x = firstMenuX;

	for (int32 i = 0; i < menuCount; i++) {
		Point menuPosition(x, 25);

		controls[i]->setPosition(&menuPosition);
		x += firstMenuX + controls[i]->getRect().right - controls[i]->getRect().left;
	}
}

void SidneyMgr::buildHeaderSprites(Control *titleText, GAutoSprite *stretchSprite, GAutoSprite *stripSprite) {
	tileSprite(stripSprite, "s_bar_topstrip_lr", titleText->getRect().right - titleText->getRect().left + 9);
	tileSprite(stretchSprite, "s_bar_stretch", 640);
}

void SidneyMgr::createStripSurface(GAutoSprite *sprite, const char *spriteName, int32 width) {
	int source = g_engine->getSprite(spriteName, 0, 0);
	const Point *size = g_engine->getSpriteSize(source);

	sprite->create("SidneyMgrMenuSprite", width, size->y, 0);
}

void SidneyMgr::tileSprite(GAutoSprite *sprite, const char *spriteName, int32 count) {
	int source = g_engine->getSprite(spriteName, 0, 0);

	for (int32 i = 0; i < count; i++) {
		Point position(i, 0);

		g_engine->blitSprite(sprite->getHandle(), source, &position, nullptr, nullptr);
	}
}

void SidneyMgr::createScreen(int screen) {
	switch (screen) {
	case kScreenMain:
		_screens[0] = new SidneyMainScreen();
		break;

	case kScreenSearch:
		_screens[1] = new SidneySearchScreen();
		break;

	case kScreenMap:
		_screens[2] = new SidneyMapScreen();
		break;

	case kScreenTranslate:
		_screens[3] = new SidneyTranslateScreen();
		break;

	case kScreenMakeId:
		_screens[4] = new SidneyMakeIDScreen();
		break;

	case kScreenSuspects:
		_screens[5] = new SidneySuspectsScreen();
		break;

	case kScreenEMail:
		_screens[7] = new SidneyEMailScreen();
		break;

	default:
		break;
	}
}

void SidneyMgr::showScreen(int screen) {
	ParentControl *current = _screens[_currentScreen];

	if (current) {
		if (current->isVisible())
			current->hide();

		removeChild(_screens[_currentScreen]);
	}

	if (!_screens[screen])
		createScreen(screen);

	switch (screen) {
	case kScreenMain:
		static_cast<SidneyMainScreen *>(_screens[0])->onScreenShown();
		break;

	case kScreenMap:
		static_cast<SidneyMapScreen *>(_screens[2])->onScreenShown();
		break;

	case kScreenTranslate:
		if (!g_engine->isChineseBuild())
			static_cast<SidneyTranslateScreen *>(_screens[3])->onScreenShown();

		break;

	case kScreenSuspects:
		static_cast<SidneySuspectsScreen *>(_screens[5])->onScreenShown();
		break;

	case kScreenEMail:
		static_cast<SidneyEMailScreen *>(_screens[7])->onScreenShown();
		break;

	default:
		break;
	}

	if (screen != kScreenMain && !_homeButton.isVisible())
		_homeButton.setVisible(true);

	addChildLast(_screens[screen], true);

	if (!_screens[screen]->isVisible())
		_screens[screen]->setVisible(true);

	_currentScreen = screen;
}

ParentControl *SidneyMgr::getScreen(int screen) {
	if (!_screens[screen]) {
		createScreen(screen);

		if (screen == kScreenEMail)
			static_cast<SidneyEMailScreen *>(_screens[7])->onScreenShown();

		if (screen == kScreenSuspects)
			static_cast<SidneySuspectsScreen *>(_screens[5])->onScreenShown();

		if (screen == kScreenMap)
			static_cast<SidneyMapScreen *>(_screens[2])->onScreenShown();
	}

	return _screens[screen];
}

void SidneyMgr::translateFile(SidneyFile *file) {
	if (!g_engine->isChineseBuild() && file->getFileType() == 30 && g_engine->getApp()->getStageMgr()->getEgo() == 507) {
		queueMsg("02O4Z2ZZ81", nullptr, 1, true, true);
	} else {
		showScreen(kScreenTranslate);
		static_cast<SidneyTranslateScreen *>(_screens[_currentScreen])->translateFile(file);
		g_engine->getSoundMgr()->playSound2D(1, "SidEnter", 100.0f, false, 10, nullptr);
	}
}

void SidneyMgr::showFileOnMapScreen(SidneyFile *file) {
	showScreen(kScreenMap);
	static_cast<SidneyMapScreen *>(_screens[_currentScreen])->showFile(file);
	g_engine->getSoundMgr()->playSound2D(1, "SidEnter", 100.0f, false, 10, nullptr);
}

void SidneyMgr::showFileOnSuspectsScreen(SidneyFile *file) {
	showScreen(kScreenSuspects);
	static_cast<SidneySuspectsScreen *>(_screens[_currentScreen])->setCurrentFile(file);
	g_engine->getSoundMgr()->playSound2D(1, "SidEnter", 100.0f, false, 10, nullptr);
}

void SidneyMgr::onLayerOpening(Layer *layer, Layer *other) {
	showScreen(_currentScreen);
}

void SidneyMgr::onLayerActivated(Layer *layer, Layer *other) {
	Layer::onLayerActivated(layer, other);

	int timeBlock = g_engine->getApp()->getStageMgr()->getCurrentTime();
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();

	static_cast<SidneyEMailFile *>(_emailFiles->getChild(3))->setAvailable(timeBlock >= 14);

	if (timeBlock >= 16 && isFileAnalyzed(26))
		static_cast<SidneyEMailFile *>(_emailFiles->getChild(4))->setAvailable(true);
	else
		static_cast<SidneyEMailFile *>(_emailFiles->getChild(4))->setAvailable(false);

	bool eggSet = flagMgr->isFlagSet(105);

	static_cast<SidneyEMailFile *>(_emailFiles->getChild(5))->setAvailable(eggSet);

	if (hasUnreadEMail() && layer == g_engine->getSceneLayer()) {
		g_engine->getSoundMgr()->playSound2D(1, "NewEMail", 100.0f, false, 10, nullptr);

		if (!_newEMailText.isVisible())
			_newEMailText.setVisible(true);

		_newEMailText.setBlink(true, 500);
	}

	if (flagMgr->isFlagSet(162) && timeBlock >= 10 && !hasFile(8)) {
		_sidneyText->setSection("AddData Screen");

		SidneyFile *file = getOrCreateFile(8);

		file->setFileName(_sidneyText->getString("ScanItem8", ""));
	}
}

void SidneyMgr::onLayerDeactivated(Layer *layer, Layer *other) {
}

void SidneyMgr::onNotifyTarget(int code) {
	if (code == 1) {
		if (_currentScreen == kScreenMap)
			static_cast<SidneyMapScreen *>(_screens[2])->hideMarkerWindow();

		if (_messageBox.isVisible())
			_messageBox.hide();

		showScreen(kScreenMain);
		_homeButton.hide();
		g_engine->getSoundMgr()->playSound2D(1, "SidExit", 100.0f, false, 10, nullptr);
	} else if (code == 2) {
		if (_msgs.empty()) {
			warning("SidneyMgr::onNotifyTarget(): no queued message has finished");
			return;
		}

		Notify finished;

		finished.setTarget(_msgs[0].notify.getTarget());
		finished.setCode(_msgs[0].notify.getCode());
		g_engine->postNotify(&finished);
		_msgs.remove_at(0);

		if (!_msgs.empty()) {
			SidneyMsg next = _msgs[0];
			Common::String script = next.fidget ? "wait StartDialogue(\"" : "wait StartDialogueNoFidgets(\"";

			script += next.me;
			script += "\", ";
			script += Gk3Engine::toString((int)next.lines);
			script += ")";

			Notify notify(static_cast<GNotifyTarget *>(this), 2);

			g_engine->getApp()->getActionMgr()->playSheepScript(script.c_str(), next.allowEasySkip, &notify);
		}
	}
}

bool SidneyMgr::queueMsg(const char *me, const Notify *notify, int32 lines, bool fidget, bool allowEasySkip) {
	SidneyMsg msg;

	msg.me = me;

	if (notify) {
		msg.notify.setTarget(notify->getTarget());
		msg.notify.setCode(notify->getCode());
	} else {
		msg.notify.setTarget(0);
		msg.notify.setCode(0);
	}

	msg.lines = lines;
	msg.fidget = fidget;
	msg.allowEasySkip = allowEasySkip;

	if (_msgs.empty()) {
		Common::String script = fidget ? "wait StartDialogue(\"" : "wait StartDialogueNoFidgets(\"";

		script += msg.me;
		script += "\", ";
		script += Gk3Engine::toString((int)msg.lines);
		script += ")";

		Notify finished(static_cast<GNotifyTarget *>(this), 2);

		g_engine->getApp()->getActionMgr()->playSheepScript(script.c_str(), allowEasySkip, &finished);
	}

	_msgs.push_back(msg);
	return true;
}

SidneyFile *SidneyMgr::getOrCreateFile(int id) {
	if (hasFile(id))
		return _fileList->findFileById(id);

	SidneyFile *file;

	if (id > 29) {
		if (id == 30) {
			file = new SidneyFile(30);
			_textDir->addChild(file);
			return file;
		}

		if (id > 32 && id <= 37) {
			file = new SidneyFile(id);
			_licenseDir->addChild(file);
			return file;
		}

		file = new SidneyFile(id);
		_fileList->addChild(file);
		return file;
	}

	if (id >= 28) {
		file = new SidneyFile(id);
		_audioDir->addChild(file);
		return file;
	}

	if (id <= 0) {
		file = new SidneyFile(id);
		_fileList->addChild(file);
		return file;
	}

	if (id <= 19) {
		SidneyFingerprintFile *fingerprint = new SidneyFingerprintFile(id);

		fingerprint->setKnown(1);
		_printDir->addChild(fingerprint);
		return fingerprint;
	}

	file = new SidneyFile(id);
	_imageDir->addChild(file);
	return file;
}

SidneyFile *SidneyMgr::getRootFile() {
	return _fileList;
}

SidneyFile *SidneyMgr::getEMailFolder() {
	return _emailFiles;
}

bool SidneyMgr::hasUnreadEMail() {
	for (uint32 i = 0; i < _emailFiles->getChildCount(); i++) {
		SidneyEMailFile *emailFile = static_cast<SidneyEMailFile *>(_emailFiles->getChild(i));

		if (!emailFile->isRead() && emailFile->isAvailable())
			return true;
	}

	return false;
}

void SidneyMgr::hideNewEMailText() {
	_newEMailText.stopBlinkAndHide();
}

bool SidneyMgr::hasFileByName(const char *name) {
	if (!scumm_stricmp(name, "fileMap"))
		return hasFile(20);

	if (!scumm_stricmp(name, "fileParchment1"))
		return hasFile(21);

	if (!scumm_stricmp(name, "fileParchment2"))
		return hasFile(22);

	if (!scumm_stricmp(name, "filePainting1"))
		return hasFile(23);

	if (!scumm_stricmp(name, "filePainting2"))
		return hasFile(24);

	if (!scumm_stricmp(name, "filePainting3"))
		return hasFile(25);

	if (!scumm_stricmp(name, "fileHermNote"))
		return hasFile(26);

	if (!scumm_stricmp(name, "fileSUMNote"))
		return hasFile(27);

	return false;
}

bool SidneyMgr::hasFile(int id) {
	return _fileList->findFileById(id) != nullptr;
}

bool SidneyMgr::isEMailRead(int fileId) {
	if (!_screens[7])
		createScreen(kScreenEMail);

	return static_cast<SidneyEMailScreen *>(_screens[7])->isEMailRead(fileId);
}

bool SidneyMgr::isFileAnalyzed(int bit) {
	return ((1 << bit) & g_engine->getApp()->getFlagMgr()->getGlobalIntVar(11)) != 0;
}

void SidneyMgr::pushSidneyLock() {
	if (!g_engine->getApp()->getGameState()->isSidneyState()) {
		g_engine->getApp()->getInterfaceMgr()->releaseMouseCapture();
		delete _sidneyLock;
		_sidneyLock = new StateLock(4);
	}
}

void SidneyMgr::popSidneyLock() {
	if (_sidneyLock) {
		delete _sidneyLock;
		_sidneyLock = nullptr;

		if (!g_engine->isChineseBuild()) {
			Point position;

			g_engine->setMousePosition(g_engine->getMousePosition(&position));
		}
	}
}

void SidneyMgr::goHome() {
	onNotifyTarget(1);
}

void SidneyMgr::playEmptyFilelistDialog() {
	int timeBlock = g_engine->getApp()->getStageMgr()->getCurrentTime();
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();

	if (!flagMgr->isFlagSet(130) && timeBlock == 6) {
		flagMgr->setFlagTrue(130);
		queueMsg("026y22z291", nullptr, 1, true, true);
	}
}

void SidneyMgr::showMessageBox(Common::String text, int style, bool buttonVisible, const Point *position) {
	_messageBox.setCentered(style != 0);
	_messageBox.setMessage(Gk3Engine::unescapeString(text));

	int32 boxHeight = _messageBox.getRect().bottom - _messageBox.getRect().top;
	int32 boxWidth = _messageBox.getRect().right - _messageBox.getRect().left;
	Point boxPosition(_origin.x + (640 - boxWidth) / 2, _origin.y + (480 - boxHeight) / 2);

	if (position->x != -1)
		boxPosition.x = _origin.x + position->x;

	if (position->y != -1)
		boxPosition.y = _origin.y + position->y;

	_messageBox.setButtonVisible(buttonVisible);
	_messageBox.moveTo(&boxPosition);

	if (!_messageBox.isVisible())
		_messageBox.setVisible(true);
}

void SidneyMgr::hideMessageBox() {
	if (_messageBox.isVisible())
		_messageBox.hide();
}

void SidneyMgr::setZodiacFlag(int flag) {
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
	int count = 0;

	flagMgr->setFlagTrue(flag);

	while (flagMgr->isFlagSet(kZodiacFlagTable[count])) {
		count++;

		if (count >= 13) {
			warning("SidneyMgr::setZodiacFlag(): all the zodiac flags are set, the original reads past the flag table");
			break;
		}
	}

	flagMgr->setGlobalIntVar(8, count);
}

void SidneyMgr::showHint() {
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
	Generics *generics = g_engine->getApp()->getGenerics();
	int progress = flagMgr->getGlobalIntVar(8);
	int hasLsr = 0;

	generics->doesEgoHaveInvItem(&hasLsr, "LSR");

	if (!hasLsr)
		return;

	switch (progress) {
	case 0: {
		int hasPamphlet = 0;

		generics->doesEgoHaveInvItem(&hasPamphlet, "CHURCH_PAMPHLET");

		if (hasPamphlet) {
			if (hasFile(20)) {
				if (flagMgr->isFlagSet(72))
					queueMsg("2GLSV628D1", nullptr, 2, true, false);
				else
					queueMsg("10L0M0LL31", nullptr, 2, true, false);
			} else {
				queueMsg("2GLSV628C1", nullptr, 1, true, false);
			}
		} else {
			queueMsg("2GLSV62OU1", nullptr, 2, true, false);
		}

		return;
	}

	case 1: {
		if (!flagMgr->isFlagSet(121) || !flagMgr->isFlagSet(122) || !_shapeDir->findFileById(45)) {
			queueMsg("10L0S0L891", nullptr, 1, true, false);
			queueMsg("2GLSV62892", nullptr, 1, true, false);
			return;
		}

		if (!_screens[kScreenMap]) {
			warning("SidneyMgr::showHint(): the map screen does not exist");
			return;
		}

		SidneyMainMap *mainMap = static_cast<SidneyMapScreen *>(_screens[kScreenMap])->getMainMap();
		Point first(267, 415);
		Point second(403, 273);
		Point third(300, 982);
		Point fourth(990, 1042);
		bool allPoints = false;

		if (mainMap->findAnyPointNear(7, &first) && mainMap->findAnyPointNear(7, &second) && mainMap->findAnyPointNear(7, &third) && mainMap->findAnyPointNear(7, &fourth))
			allPoints = true;

		if (mainMap->findPrimitive(2, 0)) {
			if (allPoints)
				queueMsg("2GLSV62RK1", nullptr, 1, true, false);
			else
				queueMsg("2GLSV62R01", nullptr, 1, true, false);
		} else if (allPoints) {
			queueMsg("2GLSV62QO1", nullptr, 1, true, false);
		} else {
			queueMsg("2GLSV628E1", nullptr, 2, true, false);
		}

		return;
	}

	case 2:
		if (flagMgr->isFlagSet(74) || flagMgr->isFlagSet(75)) {
			if (!_screens[kScreenMap]) {
				warning("SidneyMgr::showHint(): the map screen does not exist");
				return;
			}

			if (static_cast<SidneyMapScreen *>(_screens[kScreenMap])->getMainMap()->findPrimitive(1, 0))
				queueMsg("2GLSV62SD1", nullptr, 1, true, false);
			else
				queueMsg("2GLSV628M1", nullptr, 2, true, false);
		} else {
			queueMsg("2GLSV628J1", nullptr, 1, true, false);
		}

		return;

	case 3:
		if (flagMgr->isFlagSet(109)) {
			queueMsg("2GLSV628V1", nullptr, 1, true, false);
		} else if (flagMgr->getNounVerbCount(138, 308)) {
			queueMsg("2GLSV62Y41", nullptr, 1, true, false);
		} else {
			queueMsg("2GLSV628R1", nullptr, 2, true, false);

			if (flagMgr->egoHasItem(9))
				queueMsg("2GLSV628R3", nullptr, 1, true, false);
		}

		return;

	case 4:
	case 5:
		if (flagMgr->isFlagSet(77) || flagMgr->getNounVerbCount(232, 308))
			queueMsg("2GLSV62921", nullptr, 1, true, false);
		else
			queueMsg("2GLSV62901", nullptr, 1, true, false);

		return;

	case 6:
		if ((flagMgr->egoHasItem(108) || hasFile(23)) && (flagMgr->egoHasItem(126) || hasFile(25))) {
			if (flagMgr->isFlagSet(125) || flagMgr->getNounVerbCount(217, 306)) {
				if (flagMgr->isFlagSet(123) && flagMgr->isFlagSet(124)) {
					if (flagMgr->getNounVerbCount(217, 306))
						queueMsg("10LCI0LB91", nullptr, 1, true, false);
					else
						queueMsg("2GLSV62NH1", nullptr, 2, true, false);
				} else {
					queueMsg("2GLSV62Y91", nullptr, 1, true, false);
					queueMsg("2GLSV62892", nullptr, 1, true, false);
				}
			} else {
				queueMsg("2GLSV629B1", nullptr, 1, true, false);
			}
		} else {
			queueMsg("10LCI0L8B1", nullptr, 1, true, false);
		}

		return;

	case 7:
		if (flagMgr->isFlagSet(86)) {
			if (flagMgr->getNounVerbCount(213, 63) || flagMgr->getNounVerbCount(1186, 308)) {
				queueMsg("2GLSV629F1", nullptr, 1, true, false);
				queueMsg("2GLSV629L1", nullptr, 1, true, false);
			} else {
				queueMsg("2GLSV629F1", nullptr, 2, true, false);
			}
		} else {
			queueMsg("2GLSV629E1", nullptr, 1, true, false);
		}

		return;

	case 8:
		if (flagMgr->isFlagSet(83))
			queueMsg("2GLSV627H1", nullptr, 2, true, false);
		else
			queueMsg("2GLSV629V1", nullptr, 1, true, false);

		return;

	case 9:
		if (g_engine->getApp()->getStageMgr()->getCurrentTime() >= 14) {
			if (isEMailRead(41) || flagMgr->isFlagSet(115)) {
				if (flagMgr->isFlagSet(115))
					queueMsg("2GLSV62R91", nullptr, 2, true, false);
				else
					queueMsg("10L7M0LR72", nullptr, 1, true, false);
			} else {
				queueMsg("2GLSV62R61", nullptr, 1, true, false);
			}
		} else {
			queueMsg("2G1SV621N1", nullptr, 1, true, false);
		}

		return;

	case 10:
		if (!_fileList->findFileById(30)) {
			queueMsg("2GLSV62TG1", nullptr, 1, true, false);
			return;
		}

		if (!hasFile(27) && !flagMgr->isFlagSet(118)) {
			queueMsg("2GLSV62TH1", nullptr, 2, true, false);
			return;
		}

		if (flagMgr->isFlagSet(119)) {
			if (flagMgr->isFlagSet(118)) {
				if (flagMgr->isFlagSet(120)) {
					queueMsg("2GLSV62AG1", nullptr, 2, true, false);
				} else {
					queueMsg("107DX0LRR1", nullptr, 1, true, false);
					queueMsg("2GLSV62RR2", nullptr, 1, true, false);
				}
			} else if (!flagMgr->isFlagSet(120)) {
				queueMsg("2GLSV62TH1", nullptr, 1, true, false);
			} else {
				queueMsg("2GLSV62AH1", nullptr, 1, true, false);
			}
		} else {
			queueMsg("2GLSV62RM1", nullptr, 2, true, false);
		}

		return;

	case 11:
		queueMsg("2GLSV62AO1", nullptr, 1, true, false);
		return;

	case 12:
		queueMsg("1072W0LAX1", nullptr, 1, true, false);
		return;

	default:
		return;
	}
}

SidneyMsg::SidneyMsg() : lines(0), fidget(false), allowEasySkip(false) {
	notify.setTarget(0);
	notify.setCode(0);
}

SidneyMsg::SidneyMsg(const SidneyMsg &other) {
	me = other.me;
	notify.setTarget(other.notify.getTarget());
	notify.setCode(other.notify.getCode());
	lines = other.lines;
	fidget = other.fidget;
	allowEasySkip = other.allowEasySkip;
}

SidneyMsg &SidneyMsg::operator=(const SidneyMsg &other) {
	me = other.me;
	notify.setTarget(other.notify.getTarget());
	notify.setCode(other.notify.getCode());
	lines = other.lines;
	fidget = other.fidget;
	allowEasySkip = other.allowEasySkip;
	return *this;
}

bool SidneyMsg::persist(Persist *persist, const char *name) {
	const int32 defaultZeroInt = 0;
	const bool defaultBoolFalse = false;

	persist->beginObject(name);

	bool result = Persist::persistString(persist, "me", &me);

	if (!notify.persistWithoutAutoSend(persist, "notify"))
		result = false;

	if (!Persist::persistValue(persist, "lines", &lines, &defaultZeroInt))
		result = false;

	if (!Persist::persistBool(persist, "fidget", &fidget, &defaultBoolFalse))
		result = false;

	if (!Persist::persistBool(persist, "allowEasySkip", &allowEasySkip, &defaultBoolFalse))
		result = false;

	persist->endObject();
	return result;
}

} // End of namespace Gk3
