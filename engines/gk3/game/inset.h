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

#ifndef GK3_GAME_INSET_H
#define GK3_GAME_INSET_H

#include "gk3/game/std_deque.h"
#include "gk3/interface/parent_control.h"

namespace Gk3 {

class ClassInfo;
class InsetData;
class Persist;
class Plate;

class Inset : public ParentControl {
public:
	explicit Inset(InsetData *data);
	explicit Inset(int dynamicCtor);
	~Inset() override;

	void draw(int surface, const RectList *clip) override;

	virtual void open();
	virtual void close();
	virtual void preOpen();
	virtual void createPlates();
	virtual void createBackground();
	virtual void postOpen();
	virtual void preClose();
	virtual void destroyBackground();
	virtual void destroyPlates();
	virtual void postClose();

	Plate *findPlateByName(const char *name);

	static Inset *getCurrentInset();

	void serializeFields(Persist *persist, int version);
	static void serializeStatics(Persist *persist);
	static void serializeFieldsCallback(Inset *object, Persist *persist, int version);
	static Inset *createInstance();
	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();

private:
	StdDeque<Plate *> _plates;
	SpriteControl *_background;
	InsetData *_data;
};

} // End of namespace Gk3

#endif // GK3_GAME_INSET_H
