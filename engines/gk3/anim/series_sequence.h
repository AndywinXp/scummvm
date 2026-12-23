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

#ifndef GK3_ANIM_SERIES_SEQUENCE_H
#define GK3_ANIM_SERIES_SEQUENCE_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/anim/anim_sequence.h"

namespace Gk3 {

class SeriesSequence : public AnimSequence {
public:
	SeriesSequence(const SeriesSequence &other);
	explicit SeriesSequence(ConfigFile *config);
	explicit SeriesSequence(uint32 dynamicCtor);
	~SeriesSequence() override;

	void lock() override;
	void unlock() override;
	int32 getFrameCount() override;
	Point *getCelSize(Point *out, int32 frame) override;
	void draw(int surface, const Point *origin, const RectList *clip, int32 frame, const BlitFx *fx) override;
	bool hitTest(const Point *point, int32 frame) override;
	AnimSequence *clone() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SeriesSequence *object, Persist *persist, int version);
	static SeriesSequence *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	Common::Array<int> _sprites;
};

} // End of namespace Gk3

#endif // GK3_ANIM_SERIES_SEQUENCE_H
