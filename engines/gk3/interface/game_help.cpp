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

#include "common/keyboard.h"
#include "common/textconsole.h"
#include "common/tokenizer.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/base/geometry_types.h"
#include "gk3/config/config.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/game_help.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

GameHelpText::GameHelpText() : _font(nullptr), _pos(0, 0), _numLines(0), _width(0) {
	ClassInfo::registerObject("GameHelpText", this);
}

GameHelpText::GameHelpText(int dynamicCtor) : Control(dynamicCtor), _font(nullptr), _pos(0, 0), _numLines(0), _width(0) {
	ClassInfo::registerObject("GameHelpText", this);
}

GameHelpText::~GameHelpText() {
	ClassInfo::unregisterObject("GameHelpText", this);
}

ClassInfo *GameHelpText::initClassInfo() {
	static const char *const parents[] = {"Control"};

	return new ClassInfo("GameHelpText", 2, 96, 500, reinterpret_cast<CreateInstanceFunction>(&GameHelpText::createInstance), reinterpret_cast<PersistCallbackFunction>(&GameHelpText::serializeFieldsCallback), nullptr, 1, parents);
}

void *GameHelpText::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "GameHelpText", kInstanceKindHeap);
}

void GameHelpText::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

GameHelpText *GameHelpText::createInstance() {
	return new GameHelpText(0);
}

void GameHelpText::serializeFieldsCallback(GameHelpText *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GameHelpText::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Gk3Engine::persistFont(persist, "mpFont", &_font);
	Persist::persistPointWithDefault(persist, "mPos", &_pos.x);
	Persist::persistString(persist, "mText", &_text);
	Persist::persistValue(persist, "mNumLines", &_numLines, &defaultZero);
	Persist::persistValue(persist, "mWidth", &_width, &defaultZero);
	persist->persistIntDeque("mpBreakOffsets", &_breakOffsets, 1);
}

void GameHelpText::init(const char *text, const Point *position, int32 width, Font *font) {
	_text = text;
	_pos = *position;
	_width = width;

	if (!font)
		font = g_engine->getFontMgr()->getFont("f_caption_default");

	_font = font;
	layoutText();
}

void GameHelpText::layoutText() {
	int32 length = _text.size();
	if (length) {
		int32 maxLines = length / 2;
		if (maxLines <= 1)
			maxLines = 1;

		_breakOffsets.resize(maxLines, 0);
		_numLines = _font->wordWrap(_breakOffsets.begin(), nullptr, maxLines, nullptr, _width, _text.c_str(), length);

		int32 height = _numLines * (_font->getLineHeight() + 2 * _font->getLineExtra());
		Rect rect(_pos.x, _pos.y, _width + _pos.x, height + _pos.y);

		setRect(&rect);
	}
}

void GameHelpText::draw(int surface, const RectList *clip) {
	if (!_visible || !_text.size())
		return;

	Rect rect = _rect;
	RectList clipped;
	if (clip->clip(&rect, &clipped)) {
		int32 step = _font->getLineHeight() + _font->getLineExtra() + (g_engine->isChineseBuild() ? 1 : 0);

		for (uint32 clipIndex = 0; clipIndex < clipped.getCount(); clipIndex++) {
			Rect clipRect = clipped.getRect(clipIndex);
			int32 y = rect.top;

			for (int32 line = 0; line < _numLines; line++) {
				int32 start = line ? _breakOffsets[line - 1] : 0;
				int32 length = _breakOffsets[line] - start;
				Point position(rect.left, y);

				_font->drawString(surface, &position, 4, _text.c_str() + start, length, &clipRect, nullptr);
				y += step;
			}
		}
	}
}

