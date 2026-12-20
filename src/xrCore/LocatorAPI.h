// LocatorAPI.h: interface for the CLocatorAPI class.
//
//////////////////////////////////////////////////////////////////////

#ifndef LocatorAPIH
#define LocatorAPIH
#include "log.h"
#include <memory>
#include <unordered_map>
#pragma once

#include "FS.h"
#include "LocatorAPI_defs.h"
#include <chrono>
#include <filesystem>
#include <regex>
#include <boost/interprocess/file_mapping.hpp>
#include <boost/interprocess/mapped_region.hpp>

class XRCORE_API CStreamReader;
class CInifile;

class XRCORE_API CLocatorAPI
{
	friend class FS_Path;
public:
	struct file
	{
		std::fs::path name; // low-case name
		std::fs::path realPath;
		u32 vfs; // 0xffffffff - standart file
		u32 crc; // contents CRC
		u32 ptr; // pointer inside vfs
		u32 size_real; //
		u32 size_compressed; // if (size_real==size_compressed) - uncompressed
		time_t modif; // for editor

		bool operator<(const file& other) const {
			return name < other.name;
		}
	};

	struct archive
	{
		std::fs::path path;
		void *hSrcFile, *hSrcMap;
		std::shared_ptr<boost::interprocess::file_mapping> fileMapping;
		u32 size;
		CInifile* header;
		u32 vfs_idx;

		archive() : hSrcFile(NULL), hSrcMap(NULL), fileMapping(nullptr), header(NULL), size(0), vfs_idx(u32(-1))
		{
		}

		void open();
		void close();
	};

	DEFINE_VECTOR(archive, archives_vec, archives_it);
	archives_vec m_archives;
	void LoadArchive(archive& A, LPCSTR entrypoint = NULL);

private:
	DEFINE_MAP_PRED(LPCSTR, FS_Path*, PathMap, PathPairIt, pred_str);
	PathMap pathes;

	int m_iLockRescan;
	std::set<file> m_files;
	using files_it = std::set<file>::iterator;
	BOOL bNoRecurse;

	xrCriticalSection m_auth_lock;
	u64 m_auth_code;

	void check_pathes();
	void Register(std::fs::path path, u32 vfs, u32 crc, u32 ptr, u32 size_real, u32 size_compressed, time_t modif);
	void ProcessArchive(std::fs::path path);
	bool Recurse(std::fs::path path);

	files_it file_find_it(LPCSTR n);
public:
	enum
	{
		flNeedRescan = (1 << 0),
		flBuildCopy = (1 << 1),
		flReady = (1 << 2),
		flEBuildCopy = (1 << 3),
		flEventNotificator = (1 << 4),
		flTargetFolderOnly = (1 << 5),
		flCacheFiles = (1 << 6),
		flScanAppRoot = (1 << 7),
		flNeedCheck = (1 << 8),
		flDumpFileActivity = (1 << 9),
		flPrintLTX = (1 << 10),
	};

	Flags32 m_Flags;
	u32 dwAllocGranularity;
	u32 dwOpenCounter;

private:
	void check_cached_files(char * fname, const u32& fname_size, const file& desc, LPCSTR& source_name);

	void file_from_cache_impl(IReader*& R, char * fname, const file& desc);
	void file_from_cache_impl(CStreamReader*& R, char * fname, const file& desc);
	template <typename T>
	void file_from_cache(T*& R, char * fname, const u32& fname_size, const file& desc, LPCSTR& source_name);

	void file_from_archive(IReader*& R, LPCSTR fname, const file& desc);
	void file_from_archive(CStreamReader*& R, LPCSTR fname, const file& desc);

	void copy_file_to_build(IWriter* W, IReader* r);
	void copy_file_to_build(IWriter* W, CStreamReader* r);
	template <typename T>
	void copy_file_to_build(T*& R, LPCSTR source_name);

	bool check_for_file(LPCSTR path, LPCSTR _fname, string_path& fname, const file*& desc);

	template <typename T>
	inline T* r_open_impl(LPCSTR path, LPCSTR _fname);

private:
	void setup_fs_path(LPCSTR fs_name, string_path& fs_path);
	void setup_fs_path(LPCSTR fs_name);
	IReader* setup_fs_ltx(LPCSTR fs_name);

	std::vector<CLocatorAPI::file> file_list_open_impl(const std::string& path, uint32_t flags = FS_ListFiles, std::initializer_list<std::string> patterns = {});
public:
	CLocatorAPI();
	~CLocatorAPI();
	void _initialize(u32 flags, LPCSTR target_folder = 0, LPCSTR fs_name = 0);
	void _destroy();

