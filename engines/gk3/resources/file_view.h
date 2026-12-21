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

#ifndef GK3_RESOURCES_FILE_VIEW_H
#define GK3_RESOURCES_FILE_VIEW_H

#include "common/scummsys.h"

#include "gk3/ref_counted.h"

namespace Gk3 {

class DataSource;

class FileView : public Releasable {
public:
	FileView();
	~FileView() override;

	bool releaseAll() override;

	void setWritable();
	void connect(DataSource *dataSource, int offset, int size);
	void connectRangeOrWhole(DataSource *dataSource, int offset, int size);
	void connectWhole(DataSource *dataSource);
	void attachSource(DataSource *dataSource);
	void connectCopy(const FileView *other);
	void disconnect();
	bool map();
	bool unmap();
	bool isMappedOrEmpty() const;
	void touchPages(int offset, int count);
	byte *getPointer();
	const byte *getPointer() const;

	int getUseCount() const { return _useCount; }
	int addUseCount() { return ++_useCount; }
	int releaseUseCount() { return --_useCount; }
	int getSize() const { return _size; }
	int getOffsetInWindow() const { return _offsetInWindow; }
	int getAlignedStart() const { return _alignedStart; }
	DataSource *getDataSource() const { return _dataSource; }

private:
	FileView(const FileView &other);
	FileView &operator=(const FileView &other);

	int _useCount;
	int _offsetInWindow;
	int _alignedStart;
	int _size;
	DataSource *_dataSource;
	byte *_view;
	byte *_directPointer;
	bool _writable;
};

} // End of namespace Gk3

#endif // GK3_RESOURCES_FILE_VIEW_H
