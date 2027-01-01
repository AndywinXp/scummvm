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


// ---------------------------------------------------------------------------------------------
// Parameters, expressions and the operands of the general, date and movie groups
// ---------------------------------------------------------------------------------------------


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
