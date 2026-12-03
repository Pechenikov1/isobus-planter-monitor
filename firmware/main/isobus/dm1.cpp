#include "dm1.hpp"

#include "isobus/hardware_integration/can_hardware_interface.hpp"

namespace dm1
{
	namespace
	{
		using FMI = isobus::DiagnosticProtocol::FailureModeIdentifier;
		using Lamp = isobus::DiagnosticProtocol::LampStatus;
	} // namespace

	void Dm1::start(std::shared_ptr<isobus::InternalControlFunction> internal, const char *softwareVersion, const char *serialNumber)
	{
		protocol = std::make_unique<isobus::DiagnosticProtocol>(internal);
		protocol->initialize();
		protocol->set_product_identification_code(serialNumber);
		protocol->set_product_identification_brand("Pechenikov");
		protocol->set_product_identification_model("ISOBUS planter monitor");
		protocol->set_software_id_field(0, softwareVersion);
		protocol->set_ecu_id_field(isobus::DiagnosticProtocol::ECUIdentificationFields::HardwareID, "seed_monitor DevKitC");
		protocol->set_ecu_id_field(isobus::DiagnosticProtocol::ECUIdentificationFields::SerialNumber, serialNumber);
		protocol->set_ecu_id_field(isobus::DiagnosticProtocol::ECUIdentificationFields::ManufacturerName, "Pechenikov");

		auto &functionalities = protocol->ControlFunctionFunctionalitiesMessageInterface;
		functionalities.set_functionality_is_supported(isobus::ControlFunctionFunctionalities::Functionalities::MinimumControlFunction, 1, true);
		functionalities.set_functionality_is_supported(isobus::ControlFunctionFunctionalities::Functionalities::UniversalTerminalWorkingSet, 1, true);
		functionalities.set_functionality_is_supported(isobus::ControlFunctionFunctionalities::Functionalities::TaskControllerBasicClient, 1, true);
		functionalities.set_functionality_is_supported(isobus::ControlFunctionFunctionalities::Functionalities::TaskControllerSectionControlClient, 1, true);
		functionalities.set_task_controller_section_control_client_option_state(1, 32);

		isobus::DiagnosticProtocol *raw = protocol.get();
		isobus::CANHardwareInterface::get_periodic_update_event_dispatcher().add_listener([raw]() { raw->update(); });
	}

	void Dm1::set(std::uint32_t spn, FMI fmi, bool active)
	{
		protocol->set_diagnostic_trouble_code_active(isobus::DiagnosticProtocol::DiagnosticTroubleCode(spn, fmi, Lamp::AmberWarningLampSolid), active);
	}

	void Dm1::set_status(const monitor::Status &st)
	{
		if (nullptr == protocol)
		{
			return;
		}
		const std::uint32_t skipChanged = st.skipAlarmRows ^ lastSkips;
		const std::uint32_t blockedChanged = st.blockedRows ^ lastBlocked;
		for (std::uint8_t i = 0; i < monitor::MAX_ROWS; i++)
		{
			const std::uint32_t bit = 1u << i;
			if (0 != (skipChanged & bit))
			{
				set(SPN_SKIPS_ROW1 + i, FMI::DataErratic, 0 != (st.skipAlarmRows & bit));
			}
			if (0 != (blockedChanged & bit))
			{
				set(SPN_BLOCKED_ROW1 + i, FMI::ConditionExists, 0 != (st.blockedRows & bit));
			}
		}
		lastSkips = st.skipAlarmRows;
		lastBlocked = st.blockedRows;
		if (st.noSpeed != lastNoSpeed)
		{
			set(SPN_NO_SPEED, FMI::AbnormalUpdateRate, st.noSpeed);
			lastNoSpeed = st.noSpeed;
		}
		if (st.vacuumLow != lastVacuum)
		{
			set(SPN_VACUUM, FMI::DataValidBelowNormalModeratelySevere, st.vacuumLow);
			lastVacuum = st.vacuumLow;
		}
		if (st.driveStopped != lastDrive)
		{
			set(SPN_DRIVE, FMI::MechanicalSystemNotResponding, st.driveStopped);
			lastDrive = st.driveStopped;
		}
	}
} // namespace dm1
