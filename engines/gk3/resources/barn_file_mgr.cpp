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

#include "common/algorithm.h"
#include "common/array.h"
#include "common/debug.h"
#include "common/hash-ptr.h"
#include "common/hashmap.h"
#include "common/str.h"
#include "common/textconsole.h"
#include "common/tokenizer.h"

#include "gk3/gk3.h"
#include "gk3/dev/report_system.h"
#include "gk3/interface/load_save.h"
#include "gk3/persist/class_info.h"
#include "gk3/reg_exp.h"
#include "gk3/resources/barn_file_mgr.h"
#include "gk3/resources/file_mgrs.h"

namespace Gk3 {

BarnFileMgr::BarnFileMgr(bool fastSpinDown) : _forceNativeLocal(false), _eagerDecode(false), _touchPagesOnCreateView(false),
	_discPromptEnabled(true), _resourceOnOtherDisc(false) {
	ClassInfo::registerObject("BarnFileMgr", this);

	if (fastSpinDown) {
		_eagerDecode = true;
		_touchPagesOnCreateView = true;
	}
}

BarnFileMgr::~BarnFileMgr() {
	ClassInfo::unregisterObject("BarnFileMgr", this);

	for (Common::List<BarnPriority>::iterator it = _barnsByPriority.begin(); it != _barnsByPriority.end(); ++it)
		it->barn->release();
}

ClassInfo *BarnFileMgr::initClassInfo() {
	static const char *const parents[] = {"GFileMgr"};

	return new ClassInfo("BarnFileMgr", 1, 184, 500, nullptr, nullptr, nullptr, 1, parents);
}

void *BarnFileMgr::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "BarnFileMgr", kInstanceKindCore);
}

void BarnFileMgr::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

Common::String BarnFileMgr::fourCCToString(uint32 value) {
	char text[5];
	text[0] = (char)((value >> 24) & 0xFF);
	text[1] = (char)((value >> 16) & 0xFF);
	text[2] = (char)((value >> 8) & 0xFF);
	text[3] = (char)(value & 0xFF);
	text[4] = 0;
	return Common::String(text);
}

void BarnFileMgr::collectSubdirectories(const Common::FSNode &directory, Common::Array<Common::FSNode> *found) {
	Common::FSList children;
	if (!directory.getChildren(children, Common::FSNode::kListDirectoriesOnly, true))
		return;

	Common::sort(children.begin(), children.end());
	for (uint i = 0; i < children.size(); i++) {
		found->push_back(children[i]);
		collectSubdirectories(children[i], found);
	}
}

void BarnFileMgr::collectDirectories(const Common::String &paths, Common::Array<Common::FSNode> *found, Common::String *missing) {
	Common::StringTokenizer tokenizer(paths, ";");
	while (!tokenizer.empty()) {
		Common::String token = tokenizer.nextToken();
		token.trim();
		if (token.empty())
			continue;

		bool recurse = false;

		if (token.lastChar() == '\\') {
			token.deleteLastChar();
		} else if (token.size() > 1 && token.hasSuffix("\\*")) {
			recurse = true;
			token.erase(token.size() - 2);
		}

		const Common::Path path(token);
		Common::FSNode node(path);
		if (token.empty() || !node.exists() || !node.isDirectory()) {
			if (!missing->empty())
				*missing += ";";

			*missing += token;
			continue;
		}

		found->push_back(node);

		if (recurse)
			collectSubdirectories(node, found);
	}
}

Common::String BarnFileMgr::mergeDirectoryFiles(Common::List<DirectoryEntry> *directories, const Common::String &paths, int priority) {
	Common::Array<Common::FSNode> found;
	Common::String missing;
	collectDirectories(paths, &found, &missing);

	for (uint i = 0; i < found.size(); i++) {
		Common::String name = found[i].getPath().toString();
		name.toUppercase();

		bool exists = false;

		for (Common::List<DirectoryEntry>::iterator it = directories->begin(); it != directories->end(); ++it) {
			if (it->name == name) {
				exists = true;

				if (priority > it->priority)
					it->priority = priority;
			}
		}

		if (!exists) {
			DirectoryEntry entry;
			entry.name = name;
			entry.node = found[i];
			entry.priority = priority;
			directories->push_back(entry);
		}
	}

	return missing;
}

