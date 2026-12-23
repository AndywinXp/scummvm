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

#ifndef GK3_SIDNEY_SIDNEY_CONTENT_NODE_H
#define GK3_SIDNEY_SIDNEY_CONTENT_NODE_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/interface/control.h"

namespace Gk3 {

class SidneyContentNode : public Control {
public:
	SidneyContentNode();
	explicit SidneyContentNode(int dynamicCtor);
	~SidneyContentNode() override;

	void draw(int surface, const RectList *clip) override = 0;

	virtual void setXY(int32 x, int32 y);
	virtual void getXY(int32 *x, int32 *y);
	virtual void setWidth(int32 width) = 0;
	virtual int32 getWidth() = 0;
	virtual int32 getHeightForWidth(int32 width) = 0;
	virtual int getNodeType() = 0;
	virtual bool isInline() = 0;
	virtual bool getLinkAt(int32 x, int32 y, Common::String &link) = 0;

	static void serializeFieldsCallback(SidneyContentNode *object, Persist *persist, int version);
	static ClassInfo *initClassInfo();

protected:
	int32 _x;
	int32 _y;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_CONTENT_NODE_H