GameHelpLayer::GameHelpLayer() : _appearance(nullptr), _helpScreenConfig(nullptr), _keyboardConfig(nullptr), _numPages(0), _currentPage(0), _forceShowCursor(nullptr) {
	ClassInfo::registerObject("GameHelpLayer", this);

	_helpScreenConfig = new ConfigFile("HelpScreen.txt", "HelpScreen");
	if (!_helpScreenConfig->load(true)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Unable to find/load/read Game Help layout file '%s'.", "HelpScreen");

		return;
	}

	_keyboardConfig = new ConfigFile("Keyboard.txt", "Keyboard");
	if (!_keyboardConfig->load(true)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Unable to find/load/read Keyboard Text layout file '%s'.", "Keyboard");

		return;
	}

	_appearance = new AppearanceUtil();
	_appearance->setControl(this);

	Common::String topSprite = _helpScreenConfig->getString("TopSprite", "help_box_top");
	Common::String sideSprite = _helpScreenConfig->getString("SideSprite", "help_box_side");
	Common::String trCornerSprite = _helpScreenConfig->getString("TRCornerSprite", "help_box_corner_tr");
	Common::String blCornerSprite = _helpScreenConfig->getString("BLCornerSprite", "help_box_corner_bl");
	Common::String brCornerSprite = _helpScreenConfig->getString("BRCornerSprite", "help_box_corner_br");
	Common::String tlCornerSprite = _helpScreenConfig->getString("TLCornerSprite", "help_box_corner_tl");

	_appearance->setBorderSprites(tlCornerSprite.c_str(), brCornerSprite.c_str(), blCornerSprite.c_str(), trCornerSprite.c_str(), sideSprite.c_str(), topSprite.c_str());

	float alpha = _helpScreenConfig->getFloat("Alpha", 0.5f);
	uint32 backColor = _helpScreenConfig->getColor("BackColor", (uint32)0);

	_appearance->setBackground(backColor, alpha);

	Common::String titleFontName = _helpScreenConfig->getString("TitleFont", "f_arial_t12");
	Font *titleFont = g_engine->getFontMgr()->getFont(titleFontName.c_str());

	addChildLast(&_title, true);
	_title.setFont(titleFont);
	_title.setRect(g_engine->getScreenRect());
	_title.setVisible(true);

	Common::String upSprite = _helpScreenConfig->getString("NextBtnUp", "");
	Common::String downSprite = _helpScreenConfig->getString("NextBtnDown", "");
	Common::String hoverSprite = _helpScreenConfig->getString("NextBtnHov", "");
	ButtonSpec nextSpec(0, 0, upSprite.c_str(), downSprite.c_str(), hoverSprite.c_str(), nullptr, nullptr, nullptr, 0, true, false, 0);

	_nextButton.initFromSpecNames(&nextSpec, this);
	addChildLast(&_nextButton, true);
	_nextButton.setToolTipFromConfig("nextgamehelp");

	upSprite = _helpScreenConfig->getString("PrevBtnUp", "");
	downSprite = _helpScreenConfig->getString("PrevBtnDown", "");
	hoverSprite = _helpScreenConfig->getString("PrevBtnHov", "");

	ButtonSpec prevSpec(0, 0, upSprite.c_str(), downSprite.c_str(), hoverSprite.c_str(), nullptr, nullptr, nullptr, 0, true, false, 1);

	_prevButton.initFromSpecNames(&prevSpec, this);
	addChildLast(&_prevButton, true);
	_prevButton.setToolTipFromConfig("prevgamehelp");

	upSprite = _helpScreenConfig->getString("ExitBtnUp", "");
	downSprite = _helpScreenConfig->getString("ExitBtnDown", "");
	hoverSprite = _helpScreenConfig->getString("ExitBtnHov", "");

	ButtonSpec exitSpec(0, 0, upSprite.c_str(), downSprite.c_str(), hoverSprite.c_str(), nullptr, nullptr, nullptr, 0, true, false, 2);

	_exitButton.initFromSpecNames(&exitSpec, this);
	addChildLast(&_exitButton, true);
	_exitButton.setToolTipFromConfig("exitgamehelp");
	_exitButton.setVisible(true);
	_numPages = _helpScreenConfig->getInt("NumPages", 0);

	int32 centerX = g_engine->getScreenHeight() / 2;
	int32 centerY = g_engine->getScreenWidth() / 2;
	Rect rect(centerY - 1, centerX - 1, centerY + 1, centerX + 1);

	setRect(&rect);
	_currentPage = 0;
	setVisible(true);
}

