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

#ifndef GK3_INTERFACE_HOLD_BUTTON_H
#define GK3_INTERFACE_HOLD_BUTTON_H

#include "gk3/interface/button.h"

namespace Gk3 {

class HoldButton : public Button {
public:
	HoldButton();
	explicit HoldButton(int dynamicCtor);
	~HoldButton() override;

	int onLeftDown(const Point *point) override;
	int onLeftUp(const Point *point) override;
	void update(uint32 now) override;

	void setInitDelay(uint32 delay) { _initDelay = delay; }
	void setDelay(uint32 delay) { _delay = delay; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(HoldButton *object, Persist *persist, int version);
	static HoldButton *createInstance();
	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();

private:
	uint32 _lastUpdate;
	uint32 _initDelay;
	uint32 _delay;
	bool _running;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_HOLD_BUTTON_H