Common::String BarnFileMgr::addDirectoryFiles(const Common::String &paths, int priority) {
	return mergeDirectoryFiles(&_directories, paths, priority);
}

void BarnFileMgr::findOrAddBarnFile(const Common::FSNode &barnNode, int priority) {
	Common::String directory = barnNode.getParent().getPath().toString();
	Common::String fileName = barnNode.getName();

	if (!directory.empty() && directory.lastChar() == '/')
		directory.deleteLastChar();

	directory.toUppercase();
	fileName.toUppercase();

	RefPtr<BarnFile> barn;
	bool insert = false;

	for (Common::List<BarnPriority>::iterator it = _barnsByPriority.begin(); it != _barnsByPriority.end(); ++it) {
		Common::String knownDirectory = it->barn->getDirectory();
		if (!knownDirectory.empty() && knownDirectory.lastChar() == '/')
			knownDirectory.deleteLastChar();

		knownDirectory.toUppercase();
		Common::String knownName = it->barn->getFileName();
		knownName.toUppercase();

		if (knownDirectory == directory && knownName == fileName) {
			barn = it->barn;

			if (priority > it->priority) {
				insert = true;
				_barnsByPriority.erase(it);
			}

			break;
		}
	}

	if (!barn.get()) {
		barn = RefPtr<BarnFile>(new BarnFile(barnNode));
		barn->addRef();
		insert = true;
	}

	if (insert)
		insertBarnFile(barn, priority);
}

void BarnFileMgr::addBarnFileByPath(const Common::Path &path, int priority) {
	Common::FSNode node(path);
	findOrAddBarnFile(node, priority);
}

void BarnFileMgr::insertBarnFile(const RefPtr<BarnFile> &barn, int priority) {
	Common::List<BarnPriority>::iterator it = _barnsByPriority.begin();
	while (it != _barnsByPriority.end()) {
		if (priority > it->priority)
			break;

		++it;
	}

	BarnPriority entry;
	entry.barn = barn;
	entry.priority = priority;
	_barnsByPriority.insert(it, entry);

	_fileDataSources.push_back(RefPtr<FileDataSource>(barn));
	debug(1, "Found barn file '%s'", barn->getFullPath().c_str());
}

bool BarnFileMgr::verifyAllBarns(Common::String *path) {
	for (uint i = 0; i < _prioritySectionSets.size(); i++) {
		if (!_prioritySectionSets[i].sectionSet->isAvailable(path))
			return false;
	}

	for (uint i = 0; i < _defaultSectionSets.size(); i++) {
		if (!_defaultSectionSets[i].sectionSet->isAvailable(path))
			return false;
	}

	return true;
}

bool BarnFileMgr::hasBarnFiles() const {
	return !_barnsByPriority.empty();
}

void BarnFileMgr::setForceNativeLocal(bool value) {
	_forceNativeLocal = value;
}

void BarnFileMgr::setEagerDecode(bool eager) {
	_eagerDecode = eager;
	if (eager)
		decodeAllOpenResources();
}

void BarnFileMgr::setDiscPromptEnabled(bool value) {
	_discPromptEnabled = value;
}

void BarnFileMgr::decodeAllOpenResources() {
	for (uint i = 0; i < _openResources.size(); i++) {
		if (_openResources[i].get())
			_openResources[i]->ensureDecoded(0, _openResources[i]->getSize());
	}
}

BarnResource *BarnFileMgr::getOpenResource(int handle, const char *caller) {
	uint index = (uint16)handle;
	if (index >= _openResources.size() || !_openResources[index].get()) {
		warning("BarnFileMgr::%s(): invalid file handle", caller);
		return nullptr;
	}

	return _openResources[index].get();
}

