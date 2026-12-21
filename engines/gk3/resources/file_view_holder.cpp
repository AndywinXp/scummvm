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
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/file_view_holder.h"

namespace Gk3 {

int FileViewHolder::release() {
	int result = 0;

	if (_viewHandle) {
		result = g_engine->getFileMgr()->closeView(_viewHandle);
		_viewHandle = 0;
	}

	return result;
}

FileViewHolder FileViewHolder::createView(int fileHandle, int32 offset, int32 length) {
	int viewHandle = 0;
	g_engine->getFileMgr()->createView(&viewHandle, fileHandle, offset, length);
	_viewHandle = viewHandle;

	FileViewHolder result;
	result._viewHandle = viewHandle;
	return result;
}

int FileViewHolder::releaseUnchecked() {
	int result = g_engine->getFileMgr()->closeView(_viewHandle);
	_viewHandle = 0;
	return result;
}

} // End of namespace Gk3
