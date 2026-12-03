// Опашка от събития от CAN нишката (VT) към управляващата задача – логиката работи само в една нишка.
#pragma once

#include <cstdint>

namespace app_events
{
	enum class Type : std::uint8_t
	{
		SoftKey, ///< натиснат бутон на VT (objectId)
		NumericChange, ///< въведено число на VT (objectId, value)
	};

	struct Event
	{
		Type type;
		std::uint16_t objectId;
		std::uint32_t value;
	};

	void init();

	/// Не блокира. Връща false, ако опашката е пълна.
	bool post(const Event &event);

	/// Не блокира. Връща false, ако няма събитие.
	bool receive(Event &event);
} // namespace app_events
