#include "tc_link.hpp"

#include "isobus/isobus/can_constants.hpp"
#include "isobus/isobus/isobus_standard_data_description_indices.hpp"

#include <array>
#include <cstdio>
#include <string>

namespace tc_link
{
	namespace
	{
		using isobus::DataDescriptionIndex;
		using PD = isobus::task_controller_object::DeviceProcessDataObject;
		using ElementType = isobus::task_controller_object::DeviceElementObject::Type;

		enum ObjectId : std::uint16_t
		{
			OBJ_DEVICE_ELEMENT = 1,
			OBJ_DEVICE_WORK_STATE = 2,
			OBJ_CONNECTOR = 3,
			OBJ_CONNECTOR_X = 4,
			OBJ_CONNECTOR_Y = 5,
			OBJ_CONNECTOR_TYPE = 6,
			OBJ_BOOM = 7,
			OBJ_BOOM_X = 8,
			OBJ_BOOM_Y = 9,
			OBJ_BOOM_Z = 10,
			OBJ_BOOM_WIDTH = 11,
			OBJ_SECTION_CONTROL_STATE = 12,
			OBJ_ACTUAL_1_16 = 13,
			OBJ_SETPOINT_1_16 = 14,
			OBJ_ACTUAL_17_32 = 15,
			OBJ_SETPOINT_17_32 = 16,
			OBJ_ACTUAL_RATE = 17,
			OBJ_PRESENTATION_MM = 100,
			OBJ_PRESENTATION_M = 101,
			OBJ_PRESENTATION_RATE = 102,
			OBJ_SECTION = 200, ///< 200..231
			OBJ_SECTION_X = 300,
			OBJ_SECTION_Y = 400,
			OBJ_SECTION_WIDTH = 500,
		};

		constexpr std::uint8_t PROP_DEFAULT_SET = static_cast<std::uint8_t>(PD::PropertiesBit::MemberOfDefaultSet);
		constexpr std::uint8_t PROP_SETTABLE = static_cast<std::uint8_t>(PD::PropertiesBit::Settable);
		constexpr std::uint8_t TRIG_ON_CHANGE = static_cast<std::uint8_t>(PD::AvailableTriggerMethods::OnChange);
		constexpr std::uint8_t TRIG_TIME = static_cast<std::uint8_t>(PD::AvailableTriggerMethods::TimeInterval);
		constexpr std::int32_t CONNECTOR_TYPE_3POINT_MOUNTED = 3;

		constexpr std::uint16_t ddi(DataDescriptionIndex d)
		{
			return static_cast<std::uint16_t>(d);
		}

		/// Отпечатък (7 знака) – TC презарежда DDOP само ако той се промени
		std::string structure_label(std::uint8_t rows, std::int32_t spacing, std::int32_t offsetX, const char *version)
		{
			std::uint32_t h = 2166136261u;
			auto mix = [&h](std::uint32_t v) {
				for (int i = 0; i < 4; i++)
				{
					h = (h ^ ((v >> (8 * i)) & 0xFF)) * 16777619u;
				}
			};
			mix(rows);
			mix(static_cast<std::uint32_t>(spacing));
			mix(static_cast<std::uint32_t>(offsetX));
			for (const char *p = version; (nullptr != p) && (0 != *p); p++)
			{
				mix(static_cast<unsigned char>(*p));
			}
			char label[8];
			std::snprintf(label, sizeof(label), "P%06X", static_cast<unsigned>(h & 0xFFFFFF));
			return std::string(label, 7);
		}
	} // namespace

	std::uint32_t encode_condensed(std::uint32_t mask, std::uint8_t count, std::uint8_t first)
	{
		std::uint32_t value = 0;
		for (std::uint8_t i = 0; i < 16; i++)
		{
			const std::uint8_t section = static_cast<std::uint8_t>(first + i);
			std::uint32_t state = 0x03; // няма такава секция
			if (section < count)
			{
				state = (0 != (mask & (1u << section))) ? 0x01 : 0x00;
			}
			value |= state << (2 * i);
		}
		return value;
	}

