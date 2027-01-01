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

#include "video/quicktime/modern/wired.h"

namespace QuickTimeModern {

// The registry of the engine: which handler runs a range of action codes and which provider
// evaluates a range of operand codes.

void WiredEngine::registerActions(int32 firstCode, int32 lastCode, WiredActionHandler *handler) {
	ActionRange range;
	range.first = firstCode;
	range.last = lastCode;
	range.handler = handler;
	_actionRanges.push_back(range);
}

void WiredEngine::registerOperands(int32 firstCode, int32 lastCode, WiredOperandProvider *provider) {
	OperandRange range;
	range.first = firstCode;
	range.last = lastCode;
	range.provider = provider;
	_operandRanges.push_back(range);
}

void WiredEngine::adoptActionHandler(WiredActionHandler *handler) {
	_ownedHandlers.push_back(Common::SharedPtr<WiredActionHandler>(handler));
}

void WiredEngine::adoptOperandProvider(WiredOperandProvider *provider) {
	_ownedProviders.push_back(Common::SharedPtr<WiredOperandProvider>(provider));
}

WiredActionHandler *WiredEngine::findActionHandler(int32 code) const {
	// The last registration of a code is the one that counts
	for (uint i = _actionRanges.size(); i > 0; i--) {
		const ActionRange &range = _actionRanges[i - 1];
		if (code >= range.first && code <= range.last)
			return range.handler;
	}

	return nullptr;
}

WiredOperandProvider *WiredEngine::findOperandProvider(int32 code) const {
	for (uint i = _operandRanges.size(); i > 0; i--) {
		const OperandRange &range = _operandRanges[i - 1];
		if (code >= range.first && code <= range.last)
			return range.provider;
	}

	return nullptr;
}

// The factories of the packages, declared in wired.h, one for each group of codes. Each package has its
// own source file that defines its factories: they make the handlers and register them.
void registerWiredPackages(WiredEngine &engine) {
	createWiredMovieActions(engine);
	createWiredSystemActions(engine);
	createWiredTrackActions(engine);
	createWiredSpriteActions(engine);
	createWiredSpriteTrackActions(engine);
	createWiredMusicActions(engine);
	createWiredVrActions(engine);
	createWiredTextActions(engine);
	createWiredChildMovieActions(engine);

	createWiredGeneralOperands(engine);
	createWiredDateOperands(engine);
	createWiredMovieOperands(engine);
	createWiredTrackOperands(engine);
	createWiredSpriteOperands(engine);
	createWiredVrOperands(engine);
	createWiredTextOperands(engine);
}

} // End of namespace QuickTimeModern
