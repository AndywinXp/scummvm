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
#include "common/tokenizer.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/base/notify.h"
#include "gk3/config/config_file.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/game/score_mgr.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"
#include "gk3/sidney/search_dialog_entry.h"
#include "gk3/sidney/search_score_entry.h"
#include "gk3/sidney/search_window.h"
#include "gk3/sidney/sidney_button_spec.h"
#include "gk3/sidney/sidney_main_screen.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/sidney_search_screen.h"

namespace Gk3 {

static const int32 kSearchHistoryLimit = 10;
static const int32 kSearchWindowWidth = 519;
static const int32 kSearchWindowHeight = 333;

SearchDialogEntry::SearchDialogEntry() : flag(0), lsrState(0), lsrStateMax(0), oneTime(false) {
}

bool SearchDialogEntry::persist(Persist *persist, const char *name) {
	const int defaultFlagIndex = -1;
	const int32 defaultZero = 0;
	const bool defaultFalse = false;

	persist->beginObject(name);

	bool result = persist->persistFlagName("flag", &flag, &defaultFlagIndex);

	if (!Persist::persistString(persist, "subject", &subject))
		result = false;

	if (!persist->serializeStringVector("mes", &mes, 3))
		result = false;

	if (!Persist::persistValue(persist, "lsrstate", &lsrState, &defaultZero))
		result = false;

	if (!Persist::persistValue(persist, "lsrstatemax", &lsrStateMax, &defaultZero))
		result = false;

	if (!persist->persistBoolDeque("fnots", &fnots, 3))
		result = false;

	if (!persistFlagVector(persist, "flags", &flags, 3))
		result = false;

	if (!Persist::persistBool(persist, "onetime", &oneTime, &defaultFalse))
		result = false;

	persist->endObject();
	return result;
}

bool SearchDialogEntry::persistFlagVector(Persist *persist, const char *name, Common::Array<int> *vector, int32 kind) {
	PersistScope scope(persist, name, kind);
	int32 count = (int32)vector->size();
	Common::String countKey = scope.getName() + "-count";
	bool result = Persist::persistInt(persist, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("SearchDialogEntry::persistFlagVector(): negative count %d", count);
		count = 0;
	}

	vector->resize(count);

	if (!persist->persistFlagRange(vector->begin(), vector->end(), &scope))
		result = false;

	return result;
}

SearchScoreEntry::SearchScoreEntry() : score(0), set(false) {
}

bool SearchScoreEntry::persist(Persist *persist, const char *name) {
	const int defaultScoreName = 0;
	const bool defaultFalse = false;

	persist->beginObject(name);

	bool result = Persist::persistString(persist, "subject", &subject);

	if (!persist->persistScoreName("score", &score, &defaultScoreName))
		result = false;

	if (!Persist::persistBool(persist, "set", &set, &defaultFalse))
		result = false;

	persist->endObject();
	return result;
}

SearchWindow::SearchWindow() : ParentControl(), GNotifyTarget(), _statusText(), _titleControl(), _contentWindow(), _frameControl(), _editControl(), _forwardButton(), _backButton(), _searchButton(), _resetButton(), _parent(nullptr), _sidneyFile(nullptr), _current(0), _historySet(false) {
	ClassInfo::registerObject("SearchWindow", this);

	if (!Gk3Engine::isDeveloperMode())
		ClassInfo::unregisterRange(&_statusText, sizeof(TextControl));

	addChildFirst(&_titleControl, true);
	addChildFirst(&_editControl, true);
	addChildFirst(&_frameControl, true);
	addChildFirst(&_forwardButton, true);
	addChildFirst(&_backButton, true);
	addChildFirst(&_searchButton, true);
	addChildFirst(&_resetButton, true);
	addChildFirst(&_contentWindow, true);

	if (Gk3Engine::isDeveloperMode())
		addChildFirst(&_statusText, true);
}

SearchWindow::SearchWindow(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _statusText(dynamicCtor), _titleControl(dynamicCtor), _contentWindow(dynamicCtor), _frameControl(dynamicCtor), _editControl(dynamicCtor), _forwardButton(dynamicCtor), _backButton(dynamicCtor), _searchButton(dynamicCtor), _resetButton(dynamicCtor), _parent(nullptr), _sidneyFile(nullptr), _current(0), _historySet(false) {
	ClassInfo::registerObject("SearchWindow", this);

	if (!Gk3Engine::isDeveloperMode())
		ClassInfo::unregisterRange(&_statusText, sizeof(TextControl));
}

SearchWindow::~SearchWindow() {
	ClassInfo::unregisterObject("SearchWindow", this);
}

ClassInfo *SearchWindow::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("SearchWindow", 3, 2120, 500, reinterpret_cast<CreateInstanceFunction>(&SearchWindow::createInstance), reinterpret_cast<PersistCallbackFunction>(&SearchWindow::serializeFieldsCallback), nullptr, 2, parents);
}

void *SearchWindow::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SearchWindow", kInstanceKindHeap);
}

