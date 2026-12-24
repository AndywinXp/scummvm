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
#include "common/savefile.h"
#include "common/system.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/game/generics.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/graphics/resource.h"
#include "gk3/graphics/sprite.h"
#include "gk3/interface/app.h"
#include "gk3/interface/game_help.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/load_save.h"
#include "gk3/interface/scroll_controls.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_header.h"

namespace Gk3 {

static const Rect kLoadSaveColumnRects[3] = {
	Rect(34, 71, 212, 435),
	Rect(218, 71, 364, 435),
	Rect(370, 71, 429, 435)
};

static const Point kLoadSaveThumbnailPosition(466, 120);
static const Point kLoadSaveOrigin(0, 0);
static const int32 kLoadSaveEntryLimit = 9999;

LoadSaveLayer::LoadSaveLayer(int mode) : Layer(&kLoadSaveOrigin, g_engine->getSprite("loadsave", 0, 0)), ScrollTarget(), GNotifyTarget(), _mode(mode), _exitButton(), _actionButton(), _scrollBar(nullptr), _entryCount(0), _lineExtra(0), _thumbnail(), _selectedNum(-1), _firstVisible(0), _lastVisible(0), _keyboardMovement(true) {
	ClassInfo::registerObject("LoadSaveLayer", this);

	_backgrounds[0] = nullptr;
	_backgrounds[1] = nullptr;
	_backgrounds[2] = nullptr;

	ButtonSpec exitSpec(5, 0x1B3, "exitn", "exitd", "exithov", "exitdis", "SidButn-1", nullptr, 0x1B, true, true, 2);

	_exitButton.initFromSpecNames(&exitSpec, this);
	_exitButton.setCancel(true);
	addChildLast(&_exitButton, true);
	_exitButton.setToolTipFromConfig("exitloadsave");

	if (_mode) {
		ButtonSpec saveSpec(0x1D9, 0x1F, "saven", "saved", "savehov", "savedis", "SidButn-1", nullptr, 0xD, true, true, 1);

		_actionButton.initFromSpecNames(&saveSpec, this);
		_actionButton.setToolTipFromConfig("savegame");
	} else {
		ButtonSpec loadSpec(0x1D9, 0x1F, "restoren", "restored", "restorehov", "restoredis", "SidButn-1", nullptr, 0xD, true, true, 0);

		_actionButton.initFromSpecNames(&loadSpec, this);
		_actionButton.setToolTipFromConfig("loadgame");
	}

	_actionButton.setDefault(true);
	addChildLast(&_actionButton, true);
	resetLayout();

	ScrollBarSkin skin;

	skin.position = Point(430, 66);
	skin.size = Point(22, 385);
	skin.buttonSize = Point(22, 20);
	skin.upButtonSprites[0] = "saveload_ScrollUp_std";
	skin.upButtonSprites[1] = "saveload_ScrollUp_dwn";
	skin.upButtonSprites[2] = "saveload_ScrollUp_hov";
	skin.upButtonSprites[3] = "saveload_ScrollUp_dis";
	skin.downButtonSprites[0] = "saveload_ScrollDn_std";
	skin.downButtonSprites[1] = "saveload_ScrollDn_dwn";
	skin.downButtonSprites[2] = "saveload_ScrollDn_hov";
	skin.downButtonSprites[3] = "saveload_ScrollDn_dis";
	skin.thumbColor = 0xF4C7F;
	skin.backgroundSprite = "saveload_ScrollBack";
	skin.maxPosition = 0;
	skin.viewArea = 5;

	_scrollBar = new ScrollBar(&skin, this);
	_scrollBar->_upButton.setInitDelay(600);
	_scrollBar->_upButton.setDelay(100);
	_scrollBar->_downButton.setInitDelay(600);
	_scrollBar->_downButton.setDelay(100);
	_scrollBar->setVisible(true);
	addChildLast(_scrollBar, true);

	for (int i = 0; i < 3; i++) {
		_backgrounds[i] = new ColorControl(0xFFFFFF, 0.5f);
		addChildLast(_backgrounds[i], true);
	}

	addChildLast(&_thumbnail, true);
	layoutForScreen();
	setVisible(true);
}

LoadSaveLayer::LoadSaveLayer(int dynamicCtor, bool persistTag) : Layer(dynamicCtor), ScrollTarget(dynamicCtor), GNotifyTarget(dynamicCtor), _mode(0), _exitButton(dynamicCtor), _actionButton(dynamicCtor), _scrollBar(nullptr), _entryCount(0), _lineExtra(0), _thumbnail(dynamicCtor), _selectedNum(0), _firstVisible(0), _lastVisible(0), _keyboardMovement(false) {
	ClassInfo::registerObject("LoadSaveLayer", this);

	_backgrounds[0] = nullptr;
	_backgrounds[1] = nullptr;
	_backgrounds[2] = nullptr;
}

LoadSaveLayer::~LoadSaveLayer() {
	ClassInfo::unregisterObject("LoadSaveLayer", this);

	for (uint32 i = 0; i < _borders.size(); i++) {
		removeChild(_borders[i]);
		delete _borders[i];
	}

	_borders.clear();

	for (uint32 i = 0; i < _entries.size(); i++) {
		removeChild(_entries[i].descriptionText);
		removeChild(_entries[i].timeblockText);
		removeChild(_entries[i].scoreText);
		delete _entries[i].descriptionText;
		delete _entries[i].timeblockText;
		delete _entries[i].scoreText;
	}

	_entries.clear();
	removeChild(&_thumbnail);
	removeChild(_scrollBar);
	delete _scrollBar;

	for (int i = 0; i < 3; i++) {
		removeChild(_backgrounds[i]);
		delete _backgrounds[i];
	}
}

ClassInfo *LoadSaveLayer::initClassInfo() {
	static const char *const parents[] = {"Layer", "ScrollTarget", "GNotifyTarget"};

	return new ClassInfo("LoadSaveLayer", 4, 848, 500, nullptr, reinterpret_cast<PersistCallbackFunction>(&LoadSaveLayer::serializeFieldsCallback), nullptr, 3, parents);
}

void LoadSaveLayer::serializeFieldsCallback(LoadSaveLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void LoadSaveLayer::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const bool defaultFalse = false;

	if (Gk3Engine::isDeveloperMode()) {
		persist->comment("member: type=%s, owner type=%s", "Button", "LoadSaveLayer");
		persist->comment("member: type=%s, owner type=%s", "Button", "LoadSaveLayer");
	}

	Persist::persistValue(persist, "mMode", &_mode);

	if (Gk3Engine::isDeveloperMode())
		persist->comment("member: type=%s, owner type=%s", "SpriteControl", "LoadSaveLayer");

	persist->persistInstanceReference("mpScrollBar", (void **)&_scrollBar, ClassInfo::findByName("ScrollBar"));
	persist->persistPointerArray("mpBackground", _backgrounds, _backgrounds + 3, false);
	persist->persistPointerVector("mpBorders", &_borders, false);
	Persist::persistValue(persist, "mSelectedNum", &_selectedNum, &defaultZero);
	Persist::persistValue(persist, "mFirstVisible", &_firstVisible, &defaultZero);
	Persist::persistValue(persist, "mLastVisible", &_lastVisible, &defaultZero);
	Persist::persistBool(persist, "mKeyboardMovement", &_keyboardMovement, &defaultFalse);
}

void LoadSaveLayer::layoutForScreen() {
	Point designSize(640, 480);

	setSize(&designSize);

	for (uint32 i = 0; i < _borders.size(); i++) {
		removeChild(_borders[i]);
		delete _borders[i];
	}

	_borders.clear();

	Rect rect = _rect;
	const Rect *screenRect = g_engine->getScreenRect();
	if (rect.left == screenRect->left && rect.top == screenRect->top && rect.right == screenRect->right && rect.bottom == screenRect->bottom) {
		Point origin(0, 0);

		moveTo(&origin);
	} else {
		Point offset((rect.left + g_engine->getScreenWidth() - rect.right) / 2, (rect.top + g_engine->getScreenHeight() - rect.bottom) / 2);

		moveTo(&offset);

		for (int i = 0; i < 3; i++) {
			_columnRects[i].top += offset.y;
			_columnRects[i].bottom += offset.y;
			_columnRects[i].left += offset.x;
			_columnRects[i].right += offset.x;
		}

		int32 left = _rect.left;
		int32 top = _rect.top;
		int32 right = _rect.right;
		int32 bottom = _rect.bottom;

		Rect border(0, 0, right, top);

		addBorder(&border);
		border = Rect(right, 0, g_engine->getScreenWidth(), bottom);
		addBorder(&border);
		border = Rect(left, bottom, g_engine->getScreenWidth(), g_engine->getScreenHeight());
		addBorder(&border);
		border = Rect(0, top, left, g_engine->getScreenHeight());
		addBorder(&border);
	}
}

void LoadSaveLayer::addBorder(const Rect *rect) {
	ColorControl *border = new ColorControl(rect, 0, 1.0f);

	addChildLast(border, true);
	border->setVisible(true);
	_borders.push_back(border);
}

void LoadSaveLayer::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	Layer::onScreenSizeChanged(size, designRect, screenRect);
	layoutForScreen();
}