	std::uint32_t decode_condensed(std::uint32_t value, std::uint8_t first)
	{
		std::uint32_t mask = 0;
		for (std::uint8_t i = 0; i < 16; i++)
		{
			if (0x01 == ((value >> (2 * i)) & 0x03))
			{
				mask |= 1u << (first + i);
			}
		}
		return mask;
	}

	bool build_ddop(isobus::DeviceDescriptorObjectPool &ddop,
	                std::uint64_t clientName,
	                std::uint8_t rows,
	                std::int32_t rowSpacingMm,
	                std::int32_t offsetXMm,
	                bool languageBg,
	                const char *softwareVersion,
	                const char *serialNumber)
	{
		if ((0 == rows) || (rows > MAX_SECTIONS))
		{
			return false;
		}
		ddop.clear();
		bool ok = true;
		const std::int32_t widthMm = rows * rowSpacingMm;
		const std::array<std::uint8_t, 7> localization = languageBg ? std::array<std::uint8_t, 7>{ 'b', 'g', 0x00, 0x00, 0x00, 0x00, 0xFF } :
		                                                              std::array<std::uint8_t, 7>{ 'e', 'n', 0x40, 0x00, 0x00, 0x00, 0xFF };

		ok &= ddop.add_device("Planter monitor", softwareVersion, serialNumber, structure_label(rows, rowSpacingMm, offsetXMm, softwareVersion), localization, std::vector<std::uint8_t>(), clientName);
		ok &= ddop.add_device_element("Planter", ELEMENT_DEVICE, 0, ElementType::Device, OBJ_DEVICE_ELEMENT);
		ok &= ddop.add_device_process_data("Actual Work State", ddi(DataDescriptionIndex::ActualWorkState), isobus::NULL_OBJECT_ID, PROP_DEFAULT_SET, TRIG_ON_CHANGE, OBJ_DEVICE_WORK_STATE);

		ok &= ddop.add_device_element("Connector", ELEMENT_CONNECTOR, OBJ_DEVICE_ELEMENT, ElementType::Connector, OBJ_CONNECTOR);
		ok &= ddop.add_device_process_data("Connector X", ddi(DataDescriptionIndex::DeviceElementOffsetX), OBJ_PRESENTATION_MM, PROP_SETTABLE, 0, OBJ_CONNECTOR_X);
		ok &= ddop.add_device_process_data("Connector Y", ddi(DataDescriptionIndex::DeviceElementOffsetY), OBJ_PRESENTATION_MM, PROP_SETTABLE, 0, OBJ_CONNECTOR_Y);
		ok &= ddop.add_device_property("Type", CONNECTOR_TYPE_3POINT_MOUNTED, ddi(DataDescriptionIndex::ConnectorType), isobus::NULL_OBJECT_ID, OBJ_CONNECTOR_TYPE);

		ok &= ddop.add_device_element("Rows", ELEMENT_BOOM, OBJ_DEVICE_ELEMENT, ElementType::Function, OBJ_BOOM);
		ok &= ddop.add_device_property("Offset X", offsetXMm, ddi(DataDescriptionIndex::DeviceElementOffsetX), OBJ_PRESENTATION_MM, OBJ_BOOM_X);
		ok &= ddop.add_device_property("Offset Y", 0, ddi(DataDescriptionIndex::DeviceElementOffsetY), OBJ_PRESENTATION_MM, OBJ_BOOM_Y);
		ok &= ddop.add_device_property("Offset Z", 0, ddi(DataDescriptionIndex::DeviceElementOffsetZ), OBJ_PRESENTATION_MM, OBJ_BOOM_Z);
		ok &= ddop.add_device_process_data("Working Width", ddi(DataDescriptionIndex::ActualWorkingWidth), OBJ_PRESENTATION_M, PROP_DEFAULT_SET, TRIG_ON_CHANGE, OBJ_BOOM_WIDTH);
		ok &= ddop.add_device_process_data("Section Control State", ddi(DataDescriptionIndex::SectionControlState), isobus::NULL_OBJECT_ID, PROP_DEFAULT_SET | PROP_SETTABLE, TRIG_ON_CHANGE | TRIG_TIME, OBJ_SECTION_CONTROL_STATE);
		ok &= ddop.add_device_process_data("Actual Work State 1-16", ddi(DataDescriptionIndex::ActualCondensedWorkState1_16), isobus::NULL_OBJECT_ID, PROP_DEFAULT_SET, TRIG_ON_CHANGE | TRIG_TIME, OBJ_ACTUAL_1_16);
		ok &= ddop.add_device_process_data("Setpoint Work State 1-16", ddi(DataDescriptionIndex::SetpointCondensedWorkState1_16), isobus::NULL_OBJECT_ID, PROP_DEFAULT_SET | PROP_SETTABLE, TRIG_ON_CHANGE, OBJ_SETPOINT_1_16);
		if (rows > 16)
		{
			ok &= ddop.add_device_process_data("Actual Work State 17-32", ddi(DataDescriptionIndex::ActualCondensedWorkState17_32), isobus::NULL_OBJECT_ID, PROP_DEFAULT_SET, TRIG_ON_CHANGE | TRIG_TIME, OBJ_ACTUAL_17_32);
			ok &= ddop.add_device_process_data("Setpoint Work State 17-32", ddi(DataDescriptionIndex::SetpointCondensedWorkState17_32), isobus::NULL_OBJECT_ID, PROP_DEFAULT_SET | PROP_SETTABLE, TRIG_ON_CHANGE, OBJ_SETPOINT_17_32);
		}
		// Средна гъстота за документиране: DDI 12 е в 0.001 бр./m² = бр./дка
		ok &= ddop.add_device_process_data("Actual Seed Rate", ddi(DataDescriptionIndex::ActualCountPerAreaApplicationRate), OBJ_PRESENTATION_RATE, PROP_DEFAULT_SET, TRIG_ON_CHANGE | TRIG_TIME, OBJ_ACTUAL_RATE);

		for (std::uint8_t i = 0; i < rows; i++)
		{
			char name[16];
			std::snprintf(name, sizeof(name), "Row %u", i + 1u);
			const std::int32_t offsetY = static_cast<std::int32_t>((2 * i - (rows - 1)) * rowSpacingMm / 2); // ред 1 вляво (Y < 0)
			ok &= ddop.add_device_element(name, static_cast<std::uint16_t>(ELEMENT_SECTION1 + i), OBJ_BOOM, ElementType::Section, static_cast<std::uint16_t>(OBJ_SECTION + i));
			ok &= ddop.add_device_property("Offset X", offsetXMm, ddi(DataDescriptionIndex::DeviceElementOffsetX), OBJ_PRESENTATION_MM, static_cast<std::uint16_t>(OBJ_SECTION_X + i));
			ok &= ddop.add_device_property("Offset Y", offsetY, ddi(DataDescriptionIndex::DeviceElementOffsetY), OBJ_PRESENTATION_MM, static_cast<std::uint16_t>(OBJ_SECTION_Y + i));
			ok &= ddop.add_device_property("Width", rowSpacingMm, ddi(DataDescriptionIndex::ActualWorkingWidth), OBJ_PRESENTATION_M, static_cast<std::uint16_t>(OBJ_SECTION_WIDTH + i));
		}

		ok &= ddop.add_device_value_presentation("mm", 0, 1.0f, 0, OBJ_PRESENTATION_MM);
		ok &= ddop.add_device_value_presentation("m", 0, 0.001f, 2, OBJ_PRESENTATION_M);
		ok &= ddop.add_device_value_presentation("seeds/daa", 0, 1.0f, 0, OBJ_PRESENTATION_RATE);
		if (!ok)
		{
			return false;
		}

		auto element = [&ddop](std::uint16_t id) {
			return std::static_pointer_cast<isobus::task_controller_object::DeviceElementObject>(ddop.get_object_by_id(id));
		};
		element(OBJ_DEVICE_ELEMENT)->add_reference_to_child_object(OBJ_DEVICE_WORK_STATE);
		auto connector = element(OBJ_CONNECTOR);
		connector->add_reference_to_child_object(OBJ_CONNECTOR_X);
		connector->add_reference_to_child_object(OBJ_CONNECTOR_Y);
		connector->add_reference_to_child_object(OBJ_CONNECTOR_TYPE);
		auto boom = element(OBJ_BOOM);
		for (std::uint16_t child : { OBJ_BOOM_X, OBJ_BOOM_Y, OBJ_BOOM_Z, OBJ_BOOM_WIDTH, OBJ_SECTION_CONTROL_STATE, OBJ_ACTUAL_1_16, OBJ_SETPOINT_1_16, OBJ_ACTUAL_RATE })
		{
			boom->add_reference_to_child_object(child);
		}
		if (rows > 16)
		{
			boom->add_reference_to_child_object(OBJ_ACTUAL_17_32);
			boom->add_reference_to_child_object(OBJ_SETPOINT_17_32);
		}
		for (std::uint8_t i = 0; i < rows; i++)
		{
			auto section = element(static_cast<std::uint16_t>(OBJ_SECTION + i));
			section->add_reference_to_child_object(static_cast<std::uint16_t>(OBJ_SECTION_X + i));
			section->add_reference_to_child_object(static_cast<std::uint16_t>(OBJ_SECTION_Y + i));
			section->add_reference_to_child_object(static_cast<std::uint16_t>(OBJ_SECTION_WIDTH + i));
		}
		(void)widthMm;
		return true;
	}

