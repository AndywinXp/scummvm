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

#ifndef GK3_INTERFACE_LAYER_MGR_H
#define GK3_INTERFACE_LAYER_MGR_H

#include "common/scummsys.h"

namespace Gk3 {

class CaptionMgr;
class ClassInfo;
class Layer;
class Persist;

class LayerMgr {
public:
	enum {
		kLayerCount = 21
	};

	LayerMgr();
	explicit LayerMgr(int dynamicCtor);
	virtual ~LayerMgr();

	void push(int index, int mode);
	void popIfTopMode1(int index);
	void popIfTopMode0(int index);
	void popAboveMode1(int index);
	void popAboveMode0(int index);
	int indexOf(Layer *layer);
	int getTopLayerIndex();
	bool hasLayer(int index);
	bool isTop(int index);
	bool isOpen(int index);
	void destroySidneyMgr();
	void destroyTitleLayer();
	CaptionMgr *getCaptionMgr();
	bool hasCaptionMgr();
	Layer **getLayerSlot(int index, bool create);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(LayerMgr *object, Persist *persist, int version);
	static LayerMgr *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	Layer *_layers[kLayerCount];
	CaptionMgr *_captionMgr;
	Layer *_invalidSlot;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_LAYER_MGR_H