void LoadSaveLayer::resetLayout() {
	for (int i = 0; i < 3; i++)
		_columnRects[i] = kLoadSaveColumnRects[i];
}

void LoadSaveLayer::onNotifyTarget(int code) {
	if (code >= 0) {
		if (code <= 1) {
			loadSelected();
		} else if (code == 2) {
			LayerMgr *layerMgr = g_engine->getApp()->getLayerMgr();
			if (layerMgr->isTop(9))
				layerMgr->popIfTopMode1(9);
			else
				layerMgr->popIfTopMode1(14);
		}
	}
}

void LoadSaveLayer::onEvent(int id) {
	LayerMgr *layerMgr = g_engine->getApp()->getLayerMgr();
	if (id == 1128 && layerMgr->isTop(14))
		layerMgr->popIfTopMode1(14);
}

Common::StringArray LoadSaveLayer::listSaveFiles() {
	Common::String target = ConfMan.getActiveDomainName();
	Common::String prefix = target + "-";
	Common::StringArray all = g_system->getSavefileManager()->listSavefiles(prefix + "*.gk3");
	Common::StringArray files;
	const Common::ConfigManager::DomainMap &domains = ConfMan.getGameDomains();

	for (uint32 i = 0; i < all.size(); i++) {
		bool foreign = false;

		for (Common::ConfigManager::DomainMap::const_iterator domain = domains.begin(); domain != domains.end(); ++domain) {
			if (domain->_key != target && domain->_key.hasPrefixIgnoreCase(prefix) && all[i].hasPrefixIgnoreCase(domain->_key + "-"))
				foreign = true;
		}

		if (!foreign)
			files.push_back(all[i]);
	}

	return files;
}

