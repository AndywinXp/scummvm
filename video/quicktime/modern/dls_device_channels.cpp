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

#include "video/quicktime/modern/dls_device.h"

#include "video/quicktime/modern/dls_device_channels.h"

namespace QuickTimeModern {

DLSChannelState::DLSChannelState() : rpnLSB(127), rpnMSB(127), bankSelectLSB(0), bankSelectMSB(0), program(0), coarseTuneLSB(0),
		coarseTuneMSB(64), sustainPedal(false), portamento(false), sostenuto(false), gain(1.0f), index(0), isDefault(true),
		referenceCount(0), pool(nullptr) {
	construct();
}

void DLSChannelState::construct() {
	volume = DLSWordController();
	pan = DLSWordController();
	modulation = DLSWordController();
	pitchBend = DLSWordController();
	expression = DLSWordController();
	channelPressure.value = 0;
	reverbSend.value = 0;
	chorusSend.value = 0;
	pitchBendRange = DLSWordController();
	fineTuning = DLSWordController();
	rpnLSB = 127;
	rpnMSB = 127;
	bankSelectLSB = 0;
	bankSelectMSB = 0;
	program = 0;
	sustainPedal = false;
	portamento = false;
	sostenuto = false;
	gain = 1.0f;
	index = 0;
	isDefault = true;
	referenceCount = 0;
	pool = nullptr;

	resetControllers();
}

void DLSChannelState::resetControllers() {
	volume.msb = 100;
	volume.lsb = 0;
	pan.msb = 64;
	pan.lsb = 0;
	modulation.msb = 0;
	modulation.lsb = 0;
	pitchBend.msb = 64;
	pitchBend.lsb = 0;
	expression.msb = 127;
	expression.lsb = 0;
	channelPressure.value = 0;
	reverbSend.value = 40;
	chorusSend.value = 0;
	rpnLSB = 127;
	rpnMSB = 127;

	DLSMusicDevice *device = pool ? pool->device() : nullptr;

	if (device && device->widePitchBendRange())
		pitchBendRange.msb = 12;
	else
		pitchBendRange.msb = 2;

	pitchBendRange.lsb = 0;
	fineTuning.msb = 0;
	fineTuning.lsb = 0;
	coarseTuneLSB = 0;
	coarseTuneMSB = 64;
	sustainPedal = false;
	isDefault = true;
	gain = 1.0f;
}

void DLSChannelState::setProgram(uint8 value) {
	int16 bankMSB = bankSelectMSB;
	int16 bank = (int16)(bankSelectLSB | (bankMSB << 7));

	program = value;

	DLSMusicDevice *device = pool ? pool->device() : nullptr;

	if (device) {
		device->setChannelProgram((uint32)index, value, bank);
		isDefault = false;
	}
}

void DLSChannelState::setBankSelectLSB(uint8 value) {
	if (index != 9 || value == 1) {
		isDefault = false;
		bankSelectLSB = value;
	}
}

void DLSChannelState::setBankSelectMSB(uint8 value) {
	if (index != 9) {
		isDefault = false;
		bankSelectMSB = value;
	}
}

void DLSChannelState::setVolumeMSB(uint8 value) {
	isDefault = false;
	volume.msb = value;
}

void DLSChannelState::setVolumeLSB(uint8 value) {
	isDefault = false;
	volume.lsb = value;
}

void DLSChannelState::setPanMSB(uint8 value) {
	isDefault = false;
	pan.msb = value;
}

void DLSChannelState::setPanLSB(uint8 value) {
	isDefault = false;
	pan.lsb = value;
}

void DLSChannelState::setModulationMSB(uint8 value) {
	isDefault = false;
	modulation.msb = value;
}

void DLSChannelState::setModulationLSB(uint8 value) {
	isDefault = false;
	modulation.lsb = value;
}

void DLSChannelState::setExpressionMSB(uint8 value) {
	isDefault = false;
	expression.msb = value;
}

void DLSChannelState::setExpressionLSB(uint8 value) {
	isDefault = false;
	expression.lsb = value;
}

void DLSChannelState::setChannelPressure(uint8 value) {
	isDefault = false;
	channelPressure.value = value;
}

void DLSChannelState::setPitchBend(uint8 lsb, uint8 msb) {
	isDefault = false;
	pitchBend.msb = msb;
	pitchBend.lsb = lsb;
}

void DLSChannelState::setReverbSend(uint8 value) {
	reverbSend.value = value;
}

void DLSChannelState::setRpnLSB(uint8 value) {
	isDefault = false;
	rpnLSB = value;
}

void DLSChannelState::setRpnMSB(uint8 value) {
	isDefault = false;
	rpnMSB = value;
}

void DLSChannelState::setDataEntryLSB(uint8 value) {
	int32 parameter = rpnLSB | (rpnMSB << 7);

	isDefault = false;

	if (parameter == 0)
		pitchBendRange.lsb = value;
	else if (parameter == 1)
		fineTuning.lsb = value;
	else if (parameter == 2)
		coarseTuneLSB = value;
}

void DLSChannelState::setDataEntryMSB(uint8 value) {
	int32 parameter = rpnLSB | (rpnMSB << 7);

	isDefault = false;

	if (parameter == 0)
		pitchBendRange.msb = value;
	else if (parameter == 1)
		fineTuning.msb = value;
	else if (parameter == 2)
		coarseTuneMSB = value;
}

DLSChannelPool::DLSChannelPool(DLSMusicDevice *owner) : _device(owner), _freeNodes(nullptr), _usedNodes(nullptr) {
	for (int i = 0; i < kStateCount; i++)
		_channels[i].construct();

	for (int i = 0; i < kStateCount; i++) {
		_nodes[i].channel = nullptr;
		_nodes[i].next = nullptr;
	}

	for (int i = 0; i < kStateCount; i++) {
		_channels[i].pool = this;
		_nodes[i].channel = &_channels[i];
	}

	for (int i = 0; i < kDirectCount; i++) {
		DLSChannelState *channel = _nodes[i].channel;

		channel->index = i;
		_direct[i] = channel;
		_nodes[i].next = _usedNodes;
		_usedNodes = &_nodes[i];
		channel->referenceCount++;
	}

	for (int i = kDirectCount; i < kStateCount; i++) {
		_nodes[i].next = _freeNodes;
		_freeNodes = &_nodes[i];
	}

	// The channel of the drums has the bank of the drums
	DLSChannelState *drums = channelState(9);

	if (drums) {
		drums->setBankSelectMSB(0);
		drums->setBankSelectLSB(1);
	}
}

// mode 0 counts the state in use, 1 gives it back, 2 only looks
DLSChannelState *DLSChannelPool::lookup(uint32 channel, int mode) {
	DLSChannelState *result = nullptr;

	if (channel < (uint32)kDirectCount) {
		result = _direct[channel];
	} else {
		Node *node = _usedNodes;
		Node *previous = nullptr;

		while (node) {
			DLSChannelState *candidate = node->channel;

			if (candidate && (uint32)candidate->index == channel)
				break;

			previous = node;
			node = node->next;
		}

		if (node) {
			DLSChannelState *state = node->channel;

			result = state;

			if (mode == 1) {
				int32 users = state->referenceCount - 1;

				state->referenceCount = users;

				if (users == 0) {
					// A state that was changed is made again; it forgets its pool, as the original does
					if (!state->isDefault)
						state->construct();

					Node *next = node->next;

					if (previous)
						previous->next = next;

					if (node == _usedNodes)
						_usedNodes = next;

					node->next = _freeNodes;
					_freeNodes = node;
				}
			}
		} else if (mode != 1) {
			Node *freeNode = _freeNodes;

			if (freeNode) {
				DLSChannelState *state = freeNode->channel;

				result = state;
				_freeNodes = freeNode->next;
				state->index = (int32)channel;
				freeNode->next = _usedNodes;
				_usedNodes = freeNode;
			}
		}
	}

	if (mode == 0 && result)
		result->referenceCount++;

	return result;
}

DLSChannelState *DLSChannelPool::channelState(uint32 channel) {
	return lookup(channel, 2);
}

DLSChannelState *DLSChannelPool::acquire(uint32 channel) {
	return lookup(channel, 0);
}

DLSChannelState *DLSChannelPool::release(uint32 channel) {
	return lookup(channel, 1);
}

} // End of namespace QuickTimeModern
