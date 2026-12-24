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

#ifndef GK3_BASE_NOTIFY_TARGETS_H
#define GK3_BASE_NOTIFY_TARGETS_H

#include "common/array.h"
#include "common/list.h"
#include "common/scummsys.h"

#include "gk3/base/ptr_containers.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class ClassInfo;
class InterfaceEvent;
class Layer;
class Persist;
class Point;
class Rect;
class Subject;

class BroadcastTarget {
public:
	BroadcastTarget();
	explicit BroadcastTarget(int dynamicCtor);
	virtual ~BroadcastTarget();

	virtual void enable();
	virtual void disable();
	virtual void dispatchEvent(const RefPtr<InterfaceEvent> &event);
	virtual void onEvent(int id);
	virtual void onEventType1(int id, int value, int tag);
	virtual void onEnable(int value);
	virtual void onDisable(int value);
	virtual void update(uint32 now);
	virtual void onEventType3(int kind, void *data);
	virtual void onEventType4(int kind, void *data);
	virtual void onLayerOpening(Layer *layer, Layer *other);
	virtual void onLayerActivated(Layer *layer, Layer *other);
	virtual void onLayerDeactivated(Layer *layer, Layer *other);
	virtual void onLayerClosed(Layer *layer, Layer *other);
	virtual void onGameProgressEvent(int value);
	virtual void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(BroadcastTarget *object, Persist *persist, int version);
	static ClassInfo *initClassInfo();

protected:
	bool _isActive;
};

class BroadcastTargetList : public SafePtrList {
public:
	explicit BroadcastTargetList(int32 growBy) : SafePtrList(growBy) {}
	~BroadcastTargetList() override;
};

class DevObserver {
public:
	DevObserver();
	~DevObserver();

	static DevObserver *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
};

class EventHandler : public BroadcastTarget {
public:
	EventHandler();
	explicit EventHandler(int dynamicCtor);
	~EventHandler() override;

	virtual int onLeftDown(const Point *point);
	virtual int onMiddleDown(const Point *point);
	virtual int onRightDown(const Point *point);
	virtual int onMouseMove(const Point *point);
	virtual int onLeftUp(const Point *point);
	virtual int onMiddleUp(const Point *point);
	virtual int onRightUp(const Point *point);
	virtual int pollKeys();
	virtual int onKeyDown(int key, int modifiers);
	virtual int onKeyUp(int key, int modifiers);
	virtual int onChar(int key, int modifiers);
	virtual int onLeftClick(const Point *point, int buttons);
	virtual int onRightClick(const Point *point, int buttons);
	virtual int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons);
	virtual int onDragBegin(const Point *point, const Point *delta, int buttons);
	virtual int onDrag(const Point *point, const Point *delta, int buttons);
	virtual int onDragEnd(const Point *point, int buttons);

	void unregisterRtti();
	static ClassInfo *initClassInfo();
};

class EventHandlerList : public SafePtrList {
public:
	explicit EventHandlerList(int32 growBy) : SafePtrList(growBy) {}
	~EventHandlerList() override;
};

class GNotifyTarget {
public:
	GNotifyTarget();
	explicit GNotifyTarget(int dynamicCtor);
	virtual ~GNotifyTarget();

	virtual void onNotifyTarget(int code) = 0;

	uint16 getSerial() const { return _serial; }
	int getHandle() const { return _handle; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(void *object, Persist *persist, int version);
	static ClassInfo *initClassInfo();

private:
	uint16 _serial;
	int _handle;
};

class GNotifyTargetList {
public:
	GNotifyTargetList();
	virtual ~GNotifyTargetList();

	int registerTarget(GNotifyTarget *target);
	void unregisterTarget(GNotifyTarget *target);
	bool isValidHandle(int handle) const;
	void deliver(int handle, int code);

	static GNotifyTargetList *getInstance();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(void *object, Persist *persist, int version);
	static ClassInfo *initClassInfo();
	static void registerGlobalInstance();
	static void unregisterGlobalInstance();

private:
	Common::Array<GNotifyTarget *> _slots;
	Common::Array<int32> _freeSlots;
};

class Multilink {
public:
	Multilink();
	explicit Multilink(int dynamicCtor);
	Multilink(const Multilink &other);
	virtual ~Multilink();

	virtual void link(Multilink *other);
	virtual void unlinkPeer(Multilink *other);
	virtual void onPeerDestroyed(Multilink *other);

	void removeLink(Multilink *other);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(void *object, Persist *persist, int version);
	static Multilink *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	Common::List<Multilink *> _links;
};

class Notify {
public:
	Notify();
	explicit Notify(int dynamicCtor);
	explicit Notify(Notify *source);
	explicit Notify(const Notify *source);
	Notify(const GNotifyTarget *target, int code);
	Notify(int target, int code);

	bool isValid() const;
	static bool isValid(const Notify *notify);
	void deliver() const;
	void postAndClear();
	void postAndAssign(const Notify *source);
	Notify *moveTo(Notify *destination);
	Notify *assignFrom(const Notify *source);

	static void send(const Notify *notify);

	int getTarget() const { return _target; }
	int getCode() const { return _code; }
	bool getAutoSend() const { return _autoSend; }
	void setTarget(int target) { _target = target; }
	void setCode(int code) { _code = code; }
	void setAutoSend(bool autoSend) { _autoSend = autoSend; }

	bool persistWithoutAutoSend(Persist *persist, const char *name);
	bool persistTargetAndCode(Persist *persist);
	bool persist(Persist *persist, const char *name);

private:
	int _target;
	int _code;
	bool _autoSend;
};

class Observer : public Multilink {
public:
	Observer();
	explicit Observer(int dynamicCtor);
	~Observer() override;

	virtual void addSubject(Subject *other);
	virtual void removeSubject(Subject *other);
	virtual void onSubjectUpdate(Subject *subject);
	virtual void onSubjectChanged(Subject *subject) = 0;
	virtual void onSubjectDestroyed(Subject *subject);

	void onPeerDestroyed(Multilink *other) override;

	Common::Array<Subject *> &getIgnoreChanges() { return _ignoreChanges; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(void *object, Persist *persist, int version);
	static ClassInfo *initClassInfo();
	static ClassInfo *initDevObserverClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Common::Array<Subject *> _ignoreChanges;
};

class Subject : public Multilink {
public:
	Subject();
	explicit Subject(int dynamicCtor);
	Subject(const Subject &other);
	~Subject() override;

	virtual void addObserver(Observer *other);
	virtual void removeObserver(Observer *other);
	virtual void notifyObservers();
	virtual void onPeerRemoved(Multilink *peer);

	void onPeerDestroyed(Multilink *other) override;

	void registerRttiInstance();
	static Subject *createInstance();
	static ClassInfo *initClassInfo();
	static ClassInfo *initDevSubjectClassInfo();
	static const char *getRegisteredName();
	static void *operator new(size_t size);
	static void operator delete(void *block);
};

} // End of namespace Gk3

#endif // GK3_BASE_NOTIFY_TARGETS_H
