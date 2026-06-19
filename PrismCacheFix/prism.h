#pragma once
using namespace std;
#pragma pack(push, 1)

namespace prism
{
	class string_dyn_t // Size: 0x0018
	{
	public:
		char* string;			//0x0008 (0x08)
		int32_t size;			//0x0010 (0x04)
		int32_t capacity;		//0x0014 (0x04)

		// V-Table
		virtual void Function0();
		virtual void Function1();
		virtual void Function2();
		virtual void Function3();
		virtual void Function4();
		virtual void Function5();
		virtual void Function6();
		virtual void Function7();
		virtual void Function8();
		virtual void Function9();
		virtual void Function10();
		virtual void Function11();
		virtual void Function12();
		virtual void Function13();
		virtual void Function14();
		virtual void Function15();
	};
	static_assert(sizeof(string_dyn_t) == 0x18);


	class fs_cache_entry // Size: 0x014C
	{
	public:
		class fs_cache_entry* next_entry;		//0x0000 (0x08) pointer to the next entry in the entry list - nullptr if none
		class fs_cache_entry* previous_entry;	//0x0008 (0x08) pointer to the previous entry in the entry list - nullptr if none
		class string_dyn_t file_path;			//0x0010 (0x18) path to the file | some dynamic string
		byte __pad_0028[256];					//0x0028 (0x100)
		int32_t unk_int;						//0x0128 (0x04) Probably some enum
		byte __pad_012C[4];						//0x012C (0x04)
		char* file_content;						//0x0130 (0x08) cached file content
		int32_t size;							//0x0138 (0x04) "size"/length of the file content string
		byte __pad_013C[12];					//0x013C (0x0c)
		int32_t unk_int1;						//0x0148 (0x04) some unknown number maybe another enum or id
	};
	static_assert(sizeof(fs_cache_entry) == 0x14C); 


	class unk_file_info // Size: 0x0020
	{
	public:
		char pad_0000[8]; //0x0000 (0x08)
		class string_dyn_t file_path; //0x0008 (0x18)
	};
	static_assert(sizeof(unk_file_info) == 0x20);

	class gameplay_loading_task_t // Size: 0x02E4
	{
	public:
		char pad_0000[712]; //0x0000 (0x2c8)
		unk_file_info* file_info; //0x02C8 (0x08)
		char pad_02D0[8]; //0x02D0 (0x08)
		uint32_t slot; //0x02D8 (0x04)
		char pad_02DC[4]; //0x02DC (0x04)
		uint32_t type; //0x02E0 (0x04)
	};
	static_assert(sizeof(gameplay_loading_task_t) == 0x2E4);



	typedef void(*fs_cache_remove_t) (
		char** file_path,
		int device_type
		);
	inline fs_cache_remove_t fs_cache_remove;


	typedef fs_cache_entry* (__fastcall* fs_get_cache_t) (
		char** file_path,
		int device_type
	);
	inline fs_get_cache_t fs_get_cache;


	typedef __int64 (*g_load_save_t) (gameplay_loading_task_t* save_load_data);
	typedef __int64 (*bullet_stop_server) (__int64* a1, char a2);
}

#pragma pack(pop)