SearchWindow *SearchWindow::createInstance() {
	return new SearchWindow(0);
}

void SearchWindow::serializeFieldsCallback(SearchWindow *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SearchWindow::serializeFields(Persist *persist, int version) {
	persist->comment("member: type=%s, owner type=%s", "SidneyControl", "SearchWindow");
	persist->comment("member: type=%s, owner type=%s", "SidneyContentWindow", "SearchWindow");
	persist->comment("member: type=%s, owner type=%s", "SidneyControl", "SearchWindow");
	persist->comment("member: type=%s, owner type=%s", "SidneySearchEditControl", "SearchWindow");
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "SearchWindow");
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "SearchWindow");
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "SearchWindow");
	persist->logMember(this, ClassInfo::findByName("SearchWindow"), &_resetButton, ClassInfo::findByName("SidneyButton"));
	persist->persistInstanceReference("mpParent", (void **)&_parent, ClassInfo::findByName("SidneySearchScreen"));
	persist->persistInstanceReference("mpSidneyFile", (void **)&_sidneyFile, ClassInfo::findByName("ConfigFile"));
	persistDialogs(persist, "mDialog", 1);
	persistScores(persist, "mScores", 1);
	persist->serializeStringVector("mHistory", &_history, 1);
	persistHistoryIterator(persist, "mCurrent");
	Persist::persistBool(persist, "mHistorySet", &_historySet);

	if (Gk3Engine::isDeveloperMode())
		persist->comment("member: type=%s, owner type=%s", "TextControl", "SearchWindow");
}

bool SearchWindow::persistDialogs(Persist *persist, const char *name, int32 kind) {
	PersistScope scope(persist, name, kind);
	int32 count = (int32)_dialog.size();
	Common::String countKey = scope.getName() + "-count";
	bool result = Persist::persistInt(persist, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("SearchWindow::persistDialogs(): negative count %d", count);
		count = 0;
	}

	_dialog.resize(count);

	if (!persist->persistSearchDialogEntryRange(_dialog.begin(), _dialog.end(), &scope))
		result = false;

	return result;
}

bool SearchWindow::persistScores(Persist *persist, const char *name, int32 kind) {
	PersistScope scope(persist, name, kind);
	int32 count = (int32)_scores.size();
	Common::String countKey = scope.getName() + "-count";
	bool result = Persist::persistInt(persist, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("SearchWindow::persistScores(): negative count %d", count);
		count = 0;
	}

	_scores.resize(count);

	if (!persist->persistSearchScoreEntryRange(_scores.begin(), _scores.end(), &scope))
		result = false;

	return result;
}

bool SearchWindow::persistHistoryIterator(Persist *persist, const char *name) {
	const int32 defaultZero = 0;
	int32 offset = _current;

	if (persist->isSaving())
		return Persist::persistValue(persist, name, &offset, &defaultZero);

	bool result = Persist::persistValue(persist, name, &offset, &defaultZero);

	if (offset < 0 || offset > (int32)_history.size()) {
		warning("SearchWindow::persistHistoryIterator(): offset %d for '%s' is outside the history", offset, name);
		offset = 0;
	}

	_current = offset;
	return result;
}