GameHelpLayer::GameHelpLayer(int dynamicCtor) : Layer(dynamicCtor), GNotifyTarget(dynamicCtor), _appearance(nullptr), _title(dynamicCtor), _helpScreenConfig(nullptr), _keyboardConfig(nullptr), _numPages(0), _currentPage(0), _nextButton(dynamicCtor), _prevButton(dynamicCtor), _exitButton(dynamicCtor), _forceShowCursor(nullptr) {
	ClassInfo::registerObject("GameHelpLayer", this);
}

GameHelpLayer::~GameHelpLayer() {
	ClassInfo::unregisterObject("GameHelpLayer", this);

	delete _appearance;
	removeChild(&_title);
	removeChild(&_nextButton);
	removeChild(&_prevButton);
	removeChild(&_exitButton);

	for (uint32 i = 0; i < _helpTexts.size(); i++) {
		removeChild(_helpTexts[i]);
		delete _helpTexts[i];
	}

	_helpTexts.clear();

	for (uint32 i = 0; i < _pageSprites.size(); i++) {
		removeChild(_pageSprites[i]);
		delete _pageSprites[i];
	}

	_pageSprites.clear();
	delete _forceShowCursor;
	delete _keyboardConfig;
	delete _helpScreenConfig;
}

ClassInfo *GameHelpLayer::initClassInfo() {
	static const char *const parents[] = {"Layer", "GNotifyTarget"};

	return new ClassInfo("GameHelpLayer", 7, 1008, 500, reinterpret_cast<CreateInstanceFunction>(&GameHelpLayer::createInstance), reinterpret_cast<PersistCallbackFunction>(&GameHelpLayer::serializeFieldsCallback), nullptr, 2, parents);
}

void *GameHelpLayer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "GameHelpLayer", kInstanceKindHeap);
}

void GameHelpLayer::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

GameHelpLayer *GameHelpLayer::createInstance() {
	return new GameHelpLayer(0);
}

void GameHelpLayer::serializeFieldsCallback(GameHelpLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GameHelpLayer::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	persist->persistPointerDeque("mTextControls", &_helpTexts, false, "GameHelpText");
	persist->persistInstanceReference("mpAppearance", (void **)&_appearance, ClassInfo::findByName("AppearanceUtil"));
	persist->persistPointerDeque("mSpriteControls", &_pageSprites, false, "SpriteControl");
	persist->comment("member: type=%s, owner type=%s", "TextControl", "GameHelpLayer");
	persist->persistInstanceReference("mHelpConfig", (void **)&_helpScreenConfig, ClassInfo::findByName("ConfigFile"));
	persist->persistInstanceReference("mKeyTextConfig", (void **)&_keyboardConfig, ClassInfo::findByName("ConfigFile"));
	Persist::persistValue(persist, "mNumPages", &_numPages, &defaultZero);
	Persist::persistValue(persist, "mCurrPage", &_currentPage, &defaultZero);
	persist->comment("member: type=%s, owner type=%s", "Button", "GameHelpLayer");
	persist->comment("member: type=%s, owner type=%s", "Button", "GameHelpLayer");
	persist->comment("member: type=%s, owner type=%s", "Button", "GameHelpLayer");
	persist->persistInstanceReference("mShowCursor", (void **)&_forceShowCursor, ClassInfo::findByName("ForceShowCursor"));
}

int GameHelpLayer::onKeyDown(int key, int modifiers) {
	forwardKeyEvent(key, modifiers, &EventHandler::onKeyDown);

	UITranslator *translator = g_engine->getApp()->getInterfaceMgr()->getUITranslator();
	if (key == translator->getKeyBinding(9) || key == translator->getKeyBinding(10))
		return 1;

	if (key == Common::KEYCODE_ESCAPE) {
		closeHelp();
		return 1;
	}

	int page;

	if (key == Common::KEYCODE_RIGHT || key == Common::KEYCODE_DOWN) {
		page = _currentPage + 1;
		if (page >= _numPages)
			return 1;
	} else if (key == Common::KEYCODE_LEFT || key == Common::KEYCODE_UP) {
		if (_currentPage <= 0)
			return 1;

		page = _currentPage - 1;
	} else {
		return 0;
	}

	showPage(page);
	hide();
	setVisible(true);
	return 1;
}