bool LoadSaveLayer::anySaveGameExists() {
	Common::StringArray files = listSaveFiles();
	PersistHeader header;

	for (uint32 i = 0; i < files.size(); i++) {
		if (header.loadFromFile(files[i].c_str()))
			return true;
	}

	return false;
}

void LoadSaveLayer::onLayerActivated(Layer *layer, Layer *other) {
	Layer::onLayerActivated(layer, other);

	if (!_entries.empty())
		return;

	resetLayout();
	layoutForScreen();

	Point position(_rect.left, _rect.top);

	_entryCount = 0;

	Common::String prefix = ConfMan.getActiveDomainName() + "-";
	Common::StringArray files = listSaveFiles();
	Font *font = g_engine->getFontMgr()->getFont(g_engine->getStringDefaultSection("SaveLoadFont", true).c_str());

	_lineExtra = font->getLineExtra();

	PersistHeader header;

	for (uint32 i = 0; i < files.size(); i++) {
		if (!header.loadFromFile(files[i].c_str()))
			continue;

		LoadSaveEntry entry;

		entry.fileName = files[i].substr(prefix.size());
		entry.description = header.getUserDescription();
		entry.descriptionText = new GameHelpText();

		Common::String description = entry.description;
		if (description.empty())
			description = " ";

		entry.descriptionText->init(description.c_str(), &position, _columnRects[0].right - _columnRects[0].left, font);
		addChildLast(entry.descriptionText, true);

		Common::String key = Common::String("day") + Gk3Engine::timeblockToCode(header.getTimeBlock());

		entry.dayTime = g_engine->getStringDefaultSection(key.c_str(), true);
		entry.timeblockText = new GameHelpText();
		entry.timeblockText->init(entry.dayTime.c_str(), &position, _columnRects[1].right - _columnRects[1].left, font);
		addChildLast(entry.timeblockText, true);
		entry.score = header.getScore();
		entry.scoreText = new GameHelpText();

		Common::String scoreText = Common::String::format("%03d/%03d", entry.score, header.getMaxScore());

		entry.scoreText->init(scoreText.c_str(), &position, _columnRects[2].right - _columnRects[2].left, font);
		addChildLast(entry.scoreText, true);

		Common::String thumbnailName = Common::String::format("(LoadSaveThumb%04d)", _entryCount + 1);

		entry.thumbnail = g_engine->createSprite(thumbnailName.c_str(), 160, 120, 0);

		GSprite *thumbnailSprite = g_engine->getSpriteObject(entry.thumbnail);

		thumbnailSprite->setVisible(false);

		Point origin(0, 0);

		thumbnailSprite->blit(header.getThumbnail(), &origin, nullptr, nullptr);

		const uint16 *timestamp = header.getTimestamp();
		uint64 fileTime = timestamp[0];

		fileTime = fileTime * 16 + timestamp[1];
		fileTime = fileTime * 32 + timestamp[3];
		fileTime = fileTime * 24 + timestamp[4];
		fileTime = fileTime * 60 + timestamp[5];
		fileTime = fileTime * 60 + timestamp[6];
		fileTime = fileTime * 1000 + timestamp[7];
		entry.fileTime = fileTime;

		uint32 index = 0;
		while (index < _entries.size() && entry.fileTime >= _entries[index].fileTime)
			index++;

		if (index >= _entries.size())
			_entries.push_back(entry);
		else
			_entries.insert_at(index, entry);

		_entryCount++;
	}

	if (_mode == 1 && _entries.size() < (uint32)kLoadSaveEntryLimit) {
		LoadSaveEntry entry;

		entry.description = Gk3Engine::getExeString(0x3F3);
		entry.descriptionText = new GameHelpText();
		entry.descriptionText->init(entry.description.c_str(), &position, _columnRects[0].right - _columnRects[0].left, font);
		addChildLast(entry.descriptionText, true);
		entry.timeblockText = new GameHelpText();
		entry.timeblockText->init(entry.dayTime.c_str(), &position, _columnRects[1].right - _columnRects[1].left, font);
		addChildLast(entry.timeblockText, true);
		entry.score = 0;
		entry.scoreText = new GameHelpText();
		entry.scoreText->init("", &position, _columnRects[2].right - _columnRects[2].left, font);
		addChildLast(entry.scoreText, true);
		entry.thumbnail = 0;
		_entries.push_back(entry);
		_entryCount++;
	}

	selectEntry(_entryCount - 1);

	int32 columnHeight = _columnRects[0].bottom - _columnRects[0].top;
	int32 rowHeight = font->getLineHeight() + _lineExtra + font->getLineExtra() + 1;
	int32 maximum = _entryCount - columnHeight / rowHeight;
	if (maximum < 0)
		maximum = 0;

	onScroll(0);
	_scrollBar->setThumbPosition(0, true);
	_scrollBar->setMaxPosition(maximum);
	_scrollBar->setThumbPosition(maximum, true);
}

