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

#ifndef GK3_INTERFACE_ALPHA_FADER_H
#define GK3_INTERFACE_ALPHA_FADER_H

#include "common/scummsys.h"

#include "gk3/graphics/blit_fx.h"

namespace Gk3 {

class ClassInfo;
class Control;
class Persist;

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

} // End of namespace Gk3

#endif // GK3_INTERFACE_ALPHA_FADER_H
