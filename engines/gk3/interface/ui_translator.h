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

#ifndef GK3_INTERFACE_UI_TRANSLATOR_H
#define GK3_INTERFACE_UI_TRANSLATOR_H

#include "gk3/interface/parent_control.h"

namespace Gk3 {

class UITranslator : public ParentControl {
public:
	enum {
		kKeyBindingCount = 32
	};

	UITranslator();
	explicit UITranslator(int dynamicCtor);
	~UITranslator() override;

	int pollKeys() override;
	int onKeyDown(int key, int modifiers) override;
	int onChar(int key, int modifiers) override;

	void loadKeyBindings();
	void setKeyBinding(int index, int keyCode);
	int getKeyBinding(int index) const;

	static bool canQuickSave(int layerIndex);
	static bool canQuickLoad(int layerIndex);
	static int virtualKeyToKeyCode(int virtualKey);
	static int keyCodeToVirtualKey(int keyCode);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(UITranslator *object, Persist *persist, int version);
	static UITranslator *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	int _keys[kKeyBindingCount];
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_UI_TRANSLATOR_H
