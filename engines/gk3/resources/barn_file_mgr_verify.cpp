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

#include "common/array.h"
#include "common/str.h"

#include "gk3/gk3.h"
#include "gk3/interface/counted_progress_screen.h"
#include "gk3/reg_exp.h"
#include "gk3/resources/barn_file_mgr.h"

namespace Gk3 {

bool BarnFileMgr::verifyAllResources() {
	CountedProgressScreen progress;
	Common::Array<Common::String> names;
	RegExp regExp(10);

	regExp.compile(".*");
	collectResourceNames(&names, &regExp);

	int32 size = (int32)names.size();
	int32 errors = 0;
	int32 nextReport = 0;

	for (int32 index = 0; index < size; index++) {
		if (index >= nextReport) {
			int32 percent = 100 * index / size;

			Gk3Engine::report(__FILE__, __LINE__, 3, 0, "%d%% (%d of %d files scanned)\n", percent, index, size);
			nextReport += size / 20;
			progress.setProgress((float)((double)percent * 0.0099999998));
		}

		int fileSlot = 0;
		int viewSlot = 0;
		int fileHandle = *open(&fileSlot, names[index].c_str(), 1);
		int viewHandle = 0;

		if (fileHandle) {
			if (getFileSize(fileHandle) <= 0) {
				Gk3Engine::report(__FILE__, __LINE__, 6, 0, "Inconceivable! A zero-length file '%s' found its way into the barn!\n", names[index].c_str());
				errors++;
			} else {
				viewHandle = *createView(&viewSlot, fileHandle, 0, -1);

				if (viewHandle) {
					touchViewPages(viewHandle, 0, 1);
				} else {
					Gk3Engine::report(__FILE__, __LINE__, 6, 0, "An error occurred while trying to map resource '%s'\n", names[index].c_str());
					errors++;
				}
			}
		} else {
			Gk3Engine::report(__FILE__, __LINE__, 6, 0, "An error occurred while trying to open resource '%s'\n", names[index].c_str());
			errors++;
		}

		if (viewHandle)
			closeView(viewHandle);

		if (fileHandle)
			close(fileHandle);
	}

	if (errors <= 0)
		Gk3Engine::reportRaw(__FILE__, __LINE__, 3, 0, "---\nNo errors found!\n", -1);
	else
		Gk3Engine::report(__FILE__, __LINE__, 6, 0, "---\nTotal errors found: %d\n", errors);

	return errors == 0;
}

} // End of namespace Gk3
