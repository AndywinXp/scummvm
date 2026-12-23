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
#include "gk3/base/rect_list.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/interface/scroll_bar.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/sidney/cow.h"
#include "gk3/sidney/search_window.h"
#include "gk3/sidney/sidney_content_node.h"
#include "gk3/sidney/sidney_content_window.h"
#include "gk3/sidney/yy_parse.h"

namespace Gk3 {

static const int32 kContentScrollBarWidth = 9;
static const int32 kContentScrollBarArrowStep = 15;

SidneyContentWindow::SidneyContentWindow() : ParentControl(), ScrollTarget(), _parser(nullptr), _scrollBar(nullptr), _pos(0), _drawWidth(0), _parent(nullptr), _textControl(), _backdrop(0, 1.0f) {
	createParser();
}

SidneyContentWindow::SidneyContentWindow(int dynamicCtor) : ParentControl(dynamicCtor), ScrollTarget(dynamicCtor), _parser(nullptr), _scrollBar(nullptr), _pos(0), _drawWidth(0), _parent(nullptr), _textControl(dynamicCtor), _backdrop(dynamicCtor) {
}

SidneyContentWindow::~SidneyContentWindow() {
	delete _scrollBar;
	delete _parser;
	g_engine->setSidneyContentParser(nullptr);

	while (!_nodes.empty()) {
		delete _nodes.back();
		_nodes.pop_back();
	}

	removeChild(&_backdrop);
}

SidneyContentWindow *SidneyContentWindow::createInstance() {
	return new SidneyContentWindow(0);
}

void SidneyContentWindow::serializeFieldsCallback(SidneyContentWindow *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyContentWindow::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	persist->persistInstanceReference("mpScrollBar", (void **)&_scrollBar, ClassInfo::findByName("ScrollBar"));
	Persist::persistValue(persist, "mPos", &_pos, &defaultZero);
	Persist::persistValue(persist, "mDrawWidth", &_drawWidth, &defaultZero);
	persist->persistPointerDeque("mNodes", &_nodes, false, "SidneyContentNode");
	persist->persistInstanceReference("mpParent", (void **)&_parent, ClassInfo::findByName("SearchWindow"));
	persist->comment("member: type=%s, owner type=%s", "TextControl", "SidneyContentWindow");
	persist->comment("member: type=%s, owner type=%s", "ColorControl", "SidneyContentWindow");

	if (!persist->isSaving())
		createParser();
}

void SidneyContentWindow::createParser() {
	_parser = new Cow();
	g_engine->setSidneyContentParser(_parser);
}

void SidneyContentWindow::setup(const Rect *rect, SearchWindow *parent) {
	setRect(rect);
	_parent = parent;

	ScrollBarSkin skin;

	skin.position = Point(rect->right - kContentScrollBarWidth, rect->top);
	skin.size = Point(kContentScrollBarWidth, rect->bottom - rect->top);
	skin.buttonSize = Point(kContentScrollBarWidth, kContentScrollBarWidth);

	for (int i = 0; i < 4; i++) {
		skin.upButtonSprites[i] = "s_slider_uparrow";
		skin.downButtonSprites[i] = "s_slider_dwnarrow";
	}

	skin.thumbColor = 0x808080;
	skin.backgroundSprite = nullptr;
	skin.maxPosition = 1;
	skin.viewArea = rect->bottom - rect->top;
	_scrollBar = new ScrollBar(&skin, static_cast<ScrollTarget *>(this));
	_scrollBar->setVisible(true);
	_scrollBar->setArrowScrollByValue(kContentScrollBarArrowStep);
	addChildFirst(_scrollBar, true);
	_drawWidth = rect->right - rect->left - kContentScrollBarWidth - 1;

	if (_backdrop._darkness != 0.5f) {
		_backdrop._darkness = 0.5f;
		_backdrop.refresh();
	}

	if (_backdrop._color != 0) {
		_backdrop._color = 0;
		_backdrop.refresh();
	}

	addChildLast(&_backdrop, true);
	updateBackdrop("sidneysearchdefaultback");
}

void SidneyContentWindow::updateBackdrop(const char *spriteName) {
	Rect rect = _rect;

	_backdrop.setRect(&rect);

	if (!_backdrop.isVisible())
		_backdrop.setVisible(true);
}

void SidneyContentWindow::onScroll(int position) {
	_pos = position;
	layoutNodes();
}

int SidneyContentWindow::onLeftClick(const Point *point, int buttons) {
	Common::String link;
	int32 x = point->x;
	int32 y = point->y;

	if (forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick))
		return 1;

	bool found = false;

