#define WIN32_LEAN_AND_MEAN             // Exclude rarely-used stuff from Windows headers
#include <windows.h>
#include <iostream>
#include <string>
#include <sstream>
#include <synchapi.h> // SWR
#include <scs_sdk/scssdk_telemetry.h>
#include <MinHook/MinHook.h>

#include "bmem.h"
#include "prism.h"

scs_log_t __scs_log;

typedef void (*scs_log_func_t)(int, const char*);
void scs_log(scs_log_type_t log_type, scs_string_t message) { __scs_log(log_type, ("[PrismCacheFix] " + std::string(message)).c_str()); }
scs_log_func_t hook_scs_log = &scs_log;

PSRWLOCK swr_cache_lock = nullptr;
prism::fs_get_cache_t fs_get_cache;
prism::fs_cache_destructor_t fs_cache_destructor;
prism::fs_cache_remove fs_cache_remove;
prism::g_load_save_t g_load_save_original;
prism::bullet_stop_server bullet_stop_server_original;


__int64 hooked_load_save(volatile signed __int32* pointer, char** save_path) {
	hook_scs_log(0, "Request to load save | Clearing save cache...");

	char* full_save_path = new char[strlen(*save_path) + strlen("/game.sii") + 1];

	strcpy(full_save_path, *save_path); // Copy the char data at "*save_path" to "full_save_path"
	strcat(full_save_path, "/game.sii"); // Add "/game.sii" onto the end

	fs_cache_remove(&full_save_path, 1);

	hook_scs_log(0, "Save cache cleared!");

	return g_load_save_original(pointer, save_path);
}

__int64 hooked_bullet_stop_server(__int64* a1, char a2)
{
	hook_scs_log(0, "Request to reload game | Clearing all cache...");
	const char* file_path = "/def/vehicle/trailer_defs/scs.flatbed.single_4.flatbed_w.sii";
	char* char_file_path = const_cast<char*>(file_path);

	// SCS Use a SRW Lock so i also will | lower crash chance
	AcquireSRWLockExclusive(swr_cache_lock);

	prism::fs_cache_entry* trailer_def = fs_get_cache(&char_file_path, 1);
	if (!trailer_def)
	{
		file_path = "/def/vehicle/trailer_defs/scs.box.double_3_1.reefer_s.sii";
		char_file_path = const_cast<char*>(file_path);

		trailer_def = fs_get_cache(&char_file_path, 1);

		if (!trailer_def)
		{
			file_path = "/def/vehicle/trailer_defs/scs.box.double_3_1.reefer.sii";
			char_file_path = const_cast<char*>(file_path);

			trailer_def = fs_get_cache(&char_file_path, 1);

			if (!trailer_def)
			{
				scs_log(1, "Unable to find starting cache! | Probably first game load");

				// We have finished editing the memory location, release the lock
				ReleaseSRWLockExclusive(swr_cache_lock);
				return bullet_stop_server_original(a1, a2);
			}
		}
	}

	prism::fs_cache_entry* previous_entry = trailer_def->previous_entry;
	prism::fs_cache_entry* first_entry = nullptr;
	while (previous_entry)
	{ 
		if (previous_entry->file_path.string[0] != '/') { break; }

		first_entry = previous_entry;
		previous_entry = previous_entry->previous_entry;
	}

	ReleaseSRWLockExclusive(swr_cache_lock);

	if (!first_entry)
	{
		scs_log(2, "Unexpected Error! | Fist cache entry not found!");
		return bullet_stop_server_original(a1, a2);
	}


	std::stringstream ss;
	ss << "Found first cache entry => '0000" << std::hex << std::uppercase << first_entry << "'";
	scs_log(0, ss.str().c_str());


	int i = 0; 
	prism::fs_cache_entry* next_entry = first_entry->next_entry;
	while (next_entry) {
		if (next_entry->file_path.string[0] != '/') { break; }

		prism::fs_cache_entry* entry_to_remove = next_entry;
		next_entry = next_entry->next_entry;

		char** file_path = &entry_to_remove->file_path.string;
		fs_cache_remove(file_path, 1);

		i++;
	}

	ss.str("");
	ss << "Successfully removed " << std::dec << i << " cache entries!";
	scs_log(0, ss.str().c_str());
	 
	return bullet_stop_server_original(a1, a2);
}