	void TcLink::start(std::shared_ptr<isobus::PartneredControlFunction> tcPartner,
	                   std::shared_ptr<isobus::InternalControlFunction> internal,
	                   std::shared_ptr<isobus::PartneredControlFunction> vtPartner,
	                   std::uint8_t rowCount,
	                   std::int32_t rowSpacingMm,
	                   std::int32_t offsetXMm,
	                   bool languageBg,
	                   const char *softwareVersion,
	                   const char *serialNumber)
	{
		rows = (rowCount > MAX_SECTIONS) ? MAX_SECTIONS : rowCount;
		widthMm = rows * rowSpacingMm;
		ddop = std::make_shared<isobus::DeviceDescriptorObjectPool>();
		if (!build_ddop(*ddop, internal->get_NAME().get_full_name(), rows, rowSpacingMm, offsetXMm, languageBg, softwareVersion, serialNumber))
		{
			return;
		}
		client = std::make_shared<isobus::TaskControllerClient>(tcPartner, internal, vtPartner);
		client->configure(ddop,
		                  1, // гредове
		                  rows, // секции
		                  0, // канали за позиционен контрол
		                  true, // документиране (TC-BAS)
		                  false, // TC-GEO без позиционен контрол
		                  false, // TC-GEO с позиционен контрол
		                  false, // peer control
		                  true); // TC-SC
		client->add_request_value_callback(&TcLink::request_value, this);
		client->add_value_command_callback(&TcLink::value_command, this);
		client->initialize(true);
	}