	for (uint32 i = 0; i < _nodes.size() && !found; i++) {
		SidneyContentNode *node = _nodes[i];
		int32 nodeX;
		int32 nodeY;

		node->getXY(&nodeX, &nodeY);

		int32 right = nodeX + node->getWidth();
		int32 bottom = nodeY + node->getHeightForWidth(0);

		if (x >= nodeX && x <= right && y >= nodeY && y <= bottom && node->getLinkAt(x, y, link)) {
			if (_parent)
				_parent->navigateTo(link);

			found = true;
		}
	}

	return found;
}

int SidneyContentWindow::onMouseMove(const Point *point) {
	Common::String link;
	int32 x = point->x;
	int32 y = point->y;

	if (!forwardPointEvent(point, &EventHandler::onMouseMove)) {
		CursorSpec *cursor = nullptr;
		bool found = false;

		for (uint32 i = 0; i < _nodes.size() && !found; i++) {
			SidneyContentNode *node = _nodes[i];
			int32 nodeX;
			int32 nodeY;

			node->getXY(&nodeX, &nodeY);

			int32 right = nodeX + node->getWidth();
			int32 bottom = nodeY + node->getHeightForWidth(0);

			if (x >= nodeX && x <= right && y >= nodeY && y <= bottom && node->getLinkAt(x, y, link)) {
				cursor = g_engine->getApp()->getCursorMgr()->getSpec("c_zoom", 0);
				found = true;
			}
		}

		if (!found) {
			cursor = g_engine->getApp()->getCursorMgr()->getSpec("c_point", 0);
			link = "";
		}

		setCursor(cursor);

		if (Gk3Engine::isDeveloperMode()) {
			if (_parent)
				_parent->setStatusText(link);
			else
				warning("SidneyContentWindow::onMouseMove(): the window has no parent");
		}
	}

	return 1;
}

void SidneyContentWindow::setNodes(StdDeque<SidneyContentNode *> *nodes) {
	while (!_nodes.empty()) {
		delete _nodes.back();
		_nodes.pop_back();
	}

	_nodes = *nodes;

	for (uint32 i = 0; i < _nodes.size(); i++)
		_nodes[i]->setWidth(_drawWidth);

	_scrollBar->setThumbPosition(1, true);
	layoutNodes();
}

void SidneyContentWindow::layoutNodes() {
	Rect rect = _rect;
	int32 width = rect.right - rect.left;
	int32 currentX = 0;
	int32 rowTop = 0;
	int32 bottom = 0;

	for (uint32 i = 0; i < _nodes.size(); i++) {
		SidneyContentNode *node = _nodes[i];

		if (node->isInline()) {
			if (node->getWidth() > width - currentX) {
				int32 top = rect.top - _pos;

				currentX = 0;
				rowTop = bottom;
				node->setXY(rect.left, bottom + top);
			} else {
				node->setXY(currentX + rect.left, rowTop + rect.top - _pos);
			}

			currentX += node->getWidth() + 1;

			int32 nodeBottom = rowTop + node->getHeightForWidth(0);

			if (bottom < nodeBottom)
				bottom = nodeBottom;
		}
	}

	int32 maxPosition = rect.top - rect.bottom + bottom + 1;

	if (maxPosition < 0)
		maxPosition = 0;

	if (_scrollBar)
		_scrollBar->setMaxPosition(maxPosition);

	invalidate();
}

void SidneyContentWindow::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	ParentControl::draw(surface, clip);

	Rect bounds = _rect;
	RectList clipped;

	if (clip->clip(&bounds, &clipped)) {
		for (uint32 i = 0; i < _nodes.size(); i++)
			_nodes[i]->draw(surface, &clipped);
	}
}

void SidneyContentWindow::clear() {
	while (!_nodes.empty()) {
		delete _nodes.back();
		_nodes.pop_back();
	}

	layoutNodes();

	if (_visible)
		hide();

	_scrollBar->setThumbPosition(0, true);
}

bool SidneyContentWindow::loadHtml(const Common::String &name) {
	int fileHandle = 0;
	bool result = false;

	g_engine->getFileMgr()->open(&fileHandle, name.c_str(), 1);
	_parser->yyReset();
	_parser->setInputHandle(fileHandle);

	if (!fileHandle) {
		warning("SidneyContentWindow::loadHtml(): unable to open '%s'", name.c_str());
		return false;
	}

	YyParse parse(g_engine->getFileMgr()->getFileSize(fileHandle));

	if (!parse.yyParse(_parser)) {
		setNodes(_parser->finishNodes());

		if (!_visible)
			setVisible(true);

		_parser->reset();
		_parser->yyReset();
		result = true;
	}

	g_engine->getFileMgr()->close(fileHandle);
	return result;
}

} // End of namespace Gk3