#pragma comment(linker, "/export:scs_telemetry_init=scs_telemetry_init")
SCSAPI_RESULT scs_telemetry_init(const scs_u32_t version, const scs_telemetry_init_params_t* const params) {
	const scs_telemetry_init_params_v101_t* version_params = reinterpret_cast<const scs_telemetry_init_params_v101_t*>(params);
	__scs_log = version_params->common.log;

	scs_log(0, "Prism3D Cache Fix | By: Baldy09 - Insanux");
	scs_log(0, "Plugin Loading...");

	bmem::init(nullptr);


	const char* pattern = 
		"E8 ?? ?? ?? ?? 48 8B D8 48 85 C0 74 ?? ?? 8B ?? 48 8B ?? 08 ?? 89 ?? 08 ?? 8B ?? 08 48 8B ?? 33 C0 ?? 89 ?? 48 89 03 48 89 43 08 48 8D 0D ?? ?? ?? ?? FF 15 ?? ?? ?? ?? 48 85 DB 74 ?? 48 8B CB E8";
	//   +0 +1 +2 +3 +4 +5 +6 +7 +8 +9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25 26 27 28 29 30 31 32 33 34 35 36 37 38 39 40 41 42 43 44 45 46 47 48 49 50 51 52 53 54 55 56 57 58 59 60 61 62 63 64
	
	uint64_t offsets = bmem::getAddressFromPattern(pattern);
	if (offsets == NULL) {
		scs_log(2, "Unable to find the address for 'fs_get_cache', 'fs_cache_destructor', 'fs_cache_remove' and 'swr_cache_lock'!");
		return SCS_RESULT_not_found;
	}

	uint64_t fs_cache_remove_address = offsets - 33;
	fs_cache_remove = (prism::fs_cache_remove)(fs_cache_remove_address);

	uint64_t fs_get_cache_address = bmem::relativeToAbsolute<uint64_t>(offsets, 1, 5);
	fs_get_cache = (prism::fs_get_cache_t)(fs_get_cache_address);
	
	uint64_t fs_cache_destructor_address = bmem::relativeToAbsolute<uint64_t>(offsets + 64, 1, 5);
	fs_cache_destructor = (prism::fs_cache_destructor_t)(fs_cache_destructor_address);

	swr_cache_lock = bmem::relativeToAbsolute<PSRWLOCK>(offsets + 43, 3, 7);

	if (fs_cache_remove == nullptr) {
		scs_log(2, "Unable to find 'prism::fs_cache_removes'!");
		return SCS_RESULT_not_found;
	}

	if (fs_get_cache == nullptr) {
		scs_log(2, "Unable to find 'prism::fs_get_cache'!");
		return SCS_RESULT_not_found;
	}

	if (fs_cache_destructor == nullptr) {
		scs_log(2, "Unable to find 'prism::fs_get_cache'!");
		return SCS_RESULT_not_found;
	}

	if (swr_cache_lock == nullptr) {
		scs_log(2, "Unable to find 'swr_cache_lock'!");
		return SCS_RESULT_not_found;
	}


	// TMP "hook" the save loading func
	// Meaning its pattern is different
	// THis first checks for the scs one, then the tmp one 
	uint64_t g_load_save = NULL;

	g_load_save = bmem::getAddressFromPattern("48 89 4C 24 ?? 55 53 56 57 41 54 41 56 41 57 48 8D AC 24 ?? ?? ?? ?? 48 81 EC ?? ?? ?? ?? 48 8B D9");
	if (g_load_save == NULL) { 

		// SCS One not found, check for tmp one
		g_load_save = bmem::getAddressFromPattern("50 48 B8 ?? ?? ?? ?? ?? ?? ?? ?? 48 87 04 24 C3 90 90 90 90 90 90 90 48 81 EC ?? ?? ?? ?? 48 8B D9");
		if (g_load_save == NULL) {

			// SCS and TMP pattern not found
			scs_log(2, "Unable to find 'prism::g_load_save'!");
			return SCS_RESULT_not_found;
		}
	}	

	MH_CreateHook((LPVOID)g_load_save, &hooked_load_save, (LPVOID*)&g_load_save_original);
	MH_EnableHook((LPVOID)g_load_save);


	uint64_t bullet_stop_server = bmem::getAddressFromPattern("48 89 5C 24 ?? 48 89 74 24 ?? 57 48 83 EC ?? 48 8D 05 ?? ?? ?? ?? 48 8B F1 48 89 01 8B FA 48 8D 0D ?? ?? ?? ?? E8");
	if (bullet_stop_server == NULL) {
		scs_log(2, "Unable to find 'prism::bullet_stop_server'!");
		return SCS_RESULT_not_found;
	}

	MH_CreateHook((LPVOID)bullet_stop_server, &hooked_bullet_stop_server, (LPVOID*)&bullet_stop_server_original);
	MH_EnableHook((LPVOID)bullet_stop_server);

	return SCS_RESULT_ok;
}

#pragma comment(linker, "/export:scs_telemetry_shutdown=scs_telemetry_shutdown")
SCSAPI_VOID scs_telemetry_shutdown(void) {
	MH_DisableHook(MH_ALL_HOOKS);
	MH_RemoveHook(MH_ALL_HOOKS);
	MH_Uninitialize();
}  