// Активни аларми -> DM1 (ISO 11783-12 / J1939-73). Терминалите и диагностиката ги виждат като DTC.
#pragma once

#include "../logic/seed_monitor.hpp"

#include "isobus/isobus/isobus_diagnostic_protocol.hpp"

#include <cstdint>
#include <memory>

namespace dm1
{
	/// Собствени SPN (обхват на производителя 520192..524287)
	constexpr std::uint32_t SPN_SKIPS_ROW1 = 520300; ///< + ред (0..23): пропуски >= X
	constexpr std::uint32_t SPN_BLOCKED_ROW1 = 520330; ///< + ред: няма семе
	constexpr std::uint32_t SPN_NO_SPEED = 520360;
	constexpr std::uint32_t SPN_VACUUM = 520361;
	constexpr std::uint32_t SPN_DRIVE = 520362;

	class Dm1
	{
	public:
		void start(std::shared_ptr<isobus::InternalControlFunction> internal, const char *softwareVersion, const char *serialNumber);

		/// Синхронизира активните DTC със състоянието (вика се на всеки цикъл, праща само промените).
		void set_status(const monitor::Status &status);

	private:
		void set(std::uint32_t spn, isobus::DiagnosticProtocol::FailureModeIdentifier fmi, bool active);

		std::unique_ptr<isobus::DiagnosticProtocol> protocol;
		std::uint32_t lastSkips = 0;
		std::uint32_t lastBlocked = 0;
		bool lastNoSpeed = false;
		bool lastVacuum = false;
		bool lastDrive = false;
	};
} // namespace dm1