void GameHelpLayer::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	_appearance->renderBox();
}

void GameHelpLayer::draw(int surface, const RectList *clip) {
	if (_visible) {
		_appearance->draw(surface, clip);
		ParentControl::draw(surface, clip);
	}
}

void GameHelpLayer::onNotifyTarget(int id) {
	if (id == 0 || id == 1) {
		showPage(id == 0 ? _currentPage + 1 : _currentPage - 1);
		hide();
		setVisible(true);
	} else if (id == 2) {
		closeHelp();
	}
}

void GameHelpLayer::closeHelp() {
	g_engine->getApp()->getLayerMgr()->popIfTopMode1(6);
}

void GameHelpLayer::onEnable(int time) {
	showPage(_currentPage);

	ForceShowCursor *created = new ForceShowCursor();

	delete _forceShowCursor;
	_forceShowCursor = created;
	_isActive = true;
}

void GameHelpLayer::onDisable(int time) {
	int32 centerX = g_engine->getScreenHeight() / 2;
	int32 centerY = g_engine->getScreenWidth() / 2;
	Rect rect(centerY - 1, centerX - 1, centerY + 1, centerX + 1);

	setRect(&rect);
	delete _forceShowCursor;
	_forceShowCursor = nullptr;
	_isActive = false;
}

