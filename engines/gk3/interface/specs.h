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

#ifndef GK3_INTERFACE_SPECS_H
#define GK3_INTERFACE_SPECS_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"
#include "gk3/graphics/auto_resources.h"
#include "gk3/graphics/surface_processors.h"

namespace Gk3 {

class ClassInfo;
class Control;
class CursorSpec;
class Font;
class HideCursor;
class Persist;
class RectList;

class AlphaFader {
public:
	AlphaFader();
	explicit AlphaFader(int dynamicCtor);
	virtual ~AlphaFader();

	void setControl(Control *control);
	void setParams(const BlitFx *blitFx, int32 hideTime, int32 showTime);
	void update(uint32 now);
	void show(bool immediate);
	void hide(bool immediate);
	void finish();
	void setOpacity(float opacity);

	const BlitFx *getBlitFx() const { return &_blitFx; }
	uint32 getState() const { return _state; }
	void setUseSystemTime(bool useSystemTime) { _useSystemTime = useSystemTime; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AlphaFader *object, Persist *persist, int version);
	static AlphaFader *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Control *_control;
	bool _useSystemTime;
	float _maxOpacity;
	float _minOpacity;
	uint32 _hideTime;
	uint32 _showTime;
	uint32 _state;
	BlitFx _blitFx;
	uint32 _startTime;
};

class AppearanceUtil {
public:
	AppearanceUtil();
	explicit AppearanceUtil(int dynamicCtor);
	virtual ~AppearanceUtil();

	void setControl(Control *control);
	void setBorderSprites(const char *upperLeft, const char *lowerRight, const char *lowerLeft, const char *upperRight, const char *vertical, const char *horizontal);
	void setBackground(uint32 color, float opacity);
	void renderBox();
	void draw(int surface, const RectList *clip);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AppearanceUtil *object, Persist *persist, int version);
	static AppearanceUtil *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Control *_control;
	int _upperLeftCorner;
	int _lowerRightCorner;
	int _lowerLeftCorner;
	int _upperRightCorner;
	int _verticalBorder;
	int _horizontalBorder;
	int _tileBackground;
	uint32 _colorBackground;
	float _opacity;
	GAutoSprite _cachedSurface;
};

class LockedDragUtil {
public:
	LockedDragUtil();
	explicit LockedDragUtil(int dynamicCtor);
	virtual ~LockedDragUtil();

	bool hasCapture();
	void onCaptureLost(int id);
	void recenterMouse(int unused);
	void start();
	void stop(bool force);

	void setControl(Control *control) { _control = control; }
	void setUseMouseSmoothing(bool use) { _useMouseSmoothing = use; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(LockedDragUtil *object, Persist *persist, int version);
	static LockedDragUtil *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	Control *_control;
	bool _useMouseSmoothing;
	HideCursor *_hideCursor;
	bool _oldMouseSmoothing;
};

class MoveResizeUtil {
public:
	MoveResizeUtil(uint32 modes, uint32 options);
	explicit MoveResizeUtil(int dynamicCtor);
	virtual ~MoveResizeUtil();

	void setModes(uint32 modes);
	void setOptions(uint32 options);
	void setControl(Control *control) { _control = control; }
	void setConstrainRect(const Rect *rect);
	void constrainMove(Rect *rect);
	void getConstrainedRect(Rect *result, const Rect *rect);
	void onCaptureLost(int id);
	int startResize(const Point *point);
	int startMove(const Point *point, const Point *startPoint, int buttons);
	int updateDrag(const Point *point, const Point *delta, int buttons);
	int onMouseUp(const Point *point, int buttons);
	CursorSpec *getCursorAt(const Point *point);
	int getDragZone(const Point *point, bool ignoreModes);
	void endDrag();
	void applyConstraints(int zone, Rect *rect);
	void drawStats(int surface, const RectList *clip);

	static bool isCornerZone(int zone);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(MoveResizeUtil *object, Persist *persist, int version);
	static MoveResizeUtil *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Control *_control;
	uint32 _modes;
	uint32 _options;
	Rect _constrainRect;
	Rect _borderRect;
	Point _minSize;
	Point _maxSize;
	CursorSpec *_verticalResizeCursor;
	CursorSpec *_horizontalResizeCursor;
	CursorSpec *_diagonal1ResizeCursor;
	CursorSpec *_diagonal2ResizeCursor;
	CursorSpec *_moveCursor;
	Font *_statsFont;
	uint32 _statsBackground;
	Point _dragOffset;
	uint32 _currentDrag;
};

class SpecBase {
public:
	SpecBase();

	bool nameEquals(const SpecBase *other) const;
	Common::String toString(const char *prefix) const;
	bool persist(Persist *persist, const char *label);
	bool persistFields(Persist *persist);

	Common::String name;
	Common::String alpha;
	int noun;
	int verb;
	int type;
};

class HotSpotSpec : public SpecBase {
public:
	HotSpotSpec();

	bool operator==(const HotSpotSpec &other) const;

	Common::String toString() const;
	bool persist(Persist *persist, const char *label);
	bool persistFields(Persist *persist);

	bool disabled;
	Rect rect;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_SPECS_H