BarnResourceView *BarnFileMgr::getOpenView(int viewHandle, const char *caller) {
	uint index = (uint16)viewHandle;
	if (index >= _views.size() || !_views[index].get()) {
		warning("BarnFileMgr::%s(): invalid view handle", caller);
		return nullptr;
	}

	return _views[index].get();
}

int *BarnFileMgr::open(int *handle, const char *name, int mode) {
	int opened = 0;
	if (!locateResource(name, mode, &opened, nullptr, -1, false))
		opened = 0;

	*handle = opened;
	return handle;
}

int BarnFileMgr::close(int handle) {
	BarnResource *resource = getOpenResource(handle, "close");
	if (!resource)
		return -1;

	if (resource->release() == 0) {
		RefPtr<DataSource> source = resource->getSourceRef();
		_openResources[(uint16)handle].reset();

		if (source.get() && source->getRefCount() <= 0) {
			for (uint i = 0; i < _fileDataSources.size(); i++) {
				if (_fileDataSources[i].get() == source.get()) {
					_fileDataSources.remove_at(i);
					break;
				}
			}
		}
	}

	return 0;
}

int32 BarnFileMgr::read(int handle, void *buffer, int32 size, int32 count) {
	BarnResource *resource = getOpenResource(handle, "read");
	if (!resource)
		return 0;

	if (size == 0) {
		warning("BarnFileMgr::read(): item size is zero");
		return 0;
	}

	return resource->read(buffer, count * size) / size;
}

int32 BarnFileMgr::write(int handle, const void *buffer, int32 size, int32 count) {
	(void)handle;
	(void)buffer;

	if (size == 0) {
		warning("BarnFileMgr::write(): item size is zero");
		return 0;
	}

	return BarnResource::write(0, count * size) / size;
}

int32 BarnFileMgr::readLine(int handle, char *buffer, int32 maxCount) {
	BarnResource *resource = getOpenResource(handle, "readLine");
	if (!resource)
		return 0;

	return resource->readLine(buffer, maxCount);
}

int BarnFileMgr::seek(int handle, int32 offset, int whence) {
	BarnResource *resource = getOpenResource(handle, "seek");
	if (!resource)
		return -1;

	return resource->seek(offset, whence);
}

int32 BarnFileMgr::tell(int handle) {
	BarnResource *resource = getOpenResource(handle, "tell");
	if (!resource)
		return -1;

	return resource->getReadPosition();
}

int32 BarnFileMgr::getFileSize(int handle) {
	BarnResource *resource = getOpenResource(handle, "getFileSize");
	if (!resource)
		return -1;

	return resource->getSize();
}

int *BarnFileMgr::createView(int *viewHandle, int fileHandle, int32 offset, int32 size) {
	BarnResource *resource = getOpenResource(fileHandle, "createView");
	if (!resource) {
		*viewHandle = 0;
		return viewHandle;
	}

	uint slot = 0;
	while (slot < _views.size() && _views[slot].get())
		slot++;

	RefPtr<BarnResourceView> view = resource->createView(offset, size);
	if (!view.get()) {
		warning("BarnFileMgr::createView(): the view could not be created");
		*viewHandle = 0;
		return viewHandle;
	}

	int handle = (int)(((uint32)view->getViewId() << 16) | slot);

	if (slot == _views.size())
		_views.push_back(view);
	else
		_views[slot] = view;

	if (_touchPagesOnCreateView)
		view->getFileView()->touchPages(offset, size);

	*viewHandle = handle;
	return viewHandle;
}

int BarnFileMgr::closeView(int viewHandle) {
	BarnResourceView *view = getOpenView(viewHandle, "closeView");
	if (!view)
		return -1;

	BarnResource *resource = view->getResource();
	view->close();
	_views[(uint16)viewHandle].reset();

	if (!resource) {
		warning("BarnFileMgr::closeView(): the view has no resource");
	} else if (resource->getRefCount() <= 0) {
		bool found = false;

		for (uint i = 0; i < _openResources.size(); i++) {
			if (_openResources[i].get() == resource) {
				_openResources[i].reset();
				found = true;
				break;
			}
		}

		if (!found)
			warning("BarnFileMgr::closeView(): the resource is not in the open table");
	}

	return 0;
}