void SearchWindow::init() {
	Rect rect(0, 0, kSearchWindowWidth, kSearchWindowHeight);

	setRect(&rect);
	_sidneyFile = _parent->getSidneyText();
	rect = Rect(0, 0, kSearchWindowWidth, 48);
	_titleControl.setRect(&rect);
	_titleControl.setVisible(true);

	SidneyButtonSpec spec;
	GNotifyTarget *editTarget = static_cast<GNotifyTarget *>(&_editControl);

	spec.origin = Point(426, 17);
	spec.text = _sidneyFile->getString("Search", "");
	spec.center = true;
	spec.commandId = 1;
	_searchButton.init(&spec, editTarget);
	spec.origin = Point(14, 17);
	spec.text = _sidneyFile->getString("Reset", "");
	spec.center = true;
	spec.commandId = 2;
	_resetButton.init(&spec, editTarget);

	Font *font = g_engine->getFontMgr()->getFont("f_times");

	_editControl.setFont(font);
	_editControl.setCaretColor(0xC8C8C8);
	rect = Rect(0, 0, 320, 15);
	_editControl.setRect(&rect);

	Point editPosition(100, 17);

	_editControl.moveTo(&editPosition);
	_editControl.moveByFontSlack(10);
	_editControl.setVisible(true);
	rect = Rect(1, 48, 518, 302);
	_contentWindow.setup(&rect, this);
	rect = Rect(0, 302, kSearchWindowWidth, 330);
	_frameControl.setRect(&rect);
	_frameControl.setVisible(true);
	spec.origin = Point(63, 310);
	spec.text = _sidneyFile->getString("Back", "");
	spec.center = true;
	spec.commandId = 2;
	_backButton.init(&spec, static_cast<GNotifyTarget *>(this));
	spec.origin = Point(155, 310);
	spec.text = _sidneyFile->getString("Forward", "");
	spec.center = true;
	spec.commandId = 1;
	_forwardButton.init(&spec, static_cast<GNotifyTarget *>(this));

	if (Gk3Engine::isDeveloperMode()) {
		Point statusPosition(370, 310);

		_statusText.setPosition(&statusPosition);
		_statusText.setFont(g_engine->getFontMgr()->getFont("f_times_2"));
		_statusText.setText("");

		if (!_statusText.isVisible())
			_statusText.setVisible(true);
	}

	Point position((SidneyMgr::kAreaWidth - kSearchWindowWidth) / 2, (SidneyMgr::kAreaHeight - kSearchWindowHeight) / 2 + 15);

	moveTo(&position);
	loadDialogs();
	loadScores();
}

void SearchWindow::loadDialogs() {
	Common::Array<Common::String> sectionNames;
	ConfigFile config("sidneydialog.txt", "sidneydialog");

	if (!config.load(true))
		return;

	config.getSectionNames(&sectionNames);

	for (uint32 i = 0; i < sectionNames.size(); i++) {
		if (sectionNames[i].empty())
			continue;

		SearchDialogEntry entry;

		config.setSection(sectionNames[i].c_str());

		Common::String text = config.getString("ME", "");

		if (text.empty())
			continue;

		entry.subject = sectionNames[i];
		entry.subject.toLowercase();

		uint32 position = entry.subject.find(".html");

		if (position == Common::String::npos) {
			position = entry.subject.find(".htm");

			if (position != Common::String::npos)
				position += 4;
		} else {
			position += 5;
		}

		if (position != Common::String::npos && position < entry.subject.size())
			entry.subject.erase(position);

		Common::StringTokenizer messageTokenizer(text, ",");

		while (!messageTokenizer.empty())
			entry.mes.push_back(messageTokenizer.nextToken());

		text = config.getString("Flag", "");

		int flag;

		if (Gk3Engine::findFlagByName(text.c_str(), &flag))
			entry.flag = flag;
		else
			entry.flag = -1;

		entry.lsrStateMax = config.getInt("LSRMax", -2);
		entry.lsrState = config.getInt("LSR", -1);

		if (entry.lsrStateMax == -2)
			entry.lsrStateMax = entry.lsrState;

		entry.oneTime = config.getBool("Onetime", false);
		text = config.getString("Flags", "");

		Common::StringTokenizer flagTokenizer(text, ",");

		while (!flagTokenizer.empty()) {
			Common::String token = flagTokenizer.nextToken();
			int value = -1;
			bool negated = false;

			if (token[0] == '!') {
				Gk3Engine::findFlagByName(token.c_str() + 1, &value);
				negated = true;
			} else {
				Gk3Engine::findFlagByName(token.c_str(), &value);
			}

			entry.flags.push_back(value);
			entry.fnots.push_back(negated);
		}

		_dialog.push_back(entry);
	}
}