	bool TcLink::connected() const
	{
		return (nullptr != client) && client->get_is_connected();
	}

	TcInput TcLink::input()
	{
		TcInput in;
		in.connected = connected();
		if (in.connected && !wasConnected)
		{
			published = false;
			setpointReceived.store(false); // нова връзка – чакаме първата команда на TC
		}
		wasConnected = in.connected;
		in.sectionsKnown = in.connected && setpointReceived.load();
		in.sectionMask = in.sectionsKnown ? setpointMask.load() : 0;
		return in;
	}

	void TcLink::publish(std::uint32_t seedingMask, bool isWorking, std::uint16_t avgPopulation)
	{
		const bool actualChanged = (actualMask.exchange(seedingMask) != seedingMask);
		const bool workingChanged = (working.exchange(isWorking) != isWorking);
		const std::int32_t pop = (0xFFFF == avgPopulation) ? 0 : avgPopulation;
		const bool popChanged = (population.exchange(pop) != pop);
		if (!connected())
		{
			return;
		}
		if (actualChanged || !published)
		{
			client->on_value_changed_trigger(ELEMENT_BOOM, ddi(DataDescriptionIndex::ActualCondensedWorkState1_16));
			if (rows > 16)
			{
				client->on_value_changed_trigger(ELEMENT_BOOM, ddi(DataDescriptionIndex::ActualCondensedWorkState17_32));
			}
		}
		if (workingChanged || !published)
		{
			client->on_value_changed_trigger(ELEMENT_DEVICE, ddi(DataDescriptionIndex::ActualWorkState));
		}
		if (popChanged || !published)
		{
			client->on_value_changed_trigger(ELEMENT_BOOM, ddi(DataDescriptionIndex::ActualCountPerAreaApplicationRate));
		}
		if (!published)
		{
			client->on_value_changed_trigger(ELEMENT_BOOM, ddi(DataDescriptionIndex::SectionControlState));
		}
		published = true;
	}