int32 BarnFileMgr::getViewSize(int viewHandle) {
	BarnResourceView *view = getOpenView(viewHandle, "getViewSize");
	if (!view)
		return -1;

	return view->getFileView()->getSize();
}

void *BarnFileMgr::getViewPointer(int viewHandle, int32 *size) {
	BarnResourceView *view = getOpenView(viewHandle, "getViewPointer");
	if (!view)
		return nullptr;

	if (size)
		*size = view->getFileView()->getSize();

	byte *pointer = view->getFileView()->getPointer();
	if (!pointer && view->getFileView()->getSize()) {
		BarnResource *resource = view->getResource();
		error("%s", Gk3Engine::toUtf8(Common::String::format(Gk3Engine::getExeString(0x138D).c_str(), resource ? resource->getName().c_str() : "")).c_str());
	}

	return pointer;
}

int BarnFileMgr::touchViewPages(int viewHandle, int32 offset, int32 size) {
	BarnResourceView *view = getOpenView(viewHandle, "touchViewPages");
	if (!view)
		return 0;

	view->getFileView()->touchPages(offset, size);
	return 0;
}

int BarnFileMgr::addViewRef(int viewHandle) {
	BarnResourceView *view = getOpenView(viewHandle, "addViewRef");
	if (!view)
		return 0;

	return view->getFileView()->addUseCount();
}

int BarnFileMgr::releaseViewRef(int viewHandle) {
	BarnResourceView *view = getOpenView(viewHandle, "releaseViewRef");
	if (!view)
		return 0;

	return view->getFileView()->releaseUseCount();
}

int BarnFileMgr::getViewRefCount(int viewHandle) {
	BarnResourceView *view = getOpenView(viewHandle, "getViewRefCount");
	if (!view)
		return 0;

	return view->getFileView()->getUseCount();
}

bool BarnFileMgr::findResourcePath(const char *name, char *buffer, int32 size) {
	return locateResource(name, 1, nullptr, buffer, size, false);
}

bool BarnFileMgr::resourceExists(const char *name) {
	char buffer[1];
	return locateResource(name, 1, nullptr, buffer, 1, true);
}

void BarnFileMgr::dump() {
	dump(nullptr);
}

void BarnFileMgr::dump(const ReportScope *parent) {
	if (!Gk3Engine::isDeveloperMode())
		return;

	ReportScope scope(__FILE__, __LINE__, 7, parent);
	Common::HashMap<const BarnResourceView *, bool> resourceViews;

	for (uint i = 0; i < _openResources.size(); i++) {
		BarnResource *resource = _openResources[i].get();
		if (resource) {
			resource->dump(&scope);

			const Common::Array<RefPtr<BarnResourceView> > &views = resource->getViews();
			for (uint j = 0; j < views.size(); j++)
				resourceViews.setVal(views[j].get(), true);
		}
	}

	bool firstLeak = true;

	for (uint i = 0; i < _views.size(); i++) {
		BarnResourceView *view = _views[i].get();
		if (view && !resourceViews.contains(view) && firstLeak) {
			firstLeak = false;
			scope.print("\nLeaks detected!\n");
			scope.indent();
			view->dump(&scope);
			scope.unindent();
		}
	}
}

const char *BarnFileMgr::getClassName() const {
	return "BarnFileMgr";
}

void BarnFileMgr::collectResourceNames(Common::Array<Common::String> *names, RegExp *regExp) {
	Common::Array<SectionSetEntry> sets = _prioritySectionSets;

	for (uint i = 0; i < _defaultSectionSets.size(); i++)
		sets.push_back(_defaultSectionSets[i]);

	for (uint i = 0; i < sets.size(); i++) {
		RefPtr<BarnSectionSet> sectionSet = sets[i].sectionSet;
		if (sectionSet->resolveDataSection())
			sectionSet->collectNames(names, regExp);
	}
}