void LoadSaveLayer::onLayerDeactivated(Layer *layer, Layer *other) {
	Layer **modalSlot = g_engine->getApp()->getLayerMgr()->getLayerSlot(11, true);
	if (other == *modalSlot)
		return;

	if (_thumbnail.isVisible()) {
		_thumbnail.clearSprite();
		_thumbnail.hide();
	}

	for (uint32 i = 0; i < _entries.size(); i++) {
		removeChild(_entries[i].descriptionText);
		removeChild(_entries[i].timeblockText);
		removeChild(_entries[i].scoreText);
		delete _entries[i].descriptionText;
		delete _entries[i].timeblockText;
		delete _entries[i].scoreText;

		if (_entries[i].thumbnail) {
			g_engine->releaseSpriteRef(_entries[i].thumbnail);
			g_engine->getSpriteTable()->destroy(g_engine->getSpriteObject(_entries[i].thumbnail));
		}
	}

	_entries.clear();
}

void LoadSaveLayer::onScroll(int position) {
	for (int32 i = 0; i < position && i < (int32)_entries.size(); i++) {
		if (_entries[i].descriptionText->isVisible())
			_entries[i].descriptionText->hide();

		if (_entries[i].timeblockText->isVisible())
			_entries[i].timeblockText->hide();

		if (_entries[i].scoreText->isVisible())
			_entries[i].scoreText->hide();
	}

	int32 y = _columnRects[0].top + _lineExtra;

	_firstVisible = position;
	_lastVisible = _entryCount - 1;

	int32 index = position;
	while (index < (int32)_entries.size()) {
		LoadSaveEntry &entry = _entries[index];
		int32 height = entry.descriptionText->getRect().bottom - entry.descriptionText->getRect().top;
		if (y + height >= _columnRects[0].bottom) {
			_lastVisible = index - 1;

			while (index < (int32)_entries.size()) {
				if (_entries[index].descriptionText->isVisible())
					_entries[index].descriptionText->hide();

				if (_entries[index].timeblockText->isVisible())
					_entries[index].timeblockText->hide();

				if (_entries[index].scoreText->isVisible())
					_entries[index].scoreText->hide();

				index++;
			}

			break;
		}

		Point descriptionPosition(_columnRects[0].left + _lineExtra, y);

		entry.descriptionText->setPosition(&descriptionPosition);

		if (!entry.descriptionText->isVisible())
			entry.descriptionText->setVisible(true);

		Point timeblockPosition(_columnRects[1].left + _lineExtra, y);

		entry.timeblockText->setPosition(&timeblockPosition);

		if (!entry.timeblockText->isVisible())
			entry.timeblockText->setVisible(true);

		Point scorePosition(_columnRects[2].left + _lineExtra, y);

		entry.scoreText->setPosition(&scorePosition);

		if (!entry.scoreText->isVisible())
			entry.scoreText->setVisible(true);

		y = entry.descriptionText->getRect().bottom + 1;
		index++;
	}

	selectEntry(_selectedNum);
}

