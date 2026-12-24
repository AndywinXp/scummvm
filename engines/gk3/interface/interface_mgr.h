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

#ifndef GK3_INTERFACE_INTERFACE_MGR_H
#define GK3_INTERFACE_INTERFACE_MGR_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/base/notify_targets.h"
#include "gk3/game/std_deque.h"
#include "gk3/interface/layers.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class InterfaceEvent;
class ClassInfo;
class Control;
class Cursor;
class CursorSpec;
class EventHandler;
class Layer;
class Persist;
class Point;
class RectList;
class ReportScope;
class ToolTip;
class ToolTipSpec;
class UITranslator;

class InterfaceMgr {
public:
	typedef int (EventHandler::*PointEventFunction)(const Point *point);
	typedef int (EventHandler::*PointButtonsEventFunction)(const Point *point, int buttons);
	typedef int (EventHandler::*PointDeltaButtonsEventFunction)(const Point *point, const Point *delta, int buttons);
	typedef int (EventHandler::*KeyEventFunction)(int key, int modifiers);

	InterfaceMgr();
	explicit InterfaceMgr(int dynamicCtor);
	virtual ~InterfaceMgr();

	void init();
	int32 getTopLayerTime(int32 currentTime);
	void setMouseCapture(Control *control);
	void releaseMouseCapture();
	void releaseMouseCaptureIf(Control *control);
	void setKeyCapture(Control *control);
	void releaseKeyCapture();
	void releaseKeyCaptureIf(Control *control);
	bool isLayerOnStack(Layer *layer);
	void removeLayerFromStack(Layer *layer);
	void dumpLayerInfo(const ReportScope *parent);
	void dumpInputState(const ReportScope *parent);
	void restartCursorFade();
	void updateCursorAtMouse(bool force);
	void updateToolTipAtMouse();
	void invalidateCursorAndToolTip(Control *control);
	int onMouseMove(const Point *point);
	void dispatchEvent(const RefPtr<InterfaceEvent> &event);
	int pollKeys();
	void draw(int surface, const RectList *clip);
	int onMiddleClick(const Point *point, int buttons);
	void activateLayer(Layer *layer);
	void beginLayerChange(Layer *newLayer, Layer *oldLayer);
	void updateCursor(const Point *point, bool force);
	void updateToolTip(const Point *point);
	int onKeyDown(int key, int modifiers);
	int onLeftDown(const Point *point);
	int onMiddleDown(const Point *point);
	int onRightDown(const Point *point);
	int onChar(int key, int modifiers);
	int dispatchMouseEvent(const Point *point, PointEventFunction function);
	int dispatchMouseButtonEvent(const Point *point, int buttons, PointButtonsEventFunction function);
	int dispatchDragStart(const Point *point, const Point *delta, int buttons, PointDeltaButtonsEventFunction function);
	int dispatchMouseMoveWithButtons(const Point *point, const Point *delta, int buttons, PointDeltaButtonsEventFunction function);
	int dispatchKeyEvent(int key, int modifiers, KeyEventFunction function);

	static Layer *getTopOrPendingLayer();

	UITranslator *getUITranslator() const { return _uiTranslator; }
	Cursor *getCursor() const { return _cursor; }
	Layer *getGlobalLayer() const { return _globalLayer; }
	Layer *getPausingGlobalLayer() const { return _pausingGlobalLayer; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(InterfaceMgr *object, Persist *persist, int version);
	static InterfaceMgr *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	friend class Button;
	friend class ConsoleDisplay;
	friend class Control;
	friend class Cursor;
	friend class DialogueMgr;
	friend class HideCursor;
	friend class HookControl;
	friend class LayerMgr;
	friend class LayerPop;
	friend class LayerPush;
	friend class LockedDragUtil;
	friend class MoveResizeUtil;
	friend class ParentControl;
	friend class ReportIndicator;
	friend class Scene;
	friend class SidneyButton;
	friend class SidneyMenu;
	friend class SidneyMenuName;
	friend class SidneyStickyButton;
	friend class SingleLineEditBox;
	friend class SndTrack;
	friend class StageMgr;
	friend class WaitCursor;

	CursorSpec *_lastCursor;
	Cursor *_cursor;
	bool _cursorDirty;
	ToolTipSpec *_lastToolTip;
	ToolTip *_toolTip;
	bool _toolTipDirty;
	Layer *_globalLayer;
	Layer *_pausingGlobalLayer;
	Layer *_privateBottomLayer;
	StdDeque<LayerStackEntry> _layerStack;
	Layer *_pendingLayer;
	bool _activatePairPending;
	Control *_mouseCaptured;
	EventHandler *_keyCaptured;
	bool _updateOnLayerChange;
	UITranslator *_uiTranslator;
	int32 _mouseX;
	int32 _mouseY;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_INTERFACE_MGR_H
