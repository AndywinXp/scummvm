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

#include "video/quicktime/modern/icm.h"

#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

bool ImageCodec::isDescriptionEquivalent(ComponentInstance *instance, const SampleDescription &first, const SampleDescription &second) {
	return first.format == second.format && first.video.width == second.video.width && first.video.height == second.video.height &&
		first.video.depth == second.video.depth;
}

bool ImageCodec::canDo(int16 selector) const {
	switch (selector) {
	case kImageCodecGetCodecInfo:
	case kImageCodecPreDecompress:
	case kImageCodecBandDecompress:
	case kImageCodecBusy:
	case kImageCodecFlush:
	case kImageCodecIsImageDescriptionEquivalent:
		return true;
	default:
		return false;
	}
}

ComponentResult ImageCodec::dispatch(ComponentInstance *instance, int16 selector, void *params) {
	switch (selector) {
	case kImageCodecGetCodecInfo:
		return getCodecInfo(instance, *static_cast<CodecInfo *>(params));
	case kImageCodecPreDecompress: {
		const ImageCodecPreDecompressParams *block = static_cast<const ImageCodecPreDecompressParams *>(params);
		return preDecompress(instance, *block->frame, *block->wants);
	}
	case kImageCodecBandDecompress: {
		ImageCodecBandParams *block = static_cast<ImageCodecBandParams *>(params);
		return bandDecompress(instance, *block->frame, block->completion);
	}
	case kImageCodecHitTestDataWithFlags: {
		ImageCodecHitTestParams *block = static_cast<ImageCodecHitTestParams *>(params);
		return hitTestData(instance, block->x, block->y, block->flags, block->hit);
	}
	case kImageCodecBusy:
		return busy(instance);
	case kImageCodecFlush:
		return flush(instance);
	case kImageCodecIsImageDescriptionEquivalent: {
		ImageCodecEquivalentParams *block = static_cast<ImageCodecEquivalentParams *>(params);
		block->equivalent = isDescriptionEquivalent(instance, *block->first, *block->second);
		return kNoErr;
	}
	default:
		return kBadComponentSelector;
	}
}

} // End of namespace QuickTimeModern