	bool TcLink::request_value(std::uint16_t, std::uint16_t requestedDdi, std::int32_t &value, void *selfPtr)
	{
		auto self = static_cast<TcLink *>(selfPtr);
		switch (requestedDdi)
		{
			case ddi(DataDescriptionIndex::ActualWorkState):
				value = self->working.load() ? 1 : 0;
				break;
			case ddi(DataDescriptionIndex::ActualWorkingWidth):
				value = self->widthMm;
				break;
			case ddi(DataDescriptionIndex::SectionControlState):
				value = 1; // авто – секциите следват TC
				break;
			case ddi(DataDescriptionIndex::ActualCondensedWorkState1_16):
				value = static_cast<std::int32_t>(encode_condensed(self->actualMask.load(), self->rows, 0));
				break;
			case ddi(DataDescriptionIndex::ActualCondensedWorkState17_32):
				value = static_cast<std::int32_t>(encode_condensed(self->actualMask.load(), self->rows, 16));
				break;
			case ddi(DataDescriptionIndex::SetpointCondensedWorkState1_16):
				value = static_cast<std::int32_t>(encode_condensed(self->setpointMask.load(), self->rows, 0));
				break;
			case ddi(DataDescriptionIndex::SetpointCondensedWorkState17_32):
				value = static_cast<std::int32_t>(encode_condensed(self->setpointMask.load(), self->rows, 16));
				break;
			case ddi(DataDescriptionIndex::ActualCountPerAreaApplicationRate):
				value = self->population.load();
				break;
			default:
				value = 0;
				break;
		}
		return true;
	}

	bool TcLink::value_command(std::uint16_t, std::uint16_t commandedDdi, std::int32_t value, void *selfPtr)
	{
		auto self = static_cast<TcLink *>(selfPtr);
		const std::uint32_t v = static_cast<std::uint32_t>(value);
		if (ddi(DataDescriptionIndex::SetpointCondensedWorkState1_16) == commandedDdi)
		{
			const std::uint32_t keep = self->setpointMask.load() & 0xFFFF0000u;
			self->setpointMask.store(keep | decode_condensed(v, 0));
			self->setpointReceived.store(true);
		}
		else if (ddi(DataDescriptionIndex::SetpointCondensedWorkState17_32) == commandedDdi)
		{
			const std::uint32_t keep = self->setpointMask.load() & 0x0000FFFFu;
			self->setpointMask.store(keep | decode_condensed(v, 16));
			self->setpointReceived.store(true);
		}
		return true;
	}
} // namespace tc_link
