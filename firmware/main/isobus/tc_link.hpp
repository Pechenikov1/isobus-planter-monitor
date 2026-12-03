// Task Controller клиент (TC-SC): описание на сеялката (DDOP) – по една секция на ред.
// Мониторът не управлява нищо: от TC взема кои редове трябва да сеят (за алармите),
// а като „реално състояние“ връща редовете, в които падат семена – така картата на покритието
// в AgOpenGPS показва реално засятото.
#pragma once

#include "isobus/isobus/isobus_device_descriptor_object_pool.hpp"
#include "isobus/isobus/isobus_task_controller_client.hpp"

#include <atomic>
#include <cstdint>
#include <memory>

namespace tc_link
{
	constexpr std::uint16_t ELEMENT_DEVICE = 0;
	constexpr std::uint16_t ELEMENT_CONNECTOR = 1;
	constexpr std::uint16_t ELEMENT_BOOM = 2;
	constexpr std::uint16_t ELEMENT_SECTION1 = 3;
	constexpr std::uint8_t MAX_SECTIONS = 32; ///< DDI 161/162 – до 32 секции

	/// Създава DDOP за rows реда през rowSpacingMm. Чиста функция.
	bool build_ddop(isobus::DeviceDescriptorObjectPool &ddop,
	                std::uint64_t clientName,
	                std::uint8_t rows,
	                std::int32_t rowSpacingMm,
	                std::int32_t offsetXMm,
	                bool languageBg,
	                const char *softwareVersion,
	                const char *serialNumber);

	/// Кондензирано състояние (DDI 161/162, 290/291): 2 бита на секция, 0 = изкл, 1 = вкл, 3 = няма секция
	std::uint32_t encode_condensed(std::uint32_t mask, std::uint8_t count, std::uint8_t first);
	std::uint32_t decode_condensed(std::uint32_t value, std::uint8_t first);

	struct TcInput
	{
		bool connected = false;
		bool sectionsKnown = false; ///< TC е изпратил поне една команда за секциите (иначе всички се смятат за включени)
		std::uint32_t sectionMask = 0; ///< бит i = TC иска ред i да сее
	};

	class TcLink
	{
	public:
		void start(std::shared_ptr<isobus::PartneredControlFunction> tcPartner,
		           std::shared_ptr<isobus::InternalControlFunction> client,
		           std::shared_ptr<isobus::PartneredControlFunction> vtPartner,
		           std::uint8_t rows,
		           std::int32_t rowSpacingMm,
		           std::int32_t offsetXMm,
		           bool languageBg,
		           const char *softwareVersion,
		           const char *serialNumber);

		TcInput input();

		/// seedingMask – редове с падащи семена; population – средна гъстота (семена/дка = 0.001 /m²)
		void publish(std::uint32_t seedingMask, bool working, std::uint16_t population);

		bool connected() const;

	private:
		static bool request_value(std::uint16_t element, std::uint16_t ddi, std::int32_t &value, void *self);
		static bool value_command(std::uint16_t element, std::uint16_t ddi, std::int32_t value, void *self);

		std::shared_ptr<isobus::TaskControllerClient> client;
		std::shared_ptr<isobus::DeviceDescriptorObjectPool> ddop;
		std::uint8_t rows = 0;
		std::int32_t widthMm = 0;
		std::atomic<std::uint32_t> setpointMask{ 0 };
		std::atomic<bool> setpointReceived{ false };
		std::atomic<std::uint32_t> actualMask{ 0 };
		std::atomic<bool> working{ false };
		std::atomic<std::int32_t> population{ 0 };
		bool wasConnected = false;
		bool published = false;
	};
} // namespace tc_link