void SearchWindow::loadScores() {
	static const struct {
		const char *subject;
		int score;
	} kScores[] = {
		{ "vampire.html", 89 },
		{ "holygrail.html", 90 },
		{ "quaternity.html", 242 },
		{ "stmichael.html", 243 },
		{ "pythagoras.html", 244 },
		{ "asmodeus.html", 248 },
		{ "chessboard.html", 249 },
		{ "duality.html", 250 },
		{ "solomon.html", 275 },
		{ "stvincent.html", 280 },
		{ "templeentry.html", 281 },
		{ "templefloorplan.html", 282 },
		{ "soul.html", 284 },
		{ "hexagram.html", 285 },
		{ "seal.html", 286 }
	};

	for (int i = 0; i < ARRAYSIZE(kScores); i++) {
		SearchScoreEntry entry;

		entry.subject = kScores[i].subject;
		entry.score = kScores[i].score;
		entry.set = false;
		_scores.push_back(entry);
	}
}

void SearchWindow::goForward() {
	if (_current != 0) {
		_current--;
		_historySet = true;
		navigateTo(_history[_current]);
		_historySet = false;
	}
}

void SearchWindow::goBack() {
	if (_current != (int32)_history.size()) {
		_current++;

		if (_current == (int32)_history.size())
			_current--;

		_historySet = true;
		navigateTo(_history[_current]);
		_historySet = false;
	}
}

void SearchWindow::onNotifyTarget(int code) {
	if (code >= 10 && code <= 20) {
		int32 index = code - 10;

		if (index >= (int32)_history.size()) {
			warning("SearchWindow::onNotifyTarget(): history entry %d does not exist", index);
		} else {
			_historySet = true;
			navigateTo(_history[index]);
			_historySet = false;
		}
	}

	if (code == 1)
		goForward();
	else if (code == 2)
		goBack();
}

int SearchWindow::onKeyDown(int key, int modifiers) {
	if ((g_engine->getButtonAndModifierState(0) & 0x38) == 0x20) {
		int virtualKey = UITranslator::keyCodeToVirtualKey(key);

		if (virtualKey == 37) {
			goBack();
			return 1;
		}

		if (virtualKey == 39) {
			goForward();
			return 1;
		}
	}

	return forwardKeyEvent(key, modifiers, &EventHandler::onKeyDown);
}

void SearchWindow::setParent(SidneySearchScreen *screen) {
	_parent = screen;
	_editControl.setParents(screen, this);
}

void SearchWindow::moveTo(const Point *position) {
	ParentControl::moveTo(position);
	_contentWindow.layoutNodes();
}

void SearchWindow::draw(int surface, const RectList *clip) {
	if (isAtNewestPage()) {
		if (_forwardButton.getMode() != 4)
			_forwardButton.setActive(false);
	} else if (_forwardButton.getMode() == 4) {
		_forwardButton.setActive(true);
	}

	if (isAtOldestPage()) {
		if (_backButton.getMode() != 4)
			_backButton.setActive(false);
	} else if (_backButton.getMode() == 4) {
		_backButton.setActive(true);
	}

	ParentControl::draw(surface, clip);
}

