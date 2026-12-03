#include "isobus_app.hpp"

#include "../app_events.hpp"
#include "../board.hpp"
#include "../pool/pool_table.hpp"
#include "../vt_ids.hpp"
#include "speed_source.hpp"

#include "isobus/hardware_integration/can_hardware_interface.hpp"
#include "isobus/hardware_integration/twai_plugin.hpp"
#include "isobus/isobus/can_NAME.hpp"
#include "isobus/isobus/can_constants.hpp"
#include "isobus/isobus/can_network_manager.hpp"
#include "isobus/isobus/can_partnered_control_function.hpp"
#include "isobus/isobus/can_stack_logger.hpp"
#include "isobus/isobus/isobus_virtual_terminal_client.hpp"

#include "driver/twai.h"
#include "esp_log.h"
#include "esp_mac.h"

#include <atomic>
#include <cstdio>
#include <memory>
#include <string>

namespace isobus_app
{
	namespace
	{
		constexpr const char *TAG = "isobus";

		/// Код на производител: 1407 е тестовият код от примерите на AgIsoStack++ (за продажба – собствен код от AEF/SAE)
		constexpr std::uint16_t MANUFACTURER_CODE = 1407;

		// TWAIPlugin пази указатели към тези структури – трябва да са статични
		twai_general_config_t twaiGeneral = TWAI_GENERAL_CONFIG_DEFAULT(board::CAN_TX_PIN, board::CAN_RX_PIN, TWAI_MODE_NORMAL);
		twai_timing_config_t twaiTiming = TWAI_TIMING_CONFIG_250KBITS(); // ISOBUS = 250 kbit/s
		twai_filter_config_t twaiFilter = TWAI_FILTER_CONFIG_ACCEPT_ALL();

		std::shared_ptr<isobus::CANHardwarePlugin> canDriver;
		std::shared_ptr<isobus::InternalControlFunction> internalCf;
		std::shared_ptr<isobus::PartneredControlFunction> vtPartner;
		std::shared_ptr<isobus::PartneredControlFunction> tcPartner;
		std::shared_ptr<isobus::VirtualTerminalClient> vtClient;
		tc_link::TcLink tcLink;
		dm1::Dm1 dm1Instance;
		char serialNumber[16] = "0";

		std::atomic<std::uint16_t> framesBySource[256];
		std::atomic<std::uint32_t> framesTotal{ 0 };

		class EspLogger : public isobus::CANStackLogger
		{
		public:
			void sink_CAN_stack_log(CANStackLogger::LoggingLevel level, const std::string &text) override
			{
				switch (level)
				{
					case LoggingLevel::Debug:
						ESP_LOGD("agiso", "%s", text.c_str());
						break;
					case LoggingLevel::Info:
						ESP_LOGI("agiso", "%s", text.c_str());
						break;
					case LoggingLevel::Warning:
						ESP_LOGW("agiso", "%s", text.c_str());
						break;
					default:
						ESP_LOGE("agiso", "%s", text.c_str());
						break;
				}
			}
		};
		EspLogger logger;

		class VtSink : public ui::Sink
		{
		public:
			bool change_string(std::uint16_t objectId, const std::string &vtEncoded) override
			{
				return vt_connected() && vtClient->send_change_string_value(objectId, vtEncoded);
			}
			bool change_number(std::uint16_t objectId, std::uint32_t value) override
			{
				return vt_connected() && vtClient->send_change_numeric_value(objectId, value);
			}
			bool change_attribute(std::uint16_t objectId, std::uint8_t attributeId, std::uint32_t value) override
			{
				return vt_connected() && vtClient->send_change_attribute(objectId, attributeId, value);
			}
			bool change_active_mask(std::uint16_t maskId) override
			{
				return vt_connected() && vtClient->send_change_active_mask(vt_ids::WORKING_SET, maskId);
			}
			bool set_visible(std::uint16_t objectId, bool visible) override
			{
				return vt_connected() &&
				  vtClient->send_hide_show_object(objectId,
				                                  visible ? isobus::VirtualTerminalClient::HideShowObjectCommand::ShowObject :
				                                            isobus::VirtualTerminalClient::HideShowObjectCommand::HideObject);
			}
		};
		VtSink vtSinkInstance;

