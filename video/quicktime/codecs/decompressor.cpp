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

#include "video/quicktime/codecs/codec_component.h"

namespace QuickTime {

bool DecompressorComponent::canDo(int16 selector) const {
	// The standard selectors and the four of the decompressor, as the original modules answer.
	return (selector >= -6 && selector <= 0) || (selector >= kSelectorPreDecompress && selector <= kSelectorBusy);
}

ComponentResult DecompressorComponent::dispatch(ComponentInstance *instance, int16 selector, void *params) {
	ComponentInstance *previous = _callInstance;
	_callInstance = instance;

	ComponentResult result = kBadComponentSelector;
	switch (selector) {
	case kSelectorGetCodecInfo:
		result = getCodecInfo(*static_cast<CodecInfo *>(params));
		break;
	case kSelectorPreDecompress: {
		PreDecompressParams *call = static_cast<PreDecompressParams *>(params);
		result = preDecompress(*call->request, *call->capabilities);
		break;
	}
	case kSelectorDecompressBand:
		result = decompressBand(*static_cast<const DecompressRequest *>(params));
		break;
	case kSelectorBusy:
		result = busy();
		break;
	default:
		break;
	}

	_callInstance = previous;
	return result;
}

ComponentResult callGetCodecInfo(ComponentManager &manager, ComponentInstance *instance, CodecInfo &info) {
	return manager.call(instance, kSelectorGetCodecInfo, &info);
}

ComponentResult callPreDecompress(ComponentManager &manager, ComponentInstance *instance, const DecompressRequest &request, CodecCapabilities &capabilities) {
	PreDecompressParams params;
	params.request = &request;
	params.capabilities = &capabilities;
	return manager.call(instance, kSelectorPreDecompress, &params);
}

ComponentResult callDecompressBand(ComponentManager &manager, ComponentInstance *instance, const DecompressRequest &request) {
	return manager.call(instance, kSelectorDecompressBand, const_cast<DecompressRequest *>(&request));
}

ComponentResult callBusy(ComponentManager &manager, ComponentInstance *instance) {
	return manager.call(instance, kSelectorBusy, 0);
}

} // End of namespace QuickTime
