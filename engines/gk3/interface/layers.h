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

#ifndef GK3_INTERFACE_LAYERS_H
#define GK3_INTERFACE_LAYERS_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"
#include "gk3/engine/pause_cookie.h"
#include "gk3/graphics/auto_resources.h"
#include "gk3/interface/parent_control.h"
#include "gk3/ref_ptr.h"
#include "gk3/sound/sound.h"

namespace Gk3 {

class CaptionMgr;
class ClassInfo;
class HideCursor;
class InterfaceMgr;
class Persist;
class RectList;

class LayerBorder {
public:
	LayerBorder();
	virtual ~LayerBorder();

	void create(const char *name, const Rect *rect);
	void clear();
	void draw(int surface, const RectList *clip);
	bool persist(Persist *persist, const char *name);

private:
	friend class Layer;

	GAutoSprite _sprite;
	Rect _rect;
};

class Layer : public ParentControl {
public:
	Layer();
	explicit Layer(const Rect *rect);
	Layer(const Point *position, int sprite);
	explicit Layer(int dynamicCtor);
	~Layer() override;

	void enable() override;
	void disable() override;
	void dispatchEvent(const RefPtr<InterfaceEvent> &event) override;
	void onLayerActivated(Layer *layer, Layer *other) override;
	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;

	virtual void push(int mode);
	virtual void popIfTopMode1();
	virtual void popIfTopMode0();
	virtual bool isTop();
	virtual bool isOpen();
	virtual void captureBorders(int surface, const Rect *rect);
	virtual void drawBorders(int surface, const RectList *clip);

	int32 getTime();
	const Common::String &getLayerName() const { return _layerName; }
	void setLayerName(const char *name) { _layerName = name; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Layer *object, Persist *persist, int version);
	static Layer *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	int32 _timeDelay;
	int32 _savedTime;
	LayerBorder _left;
	LayerBorder _top;
	LayerBorder _right;
	LayerBorder _bottom;
	Common::String _layerName;

private:
	friend class InterfaceMgr;
	friend class ToolTip;
};

class PauseCookie : public GPauseCookie {
public:
	PauseCookie();
	explicit PauseCookie(int dynamicCtor);
	~PauseCookie() override;

	bool shouldPause(int soundHandle) override;

	static PauseCookie *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();
};

class LayerStackEntry {
public:
	LayerStackEntry();

	bool persist(Persist *persist, const char *name);

	Layer *layer;
	RefPtr<PauseCookie> pauseCookie;
	RefPtr<SoundTrackPauseCookie> sndPauseCookie;
	int saveAmbientSound;
};

class LayerTransition {
public:
	LayerTransition();
	virtual ~LayerTransition();

protected:
	InterfaceMgr *_interfaceMgr;
};

class LayerPush : public LayerTransition {
public:
	LayerPush(Layer *layer, int saveAmbientSound);
	~LayerPush() override;

	virtual void beginPush();
	virtual void pauseBelow();
	virtual void openLayer();
	virtual void finishPush();

private:
	int _state;
	Layer *_layer;
	Layer *_previousTop;
	LayerStackEntry _entry;
};

class LayerPop : public LayerTransition {
public:
	explicit LayerPop(bool resumeBelow);
	~LayerPop() override;

	virtual void beginPop();
	virtual void resumeBelow();
	virtual void finishPop();

private:
	bool _resumeBelow;
	int _state;
	Layer *_poppedLayer;
	Layer *_revealedLayer;
	LayerStackEntry _entry;
};

class LayerMgr {
public:
	enum {
		kLayerCount = 21
	};

	LayerMgr();
	explicit LayerMgr(int dynamicCtor);
	virtual ~LayerMgr();

	void push(int index, int mode);
	void popIfTopMode1(int index);
	void popIfTopMode0(int index);
	void popAboveMode1(int index);
	void popAboveMode0(int index);
	int indexOf(Layer *layer);
	int getTopLayerIndex();
	bool hasLayer(int index);
	bool isTop(int index);
	bool isOpen(int index);
	void destroySidneyMgr();
	void destroyTitleLayer();
	CaptionMgr *getCaptionMgr();
	bool hasCaptionMgr();
	Layer **getLayerSlot(int index, bool create);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(LayerMgr *object, Persist *persist, int version);
	static LayerMgr *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Layer *_layers[kLayerCount];
	CaptionMgr *_captionMgr;
	Layer *_invalidSlot;
};

class GameLayer : public Layer {
public:
	GameLayer();
	explicit GameLayer(int dynamicCtor);
	~GameLayer() override;

	int onKeyDown(int key, int modifiers) override;

	void setCenter(Control *center);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GameLayer *object, Persist *persist, int version);
	static GameLayer *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	Control *_center;
};

class PauseLayer : public Layer {
public:
	PauseLayer();
	explicit PauseLayer(int dynamicCtor);
	~PauseLayer() override;

	int onKeyDown(int key, int modifiers) override;
	void onEnable(int time) override;
	void onDisable(int time) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(PauseLayer *object, Persist *persist, int version);
	static PauseLayer *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	HideCursor *_hideCursor;
};

class PrivateBottomLayer : public Layer {
public:
	PrivateBottomLayer();
	explicit PrivateBottomLayer(int dynamicCtor);
	~PrivateBottomLayer() override;

	void draw(int surface, const RectList *clip) override;
	void drawBorders(int surface, const RectList *clip) override;

	virtual void onSlot61(int value);

	static PrivateBottomLayer *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_LAYERS_H