		/// Етикет на версията на пула (7 знака) – при всяка промяна е различен, терминалът не зарежда стар запис
		std::string pool_version(char prefix, const std::uint8_t *data, std::size_t size)
		{
			std::uint32_t h = 2166136261u;
			for (std::size_t i = 0; i < size; i++)
			{
				h = (h ^ data[i]) * 16777619u;
			}
			char text[8];
			std::snprintf(text, sizeof(text), "%c%06X", prefix, static_cast<unsigned>(h & 0xFFFFFF));
			return std::string(text, 7);
		}

		void on_soft_key(const isobus::VirtualTerminalClient::VTKeyEvent &event)
		{
			if (isobus::VirtualTerminalClient::KeyActivationCode::ButtonPressedOrLatched == event.keyEvent)
			{
				app_events::post({ app_events::Type::SoftKey, event.objectID, 0 });
			}
		}

		void on_numeric_change(const isobus::VirtualTerminalClient::VTChangeNumericValueEvent &event)
		{
			app_events::post({ app_events::Type::NumericChange, event.objectID, event.value });
		}
	} // namespace

	bool start(const monitor::Params &params, const char *softwareVersion, std::uint8_t &poolRows)
	{
		isobus::CANStackLogger::set_can_stack_logger_sink(&logger);
		isobus::CANStackLogger::set_log_level(isobus::CANStackLogger::LoggingLevel::Info);

		twaiGeneral.rx_queue_len = 40;
		twaiGeneral.tx_queue_len = 40;
		canDriver = std::make_shared<isobus::TWAIPlugin>(&twaiGeneral, &twaiTiming, &twaiFilter);
		isobus::CANHardwareInterface::set_number_of_can_channels(1);
		isobus::CANHardwareInterface::assign_can_channel_frame_handler(0, canDriver);
		isobus::CANHardwareInterface::get_can_frame_received_event_dispatcher().add_listener([](const isobus::CANMessageFrame &frame) {
			framesTotal.fetch_add(1, std::memory_order_relaxed);
			if (frame.isExtendedFrame)
			{
				framesBySource[frame.identifier & 0xFF].fetch_add(1, std::memory_order_relaxed);
			}
		});
		if (!isobus::CANHardwareInterface::start() || !canDriver->get_is_valid())
		{
			ESP_LOGE(TAG, "CAN драйверът не стартира");
			return false;
		}

		std::uint8_t mac[6] = {};
		esp_efuse_mac_get_default(mac);
		const std::uint32_t identity = ((static_cast<std::uint32_t>(mac[3]) << 16) | (mac[4] << 8) | mac[5]) & 0x1FFFFF;
		std::snprintf(serialNumber, sizeof(serialNumber), "%02X%02X%02X%02X%02X%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

		isobus::NAME name(0);
		name.set_arbitrary_address_capable(true);
		name.set_industry_group(static_cast<std::uint8_t>(isobus::NAME::IndustryGroup::AgriculturalAndForestryEquipment));
		name.set_device_class(static_cast<std::uint8_t>(isobus::NAME::DeviceClass::PlanterSeeder));
		name.set_device_class_instance(0);
		name.set_function_code(static_cast<std::uint8_t>(isobus::NAME::Function::SectionOnOffControl));
		name.set_function_instance(0);
		name.set_ecu_instance(0);
		name.set_identity_number(identity);
		name.set_manufacturer_code(MANUFACTURER_CODE);
		internalCf = isobus::CANNetworkManager::CANNetwork.create_internal_control_function(name, 0);

		const std::vector<isobus::NAMEFilter> vtFilters = {
			isobus::NAMEFilter(isobus::NAME::NAMEParameters::FunctionCode, static_cast<std::uint8_t>(isobus::NAME::Function::VirtualTerminal)),
			isobus::NAMEFilter(isobus::NAME::NAMEParameters::FunctionInstance, 0),
		};
		const std::vector<isobus::NAMEFilter> tcFilters = {
			isobus::NAMEFilter(isobus::NAME::NAMEParameters::FunctionCode, static_cast<std::uint8_t>(isobus::NAME::Function::TaskController)),
			isobus::NAMEFilter(isobus::NAME::NAMEParameters::FunctionInstance, 0),
		};
		vtPartner = isobus::CANNetworkManager::CANNetwork.create_partnered_control_function(0, vtFilters);
		tcPartner = isobus::CANNetworkManager::CANNetwork.create_partnered_control_function(0, tcFilters);

		// --- Virtual Terminal: пулът за езика и броя редове
		const bool bg = (0 == params.get(monitor::ParamId::Language));
		const std::uint8_t rows = static_cast<std::uint8_t>(params.get(monitor::ParamId::RowCount));
		const pool_table::Entry &pool = pool_table::select(bg, rows);
		poolRows = pool.rows;
		const std::size_t poolSize = static_cast<std::size_t>(pool.end - pool.start);
		vtClient = std::make_shared<isobus::VirtualTerminalClient>(vtPartner, internalCf);
		vtClient->set_object_pool(0, pool.start, static_cast<std::uint32_t>(poolSize), pool_version(bg ? 'B' : 'E', pool.start, poolSize));
		vtClient->set_object_pool_scaling(0, vt_ids::DESIGN_MASK_PX, vt_ids::DESIGN_KEY_PX);
		vtClient->get_vt_soft_key_event_dispatcher().add_listener(on_soft_key);
		vtClient->get_vt_button_event_dispatcher().add_listener(on_soft_key);
		vtClient->get_vt_change_numeric_value_event_dispatcher().add_listener(on_numeric_change);
		vtClient->initialize(true);

		// --- Скорост (AgOpenGPS TC праща GBSD/WBSD), Task Controller, диагностика
		speed_source::start();
		tcLink.start(tcPartner,
		             internalCf,
		             vtPartner,
		             rows,
		             params.get(monitor::ParamId::RowSpacingMm),
		             params.get(monitor::ParamId::OffsetXMm),
		             bg,
		             softwareVersion,
		             serialNumber);
		dm1Instance.start(internalCf, softwareVersion, serialNumber);

		ESP_LOGI(TAG, "ISOBUS стартиран, сериен номер %s, пул %s за %u реда (%u B)", serialNumber, bg ? "BG" : "EN", static_cast<unsigned>(pool.rows), static_cast<unsigned>(poolSize));
		return true;
	}

	ui::Sink &vt_sink()
	{
		return vtSinkInstance;
	}

	bool vt_connected()
	{
		return (nullptr != vtClient) && vtClient->get_is_connected();
	}

	tc_link::TcLink &tc()
	{
		return tcLink;
	}

	dm1::Dm1 &diagnostics()
	{
		return dm1Instance;
	}

	void log_bus_diagnostics()
	{
		twai_status_info_t status = {};
		twai_get_status_info(&status);
		static const char *const STATES[] = { "STOPPED", "RUNNING", "BUS_OFF", "RECOVERING" };
		char sources[200] = "";
		std::size_t used = 0;
		for (int sa = 0; sa < 256; sa++)
		{
			const std::uint16_t n = framesBySource[sa].exchange(0, std::memory_order_relaxed);
			if ((0 != n) && (used < sizeof(sources) - 16))
			{
				used += std::snprintf(sources + used, sizeof(sources) - used, " %02X:%u", sa, static_cast<unsigned>(n));
			}
		}
		const unsigned myAddress = (nullptr != internalCf) ? internalCf->get_address() : 0xFE;
		ESP_LOGI(TAG,
		         "Шина: %s, моят адрес %02X, TEC=%lu REC=%lu, приети %lu кадъра, по адрес:%s",
		         STATES[status.state & 3],
		         myAddress,
		         static_cast<unsigned long>(status.tx_error_counter),
		         static_cast<unsigned long>(status.rx_error_counter),
		         static_cast<unsigned long>(framesTotal.exchange(0, std::memory_order_relaxed)),
		         (0 != used) ? sources : " няма");
	}

	void check_can_bus()
	{
		twai_status_info_t status = {};
		if (ESP_OK != twai_get_status_info(&status))
		{
			return;
		}
		if (TWAI_STATE_BUS_OFF == status.state)
		{
			ESP_LOGW(TAG, "CAN bus-off – възстановяване");
			twai_initiate_recovery();
		}
		else if (TWAI_STATE_STOPPED == status.state)
		{
			twai_start();
		}
	}
} // namespace isobus_app