void GameHelpLayer::showPage(int page) {
	_currentPage = page;

	Common::String pageNumber = Gk3Engine::toString(page + 1);

	_helpScreenConfig->setSection("");

	Point defaultSize(320, 240);
	Point size;

	_helpScreenConfig->getSize(&size.x, (Common::String("Size") + pageNumber).c_str(), &defaultSize.x);

	Point origin(_rect.left, _rect.top);
	Rect pageRect(&origin, &size);

	setRect(&pageRect);

	Point screenPosition((g_engine->getScreenWidth() - size.x) / 2, (g_engine->getScreenHeight() - size.y) / 2);

	setPosition(&screenPosition);

	Point zero(0, 0);
	Point buttonPosition;

	_helpScreenConfig->getPoint(&buttonPosition.x, (Common::String("ExitBtnPos") + pageNumber).c_str(), &zero.x);
	buttonPosition.x += _rect.left;
	buttonPosition.y += _rect.top;
	_exitButton.setPosition(&buttonPosition);

	if (page + 1 >= _numPages) {
		if (_nextButton.isVisible())
			_nextButton.hide();
	} else {
		_helpScreenConfig->getPoint(&buttonPosition.x, (Common::String("NextBtnPos") + pageNumber).c_str(), &zero.x);
		buttonPosition.x += _rect.left;
		buttonPosition.y += _rect.top;
		_nextButton.setPosition(&buttonPosition);

		if (!_nextButton.isVisible())
			_nextButton.setVisible(true);
	}

	if (page <= 0) {
		if (_prevButton.isVisible())
			_prevButton.hide();
	} else {
		_helpScreenConfig->getPoint(&buttonPosition.x, (Common::String("PrevBtnPos") + pageNumber).c_str(), &zero.x);
		buttonPosition.x += _rect.left;
		buttonPosition.y += _rect.top;
		_prevButton.setPosition(&buttonPosition);

		if (!_prevButton.isVisible())
			_prevButton.setVisible(true);
	}

	Font *keyFont = g_engine->getFontMgr()->getFont(_helpScreenConfig->getString("KeyFont", "f_arial_t12").c_str());
	Font *useFont = g_engine->getFontMgr()->getFont(_helpScreenConfig->getString("UseFont", "f_arial_t8").c_str());
	Font *titleFont = g_engine->getFontMgr()->getFont(_helpScreenConfig->getString("TitleFont", "f_arial_t12").c_str());

	_title.setText(_helpScreenConfig->getString((Common::String("Title") + pageNumber).c_str(), "Keyboard").c_str());

	Rect titleRect(_rect.left + 5, _rect.top + 5, _rect.right - 5, _rect.top + 5 + titleFont->getLineHeight() + titleFont->getLineExtra());

	_title.setRect(&titleRect);
	_title.setCentered(true, 1);

	Common::String sections = _helpScreenConfig->getString((Common::String("PageSections") + pageNumber).c_str(), "");

	for (uint32 i = 0; i < _helpTexts.size(); i++) {
		removeChild(_helpTexts[i]);
		delete _helpTexts[i];
	}

	_helpTexts.clear();

	for (uint32 i = 0; i < _pageSprites.size(); i++) {
		removeChild(_pageSprites[i]);
		delete _pageSprites[i];
	}

	_pageSprites.clear();

	Common::StringTokenizer tokenizer(sections, " ,\t\n");
	while (!tokenizer.empty()) {
		Common::String section = tokenizer.nextToken();

		_helpScreenConfig->setSection(section.c_str());

		Point position;
		Point defaultPosition(0, 0);

		_helpScreenConfig->getPoint(&position.x, "Pos", &defaultPosition.x);

		if (position.x == 0 && position.y == 0) {
			if (Gk3Engine::isDeveloperMode())
				warning("Must specify Pos in HelpScreen.txt, section %s.", section.c_str());

			break;
		}

		Common::String spriteName = _helpScreenConfig->getString("Sprite", "");
		if (!spriteName.empty()) {
			Point spritePosition(_rect.left + position.x, _rect.top + position.y);
			SpriteControl *sprite = new SpriteControl(&spritePosition, g_engine->getSprite(spriteName.c_str(), 0, 0));

			_pageSprites.push_back(sprite);
			sprite->setVisible(true);
			addChildLast(sprite, true);
			continue;
		}

		int32 width = _helpScreenConfig->getInt("Width", 0);
		if (!width) {
			if (Gk3Engine::isDeveloperMode())
				warning("Must specify Width in HelpScreen.txt, section %s.", section.c_str());

			break;
		}

		Common::String keyCodeName = _helpScreenConfig->getString("KeyCode", "");
		Common::String useText;
		Font *font;

		if (keyCodeName.empty()) {
			useText = _helpScreenConfig->getString("UseText", "");
			if (useText.empty()) {
				if (Gk3Engine::isDeveloperMode())
					warning("Must specify KeyCode or UseText in HelpScreen.txt, section %s.", section.c_str());

				break;
			}

			font = useFont;
		} else {
			int keyType = 0;

			Gk3Engine::stringToUIKeyType(keyCodeName.c_str(), &keyType);

			int virtualKey = UITranslator::keyCodeToVirtualKey(g_engine->getApp()->getInterfaceMgr()->getUITranslator()->getKeyBinding(keyType));
			if ((Common::isAlpha(virtualKey) && Common::isUpper(virtualKey)) || Common::isDigit(virtualKey)) {
				useText = Common::String::format("%c", virtualKey);
			} else {
				const char *keyName = Gk3Engine::keyCodeToName(virtualKey);
				if (keyName) {
					keyCodeName = keyName;
					useText = _keyboardConfig->getString(keyName, "");
				}
			}

			if (useText.empty()) {
				if (Gk3Engine::isDeveloperMode())
					warning("Must specify KeyCode or UseText in HelpScreen.txt, section %s.", section.c_str());

				break;
			}

			font = keyFont;
		}

		GameHelpText *text = new GameHelpText();
		Point textPosition(_rect.left + position.x, _rect.top + position.y);

		text->init(useText.c_str(), &textPosition, width, font);
		_helpTexts.push_back(text);
		text->setVisible(true);
		addChildLast(text, true);
	}
}

} // End of namespace Gk3
