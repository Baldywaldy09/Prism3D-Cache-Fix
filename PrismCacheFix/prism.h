/*----------------------------------------*/
// Project	: PrismCacheFix
// File		: prism.h
//
// Author	: Baldywaldy09 | Hunter - github.com/Baldywaldy09
/*-----------------------------------------*/

#pragma once
using namespace std;
#pragma pack(push, 1)

namespace prism
{
	class string_dyn_t // Size: 0x0020
	{
	public:
		char* string;	  //0x0008 (0x08)
		int32_t size;     //0x0010 (0x04)
		int32_t capacity; //0x0014 (0x04)
		char pad_0018[8]; //0x0018 (0x08)

		virtual void Function0();
	};
	static_assert(sizeof(string_dyn_t) == 0x20);


	class io_cache_entry_t // Size: 0x0170
	{
	public:
		io_cache_entry_t* next;       //0x0000 (0x08)
		io_cache_entry_t* prev;       //0x0008 (0x08)
		string_dyn_t file_path;       //0x0010 (0x20)
		char pad_0030[256];           //0x0030 (0x100)
		char* file_content;           //0x0130 (0x08)
		uint64_t file_content_length; //0x0138 (0x08)
		char pad_0140[48];            //0x0140 (0x30)
	};
	static_assert(sizeof(io_cache_entry_t) == 0x170);



	class unk_file_info // Size: 0x0028
	{
	public:
		char pad_0000[8];       //0x0000 (0x08)
		string_dyn_t file_path; //0x0008 (0x20)
	};
	static_assert(sizeof(unk_file_info) == 0x28);

	class gameplay_loading_task_t // Size: 0x0340
	{
	public:
		char pad_0000[776];           //0x0000 (0x308)
		unk_file_info* unk_file_save; //0x0308 (0x08)
		char pad_0310[8];             //0x0310 (0x08)
		uint32_t slot;                //0x0318 (0x04)
		char pad_031C[4];             //0x031C (0x04)
		uint32_t type;                //0x0320 (0x04)
		char pad_0324[20];            //0x0324 (0x14)
		unk_file_info* unk_file_info; //0x0338 (0x08)
	};
	static_assert(sizeof(gameplay_loading_task_t) == 0x340);



	typedef void(*fs_cache_remove_t) (
		char** file_path,
		int device_type
		);
	inline fs_cache_remove_t fs_cache_remove;


	typedef io_cache_entry_t* (__fastcall* fs_get_cache_t) (
		char** file_path,
		int device_type
	);
	inline fs_get_cache_t fs_get_cache;


	typedef uint64_t (*g_load_save_t) (gameplay_loading_task_t* save_load_data);
	typedef uint64_t (*bullet_stop_server) (uint64_t a1, char a2);
}

#pragma pack(pop)