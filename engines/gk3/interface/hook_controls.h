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

#ifndef GK3_INTERFACE_HOOK_CONTROLS_H
#define GK3_INTERFACE_HOOK_CONTROLS_H

#include "common/scummsys.h"

#include "gk3/base/geometry_types.h"
#include "gk3/game/std_deque.h"
#include "gk3/graphics/surface_processors.h"
#include "gk3/interface/control.h"

namespace Gk3 {

class AnimSequence;
class ClassInfo;
class Layer;
class Persist;

class AnimatedControl : public Control {
public:
	explicit AnimatedControl(int dynamicCtor);
	~AnimatedControl() override;

	void update(uint32 now) override;
	void draw(int surface, const RectList *clip) override;

	virtual void setSequenceAt(const Point *position, AnimSequence *sequence);
	virtual bool isPixelOpaque(const Point *point);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AnimatedControl *object, Persist *persist, int version);
	static AnimatedControl *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	void applyFrameSize();

	AnimSequence *_sequence;
	BlitFx _blitFx;
	bool _useBlitFx;
	int32 _currentFrame;
	uint32 _nextUpdate;
};

class BackgroundControl : public Control {
public:
	explicit BackgroundControl(const Rect *rect);
	BackgroundControl(const BackgroundControl &other);
	explicit BackgroundControl(int dynamicCtor);
	~BackgroundControl() override;

	void releaseResources() override;
	void draw(int surface, const RectList *clip) override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;

	void setBackground(int image, const Point *offset, uint32 borderColor, int32 tileX, int32 tileY);
	void drawTiledArea(int surface, int32 left, int32 top, const Rect *area);
	void recalcTiling();
	bool calcAxisTiling(int32 tileSize, int32 span, int32 *tileCount, int32 *offset, int32 *start, int32 *end);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(BackgroundControl *object, Persist *persist, int version);
	static BackgroundControl *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

	friend class Menu;
	friend class MiniConsole;

protected:
	int _image;
	Point _offset;
	uint32 _borderColor;
	int32 _tileX;
	int32 _tileY;
	int32 _extraRight;
	int32 _extraBottom;
	int _calcImage;
	Point _calcOffset;
	int32 _calcTileX;
	int32 _calcTileY;
	Rect _tiledRect;
	Point _tileSize;
	Rect _leftBorder;
	Rect _topBorder;
	Rect _rightBorder;
	Rect _bottomBorder;
};

class ColorControl : public Control {
public:
	ColorControl(uint32 color, float darkness);
	ColorControl(const Rect *rect, uint32 color, float darkness);
	explicit ColorControl(int dynamicCtor);
	~ColorControl() override;

	void draw(int surface, const RectList *clip) override;

	virtual uint32 getColor();
	virtual float getDarkness();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ColorControl *object, Persist *persist, int version);
	static ColorControl *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	uint32 _color;
	float _darkness;

private:
	friend class CaptionMgr;
	friend class SidneyContentWindow;
};

class FakeControl : public Control {
public:
	FakeControl();
	explicit FakeControl(int dynamicCtor);
	~FakeControl() override;

	void setVisible(bool visible) override;
	void invalidate() override;

	static FakeControl *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);
};

class SpriteControl : public Control {
public:
	SpriteControl();
	explicit SpriteControl(const Rect *rect);
	SpriteControl(const Point *position, int sprite);
	SpriteControl(const SpriteControl &other);
	explicit SpriteControl(int dynamicCtor);
	~SpriteControl() override;

	void acquireResources() override;
	void releaseResources() override;
	void draw(int surface, const RectList *clip) override;

	virtual void setSprite(const Point *position, int sprite);
	virtual int getSpriteHandle() const;
	virtual bool isPixelOpaque(const Point *point);

	void clearSprite();
	bool isSpritePixelOpaque(const Point *point, int sprite);
	void setBlitFx(const BlitFx &fx) { _blitFx = fx; _useBlitFx = true; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SpriteControl *object, Persist *persist, int version);
	static SpriteControl *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	friend class DebugMgr;

protected:
	int _sprite;
	BlitFx _blitFx;
	bool _useBlitFx;
};

class HookControl : public SpriteControl {
public:
	explicit HookControl(const Rect *rect);
	explicit HookControl(int dynamicCtor);
	~HookControl() override;

	void dispatchEvent(const RefPtr<InterfaceEvent> &event) override;
	int onLeftDown(const Point *point) override;
	int onMiddleDown(const Point *point) override;
	int onRightDown(const Point *point) override;
	int onMouseMove(const Point *point) override;
	int onLeftUp(const Point *point) override;
	int onMiddleUp(const Point *point) override;
	int onRightUp(const Point *point) override;
	int pollKeys() override;
	int onKeyDown(int key, int modifiers) override;
	int onKeyUp(int key, int modifiers) override;
	int onChar(int key, int modifiers) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onRightClick(const Point *point, int buttons) override;
	int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	void releaseResources() override;
	Control *getControlAt(const Point *point) override;
	bool containsPoint(const Point *point) override;
	void invalidate() override;
	void draw(int surface, const RectList *clip) override;
	void moveTo(const Point *position) override;
	CursorSpec *getCursorAt(const Point *point) override;
	ToolTipSpec *getToolTipAt(const Point *point) override;

	void setHook(Control *hook, bool syncState);
	void clearHook();
	Control *getHook() const { return _hook; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(HookControl *object, Persist *persist, int version);
	static HookControl *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	Control *_hook;
};

class HandsOffControl : public HookControl {
public:
	HandsOffControl();
	explicit HandsOffControl(int dynamicCtor);
	~HandsOffControl() override;

	int onLeftDown(const Point *point) override;
	int onMiddleDown(const Point *point) override;
	int onRightDown(const Point *point) override;
	int onMouseMove(const Point *point) override;
	int onLeftUp(const Point *point) override;
	int onMiddleUp(const Point *point) override;
	int onRightUp(const Point *point) override;
	int pollKeys() override;
	int onKeyDown(int key, int modifiers) override;
	int onKeyUp(int key, int modifiers) override;
	int onChar(int key, int modifiers) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onRightClick(const Point *point, int buttons) override;
	int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	void invalidate() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(HandsOffControl *object, Persist *persist, int version);
	static HandsOffControl *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Layer *_owner;
};

class StackedHookControl : public HookControl {
public:
	explicit StackedHookControl(const Rect *rect);
	explicit StackedHookControl(int dynamicCtor);
	~StackedHookControl() override;

	void dispatchEvent(const RefPtr<InterfaceEvent> &event) override;

	void pushHook(Control *hook);
	void popHook();
	Control *getTopHook() const { return _hookStack.back(); }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(StackedHookControl *object, Persist *persist, int version);
	static StackedHookControl *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	void enableTop();
	void disableTop();

	friend class Camera;

	StdDeque<Control *> _hookStack;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_HOOK_CONTROLS_H
