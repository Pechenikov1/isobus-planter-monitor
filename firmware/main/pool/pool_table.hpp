// ГЕНЕРИРАН ФАЙЛ – не редактирайте. Източник: tools/gen_pool.py
#pragma once

#include <cstddef>
#include <cstdint>

extern "C" const std::uint8_t object_pool_bg_6_iop_start[] asm("_binary_object_pool_bg_6_iop_start");
extern "C" const std::uint8_t object_pool_bg_6_iop_end[] asm("_binary_object_pool_bg_6_iop_end");
extern "C" const std::uint8_t object_pool_bg_8_iop_start[] asm("_binary_object_pool_bg_8_iop_start");
extern "C" const std::uint8_t object_pool_bg_8_iop_end[] asm("_binary_object_pool_bg_8_iop_end");
extern "C" const std::uint8_t object_pool_bg_12_iop_start[] asm("_binary_object_pool_bg_12_iop_start");
extern "C" const std::uint8_t object_pool_bg_12_iop_end[] asm("_binary_object_pool_bg_12_iop_end");
extern "C" const std::uint8_t object_pool_bg_16_iop_start[] asm("_binary_object_pool_bg_16_iop_start");
extern "C" const std::uint8_t object_pool_bg_16_iop_end[] asm("_binary_object_pool_bg_16_iop_end");
extern "C" const std::uint8_t object_pool_bg_24_iop_start[] asm("_binary_object_pool_bg_24_iop_start");
extern "C" const std::uint8_t object_pool_bg_24_iop_end[] asm("_binary_object_pool_bg_24_iop_end");
extern "C" const std::uint8_t object_pool_en_6_iop_start[] asm("_binary_object_pool_en_6_iop_start");
extern "C" const std::uint8_t object_pool_en_6_iop_end[] asm("_binary_object_pool_en_6_iop_end");
extern "C" const std::uint8_t object_pool_en_8_iop_start[] asm("_binary_object_pool_en_8_iop_start");
extern "C" const std::uint8_t object_pool_en_8_iop_end[] asm("_binary_object_pool_en_8_iop_end");
extern "C" const std::uint8_t object_pool_en_12_iop_start[] asm("_binary_object_pool_en_12_iop_start");
extern "C" const std::uint8_t object_pool_en_12_iop_end[] asm("_binary_object_pool_en_12_iop_end");
extern "C" const std::uint8_t object_pool_en_16_iop_start[] asm("_binary_object_pool_en_16_iop_start");
extern "C" const std::uint8_t object_pool_en_16_iop_end[] asm("_binary_object_pool_en_16_iop_end");
extern "C" const std::uint8_t object_pool_en_24_iop_start[] asm("_binary_object_pool_en_24_iop_start");
extern "C" const std::uint8_t object_pool_en_24_iop_end[] asm("_binary_object_pool_en_24_iop_end");

namespace pool_table
{
	struct Entry
	{
		bool bg;
		std::uint8_t rows;
		const std::uint8_t *start;
		const std::uint8_t *end;
	};

	constexpr Entry ENTRIES[] = {
	  { true, 6, object_pool_bg_6_iop_start, object_pool_bg_6_iop_end },
	  { true, 8, object_pool_bg_8_iop_start, object_pool_bg_8_iop_end },
	  { true, 12, object_pool_bg_12_iop_start, object_pool_bg_12_iop_end },
	  { true, 16, object_pool_bg_16_iop_start, object_pool_bg_16_iop_end },
	  { true, 24, object_pool_bg_24_iop_start, object_pool_bg_24_iop_end },
	  { false, 6, object_pool_en_6_iop_start, object_pool_en_6_iop_end },
	  { false, 8, object_pool_en_8_iop_start, object_pool_en_8_iop_end },
	  { false, 12, object_pool_en_12_iop_start, object_pool_en_12_iop_end },
	  { false, 16, object_pool_en_16_iop_start, object_pool_en_16_iop_end },
	  { false, 24, object_pool_en_24_iop_start, object_pool_en_24_iop_end },
	};

	/// Най-малкият вариант с поне `rows` колони на дадения език
	inline const Entry &select(bool bg, std::uint8_t rows)
	{
		const Entry *best = nullptr;
		for (const Entry &e : ENTRIES)
		{
			if ((e.bg == bg) && (e.rows >= rows) && ((nullptr == best) || (e.rows < best->rows)))
			{
				best = &e;
			}
		}
		return (nullptr != best) ? *best : ENTRIES[0];
	}
} // namespace pool_table
