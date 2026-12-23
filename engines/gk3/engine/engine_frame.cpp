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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/anim/anim_sequence.h"
#include "gk3/events/action_event.h"
#include "gk3/events/cursor_time_event.h"
#include "gk3/game/game_state.h"
#include "gk3/game/generics.h"
#include "gk3/game/scene.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursor.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/interface/cursor_spec.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

void Gk3Engine::invalidateScreen() {
	int count = getBufferCount();
	for (int i = 0; i < count; i++) {
		_dirtyRects[i].removeAll();
		_dirtyRects[i].add(&_screenRect);
	}

	if (_currentScene)
		_currentScene->invalidateViewport();
}

void Gk3Engine::sendEventToInterface(const RefPtr<ActionEvent> &event) {
	InterfaceMgr *interfaceMgr = getInterfaceMgr();
	if (interfaceMgr)
		interfaceMgr->dispatchEvent(event);
}

void Gk3Engine::renderFullFrame(int32 frameTime) {
	doFrame(frameTime, true, true);
}

void Gk3Engine::doFrame(int32 frameTime, bool gameFrame, bool presentFrame) {
	if (isDeveloperMode() && getDebugManagerFlag(25)) {
		if (_frameTraceLastFrameNumber != _frameCounter) {
			_frameTraceFrameIndex = 0;
			_frameTraceLastDiffMs = 0;
			_frameTraceStartTimeMs = getTime();
		}

		_frameTraceLastFrameNumber = _frameCounter + 1;

		int32 elapsed = getTime() - _frameTraceStartTimeMs;
		int32 index = _frameTraceFrameIndex++;

		warning("Frame %05d, Time %08d msec, Diff %08d msec", index, elapsed, elapsed - _frameTraceLastDiffMs);
		_frameTraceLastDiffMs = elapsed;
	}

	InterfaceMgr *interfaceMgr = _app->getInterfaceMgr();

	interfaceMgr->getCursor()->restartAutoWait();

	if (gameFrame)
		interfaceMgr->dispatchEvent(CursorTimeEvent::create(1028, frameTime));

	if (_app->getGameState()->isStateTwo())
		return;

	if (gameFrame)
		interfaceMgr->pollKeys();

	if (_skipFramesLeft > 0) {
		_lastSkipFrames = _skipFramesLeft;
		_skipFramesLeft--;
	} else {
		_skipFramesLeft = 0;

		if (_redrawFramesLeft > 0) {
			_redrawFramesLeft--;
			invalidateScreen();
		}

		if (_lastSkipFrames == 1 && _currentScene)
			updateAllModelLights();

		RectList *dirtyRects = &_dirtyRects[_currentBuffer];
		RectList *debugRects = &_debugRects[_currentBuffer];
		if (debugRects->getCount() != 0) {
			interfaceMgr->draw(_primarySprite, debugRects);
			debugRects->removeAll();
		}

		interfaceMgr->draw(_primarySprite, dirtyRects);

		if (dirtyRects->getCount() != 0) {
			if (isDeveloperMode() && getDebugManagerFlag(18)) {
				drawRectOutlines(_primarySprite, 0xFF00, dirtyRects);

				for (uint32 i = 0; i < dirtyRects->getCount(); i++) {
					const Rect &rect = dirtyRects->getRect(i);
					Rect top(rect.left, rect.top, rect.right, rect.top + 1);
					Rect bottom(rect.left, rect.bottom - 1, rect.right, rect.bottom);
					Rect left(rect.left, rect.top, rect.left + 1, rect.bottom);
					Rect right(rect.right - 1, rect.top, rect.right, rect.bottom);

					debugRects->add(&top);
					debugRects->add(&bottom);
					debugRects->add(&left);
					debugRects->add(&right);
				}
			}
		}

		dirtyRects->removeAll();

		if ((_engineFlags & 0x200000) != 0) {
			Rect statsRect = updateFpsDisplay();

			dirtyRects->add(&statsRect);
		}

		if (presentFrame) {
			flip();
			_previousBuffer = _currentBuffer;
			_currentBuffer++;
			if (_currentBuffer >= getBufferCount())
				_currentBuffer = 0;
		}

		if (_lastSkipFrames == 1) {
			_lastSkipFrames = 0;
			resumeTime();
			_soundMgr->setPauseNewSounds(false);
			_soundMgr->resumeAllSounds();
		}
	}

	if (!_app->getGameState()->isMovieState())
		unloadStaleAnims(2000);
}

void Gk3Engine::redrawWithWaitCursor(int color, int drawCursor) {
	AnimSequence *sequence = nullptr;
	Point position(0, 0);

	fillRects(color, nullptr, 0);

	if (drawCursor) {
		Point size;

		sequence = _app->getCursorMgr()->getSpec(CursorMgr::sWaitSpecName, 1)->_sequence;
		sequence->getCelSize(&size, 0);
		position = Point(_screenSize.x / 2 - size.x / 2, _screenSize.y / 2 - size.y / 2);
		sequence->draw(_primarySprite, &position, 0, 0, nullptr);
	}

	flip();
	fillRects(color, nullptr, 0);

	if (drawCursor)
		sequence->draw(_primarySprite, &position, 0, 0, nullptr);

	invalidateScreen();
}

void Gk3Engine::drawRectOutlines(int surface, uint32 color, const RectList *rects) {
	for (uint32 i = 0; i < rects->getCount(); i++)
		drawRectOutline(surface, color, &rects->getRect(i));
}

void Gk3Engine::drawFilledRect(int surface, uint32 penColor, uint32 brushColor, const Rect *rect) {
	fillSpriteRect(surface, brushColor, rect, nullptr);
	drawRectOutline(surface, penColor, rect);
}

void Gk3Engine::advanceGameTime(int32 milliseconds) {
	advanceTime(milliseconds);
	_app->getGenerics()->updateTimers(milliseconds);
	runFrame();
}

} // End of namespace Gk3
