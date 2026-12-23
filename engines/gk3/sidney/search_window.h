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

#ifndef GK3_SIDNEY_SEARCH_WINDOW_H
#define GK3_SIDNEY_SEARCH_WINDOW_H

#include "common/array.h"
#include "common/str.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/text_control.h"
#include "gk3/sidney/search_dialog_entry.h"
#include "gk3/sidney/search_score_entry.h"
#include "gk3/sidney/sidney_button.h"
#include "gk3/sidney/sidney_content_window.h"
#include "gk3/sidney/sidney_control.h"
#include "gk3/sidney/sidney_search_edit_control.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class Persist;
class SidneySearchScreen;

class SearchWindow : public ParentControl, public GNotifyTarget {
public:
	SearchWindow();
	explicit SearchWindow(int dynamicCtor);
	~SearchWindow() override;

	void moveTo(const Point *position) override;
	void draw(int surface, const RectList *clip) override;
	int onKeyDown(int key, int modifiers) override;
	void onNotifyTarget(int code) override;

	void init();
	void loadDialogs();
	void loadScores();
	void goForward();
	void goBack();
	void setParent(SidneySearchScreen *screen);
	bool isAtNewestPage();
	bool isAtOldestPage();
	void navigateTo(Common::String page);
	void setStatusText(const Common::String &text);

	const Common::Array<Common::String> &getHistory() const { return _history; }
	SidneyContentWindow *getContentWindow() { return &_contentWindow; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SearchWindow *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static SearchWindow *createInstance();
	static ClassInfo *initClassInfo();

private:
	bool persistDialogs(Persist *persist, const char *name, int32 kind);
	bool persistScores(Persist *persist, const char *name, int32 kind);
	bool persistHistoryIterator(Persist *persist, const char *name);

	TextControl _statusText;
	SidneyControl _titleControl;
	SidneyContentWindow _contentWindow;
	SidneyControl _frameControl;
	SidneySearchEditControl _editControl;
	SidneyButton _forwardButton;
	SidneyButton _backButton;
	SidneyButton _searchButton;
	SidneyButton _resetButton;
	SidneySearchScreen *_parent;
	ConfigFile *_sidneyFile;
	Common::Array<SearchDialogEntry> _dialog;
	Common::Array<SearchScoreEntry> _scores;
	Common::Array<Common::String> _history;
	int32 _current;
	bool _historySet;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SEARCH_WINDOW_H
