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

#ifndef GK3_INTERFACE_FADING_TEXT_CONTROL_H
#define GK3_INTERFACE_FADING_TEXT_CONTROL_H

#include "gk3/base/notify.h"
#include "gk3/graphics/blit_fx.h"
#include "gk3/interface/text_control.h"

namespace Gk3 {

class FadingTextControl : public TextControl {
public:
	FadingTextControl();
	explicit FadingTextControl(int dynamicCtor);
	~FadingTextControl() override;

	void update(uint32 now) override;
	void draw(int surface, const RectList *clip) override;

	void startFade(uint32 fadeTime, const Notify *notify);
	void stopFade();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(FadingTextControl *object, Persist *persist, int version);
	static FadingTextControl *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	BlitFx _blitFx;
	uint32 _fadeTime;
	uint32 _timeLeft;
	uint32 _lastUpdate;
	Notify _notify;
	uint32 _backColor;
	float _backOpacity;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_FADING_TEXT_CONTROL_H