int LoadSaveLayer::onLeftClick(const Point *point, int buttons) {
	if (_exitButton.getMode() == 4)
		return 0;

	if (_thumbnail.isVisible() && _thumbnail.containsPoint(point)) {
		loadSelected();
		return 1;
	}

	if (_columnRects[0].left > point->x || _columnRects[0].top > point->y || point->x >= _columnRects[2].right || point->y >= _columnRects[2].bottom)
		return 0;

	if (_entryCount <= 0)
		return 0;

	int32 index = 0;

	while (true) {
		GameHelpText *text = _entries[index].descriptionText;
		if (text->isVisible()) {
			if (point->y >= text->getRect().top && point->y <= text->getRect().bottom)
				break;
		}

		index++;
		if (index >= _entryCount)
			return 0;
	}

	if ((!g_engine->isChineseBuild() && !g_engine->getApp()->getLayerMgr()->isTop(14)) || index != _selectedNum) {
		selectEntry(index);
		return 1;
	}

	loadSelected();
	return 1;
}

int LoadSaveLayer::onKeyDown(int key, int modifiers) {
	if (!_keyboardMovement || (g_engine->getButtonAndModifierState(0) & 0x38) != 0)
		return forwardKeyEvent(key, modifiers, &EventHandler::onKeyDown);

	int target;

	switch (UITranslator::keyCodeToVirtualKey(key)) {
	case 0x21:
		if (_selectedNum > _firstVisible) {
			target = _firstVisible;
		} else {
			int32 page = _lastVisible - _firstVisible;

			target = _selectedNum - page - 1;
			if (target < 0 || _selectedNum - page == 1)
				target = 0;
		}

		break;
	case 0x22:
		if (_selectedNum < _lastVisible) {
			target = _lastVisible;
		} else {
			target = _lastVisible - _firstVisible + _selectedNum + 1;
			if (target >= _entryCount - 1)
				target = _entryCount - 1;
		}

		break;
	case 0x23:
		target = _entryCount - 1;
		break;
	case 0x24:
		target = 0;
		break;
	case 0x26:
		if (_selectedNum <= 0)
			return 1;

		target = _selectedNum - 1;
		break;
	case 0x28:
		if (_selectedNum >= _entryCount - 1)
			return 1;

		target = _selectedNum + 1;
		break;
	default:
		return forwardKeyEvent(key, modifiers, &EventHandler::onKeyDown);
	}

	scrollToAndSelect(target);
	return 1;
}

void LoadSaveLayer::scrollToAndSelect(int index) {
	if (index < 0 || index >= (int)_entries.size()) {
		warning("LoadSaveLayer::scrollToAndSelect(): the index %d is outside the entry list", index);
		return;
	}

	if (!_entries[index].descriptionText->isVisible()) {
		if (index >= _firstVisible)
			_scrollBar->setThumbPosition(index - (_lastVisible - _firstVisible), true);
		else
			_scrollBar->setThumbPosition(index, true);
	}

	selectEntry(index);
}

