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

// The parts of the wired actions that are not written yet. Each function below does nothing and
// answers that it is not implemented; the file is made of one section for each part, and the
// section goes when the part is written, with the same functions defined in the files of the part.

#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/wired.h"

namespace QuickTimeModern {

namespace {

// unimpErr of the original headers
const QuickTime::ComponentResult kNotImplemented = -4;

} // End of anonymous namespace


// ---------------------------------------------------------------------------------------------
// Engine, targets, movie actions and system actions
// ---------------------------------------------------------------------------------------------

WiredEngine::WiredEngine(ModernMovie &movie, WiredHost *host) : _movie(movie), _host(host) {
	registerWiredPackages(*this);
}

WiredEngine::~WiredEngine() {
}

QuickTime::ComponentResult WiredEngine::runActions(const WiredActionList &actions, const WiredTarget &target, const WiredEvent *event) {
	return kNotImplemented;
}

QuickTime::ComponentResult WiredEngine::runAction(WiredContext &context, const WiredActionList &actions, WiredAtom action) {
	return kNotImplemented;
}

QuickTime::ComponentResult WiredEngine::deliver(ModernTrack &track, int32 objectId, const WiredEvent &event) {
	return kNotImplemented;
}

WiredContext::WiredContext(WiredEngine &engine, const WiredEvent *event, const WiredTarget &target) : _engine(engine), _event(event), _target(target) {
}

QuickTime::ComponentResult WiredContext::resolveMovie(const WiredActionList &actions, WiredAtom atom, ModernMovie *&movie) {
	movie = nullptr;
	return kNotImplemented;
}

ModernTrack *WiredContext::resolveTrack(const WiredActionList &actions, WiredAtom atom, WiredAtom *targetAtom) {
	if (targetAtom)
		*targetAtom = 0;

	return nullptr;
}

int32 WiredContext::resolveObjectId(const WiredActionList &actions, WiredAtom atom, ModernTrack *track) {
	return 0;
}

StandardController &WiredContext::controller() {
	// Only the actions that need a controller get here, and the engine is not attached to a movie yet
	return *_engine.movie().controller();
}

void WiredContext::boxMayHaveChanged(const Common::Rect &before) {
}

void createWiredMovieActions(WiredEngine &engine) {
}

void createWiredSystemActions(WiredEngine &engine) {
}


// ---------------------------------------------------------------------------------------------
// Parameters, expressions and the operands of the general, date and movie groups
// ---------------------------------------------------------------------------------------------

void createWiredDateOperands(WiredEngine &engine) {
}

void createWiredMovieOperands(WiredEngine &engine) {
}


// ---------------------------------------------------------------------------------------------
// Track actions and track operands
// ---------------------------------------------------------------------------------------------

void createWiredTrackActions(WiredEngine &engine) {
}

void createWiredTrackOperands(WiredEngine &engine) {
}


// ---------------------------------------------------------------------------------------------
// Sprite actions, sprite track actions and sprite operands
// ---------------------------------------------------------------------------------------------

void createWiredSpriteActions(WiredEngine &engine) {
}

void createWiredSpriteTrackActions(WiredEngine &engine) {
}

void createWiredSpriteOperands(WiredEngine &engine) {
}


// ---------------------------------------------------------------------------------------------
// Music actions
// ---------------------------------------------------------------------------------------------

void createWiredMusicActions(WiredEngine &engine) {
}


// ---------------------------------------------------------------------------------------------
// Text actions and text operands
// ---------------------------------------------------------------------------------------------

void createWiredTextActions(WiredEngine &engine) {
}

void createWiredTextOperands(WiredEngine &engine) {
}


// ---------------------------------------------------------------------------------------------
// QuickTime VR actions and operands
// ---------------------------------------------------------------------------------------------

void createWiredVrActions(WiredEngine &engine) {
}

void createWiredVrOperands(WiredEngine &engine) {
}


// ---------------------------------------------------------------------------------------------
// Mouse and key events of the controller
// ---------------------------------------------------------------------------------------------

bool WiredEngine::sendPointEvent(const WiredEvent &event) {
	return false;
}

bool WiredEngine::sendKeyEvent(const WiredEvent &event) {
	return false;
}

} // End of namespace QuickTimeModern
