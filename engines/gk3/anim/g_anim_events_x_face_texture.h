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

#ifndef GK3_ANIM_G_ANIM_EVENTS_X_FACE_TEXTURE_H
#define GK3_ANIM_G_ANIM_EVENTS_X_FACE_TEXTURE_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/anim/g_anim_events_x_derived.h"
#include "gk3/graphics/blit_fx.h"

namespace Gk3 {

class GAnimEventsXFaceTexture : public GAnimEventsXDerived {
public:
	GAnimEventsXFaceTexture(int32 frame, int actorId, int componentId, int extraComponentMask, const char *textureName, const BlitFx *blitFx, bool hasBitmap);
	explicit GAnimEventsXFaceTexture(const GAnimEventsXFaceTexture *source);

	GAnimEventsX *clone(GAnim *anim) override;
	void execute(GAnim *anim) override;
	void preload() override;
	void acquire() override;
	void release() override;

	static GAnimEventsXFaceTexture *parse(int32 frame, char *text, bool isFaceTexture);
	static GAnimEventsXFaceTexture *parseFaceTex(int32 frame, char *text);
	static GAnimEventsXFaceTexture *parseUnfaceTex(int32 frame, char *text);
	static int faceComponentMask(char code);

	int getComponentId() const { return _componentId; }
	void setEnabled(bool enabled) { _enabled = enabled; }

private:
	bool _enabled;
	int _actorId;
	int _componentId;
	int _extraComponentMask;
	Common::String _textureName;
	BlitFx _blitFx;
	bool _hasBitmap;
};

} // End of namespace Gk3

#endif // GK3_ANIM_G_ANIM_EVENTS_X_FACE_TEXTURE_H