bool BarnFileMgr::isSectionSetUsable(int id) {
	RefPtr<BarnSectionSet> sectionSet = findSectionSet(id);
	if (sectionSet.get())
		return sectionSet->resolveDataSection();

	return false;
}

RefPtr<BarnSectionSet> BarnFileMgr::findSectionSet(int id) {
	RefPtr<BarnSectionSet> result = findSectionSetById(id, true);
	if (!result.get())
		result = findSectionSetById(id, false);

	return result;
}

bool BarnFileMgr::locateResource(const char *name, int mode, int *handle, char *path, int32 pathSize, bool quick) {
	if (mode != 1)
		return false;

	for (const char *p = name; *p; p++) {
		if (*p == '/' || *p == '\\' || *p == ':')
			return false;
	}

	Common::String upperName(name);
	upperName.toUppercase();

	int slot = -1;

	for (uint i = 0; i < _openResources.size(); i++) {
		if (!_openResources[i].get() && slot == -1)
			slot = i;
	}

	DiscPromptContext context(handle, path, pathSize, slot);
	int result = searchSectionSets(&_prioritySectionSets, 0, upperName, false, &context);
	if (result == 1)
		return false;

	if (result == 2)
		return true;

	if (_verificationSet.get() && _verificationSet->resolveBoth()) {
		bool restart;
		int opened = openFromSectionSet(&_verificationSet, upperName, &context, &restart);
		if (opened == 1)
			return false;

		if (opened == 2)
			return true;
	}

	result = searchSectionSets(&_defaultSectionSets, 0, upperName, true, &context);
	if (result == 1)
		return false;

	if (result == 2)
		return true;

	if (!quick) {
		result = searchSectionSets(&_defaultSectionSets, 1, upperName, true, &context);
		if (result == 1)
			return false;

		if (result == 2)
			return true;

		return searchSectionSets(&_defaultSectionSets, 2, upperName, true, &context) == 2;
	}

	return false;
}

int BarnFileMgr::searchSectionSets(Common::Array<SectionSetEntry> *sets, int stage, const Common::String &name, bool rememberSet, DiscPromptContext *context) {
	uint index = 0;
	while (index < sets->size()) {
		RefPtr<BarnSectionSet> current = (*sets)[index].sectionSet;
		bool restart = false;

		if (current.get() != _verificationSet.get()) {
			bool process = false;

			if (stage == 0) {
				process = current->resolveBoth();
			} else if (stage == 1) {
				process = !current->resolveDataSection();
			} else if (stage == 2) {
				process = !current->resolveSrtASection();
			}

			if (process) {
				int result = openFromSectionSet(&current, name, context, &restart);
				if (result == 2) {
					if (rememberSet && context->outHandle)
						_verificationSet = current;

					return result;
				}

				if (result)
					return result;
			}
		}

		if (restart)
			index = 0;
		else
			index++;
	}

	return 0;
}

