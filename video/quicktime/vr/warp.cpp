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

#include "video/quicktime/vr/warp.h"

namespace QuickTimeVr {

namespace {

/** The place of an engine until its package writes it: it draws nothing. */
class UnwrittenWarp : public WarpEngine {
public:
	UnwrittenWarp(QuickTime::PanoramaWarp kind, QuickTime::Version version) : _kind(kind), _version(version) {}

	QuickTime::PanoramaWarp kind() const override { return _kind; }

	bool render(const PanoWarpPacket &packet, Graphics::ManagedSurface &destination, const Common::Rect &area) override {
		return false;
	}

	QuickTime::Version version() const { return _version; }

private:
	QuickTime::PanoramaWarp _kind;
	QuickTime::Version _version;
};

} // End of anonymous namespace

WarpEngine *createWarpEngine(QuickTime::PanoramaWarp kind, QuickTime::Version version) {
	if (kind != QuickTime::kWarpColumn && kind != QuickTime::kWarpQuad)
		return nullptr;

	return new UnwrittenWarp(kind, version);
}

} // End of namespace QuickTimeVr
