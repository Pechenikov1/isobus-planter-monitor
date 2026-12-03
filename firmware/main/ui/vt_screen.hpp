// VT екранът на монитора: стълбчета и числа по редове, таблица, настройки, аларми.
// Чист C++ – изпраща промените през ui::Sink (на устройството – AgIsoStack VirtualTerminalClient).
#pragma once

#include "../logic/params.hpp"
#include "../logic/seed_monitor.hpp"
#include "texts.hpp"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace ui
{
	/// Какво може да се промени на терминала
	class Sink
	{
	public:
		virtual ~Sink() = default;
		virtual bool change_string(std::uint16_t objectId, const std::string &vtEncoded) = 0;
		virtual bool change_number(std::uint16_t objectId, std::uint32_t value) = 0;
		virtual bool change_attribute(std::uint16_t objectId, std::uint8_t attributeId, std::uint32_t value) = 0;
		virtual bool change_active_mask(std::uint16_t maskId) = 0;
		virtual bool set_visible(std::uint16_t objectId, bool visible) = 0;
	};

	enum class Action : std::uint8_t
	{
		None,
		ResetCounters
	};

	struct ParamChange
	{
		bool valid = false;
		monitor::ParamId id = monitor::ParamId::Count;
		std::int32_t value = 0;
	};

	struct ScreenInput
	{
		std::uint32_t nowMs = 0;
		const monitor::Status *status = nullptr;
		const monitor::Params *params = nullptr;
		bool tcConnected = false;
		bool raised = false;
		monitor::SpeedSource speedSource = monitor::SpeedSource::None;
		bool simulation = false;
	};

	class VtScreen
	{
	public:
		static constexpr std::uint32_t REALERT_MS = 120000; ///< потвърдена, но още активна аларма – отново след 2 min
		static constexpr std::uint8_t ATTR_BAR_COLOUR = 3;
		static constexpr std::uint8_t ATTR_BAR_MAX = 8;
		static constexpr std::uint8_t ATTR_BAR_TARGET = 11;

		/// rows – брой редове (параметър), poolRows – колоните на заредения пул (>= rows)
		VtScreen(texts::Lang lang, std::uint8_t rows, std::uint8_t poolRows);

		/// Терминалът току-що се свърза – всичко се изпраща наново.
		void on_connected();

		Action on_soft_key(std::uint16_t objectId, Sink &sink);
		ParamChange on_numeric_change(std::uint16_t objectId, std::uint32_t value) const;

		void show_message(const char *utf8, std::uint32_t nowMs, std::uint32_t durationMs = 5000);

		/// Обновяване (на ~200 ms): изпраща само променените стойности.
		void refresh(const ScreenInput &in, Sink &sink);

	private:
		void send_number(Sink &sink, std::uint16_t id, std::uint32_t value);
		void send_string(Sink &sink, std::uint16_t id, const std::string &utf8, std::size_t length);
		void send_attribute(Sink &sink, std::uint16_t id, std::uint8_t attr, std::uint32_t value);
		void goto_mask(Sink &sink, std::uint16_t mask);
		void update_alarms(const ScreenInput &in, Sink &sink);
		void first_refresh(const ScreenInput &in, Sink &sink);

		texts::Lang lang;
		std::uint8_t rows;
		std::uint8_t poolRows;
		bool needFull = true;
		std::uint16_t activeMask;
		std::uint16_t maskBeforeAlarm;
		std::uint8_t tablePage = 0;
		std::map<std::uint16_t, std::uint32_t> sentNumbers;
		std::map<std::uint32_t, std::uint32_t> sentAttributes;
		std::map<std::uint16_t, std::string> sentStrings;

		std::string message;
		std::uint32_t messageUntilMs = 0;
		bool messageArmed = false;
		std::uint32_t messageDurationMs = 0;

		std::vector<std::uint16_t> acknowledged; ///< потвърдени активни аларми (вид << 8 | ред)
		std::uint32_t ackMs = 0;
		bool ackPending = false;
	};
} // namespace ui
