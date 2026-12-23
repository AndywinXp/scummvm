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

#ifndef GK3_RESOURCES_BARN_FILE_MGR_H
#define GK3_RESOURCES_BARN_FILE_MGR_H

#include "common/array.h"
#include "common/fs.h"
#include "common/list.h"
#include "common/path.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/ref_counted.h"
#include "gk3/ref_ptr.h"
#include "gk3/resources/barn_file.h"
#include "gk3/resources/barn_resource.h"
#include "gk3/resources/barn_section_set.h"
#include "gk3/resources/g_file_mgr.h"

namespace Gk3 {

class RegExp;
class ReportScope;

class BarnFileMgr : public GFileMgr {
public:
	struct DirectoryEntry {
		Common::String name;
		Common::FSNode node;
		int priority;

		DirectoryEntry() : priority(0) {}
	};

	struct DiscPromptContext {
		int *outHandle;
		char *pathBuffer;
		int32 pathBufferSize;
		int slot;

		DiscPromptContext(int *handle, char *path, int32 pathSize, int openSlot)
			: outHandle(handle), pathBuffer(path), pathBufferSize(pathSize), slot(openSlot) {}
	};

	explicit BarnFileMgr(bool fastSpinDown);
	~BarnFileMgr() override;

	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

	int *open(int *handle, const char *name, int mode) override;
	int closeView(int viewHandle) override;
	int close(int handle) override;
	int32 read(int handle, void *buffer, int32 size, int32 count) override;
	int32 write(int handle, const void *buffer, int32 size, int32 count) override;
	int32 readLine(int handle, char *buffer, int32 maxCount) override;
	int seek(int handle, int32 offset, int whence) override;
	int32 tell(int handle) override;
	int32 getViewSize(int viewHandle) override;
	int32 getFileSize(int handle) override;
	int *createView(int *viewHandle, int fileHandle, int32 offset, int32 size) override;
	void *getViewPointer(int viewHandle, int32 *size) override;
	int touchViewPages(int viewHandle, int32 offset, int32 size) override;
	int addViewRef(int viewHandle) override;
	int releaseViewRef(int viewHandle) override;
	int getViewRefCount(int viewHandle) override;
	bool findResourcePath(const char *name, char *buffer, int32 size) override;
	bool resourceExists(const char *name) override;
	void dump() override;
	const char *getClassName() const override;
	void dump(const ReportScope *parent);

	static Common::String mergeDirectoryFiles(Common::List<DirectoryEntry> *directories, const Common::String &paths, int priority);
	Common::String addDirectoryFiles(const Common::String &paths, int priority);
	void findOrAddBarnFile(const Common::FSNode &barnNode, int priority);
	void addBarnFileByPath(const Common::Path &path, int priority);
	void insertBarnFile(const RefPtr<BarnFile> &barn, int priority);
	bool verifyAllBarns(Common::String *path);
	bool verifyAllResources();
	bool hasBarnFiles() const;
	void setForceNativeLocal(bool value);
	void setEagerDecode(bool eager);
	void setDiscPromptEnabled(bool value);
	void decodeAllOpenResources();
	void collectResourceNames(Common::Array<Common::String> *names, RegExp *regExp);
	bool isSectionSetUsable(int id);
	RefPtr<BarnSectionSet> findSectionSet(int id);
	bool locateResource(const char *name, int mode, int *handle, char *path, int32 pathSize, bool quick);
	void rescanBarns();
	void rebuildIndexes();
	static void nukeSectionSet(const RefPtr<BarnSectionSet> &sectionSet);
	void collectUnusedBarns();
	RefPtr<BarnSectionSet> findSectionSetById(int id, bool inPriorityList);
	RefPtr<BarnFile> findBarnWithKey(char key);
	RefPtr<BarnFile> findBarnByName(const Common::String &name);

private:
	struct SectionSetEntry {
		RefPtr<BarnSectionSet> sectionSet;
		int priority;

		SectionSetEntry() : priority(0) {}
	};

	struct BarnPriority {
		RefPtr<BarnFile> barn;
		int priority;

		BarnPriority() : priority(0) {}
	};

	int searchSectionSets(Common::Array<SectionSetEntry> *sets, int stage, const Common::String &name, bool rememberSet, DiscPromptContext *context);
	int openFromSectionSet(RefPtr<BarnSectionSet> *sectionSet, const Common::String &name, DiscPromptContext *context, bool *restart);
	void relinkDataBarns(Common::Array<SectionSetEntry> *sets);
	bool addSectionSet(const RefPtr<BarnSectionSet> &sectionSet, int priority);
	bool insertSectionSet(Common::Array<SectionSetEntry> *sets, const RefPtr<BarnSectionSet> &sectionSet, int priority);

	BarnResource *getOpenResource(int handle, const char *caller);
	BarnResourceView *getOpenView(int viewHandle, const char *caller);

	static Common::String fourCCToString(uint32 value);
	static void collectDirectories(const Common::String &paths, Common::Array<Common::FSNode> *found, Common::String *missing);
	static void collectSubdirectories(const Common::FSNode &directory, Common::Array<Common::FSNode> *found);

	Common::Array<RefPtr<BarnResource> > _openResources;
	Common::Array<RefPtr<BarnResourceView> > _views;
	bool _forceNativeLocal;
	bool _eagerDecode;
	bool _touchPagesOnCreateView;
	bool _discPromptEnabled;
	bool _resourceOnOtherDisc;
	Common::List<DirectoryEntry> _directories;
	Common::Array<RefPtr<FileDataSource> > _fileDataSources;
	Common::List<BarnPriority> _barnsByPriority;
	Common::Array<SectionSetEntry> _prioritySectionSets;
	RefPtr<BarnSectionSet> _verificationSet;
	Common::Array<SectionSetEntry> _defaultSectionSets;
};

} // End of namespace Gk3

#endif // GK3_RESOURCES_BARN_FILE_MGR_H