	CStreamReader* rs_open(LPCSTR initial, LPCSTR N);
	IReader* r_open(LPCSTR initial, LPCSTR N);
	inline IReader* r_open(LPCSTR N) { return r_open(0, N); }
	void r_close(IReader*& S);
	void r_close(CStreamReader*& fs);

	IWriter* w_open(LPCSTR initial, LPCSTR N);
	inline IWriter* w_open(LPCSTR N) { return w_open(0, N); }
	IWriter* w_open_ex(LPCSTR initial, LPCSTR N);
	inline IWriter* w_open_ex(LPCSTR N) { return w_open_ex(0, N); }
	void w_close(IWriter*& S);

	const file* exist(std::filesystem::path N);
	const file* exist(LPCSTR N);
	const file* exist(LPCSTR path, LPCSTR name);
	const file* exist(string_path& fn, LPCSTR path, LPCSTR name);
	const file* exist(std::fs::path& fn, LPCSTR path, LPCSTR name);
	const file* exist(string_path& fn, LPCSTR path, LPCSTR name, LPCSTR ext);
	inline const file* exist(std::fs::path& fn, LPCSTR path, LPCSTR name, LPCSTR ext) {
		std::fs::path nm = name;
		nm.replace_extension(ext);
		update_path(fn, path, nm);
		return exist(fn);
	}


	BOOL can_write_to_folder(LPCSTR path);
	BOOL can_write_to_alias(LPCSTR path);
	BOOL can_modify_file(LPCSTR fname);
	BOOL can_modify_file(LPCSTR path, LPCSTR name);

	BOOL dir_delete(LPCSTR path, LPCSTR nm, BOOL remove_files);
	BOOL dir_delete(LPCSTR full_path, BOOL remove_files) { return dir_delete(0, full_path, remove_files); }
	void file_delete(LPCSTR path, LPCSTR nm);
	void file_delete(LPCSTR full_path) { file_delete(0, full_path); }
	void file_copy(LPCSTR src, LPCSTR dest);
	void file_rename(LPCSTR src, LPCSTR dest, bool bOwerwrite = true);
	int file_length(LPCSTR src);

	u32 get_file_age(LPCSTR nm);
	void set_file_age(LPCSTR nm, u32 age);

	inline std::vector<std::fs::path> file_list_open(const std::string& path, uint32_t flags = FS_ListFiles, std::initializer_list<std::string> patterns = {}) {
		auto files = file_list_open_impl(path, flags, patterns);
		std::vector<std::fs::path> ret;
		ret.reserve(files.size());

		for (const auto& f : files)
			ret.push_back(f.name);

		return ret;
	}
	inline std::vector<std::fs::path> file_list_open(const std::string& initial, const std::string& folder, uint32_t flags = FS_ListFiles, std::initializer_list<std::string> patterns = {}) {
		std::fs::path N;
		R_ASSERT(!initial.empty());
		update_path(N, initial.c_str(), folder.c_str());
		return file_list_open(N.c_str(), flags, patterns);
	}

	inline int file_list(FS_FileSet& dest, LPCSTR path, u32 flags = FS_ListFiles, std::initializer_list<std::string> patterns = {}) {
		auto files = file_list_open_impl(path, flags, patterns);

		// FIXME: it looks good. Maybe everything is ok.
		//NeedAttention("f.vfs");
		//(entry.vfs != 0xffffffff ? FS_File::flVFS : 0)
		//u32 fl = FS_File::flSubDir | (entry.vfs ? FS_File::flVFS : 0);

		for (const auto& f : files)
			dest.insert(FS_File(f.name.c_str(), f.size_real, f.modif, (f.vfs != 0xffffffff ? FS_File::flVFS : 0)));

		return dest.size();
	}

	bool path_exist(LPCSTR path);
	FS_Path* get_path(LPCSTR path);
	FS_Path* append_path(LPCSTR path_alias, LPCSTR root, LPCSTR add, BOOL recursive);
	std::fs::path update_path(std::fs::path& dest, LPCSTR initial, std::fs::path src);
	LPCSTR update_path(string_path& dest, LPCSTR initial, LPCSTR src);


	bool load_all_unloaded_archives();
	void unload_archive(archive& A);

	void auth_generate(xr_vector<shared_str>& ignore, xr_vector<shared_str>& important);
	u64 auth_get();
	void auth_runtime(void*);

	void rescan_path(std::fs::path full_path, BOOL bRecurse);
	// editor functions
	void rescan_pathes();
	void lock_rescan();
	void unlock_rescan();
};

extern XRCORE_API CLocatorAPI* xr_FS;
#define FS (*xr_FS)

#endif // LocatorAPIH