void LoadSaveLayer::selectEntry(int index) {
	for (int i = 0; i < 3; i++) {
		if (_backgrounds[i]->isVisible())
			_backgrounds[i]->hide();
	}

	_selectedNum = index;

	if (index < 0 || index >= (int)_entries.size()) {
		warning("LoadSaveLayer::selectEntry(): the index %d is outside the entry list", index);
		return;
	}

	Point position(_rect.left, _rect.top);
	LoadSaveEntry &entry = _entries[index];
	if (entry.descriptionText->isVisible()) {
		int32 top = entry.descriptionText->getRect().top;
		int32 bottom = entry.descriptionText->getRect().bottom;

		for (int i = 0; i < 3; i++) {
			Rect band(position.x + kLoadSaveColumnRects[i].left, top - _lineExtra, position.x + kLoadSaveColumnRects[i].right, bottom - _lineExtra);

			_backgrounds[i]->setRect(&band);
			_backgrounds[i]->setVisible(true);
		}
	}

	if (entry.thumbnail) {
		Point thumbnailPosition(position.x + kLoadSaveThumbnailPosition.x, position.y + kLoadSaveThumbnailPosition.y);

		_thumbnail.setSprite(&thumbnailPosition, entry.thumbnail);

		if (!_thumbnail.isVisible())
			_thumbnail.setVisible(true);
	} else {
		_thumbnail.clearSprite();

		if (_thumbnail.isVisible())
			_thumbnail.hide();
	}
}

void LoadSaveLayer::showSaveLoadError(int errorCode, bool saving) {
	const char *action = saving ? "saving" : "loading";

	if (Gk3Engine::isDeveloperMode())
		warning("** Exception caught while %s the game: '%s'", action, Persist::getErrorText(errorCode));

	static const int kErrorMessageIds[9] = { 0x13BA, 0x13BB, 0x13BC, 0x13BD, 0x13BE, 0x13BF, 0x13C0, 0x13C1, 0x13C2 };

	if (errorCode < 0 || errorCode > 8) {
		warning("LoadSaveLayer::showSaveLoadError(): the error code %d is unknown", errorCode);
		errorCode = 8;
	}

	Common::String verb = Gk3Engine::toUtf8(Gk3Engine::getExeString(saving ? 0x13CF : 0x13D0));
	Common::String reason = Gk3Engine::toUtf8(Gk3Engine::getExeString(kErrorMessageIds[errorCode]));
	Common::String format = Gk3Engine::toUtf8(Gk3Engine::getExeString(0x13CE));

	g_engine->errorBox(Common::String::format(format.c_str(), verb.c_str(), reason.c_str()));
}

LoadGameLayer::LoadGameLayer() : LoadSaveLayer(0) {
	ClassInfo::registerObject("LoadGameLayer", this);

	if (Gk3Engine::isDeveloperMode())
		setLayerName("LoadLayer");
}

LoadGameLayer::LoadGameLayer(int dynamicCtor) : LoadSaveLayer(dynamicCtor, true) {
	ClassInfo::registerObject("LoadGameLayer", this);
}

LoadGameLayer::~LoadGameLayer() {
	ClassInfo::unregisterObject("LoadGameLayer", this);
}

ClassInfo *LoadGameLayer::initClassInfo() {
	static const char *const parents[] = {"LoadSaveLayer"};

	return new ClassInfo("LoadGameLayer", 1, 852, 500, reinterpret_cast<CreateInstanceFunction>(&LoadGameLayer::createInstance), reinterpret_cast<PersistCallbackFunction>(&LoadGameLayer::serializeFieldsCallback), nullptr, 1, parents);
}

void *LoadGameLayer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "LoadGameLayer", kInstanceKindHeap);
}

void LoadGameLayer::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

LoadGameLayer *LoadGameLayer::createInstance() {
	return new LoadGameLayer(0);
}

void LoadGameLayer::serializeFieldsCallback(LoadGameLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void LoadGameLayer::serializeFields(Persist *persist, int version) {
}

void LoadGameLayer::loadSelected() {
	if (_selectedNum < 0 || _selectedNum >= (int32)_entries.size()) {
		warning("LoadGameLayer::loadSelected(): there is no selected entry");
		return;
	}

	Common::String fileName = _entries[_selectedNum].fileName;

	g_engine->getApp()->getLayerMgr()->popIfTopMode1(9);
	g_engine->getApp()->getGenerics()->loadGame(fileName.c_str());
}

LoadGameLayer *Gk3Engine::getLoadGameLayer() const {
	return static_cast<LoadGameLayer *>(*_app->getLayerMgr()->getLayerSlot(9, true));
}

} // End of namespace Gk3
