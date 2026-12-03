// ГЕНЕРИРАН ФАЙЛ – не редактирайте. Източник: tools/gen_pool.py
#pragma once

#include "logic/params.hpp"

#include <array>
#include <cstdint>

namespace vt_ids
{
	constexpr std::uint16_t DESIGN_MASK_PX = 480;
	constexpr std::uint16_t DESIGN_KEY_PX = 80;
	constexpr std::uint8_t DETAIL_ROWS_MAX = 12;
	constexpr std::uint8_t TABLE_ROWS_PER_PAGE = 12;
	constexpr std::uint8_t ROW_STATUS_LEN = 8;
	constexpr std::uint8_t COLOUR_OK = 10;
	constexpr std::uint8_t COLOUR_WARN = 14;
	constexpr std::uint8_t COLOUR_ALARM = 12;
	constexpr std::uint8_t COLOUR_OFF = 8;

	constexpr std::uint16_t WORKING_SET = 0;
	constexpr std::uint16_t MASK_MAIN = 1000;
	constexpr std::uint16_t MASK_TABLE = 1010;
	constexpr std::uint16_t MASK_TABLE2 = 1011;
	constexpr std::uint16_t MASK_SETTINGS = 1100;
	constexpr std::uint16_t MASK_SETTINGS2 = 1101;
	constexpr std::uint16_t MASK_ALARM = 1200;
	constexpr std::uint16_t SKM_MAIN = 2000;
	constexpr std::uint16_t KEY_TABLE = 2001;
	constexpr std::uint16_t KEY_RESET = 2002;
	constexpr std::uint16_t KEY_SETTINGS = 2003;
	constexpr std::uint16_t SKM_TABLE = 2050;
	constexpr std::uint16_t KEY_TABLE_PAGE = 2051;
	constexpr std::uint16_t SKM_SETTINGS = 2100;
	constexpr std::uint16_t KEY_BACK = 2101;
	constexpr std::uint16_t KEY_PAGE2 = 2102;
	constexpr std::uint16_t SKM_SETTINGS2 = 2150;
	constexpr std::uint16_t KEY_PAGE1 = 2151;
	constexpr std::uint16_t SKM_ALARM = 2200;
	constexpr std::uint16_t KEY_ACK = 2201;
	constexpr std::uint16_t FONT_BIG = 3001;
	constexpr std::uint16_t FONT_MED = 3002;
	constexpr std::uint16_t FONT_SMALL = 3003;
	constexpr std::uint16_t FONT_TINY = 3004;
	constexpr std::uint16_t FONT_KEY = 3005;
	constexpr std::uint16_t FONT_INPUT = 3006;
	constexpr std::uint16_t FONT_TITLE = 3007;
	constexpr std::uint16_t FONT_MED_YELLOW = 3008;
	constexpr std::uint16_t FONT_SMALL_GREY = 3009;
	constexpr std::uint16_t LINE_GREY = 3101;
	constexpr std::uint16_t STR_SPEED = 4001;
	constexpr std::uint16_t STR_STATUS = 4002;
	constexpr std::uint16_t STR_VACUUM = 4003;
	constexpr std::uint16_t STR_MESSAGE = 4004;
	constexpr std::uint16_t STR_ALARM1 = 4011;
	constexpr std::uint16_t STR_ALARM2 = 4012;
	constexpr std::uint16_t STR_ALARM3 = 4013;
	constexpr std::uint16_t STR_TABLE_TITLE = 4020;
	constexpr std::uint16_t NUM_AVG_POP = 5001;
	constexpr std::uint16_t NUM_AVG_PLANTS = 5002;
	constexpr std::uint16_t NUM_AVG_SKIP = 5003;
	constexpr std::uint16_t NUM_AVG_DOUBLE = 5004;
	constexpr std::uint16_t NUM_AVG_SING = 5005;
	constexpr std::uint16_t NUM_TARGET = 5006;
	constexpr std::uint16_t NUM_SPACING = 5007;
	constexpr std::uint16_t NUM_AREA = 5008;
	constexpr std::uint16_t NUM_SEEDS = 5009;

