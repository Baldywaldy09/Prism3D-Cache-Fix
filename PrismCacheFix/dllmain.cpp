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
prism::g_load_save_t g_load_save_original;
prism::bullet_stop_server bullet_stop_server_original;


__int64 hooked_load_save(prism::gameplay_loading_task_t* save_load_data) {
	hook_scs_log(0, "Request to load save | Clearing save cache...");

	char* full_save_path = new char[strlen(save_load_data->file_info->file_path.string) + strlen("/game.sii") + 1];

	strcpy(full_save_path, save_load_data->file_info->file_path.string); // Copy the char data at "*save_path" to "full_save_path"

	if (!prism::fs_get_cache(&full_save_path, 1))
	{
		hook_scs_log(0, "This save wasnt cached... skipping");
	}
	else
	{
		prism::fs_cache_remove(&full_save_path, 1);
		hook_scs_log(0, "Save cache cleared!");
	}

	return g_load_save_original(save_load_data);
}

__int64 hooked_bullet_stop_server(__int64* a1, char a2)
{
	hook_scs_log(0, "Request to reload game | Clearing all cache...");

	char file_path[] = "/ui/adviser.sii";
	char* file_path_ptr = file_path;

	prism::fs_cache_entry* adviser_entry = prism::fs_get_cache(&file_path_ptr, 1);
	if (!adviser_entry)
	{
		scs_log(1, "Unable to find starting cache! first game load");

		return bullet_stop_server_original(a1, a2);
	}

	prism::fs_cache_entry* previous_entry = adviser_entry->previous_entry;
	prism::fs_cache_entry* first_entry = nullptr;
	while (previous_entry)
	{ 
		if (previous_entry->file_path.string[0] != '/') { break; }

		first_entry = previous_entry;
		previous_entry = previous_entry->previous_entry;
	}

	if (!first_entry)
	{
		scs_log(2, "Unexpected Error! | Fist cache entry not found!");
		return bullet_stop_server_original(a1, a2);
	}


	std::stringstream ss;
	ss << "Found first cache entry => " << std::hex << std::uppercase << first_entry << "'";
	scs_log(0, ss.str().c_str());


	int i = 0; 
	prism::fs_cache_entry* next_entry = first_entry->next_entry;
	while (next_entry) {
		if (next_entry->file_path.string[0] != '/') { break; }

		prism::fs_cache_entry* entry_to_remove = next_entry;
		next_entry = next_entry->next_entry;

		char** file_path = &entry_to_remove->file_path.string;
		prism::fs_cache_remove(file_path, 1);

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


	uintptr_t fs_cache_remove_address = bmem::getAddressFromPattern("48 89 5C 24 ?? 57 48 83 EC ?? 48 8B F9 8B DA 48 8D 0D ?? ?? ?? ?? FF 15");
	if (fs_cache_remove_address == NULL)
	{
		scs_log(2, "Failed to find the 'prism::fs_cache_remove()' function!");
		return SCS_RESULT_not_found;
	}
	prism::fs_cache_remove = (prism::fs_cache_remove_t)(fs_cache_remove_address);
	prism::fs_get_cache = (prism::fs_get_cache_t)(bmem::relativeToAbsolute<uintptr_t>(fs_cache_remove_address + 33, 1, 5));


	// TMP "hook" the save loading func
	// Meaning its pattern is different
	// This first checks for the scs one, then the tmp one 
	uint64_t g_load_save = NULL;

	g_load_save = bmem::getAddressFromPattern("40 55 53 56 57 41 ?? 41 57 48 8D AC 24 ?? ?? ?? ?? 48 81 EC ?? ?? ?? ?? 48 8B");
	if (g_load_save == NULL) { 
		scs_log(2, "Unable to find 'prism::g_load_save'! (check for plugin updates!)");
		return SCS_RESULT_not_found;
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

	scs_log(0, "Plugin Loaded!");

	return SCS_RESULT_ok;
}

#pragma comment(linker, "/export:scs_telemetry_shutdown=scs_telemetry_shutdown")
SCSAPI_VOID scs_telemetry_shutdown(void) {
	MH_DisableHook(MH_ALL_HOOKS);
	MH_RemoveHook(MH_ALL_HOOKS);
	MH_Uninitialize();
}  