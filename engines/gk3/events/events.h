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

#ifndef GK3_EVENTS_EVENTS_H
#define GK3_EVENTS_EVENTS_H

#include "common/scummsys.h"

#include "gk3/base/geometry_types.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class Layer;

class InterfaceEvent {
public:
	InterfaceEvent(int id, int category) : _id(id), _category(category) {}
	virtual ~InterfaceEvent();

	static RefPtr<InterfaceEvent> create(int id);

	int getId() const { return _id; }
	int getCategory() const { return _category; }

protected:
	int _id;
	int _category;
};

class CursorTimeEvent : public InterfaceEvent {
public:
	CursorTimeEvent(int id, int eventTime) : InterfaceEvent(id, 2), _time(eventTime) {}
	~CursorTimeEvent() override;

	static RefPtr<InterfaceEvent> create(int id, int eventTime);

	int getTime() const { return _time; }

private:
	int _time;
};

class GameProgressEvent : public InterfaceEvent {
public:
	explicit GameProgressEvent(int value) : InterfaceEvent(0x40C, 6), _value(value) {}
	~GameProgressEvent() override;

	static RefPtr<InterfaceEvent> create(int value);

	int getValue() const { return _value; }

private:
	int _value;
};

class LayerEvent : public InterfaceEvent {
public:
	LayerEvent(int id, Layer *layer, Layer *otherLayer) : InterfaceEvent(id, 5), _layer(layer), _otherLayer(otherLayer) {}
	~LayerEvent() override;

	static RefPtr<InterfaceEvent> makeOpeningEvent(Layer *layer, Layer *otherLayer);
	static RefPtr<InterfaceEvent> makeActivatedEvent(Layer *layer, Layer *otherLayer);
	static RefPtr<InterfaceEvent> makeDeactivatedEvent(Layer *layer, Layer *otherLayer);
	static RefPtr<InterfaceEvent> makeClosedEvent(Layer *layer, Layer *otherLayer);

	Layer *getLayer() const { return _layer; }
	Layer *getOtherLayer() const { return _otherLayer; }

private:
	Layer *_layer;
	Layer *_otherLayer;
};

class ScreenSizeChangedData {
public:
	ScreenSizeChangedData(int32 width, int32 height);

	Point size;
	Rect designRect;
	Rect screenRect;
};

class ScreenSizeChangedEvent : public InterfaceEvent {
public:
	ScreenSizeChangedEvent(int32 width, int32 height) : InterfaceEvent(1129, 7), _data(width, height) {}
	~ScreenSizeChangedEvent() override;

	static RefPtr<InterfaceEvent> create(int32 width, int32 height);

	const Point *getSize() const { return &_data.size; }
	const Rect *getDesignRect() const { return &_data.designRect; }
	const Rect *getScreenRect() const { return &_data.screenRect; }

private:
	ScreenSizeChangedData _data;
};

class SettingChangedEvent : public InterfaceEvent {
public:
	SettingChangedEvent(int kind, char value) : InterfaceEvent(1029, 3), _kind(kind), _tag(0), _charValue(value), _intValue(0) {}
	SettingChangedEvent(int kind, int tag, int value) : InterfaceEvent(1029, 3), _kind(kind), _tag(tag), _charValue(0), _intValue(value) {}
	~SettingChangedEvent() override;

	static RefPtr<InterfaceEvent> makeTag0(int kind, char value);
	static RefPtr<InterfaceEvent> makeTag1(int kind, int value);
	static RefPtr<InterfaceEvent> makeTag2(int kind, int value);

	int getKind() const { return _kind; }
	int getTag() const { return _tag; }
	void *getValuePointer() { return _tag == 0 ? static_cast<void *>(&_charValue) : static_cast<void *>(&_intValue); }

private:
	int _kind;
	int _tag;
	char _charValue;
	int _intValue;
};

class SettingRequestEvent : public InterfaceEvent {
public:
	SettingRequestEvent(int kind, char value) : InterfaceEvent(1030, 4), _kind(kind), _tag(0), _charValue(value), _intValue(0) {}
	SettingRequestEvent(int kind, int tag, int value) : InterfaceEvent(1030, 4), _kind(kind), _tag(tag), _charValue(0), _intValue(value) {}
	~SettingRequestEvent() override;

	static RefPtr<InterfaceEvent> makeTag0(int kind, char value);
	static RefPtr<InterfaceEvent> makeTag1(int kind, int value);
	static RefPtr<InterfaceEvent> makeTag2(int kind, int value);

	int getKind() const { return _kind; }
	int getTag() const { return _tag; }
	void *getValuePointer() { return _tag == 0 ? static_cast<void *>(&_charValue) : static_cast<void *>(&_intValue); }

private:
	int _kind;
	int _tag;
	char _charValue;
	int _intValue;
};

class ValueTagEvent : public InterfaceEvent {
public:
	ValueTagEvent(int id, int value, int tag) : InterfaceEvent(id, 1), _value(value), _tag(tag) {}
	~ValueTagEvent() override;

	int getValue() const { return _value; }
	int getTag() const { return _tag; }

private:
	int _value;
	int _tag;
};

} // End of namespace Gk3

#endif // GK3_EVENTS_EVENTS_H