int BarnFileMgr::openFromSectionSet(RefPtr<BarnSectionSet> *sectionSet, const Common::String &name, DiscPromptContext *context, bool *restart) {
	*restart = false;
	BarnSectionSet *set = sectionSet->get();
	if (!set->resolveSrtASection()) {
		debug(1, "Asking for new barn resources for file '%s'", name.c_str());
		*restart = true;
		warning("BarnFileMgr::openFromSectionSet(): the index of barn '%s' is not available", set->getBarnName().c_str());
		return 1;
	}

	Common::String path;
	BarnEntry entry = set->findEntry(name, &path);
	if (!entry.isValid())
		return 0;

	Common::String entryName(entry.getName());
	Common::String fullPath;

	if (!path.empty())
		fullPath = path + "/" + entryName;
	else
		fullPath = entryName;

	if (!context->outHandle) {
		if (!path.empty()) {
			Gk3Engine::copyStringToBuffer(context->pathBuffer, fullPath, context->pathBufferSize);
		} else if (context->pathBuffer && context->pathBufferSize > 0) {
			*context->pathBuffer = 0;
		}

		return 2;
	}

	RefPtr<BarnResource> resource;
	Common::String barnName("<Unknown>");
	int result = 0;
	int kind = entry.getKind();
	if (kind == 1) {
		const Common::Path filePath(PathFileMgr::resolveCase(path + "/" + entryName, nullptr));
		RefPtr<FileDataSource> fileSource(new FileDataSource(Common::FSNode(filePath)));
		if (fileSource->ensureConnected()) {
			resource = RefPtr<BarnResource>(new BarnResource(RefPtr<DataSource>(fileSource), entryName, fullPath, 0, fileSource->getSize()));
			result = 2;
		}

		_fileDataSources.push_back(fileSource);
	} else if (kind == 2) {
		result = 1;
	} else if (kind == 0) {
		if (!set->resolveDataSection()) {
			debug(1, "Asking for new barn resources for file '%s'", name.c_str());
			*restart = true;
			warning("BarnFileMgr::openFromSectionSet(): the data of barn '%s' is not available", set->getBarnName().c_str());
			return 1;
		}

		int32 offset = entry.getOffset();
		RefPtr<BarnFile> dataBarn = set->getDirSection(&offset);
		if (!dataBarn.get()) {
			warning("BarnFileMgr::openFromSectionSet(): no data barn for resource '%s'", name.c_str());
		} else {
			resource = RefPtr<BarnResource>(new BarnResource(RefPtr<DataSource>(dataBarn), entryName, fullPath, offset, entry.getSize()));
			result = 2;

			if (g_engine->getEngineFlags() & 0x10000000)
				barnName = dataBarn->getFileName();
		}
	}

	if (!resource.get())
		return result;

	if (g_engine->getEngineFlags() & 0x10000000)
		Gk3Engine::report(__FILE__, __LINE__, 2, 0, "Load %-40s  Barn %-40s\n", entryName.c_str(), barnName.c_str());

	int encoding = entry.getEncoding();
	bool decode = true;

	if (encoding == 0) {
		if (!_forceNativeLocal && !_eagerDecode && !_resourceOnOtherDisc)
			decode = false;
		else
			encoding = 3;
	}

	if (decode) {
		bool decodeNow = _eagerDecode || _resourceOnOtherDisc;
		if (!resource->startDecoding(encoding, decodeNow))
			error("Error decoding non-native format on resource '%s'", resource->getName().c_str());
	}

	resource->addRef();

	if (context->slot == -1) {
		*context->outHandle = (int)(((uint32)resource->getResourceId() << 16) | _openResources.size());
		_openResources.push_back(resource);
	} else {
		*context->outHandle = (int)(((uint32)resource->getResourceId() << 16) | (uint16)context->slot);
		_openResources[context->slot] = resource;
	}

	return result;
}

void BarnFileMgr::rescanBarns() {
	debug(1, "Searching for new barn files...");

	for (Common::List<DirectoryEntry>::iterator it = _directories.begin(); it != _directories.end(); ++it) {
		Common::FSList children;
		if (!it->node.getChildren(children, Common::FSNode::kListFilesOnly, true))
			continue;

		Common::sort(children.begin(), children.end());
		for (uint i = 0; i < children.size(); i++) {
			if (children[i].getName().hasSuffixIgnoreCase(".brn"))
				findOrAddBarnFile(children[i], it->priority);
		}
	}

	rebuildIndexes();
	collectUnusedBarns();
}

