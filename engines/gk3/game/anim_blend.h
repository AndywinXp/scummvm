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

#ifndef GK3_GAME_ANIM_BLEND_H
#define GK3_GAME_ANIM_BLEND_H

#include "common/scummsys.h"

#include "gk3/base/notify.h"
#include "gk3/game/anim_base.h"

namespace Gk3 {

class AnimBlendEntry;
class GModel;
class GModelAction;

class AnimBlend : public AnimBase {
public:
	explicit AnimBlend(const char *name);
	~AnimBlend() override;

	static AnimBlend *create(const char *name, bool loadNow);

	const char *getTypeName() override;
	void resume() override;

	void setModel(GModel *model);
	void lockEntries();
	void unlockEntries();
	float getYawChange(int8 part);
	float getPitchChange(int8 part);
	float getMaxYawChange();
	float getMaxPitchChange();
	void setTargetFrame(int32 frame, const Notify *notify);
	void resetBlend(const Notify *notify);
	void finishBlend();
	void advance(int32 elapsed);
	void visitEntriesNop();
	void applyFrame(int32 frame);

	int32 getCurrentFrame() const { return _currentFrame; }
	int32 getTargetFrame() const { return _targetFrame; }

private:
	void postAndSetNotify(const Notify *notify);

	GModel *_model;
	GModelAction *_action;
	int32 _elapsedMs;
	int32 _targetFrame;
	int32 _currentFrame;
	int32 _entryCount;
	AnimBlendEntry *_entries;
	Notify _pendingNotify;
};

} // End of namespace Gk3

#endif // GK3_GAME_ANIM_BLEND_H
