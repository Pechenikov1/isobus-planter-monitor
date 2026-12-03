// ISOBUS: CAN драйвер, адрес (NAME), Virtual Terminal, Task Controller, скорост и DM1.
#pragma once

#include "../logic/params.hpp"
#include "../ui/vt_screen.hpp"
#include "dm1.hpp"
#include "tc_link.hpp"

namespace isobus_app
{
	/// Стартира CAN и всички клиенти. Връща false, ако CAN драйверът не тръгне.
	/// poolRows – колко колони има избраният VT пул (>= броя редове).
	bool start(const monitor::Params &params, const char *softwareVersion, std::uint8_t &poolRows);

	ui::Sink &vt_sink();
	bool vt_connected();
	tc_link::TcLink &tc();
	dm1::Dm1 &diagnostics();

	/// Проверява за „bus-off“ и възстановява CAN контролера (на ~1 s).
	void check_can_bus();

	/// Състояние на шината в лога.
	void log_bus_diagnostics();
} // namespace isobus_app
