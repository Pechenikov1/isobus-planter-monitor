// Приемане на скоростта от шината (MSS, GBSD, WBSD, PGN 65256).
// Съобщенията идват в нишката на AgIsoStack и се пазят в атомарни променливи;
// управляващата задача ги чете с read() – без мютекси и без блокиране.
#pragma once

#include "../logic/speed_select.hpp"

#include <cstdint>

namespace speed_source
{
	/// Регистрира приемането (след като CAN мрежата е стартирана).
	void start();

	/// Текущата скорост според настройката SpeedSource (0 = авто, 1..4 = фиксиран източник).
	speed::Result read(std::uint32_t nowMs, int preferred);

	/// Записва в лога кои съобщения за скорост има на шината (вика се периодично, напр. на 1 s).
	void log_diagnostics(std::uint32_t nowMs, const speed::Result &active);
} // namespace speed_source