bool SearchWindow::isAtNewestPage() {
	return _current == 0;
}

bool SearchWindow::isAtOldestPage() {
	if (_history.empty())
		return true;

	return _current + 1 == (int32)_history.size();
}

void SearchWindow::setStatusText(const Common::String &text) {
	_statusText.setText(text.c_str());
}

void SearchWindow::navigateTo(Common::String page) {
	App *app = g_engine->getApp();

	page.toLowercase();

	for (uint32 i = 0; i < _scores.size(); i++) {
		if (!_scores[i].set && _scores[i].subject == page) {
			app->getScoreMgr()->increaseScore(_scores[i].score);
			_scores[i].set = true;
		}
	}

	if (!_contentWindow.loadHtml(page))
		return;

	if (!_historySet) {
		if (_current != 0)
			_history.erase(_history.begin(), _history.begin() + _current);

		_history.insert_at(0, page);
		_current = 0;

		if ((int32)_history.size() > kSearchHistoryLimit)
			_history.pop_back();
	}

	_parent->updateHistoryMenu();

	int flag = -1;
	Common::String flagName = page;
	uint32 dot = flagName.find('.');

	if (dot != Common::String::npos)
		flagName.erase(dot);

	if (Gk3Engine::findFlagByName(flagName.c_str(), &flag))
		app->getFlagMgr()->setFlagTrue(flag);

	Common::Array<int> flagsToSet;

	page.toLowercase();

	for (uint32 i = 0; i < _dialog.size(); i++) {
		SearchDialogEntry &entry = _dialog[i];

		if (entry.subject != page)
			continue;

		if (entry.oneTime && app->getFlagMgr()->isFlagSet(entry.flag))
			continue;

		int hasLsr = 0;
		int lsrState = app->getFlagMgr()->getGlobalIntVar(8);

		app->getGenerics()->doesEgoHaveInvItem(&hasLsr, "LSR");

		if (!hasLsr)
			lsrState = -1;

		if (entry.lsrState != -1 && (lsrState < entry.lsrState || lsrState > entry.lsrStateMax))
			continue;

		bool conditionsMet = true;

		for (uint32 j = 0; j < entry.flags.size() && conditionsMet; j++) {
			bool isSet = app->getFlagMgr()->isFlagSet(entry.flags[j]);

			if (entry.fnots[j]) {
				if (isSet)
					conditionsMet = false;
			} else if (!isSet) {
				conditionsMet = false;
			}
		}

		if (!conditionsMet)
			continue;

		SidneyMgr *sidneyMgr = static_cast<SidneyMgr *>(*app->getLayerMgr()->getLayerSlot(16, true));
		Notify notify;
		bool hasNotify = false;

		if (entry.flag == 52 && app->getFlagMgr()->isFlagSet(114) && app->getFlagMgr()->getNounVerbCount(529, 41)) {
			SidneyMainScreen *mainScreen = static_cast<SidneyMainScreen *>(sidneyMgr->getScreen(0));

			if (mainScreen) {
				notify = Notify(static_cast<GNotifyTarget *>(mainScreen), 9999);
				hasNotify = true;
			} else {
				warning("SearchWindow::navigateTo(): the main screen does not exist");
			}
		}

		for (uint32 j = 0; j < entry.mes.size(); j++) {
			if (hasNotify && j == entry.mes.size() - 1)
				sidneyMgr->queueMsg(entry.mes[j].c_str(), &notify, 1, true, true);
			else
				sidneyMgr->queueMsg(entry.mes[j].c_str(), nullptr, 1, true, true);
		}

		if (entry.flag != -1)
			flagsToSet.push_back(entry.flag);
	}

	while (!flagsToSet.empty()) {
		app->getFlagMgr()->setFlagTrue(flagsToSet.back());
		flagsToSet.pop_back();
	}
}

} // End of namespace Gk3
