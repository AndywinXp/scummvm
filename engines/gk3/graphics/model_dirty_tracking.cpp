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

#include "gk3/gk3.h"
#include "gk3/base/rect_list.h"
#include "gk3/game/actor.h"
#include "gk3/game/model_object.h"
#include "gk3/graphics/g_model_x.h"
#include "gk3/graphics/model_dirty_collector.h"
#include "gk3/graphics/model_rect_recorder.h"
#include "gk3/graphics/viewport.h"

namespace Gk3 {

ModelDirtyCollector::ModelDirtyCollector(Viewport *viewport, RectList *clipRects, RectList *dirtyRects, bool incremental) : _viewport(viewport), _clipRects(clipRects), _dirtyRects(dirtyRects), _incremental(incremental) {
	_expiryFrame = g_engine->getFrameCounter() + g_engine->getBufferCount();
	_currentPage = g_engine->getCurrentBuffer();
	_otherPage = g_engine->getPreviousBuffer();
}

void ModelDirtyCollector::addModel(ModelObject *model) {
	addHandle(model->getHandle(), false);
}

void ModelDirtyCollector::addActor(Actor *actor) {
	actor->refreshFaceTexture();
	addHandle(actor->getHandle(), false);
}

void ModelDirtyCollector::addHandle(int handle, bool second) {
	if (!handle)
		return;

	if (!second)
		_handles.push_back(handle);

	GModelX *model = static_cast<GModelX *>(g_engine->getModel(handle));

	if (second) {
		if (_incremental && (model->getFlags() & 0x10) != 0 && _clipRects->intersects(model->getDirtyRect(_currentPage))) {
			_clipRects->add(model->getDirtyRect(_currentPage));
			_dirtyRects->add(model->getDirtyRect(_currentPage));
		}

		return;
	}

	if ((model->getDirtyFlags() & 2) != 0 || model->getMoveCountdown() != 0 || _viewport->getIncrementalRenderState() != 3)
		model->setDirtyUntilFrame(_expiryFrame);

	if (_incremental && g_engine->getFrameCounter() < model->getDirtyUntilFrame()) {
		_clipRects->add(model->getDirtyRect(_currentPage));
		_dirtyRects->add(model->getDirtyRect(_otherPage));
		_dirtyRects->add(model->getDirtyRect(_currentPage));
	}
}

void ModelDirtyCollector::finish() {
	for (uint32 i = 0; i < _handles.size(); i++)
		addHandle(_handles[i], true);
}

ModelRectRecorder::ModelRectRecorder(Viewport *viewport, RectList *clipRects, RectList *dirtyRects, bool incremental) : _viewport(viewport), _clipRects(clipRects), _dirtyRects(dirtyRects), _incremental(incremental) {
	g_engine->lockSoftwareBuffers();
	_expiryFrame = g_engine->getFrameCounter() + g_engine->getBufferCount();
	_currentPage = g_engine->getCurrentBuffer();
	g_engine->getViewport(&_viewportRect, nullptr, nullptr, nullptr);
}

void ModelRectRecorder::recordModel(ModelObject *model) {
	recordHandle(model->getHandle());
}

void ModelRectRecorder::recordHandle(int handle) {
	if (!handle)
		return;

	Rect outRect = Rect::zero;
	GModelX *model = static_cast<GModelX *>(g_engine->getModel(handle));
	if (model->isVisible()) {
		if (!_incremental || g_engine->getFrameCounter() < model->getDirtyUntilFrame() || _clipRects->intersects(model->getDirtyRect(_currentPage))) {
			g_engine->drawModels(&handle, 1, &outRect, 1);
			if (!outRect.intersect(&_viewportRect))
				outRect = Rect::zero;

			*model->getDirtyRect(_currentPage) = outRect;
			_dirtyRects->add(&outRect);
		}
	} else {
		*model->getDirtyRect(_currentPage) = Rect::zero;
	}
}

} // End of namespace Gk3
