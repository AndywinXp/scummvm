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

#ifndef GK3_INTERFACE_THUMBNAIL_H
#define GK3_INTERFACE_THUMBNAIL_H

#include "gk3/base/notify_targets.h"
#include "gk3/graphics/viewports.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class Thumbnail : public SpriteViewport {
public:
	Thumbnail(const Rect *rect, const Notify *notify);
	explicit Thumbnail(int dynamicCtor);
	~Thumbnail() override;

	void setVisible(bool visible) override;
	void onEnable(int time) override;
	int onLeftClick(const Point *point, int buttons) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Thumbnail *object, Persist *persist, int version);
	static Thumbnail *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	Notify _notify;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_THUMBNAIL_H
