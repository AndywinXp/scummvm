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

#ifndef GK3_INTERFACE_MODAL_MESSAGE_LAYER_H
#define GK3_INTERFACE_MODAL_MESSAGE_LAYER_H

#include "common/array.h"
#include "common/str.h"

#include "gk3/base/notify_targets.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/specs.h"

namespace Gk3 {

class Button;
class ClassInfo;
class ForceShowCursor;
class GameHelpText;
class Persist;

class ModalMessageLayer : public Layer, public GNotifyTarget {
public:
	ModalMessageLayer();
	explicit ModalMessageLayer(int dynamicCtor);
	~ModalMessageLayer() override;

	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;
	void draw(int surface, const RectList *clip) override;
	void onEnable(int time) override;
	void onDisable(int time) override;
	void onNotifyTarget(int message) override;

	void setMessage(const Common::String &text);
	void setType(int type) { _type = type; }
	void setTarget(GNotifyTarget *target) { _target = target; }
	void buildLayout();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ModalMessageLayer *object, Persist *persist, int version);
	static ModalMessageLayer *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	ForceShowCursor *_showCursor;
	Common::Array<Button *> _buttons;
	AppearanceUtil _appearance;
	Common::String _textString;
	GameHelpText *_text;
	GNotifyTarget *_target;
	int _type;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_MODAL_MESSAGE_LAYER_H
