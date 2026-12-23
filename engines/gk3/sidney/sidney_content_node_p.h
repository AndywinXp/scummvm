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

#ifndef GK3_SIDNEY_SIDNEY_CONTENT_NODE_P_H
#define GK3_SIDNEY_SIDNEY_CONTENT_NODE_P_H

#include "gk3/sidney/sidney_content_node.h"

namespace Gk3 {

class SidneyContentNodeP : public SidneyContentNode {
public:
	SidneyContentNodeP();
	explicit SidneyContentNodeP(int dynamicCtor);
	~SidneyContentNodeP() override;

	void draw(int surface, const RectList *clip) override;
	void setXY(int32 x, int32 y) override;
	void setWidth(int32 width) override;
	int32 getWidth() override;
	int32 getHeightForWidth(int32 width) override;
	int getNodeType() override;
	bool isInline() override;
	bool getLinkAt(int32 x, int32 y, Common::String &link) override;

	void setHeight(int32 height) { _height = height; }

	static void serializeFieldsCallback(SidneyContentNodeP *object, Persist *persist, int version);
	static SidneyContentNodeP *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	int32 _height;
	int32 _width;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_CONTENT_NODE_P_H
