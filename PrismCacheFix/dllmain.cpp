/*----------------------------------------*/
// Project	: PrismCacheFix
// File		: dllmain.cpp
//
// Author	: Baldywaldy09 | Hunter - github.com/Baldywaldy09
/*-----------------------------------------*/

#include <windows.h>
#include <iostream>
#include <string>
#include <sstream>
#include <synchapi.h>

#include <scs_sdk/scssdk_telemetry.h>
#include <MinHook/MinHook.h>

#include "bmem.h"
#include "prism.h"

scs_log_t game_logger;
typedef void (*scs_log_func_t)(int, const char*);
void _scs_log(scs_log_type_t log_type, scs_string_t message) { game_logger(log_type, ("[PrismCacheFix] " + std::string(message)).c_str()); }
scs_log_func_t scs_log = &_scs_log;


PSRWLOCK swr_cache_lock = nullptr;
prism::g_load_save_t g_load_save_original;
prism::bullet_stop_server bullet_stop_server_original;

prism::io_cache_entry_t*** first_entry_pointer;


uint64_t hooked_load_save(prism::gameplay_loading_task_t* save_load_data) {
	scs_log(0, "Clearing save cache...");

	prism::fs_cache_remove(&save_load_data->unk_file_save->file_path.string, 1); // game.sii
	prism::fs_cache_remove(&save_load_data->unk_file_info->file_path.string, 1); // info.sii

	scs_log(0, "Save cache cleared!");

	return g_load_save_original(save_load_data);
}


uint64_t hooked_bullet_stop_server(uint64_t a1, char a2)
{
	scs_log(0, "Request to reload game | Clearing all file cache...");

	prism::io_cache_entry_t* first_entry = **first_entry_pointer;
	if (!first_entry)
	{
		scs_log(2, "Fist cache entry not found!");
		return bullet_stop_server_original(a1, a2);
	}

	std::stringstream ss;
	ss << "Found first cache entry => '" << std::hex << std::uppercase << first_entry << "'";
	scs_log(0, ss.str().c_str());


	int i = 0;
	prism::io_cache_entry_t* next = first_entry;
	while (next) {
		if ((uint64_t)(next->next) == '\0') {
			break;
		}

		prism::io_cache_entry_t* entry_to_remove = next;
		next = next->next;

		prism::fs_cache_remove(&entry_to_remove->file_path.string, 1);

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
	game_logger = version_params->common.log;

	scs_log(0, "Prism3D Cache Fix | By: Baldy09 - Insanux");
	scs_log(0, "Plugin Loading...");
	bmem::InitMinHook();

	uintptr_t fs_cache_remove_address = bmem::patternScan("48 89 5C 24 ?? 57 48 83 EC ?? 48 8B F9 8B DA 48 8D 0D ?? ?? ?? ?? FF 15");
	if (fs_cache_remove_address == NULL)
	{
		scs_log(2, "Failed to find the 'prism::fs_cache_remove()' function!");
		return SCS_RESULT_not_found;
	}
	prism::fs_cache_remove = (prism::fs_cache_remove_t)(fs_cache_remove_address);
	uint64_t fs_get_cache_func = bmem::relativeToAbsolute(fs_cache_remove_address + 33, 1, 5);
	prism::fs_get_cache = (prism::fs_get_cache_t)(fs_get_cache_func);
	first_entry_pointer = (prism::io_cache_entry_t***)bmem::relativeToAbsolute(fs_get_cache_func + 48, 3, 7); // array_dyn_t


	uint64_t g_load_save = bmem::patternScan("40 55 53 56 57 41 ?? 41 57 48 8D AC 24 ?? ?? ?? ?? 48 81 EC ?? ?? ?? ?? 48 8B 91");
	if (g_load_save == NULL) {
		scs_log(2, "Unable to find 'prism::g_load_save'!");
		return SCS_RESULT_not_found;
	}
	bmem::hookFunction((LPVOID)g_load_save, &hooked_load_save, (LPVOID*)&g_load_save_original);


	uint64_t bullet_stop_server = bmem::patternScan("48 89 5C 24 ?? 48 89 74 24 ?? 57 48 83 EC ?? 48 8D 05 ?? ?? ?? ?? 48 8B F1 48 89 01 8B FA 48 8D 0D ?? ?? ?? ?? E8");
	if (bullet_stop_server == NULL) {
		scs_log(2, "Unable to find 'prism::bullet_stop_server'!");
		return SCS_RESULT_not_found;
	}
	bmem::hookFunction((LPVOID)bullet_stop_server, &hooked_bullet_stop_server, (LPVOID*)&bullet_stop_server_original);

	scs_log(0, "Plugin Loaded!");

	return SCS_RESULT_ok;
}

#pragma comment(linker, "/export:scs_telemetry_shutdown=scs_telemetry_shutdown")
SCSAPI_VOID scs_telemetry_shutdown(void) {
	MH_DisableHook(MH_ALL_HOOKS);
	MH_RemoveHook(MH_ALL_HOOKS);
	MH_Uninitialize();
}