void BarnFileMgr::rebuildIndexes() {
	int verificationId = -1;

	if (_verificationSet.get())
		verificationId = _verificationSet->getBarnId();

	debug(1, "Nuking all indexes and constructing new ones...");
	_prioritySectionSets.clear();
	_defaultSectionSets.clear();

	for (Common::List<BarnPriority>::iterator it = _barnsByPriority.begin(); it != _barnsByPriority.end(); ++it) {
		RefPtr<BarnFile> barn = it->barn;
		if (!barn->ensureConnected())
			continue;

		Common::Array<RefPtr<BarnSectionSet> > unused;
		Common::Array<RefPtr<NamedBarnSection> > sections = barn->getSrtASections();
		for (uint i = 0; i < sections.size(); i++) {
			RefPtr<BarnSectionSet> sectionSet(new BarnSectionSet(barn, sections[i]));
			if (!addSectionSet(sectionSet, it->priority))
				unused.push_back(sectionSet);
		}

		for (uint i = 0; i < unused.size(); i++)
			nukeSectionSet(unused[i]);
	}

	relinkDataBarns(&_prioritySectionSets);
	relinkDataBarns(&_defaultSectionSets);
	_verificationSet = findSectionSetById(verificationId, false);
}

void BarnFileMgr::nukeSectionSet(const RefPtr<BarnSectionSet> &sectionSet) {
	RefPtr<BarnFile> indexBarn = sectionSet->getIndexBarn();
	if (!indexBarn.get()) {
		warning("BarnFileMgr::nukeSectionSet(): the index has no barn");
		return;
	}

	debug(1, "Barn '%s' has unused index '%s': nuked!", indexBarn->getFullPath().c_str(), fourCCToString(sectionSet->getBarnId()).c_str());
	indexBarn->removeSection(sectionSet->getSrtASectionRef());
}

void BarnFileMgr::collectUnusedBarns() {
	debug(1, "Garbage-collecting unused barns...");

	Common::Array<DataSource *> used;

	for (uint i = 0; i < _prioritySectionSets.size(); i++)
		used.push_back(_prioritySectionSets[i].sectionSet->getDataBarn().get());

	for (uint i = 0; i < _defaultSectionSets.size(); i++)
		used.push_back(_defaultSectionSets[i].sectionSet->getDataBarn().get());

	Common::List<BarnPriority>::iterator it = _barnsByPriority.begin();
	while (it != _barnsByPriority.end()) {
		RefPtr<BarnFile> barn = it->barn;
		bool isUsed = false;

		for (uint i = 0; i < used.size(); i++) {
			if (used[i] == barn.get()) {
				isUsed = true;
				break;
			}
		}

		if (isUsed) {
			++it;
			continue;
		}

		barn->release();
		it = _barnsByPriority.erase(it);

		for (uint i = 0; i < _fileDataSources.size(); i++) {
			if (_fileDataSources[i].get() == barn.get()) {
				debug(1, "Barn '%s' unused: nuked!", _fileDataSources[i]->getFullPath().c_str());
				_fileDataSources.remove_at(i);
				break;
			}
		}
	}
}

void BarnFileMgr::relinkDataBarns(Common::Array<SectionSetEntry> *sets) {
	for (uint i = 0; i < sets->size(); i++) {
		RefPtr<BarnSectionSet> sectionSet = (*sets)[i].sectionSet;
		if (sectionSet->getDataBarn().get())
			continue;

		Common::String dataBarnName = sectionSet->getDataBarnName();
		if (dataBarnName.empty())
			continue;

		RefPtr<BarnFile> barn = findBarnByName(dataBarnName);
		if (barn.get())
			sectionSet->setDataBarn(barn);
	}
}

bool BarnFileMgr::addSectionSet(const RefPtr<BarnSectionSet> &sectionSet, int priority) {
	bool inserted = false;

	if (priority == -1)
		priority = sectionSet->getPriority();

	int barnId = sectionSet->getBarnId();

	if (priority) {
		uint index = 0;
		while (index < _defaultSectionSets.size() && _defaultSectionSets[index].sectionSet->getBarnId() != barnId)
			index++;

		if (index < _defaultSectionSets.size()) {
			RefPtr<BarnSectionSet> replaced = _defaultSectionSets[index].sectionSet;
			nukeSectionSet(replaced);
			debug(1, "Overriding barn index '%s' of '%s' with '%s' (higher priority)...",
				fourCCToString(replaced->getBarnId()).c_str(),
				replaced->getIndexBarn()->getFileName().c_str(),
				sectionSet->getIndexBarn()->getFileName().c_str());
			_defaultSectionSets.remove_at(index);
		}

		inserted = insertSectionSet(&_prioritySectionSets, sectionSet, priority);
	} else {
		RefPtr<BarnSectionSet> existing = findSectionSetById(barnId, true);
		if (!existing.get())
			inserted = insertSectionSet(&_defaultSectionSets, sectionSet, 0);
	}

	return inserted;
}