	constexpr std::uint16_t row_col(std::uint8_t row) { return static_cast<std::uint16_t>(10000 + row); }
	constexpr std::uint16_t row_bar(std::uint8_t row) { return static_cast<std::uint16_t>(10100 + row); }
	constexpr std::uint16_t row_pop(std::uint8_t row) { return static_cast<std::uint16_t>(10200 + row); }
	constexpr std::uint16_t row_skip(std::uint8_t row) { return static_cast<std::uint16_t>(10300 + row); }
	constexpr std::uint16_t row_dbl(std::uint8_t row) { return static_cast<std::uint16_t>(10400 + row); }
	constexpr std::uint16_t row_trow(std::uint8_t row) { return static_cast<std::uint16_t>(10500 + row); }
	constexpr std::uint16_t row_tpop(std::uint8_t row) { return static_cast<std::uint16_t>(10600 + row); }
	constexpr std::uint16_t row_tplants(std::uint8_t row) { return static_cast<std::uint16_t>(10700 + row); }
	constexpr std::uint16_t row_tskip(std::uint8_t row) { return static_cast<std::uint16_t>(10800 + row); }
	constexpr std::uint16_t row_tdbl(std::uint8_t row) { return static_cast<std::uint16_t>(10900 + row); }
	constexpr std::uint16_t row_tsing(std::uint8_t row) { return static_cast<std::uint16_t>(11000 + row); }
	constexpr std::uint16_t row_tfill(std::uint8_t row) { return static_cast<std::uint16_t>(11100 + row); }
	constexpr std::uint16_t row_tstat(std::uint8_t row) { return static_cast<std::uint16_t>(11200 + row); }

	constexpr std::size_t LEN_SPEED = 15;
	constexpr std::size_t LEN_STATUS = 22;
	constexpr std::size_t LEN_VACUUM = 14;
	constexpr std::size_t LEN_MESSAGE = 38;
	constexpr std::size_t LEN_ALARM1 = 26;
	constexpr std::size_t LEN_ALARM2 = 26;
	constexpr std::size_t LEN_ALARM3 = 26;
	constexpr std::size_t LEN_TABLE_TITLE = 30;

	/// Поле за въвеждане на всеки параметър (0 = няма в менюто) и неговото отместване (за отрицателни стойности)
	struct ParamField
	{
		std::uint16_t objectId;
		std::int32_t offset;
	};
	constexpr std::array<ParamField, monitor::PARAM_COUNT> PARAM_FIELDS = { {
	  { 6001, 0 }, // RowCount
	  { 6002, 0 }, // RowSpacingMm
	  { 6003, 0 }, // TargetPerDa
	  { 6004, 0 }, // DiscHoles
	  { 6005, 0 }, // ShaftPulsesPerDiscRev10
	  { 6006, 0 }, // SkipAlarmCount
	  { 6007, 0 }, // AlarmWindowSeeds
	  { 6008, 0 }, // PopTolPct
	  { 6009, 0 }, // BlockedMs
	  { 6010, 0 }, // MinSpeedKmh10
	  { 6011, 0 }, // MinGapUs
	  { 6012, 0 }, // SensorActiveHigh
	  { 6013, 0 }, // GerminationPct
	  { 6014, 0 }, // VacuumMinPa
	  { 6015, 0 }, // VacuumFullScalePa
	  { 6016, 0 }, // SpeedSource
	  { 6017, -20000 }, // OffsetXMm
	  { 6018, 0 }, // Language
	  { 6019, 0 }, // SimMode
	  { 6020, 0 }, // DoubleLimitPct
	  { 6021, 0 }, // SkipLimitPct
	} };

	/// Параметрите – отметки (Input Boolean)
	constexpr bool param_is_boolean(monitor::ParamId id)
	{
		return (monitor::ParamId::SimMode == id) || (monitor::ParamId::SensorActiveHigh == id);
	}
} // namespace vt_ids