bool BarnFileMgr::insertSectionSet(Common::Array<SectionSetEntry> *sets, const RefPtr<BarnSectionSet> &sectionSet, int priority) {
	if (priority == -1)
		priority = sectionSet->getPriority();

	int barnId = sectionSet->getBarnId();
	SectionSetEntry newEntry;
	newEntry.sectionSet = sectionSet;
	newEntry.priority = priority;

	uint index = 0;

	while (true) {
		if (index == sets->size()) {
			sets->push_back(newEntry);
			debug(1, "Adding/overriding barn index '%s'...", fourCCToString(barnId).c_str());
			return true;
		}

		if (priority > (*sets)[index].priority) {
			sets->insert_at(index, newEntry);
			for (uint i = index + 1; i < sets->size(); i++) {
				if ((*sets)[i].sectionSet->getBarnId() == barnId) {
					RefPtr<BarnSectionSet> replaced = (*sets)[i].sectionSet;
					nukeSectionSet(replaced);
					debug(1, "Overriding barn index '%s' of '%s' with '%s' (higher priority)...",
						fourCCToString(replaced->getBarnId()).c_str(),
						replaced->getIndexBarn()->getFileName().c_str(),
						sectionSet->getIndexBarn()->getFileName().c_str());
					sets->remove_at(i);
					break;
				}
			}

			debug(1, "Adding/overriding barn index '%s'...", fourCCToString(barnId).c_str());
			return true;
		}

		if ((*sets)[index].sectionSet->getBarnId() == barnId)
			break;

		index++;
	}

	if (priority == (*sets)[index].priority && sectionSet->isPreferredOver((*sets)[index].sectionSet.get())) {
		RefPtr<BarnSectionSet> replaced = (*sets)[index].sectionSet;
		nukeSectionSet(replaced);
		debug(1, "Overriding barn index '%s' of '%s' with '%s' (newer build/timestamp)...",
			fourCCToString(replaced->getBarnId()).c_str(),
			replaced->getIndexBarn()->getFileName().c_str(),
			sectionSet->getIndexBarn()->getFileName().c_str());
		(*sets)[index].sectionSet = sectionSet;
		debug(1, "Adding/overriding barn index '%s'...", fourCCToString(barnId).c_str());
		return true;
	}

	debug(1, "Ignoring barn index '%s'...", fourCCToString(barnId).c_str());
	return false;
}

RefPtr<BarnSectionSet> BarnFileMgr::findSectionSetById(int id, bool inPriorityList) {
	const Common::Array<SectionSetEntry> &sets = inPriorityList ? _prioritySectionSets : _defaultSectionSets;
	for (uint i = 0; i < sets.size(); i++) {
		if (sets[i].sectionSet->getBarnId() == id)
			return sets[i].sectionSet;
	}

	return RefPtr<BarnSectionSet>();
}

RefPtr<BarnFile> BarnFileMgr::findBarnWithKey(char key) {
	for (Common::List<BarnPriority>::iterator it = _barnsByPriority.begin(); it != _barnsByPriority.end(); ++it) {
		if (it->barn->hasBarnName(key))
			return it->barn;
	}

	return RefPtr<BarnFile>();
}

RefPtr<BarnFile> BarnFileMgr::findBarnByName(const Common::String &name) {
	for (Common::List<BarnPriority>::iterator it = _barnsByPriority.begin(); it != _barnsByPriority.end(); ++it) {
		Common::String barnName = it->barn->getFileName();
		barnName.toUppercase();
		if (barnName == name)
			return it->barn;
	}

	return RefPtr<BarnFile>();
}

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
